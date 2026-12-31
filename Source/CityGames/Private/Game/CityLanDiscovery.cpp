#include "Game/CityLanDiscovery.h"

#include "CityLanDiscoveryProtocol.h"
#include "Common/UdpSocketBuilder.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "Misc/Guid.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace
{
    constexpr double SearchSeconds = 1.75;
    constexpr double BroadcastIntervalSeconds = 0.35;
    constexpr double HostBindRetryIntervalSeconds = 2.0;
    constexpr int32 MaxPacketsPerTick = 16;
    constexpr int32 MaxRooms = 16;

    void CloseDiscoverySocket(FSocket*& Socket)
    {
        if (Socket)
        {
            if (ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
            {
                Sockets->DestroySocket(Socket);
            }
            Socket = nullptr;
        }
    }
}

FCityLanDiscovery::~FCityLanDiscovery()
{
    CloseDiscoverySocket(HostSocket);
    CloseDiscoverySocket(SearchSocket);
}

bool FCityLanDiscovery::StartSearch()
{
    CancelSearch();
    ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!Sockets)
    {
        return false;
    }

    SearchSocket = FUdpSocketBuilder(TEXT("CityGames LAN room search"))
        .AsNonBlocking()
        .BoundToPort(0)
        .Build();
    if (!SearchSocket || !SearchSocket->SetBroadcast(true))
    {
        CloseDiscoverySocket(SearchSocket);
        return false;
    }

    SearchId = FGuid::NewGuid().A;
    const double Now = FPlatformTime::Seconds();
    SearchDeadline = Now + SearchSeconds;

    const TSharedRef<FInternetAddr> Broadcast = Sockets->CreateInternetAddr();
    Broadcast->SetBroadcastAddress();
    Broadcast->SetPort(CityGames::LanDiscoveryPort);
    const auto Query = CityGames::EncodeLanDiscoveryMessage({SearchId, 0});
    int32 Sent = 0;
    if (!SearchSocket->SendTo(Query.data(), static_cast<int32>(Query.size()), Sent, *Broadcast) ||
        Sent != static_cast<int32>(Query.size()))
    {
        CloseDiscoverySocket(SearchSocket);
        return false;
    }

    NextBroadcastTime = Now + BroadcastIntervalSeconds;
    TickSearch();
    return true;
}

void FCityLanDiscovery::CancelSearch()
{
    CloseDiscoverySocket(SearchSocket);
    Rooms.Reset();
}

void FCityLanDiscovery::TickSearch()
{
    if (!SearchSocket)
    {
        return;
    }

    ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!Sockets)
    {
        CloseDiscoverySocket(SearchSocket);
        return;
    }

    const double Now = FPlatformTime::Seconds();
    if (Now >= NextBroadcastTime && Now < SearchDeadline)
    {
        const TSharedRef<FInternetAddr> Broadcast = Sockets->CreateInternetAddr();
        Broadcast->SetBroadcastAddress();
        Broadcast->SetPort(CityGames::LanDiscoveryPort);
        const auto Query = CityGames::EncodeLanDiscoveryMessage({SearchId, 0});
        int32 Sent = 0;
        SearchSocket->SendTo(Query.data(), static_cast<int32>(Query.size()), Sent, *Broadcast);
        NextBroadcastTime = Now + BroadcastIntervalSeconds;
    }

    const TSharedRef<FInternetAddr> Source = Sockets->CreateInternetAddr();
    uint32 PendingSize = 0;
    for (int32 PacketIndex = 0;
        PacketIndex < MaxPacketsPerTick && SearchSocket->HasPendingData(PendingSize);
        ++PacketIndex)
    {
        uint8 Data[CityGames::FLanDiscoveryPacket{}.size() + 1];
        int32 Read = 0;
        if (!SearchSocket->RecvFrom(Data, sizeof(Data), Read, *Source))
        {
            if (Sockets->GetLastErrorCode() == SE_EMSGSIZE)
            {
                continue;
            }
            break;
        }

        CityGames::FLanDiscoveryMessage Message;
        if (CityGames::DecodeLanDiscoveryMessage(Data, Read, Message) &&
            Message.SearchId == SearchId && Message.GamePort != 0 &&
            Source->GetPort() == CityGames::LanDiscoveryPort && Rooms.Num() < MaxRooms)
        {
            Rooms.AddUnique(FCityDiscoveredLanRoom{Source->ToString(false), Message.GamePort});
        }
    }

    if (Now >= SearchDeadline)
    {
        CloseDiscoverySocket(SearchSocket);
    }
}

void FCityLanDiscovery::TickHost(int32 JoinableGamePort)
{
    if (JoinableGamePort <= 0 || JoinableGamePort > 65535)
    {
        CloseDiscoverySocket(HostSocket);
        NextHostBindRetryTime = 0.0;
        return;
    }

    ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!Sockets)
    {
        CloseDiscoverySocket(HostSocket);
        return;
    }

    const double Now = FPlatformTime::Seconds();
    if (!HostSocket && Now >= NextHostBindRetryTime)
    {
        NextHostBindRetryTime = Now + HostBindRetryIntervalSeconds;
        HostSocket = FUdpSocketBuilder(TEXT("CityGames LAN room responder"))
            .AsNonBlocking()
            .AsReusable()
            .BoundToPort(CityGames::LanDiscoveryPort)
            .Build();
        if (!HostSocket)
        {
            UE_LOG(LogTemp, Warning, TEXT("CityGames LAN discovery could not bind UDP %d; will retry."), CityGames::LanDiscoveryPort);
        }
    }
    if (!HostSocket)
    {
        return;
    }

    const TSharedRef<FInternetAddr> Source = Sockets->CreateInternetAddr();
    uint32 PendingSize = 0;
    for (int32 PacketIndex = 0;
        PacketIndex < MaxPacketsPerTick && HostSocket->HasPendingData(PendingSize);
        ++PacketIndex)
    {
        uint8 Data[CityGames::FLanDiscoveryPacket{}.size() + 1];
        int32 Read = 0;
        if (!HostSocket->RecvFrom(Data, sizeof(Data), Read, *Source))
        {
            if (Sockets->GetLastErrorCode() == SE_EMSGSIZE)
            {
                continue;
            }
            break;
        }

        CityGames::FLanDiscoveryMessage Query;
        if (CityGames::DecodeLanDiscoveryMessage(Data, Read, Query) && Query.GamePort == 0)
        {
            const auto Reply = CityGames::EncodeLanDiscoveryMessage({
                Query.SearchId, static_cast<uint16>(JoinableGamePort)
            });
            int32 Sent = 0;
            HostSocket->SendTo(Reply.data(), static_cast<int32>(Reply.size()), Sent, *Source);
        }
    }
}
