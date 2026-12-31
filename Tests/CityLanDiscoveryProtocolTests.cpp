#include "../Shared/CityLanDiscoveryProtocol.h"

#include <cstdlib>
#include <iostream>

static void Expect(bool Cond, const char* Msg)
{
    if (!Cond)
    {
        std::cerr << "FAIL: " << Msg << "\n";
        std::exit(1);
    }
}

int main()
{
    using namespace CityGames;
    const auto Query = EncodeLanDiscoveryMessage({0x9abc1234u, 0});
    FLanDiscoveryMessage Received;
    Expect(DecodeLanDiscoveryMessage(Query.data(), Query.size(), Received), "Decode query");
    Expect(Received.SearchId == 0x9abc1234u && Received.GamePort == 0, "Query fields match");

    const auto Reply = EncodeLanDiscoveryMessage({Received.SearchId, 65535});
    Expect(DecodeLanDiscoveryMessage(Reply.data(), Reply.size(), Received), "Decode reply");
    Expect(Received.SearchId == 0x9abc1234u && Received.GamePort == 65535, "Reply fields match");

    auto DifferentProtocol = Query;
    ++DifferentProtocol[3];
    Expect(!DecodeLanDiscoveryMessage(DifferentProtocol.data(), DifferentProtocol.size(), Received), "Wrong version rejected");

    auto BadMagic = Query;
    BadMagic[0] = 'X';
    Expect(!DecodeLanDiscoveryMessage(BadMagic.data(), BadMagic.size(), Received), "Bad magic rejected");

    Expect(!DecodeLanDiscoveryMessage(nullptr, Query.size(), Received), "Null buffer rejected");
    Expect(!DecodeLanDiscoveryMessage(Query.data(), 0, Received), "Zero length rejected");
    Expect(!DecodeLanDiscoveryMessage(Query.data(), Query.size() - 1, Received), "Short packet rejected");
    Expect(!DecodeLanDiscoveryMessage(Query.data(), Query.size() + 1, Received), "Long packet rejected");

    std::cout << "PASS: LAN discovery query/reply encoding, version, magic, null, and length checks.\n";
    return 0;
}
