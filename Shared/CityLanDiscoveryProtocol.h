#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace CityGames
{
    inline constexpr std::uint16_t LanDiscoveryPort = 17777;

    struct FLanDiscoveryMessage
    {
        std::uint32_t SearchId = 0;
        // Zero identifies a query. A reply contains the host's game port.
        std::uint16_t GamePort = 0;
    };

    using FLanDiscoveryPacket = std::array<std::uint8_t, 10>;

    inline FLanDiscoveryPacket EncodeLanDiscoveryMessage(const FLanDiscoveryMessage& Message)
    {
        return {
            'C', 'G', 'L', 1,
            static_cast<std::uint8_t>(Message.SearchId >> 24),
            static_cast<std::uint8_t>(Message.SearchId >> 16),
            static_cast<std::uint8_t>(Message.SearchId >> 8),
            static_cast<std::uint8_t>(Message.SearchId),
            static_cast<std::uint8_t>(Message.GamePort >> 8),
            static_cast<std::uint8_t>(Message.GamePort)
        };
    }

    inline bool DecodeLanDiscoveryMessage(
        const std::uint8_t* Data, std::size_t Size, FLanDiscoveryMessage& OutMessage)
    {
        if (!Data || Size != FLanDiscoveryPacket{}.size() ||
            Data[0] != 'C' || Data[1] != 'G' || Data[2] != 'L' || Data[3] != 1)
        {
            return false;
        }

        OutMessage.SearchId =
            (static_cast<std::uint32_t>(Data[4]) << 24) |
            (static_cast<std::uint32_t>(Data[5]) << 16) |
            (static_cast<std::uint32_t>(Data[6]) << 8) |
            static_cast<std::uint32_t>(Data[7]);
        OutMessage.GamePort = static_cast<std::uint16_t>((Data[8] << 8) | Data[9]);
        return true;
    }
}
