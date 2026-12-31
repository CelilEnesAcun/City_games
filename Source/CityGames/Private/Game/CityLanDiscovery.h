#pragma once

#include "CoreMinimal.h"

class FSocket;

struct FCityDiscoveredLanRoom
{
    FString Address;
    int32 Port = 0;

    bool operator==(const FCityDiscoveredLanRoom& Other) const
    {
        return Address == Other.Address && Port == Other.Port;
    }
};

class FCityLanDiscovery
{
public:
    ~FCityLanDiscovery();

    bool StartSearch();
    void CancelSearch();
    void TickSearch();
    void TickHost(int32 JoinableGamePort);

    bool IsSearching() const { return SearchSocket != nullptr; }
    const TArray<FCityDiscoveredLanRoom>& GetRooms() const { return Rooms; }

private:
    FSocket* HostSocket = nullptr;
    FSocket* SearchSocket = nullptr;
    double NextHostBindRetryTime = 0.0;

    uint32 SearchId = 0;
    double SearchDeadline = 0.0;
    double NextBroadcastTime = 0.0;
    TArray<FCityDiscoveredLanRoom> Rooms;
};
