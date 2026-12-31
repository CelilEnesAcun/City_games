#include "../Shared/CityLanDiscoveryProtocol.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace CityGames;
    const auto Query = EncodeLanDiscoveryMessage({0x9abc1234u, 0});
    FLanDiscoveryMessage Received;
    assert(DecodeLanDiscoveryMessage(Query.data(), Query.size(), Received));
    assert(Received.SearchId == 0x9abc1234u && Received.GamePort == 0);

    const auto Reply = EncodeLanDiscoveryMessage({Received.SearchId, 65535});
    assert(DecodeLanDiscoveryMessage(Reply.data(), Reply.size(), Received));
    assert(Received.SearchId == 0x9abc1234u && Received.GamePort == 65535);

    auto DifferentProtocol = Query;
    ++DifferentProtocol[3];
    assert(!DecodeLanDiscoveryMessage(DifferentProtocol.data(), DifferentProtocol.size(), Received));
    assert(!DecodeLanDiscoveryMessage(Query.data(), Query.size() - 1, Received));
    assert(!DecodeLanDiscoveryMessage(Query.data(), Query.size() + 1, Received));

    std::cout << "PASS: LAN discovery query/reply encoding, version, and length checks.\n";
}
