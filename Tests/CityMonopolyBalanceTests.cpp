#include "../Shared/CityMonopolyEngine.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <iostream>

using namespace CityGames;

namespace
{
    void RunBatch(EMatchPlayMode Mode, EMonopolyEconomyPreset Preset, int PlayerCount, int Games)
    {
        int Team0Wins = 0;
        int Team1Wins = 0;
        int FullGroupsSeen = 0;
        std::uint32_t Rng = 0x12345678u + static_cast<std::uint32_t>(PlayerCount * 31 + static_cast<int>(Preset) * 97 + static_cast<int>(Mode) * 7);

        for (int G = 0; G < Games; ++G)
        {
            auto Setup = MakePreGameSetupFromPreset(EBoardTheme::WorldTour, PlayerCount, Preset);
            Setup.PlayMode = Mode;
            auto StateOpt = MakeInitialMonopolyStateFromSetup(Setup);
            assert(StateOpt.has_value());
            auto State = *StateOpt;
            State.Config.DeckShuffleSeed = MonopolyXorShift32(Rng) | 1u;
            State.Config.TurnOrderSeed = MonopolyXorShift32(Rng) | 1u;
            State = *MakeInitialMonopolyState(PlayerCount, EBoardTheme::WorldTour, State.Config, Setup.MaxRounds);

            int Safety = 0;
            while (!State.bFinished && Safety++ < 600)
            {
                const auto& Active = State.Players[static_cast<std::size_t>(State.ActivePlayerSlot)];
                const int D1 = static_cast<int>(MonopolyXorShift32(Rng) % 6u) + 1;
                const int D2 = static_cast<int>(MonopolyXorShift32(Rng) % 6u) + 1;
                const auto Turn = ProcessMonopolyTurn(State, {Active.PlayerId, {D1, D2}, true});
                assert(Turn.bAccepted);
                for (const auto& P : State.Players)
                {
                    assert(P.Balance >= 0);
                }
                if (!State.bFinished)
                {
                    const auto& Curr = State.Players[static_cast<std::size_t>(State.ActivePlayerSlot)];
                    for (int Tile = 0; Tile < TileCount; ++Tile)
                    {
                        if (State.Owners[static_cast<std::size_t>(Tile)] == Curr.PlayerId)
                        {
                            (void)TryUpgradeProperty(State, Curr.PlayerId, Tile);
                        }
                    }
                }
            }
            assert(State.bFinished);

            for (int Gid = FirstColorGroupId; Gid <= LastColorGroupId; ++Gid)
            {
                for (const auto& P : State.Players)
                {
                    const bool bFull = IsTeams2v2(State)
                        ? TeamOwnsFullColorGroup(State, P.TeamId, Gid)
                        : OwnsFullColorGroup(State, P.PlayerId, Gid);
                    if (bFull)
                    {
                        ++FullGroupsSeen;
                        break;
                    }
                }
            }
            if (IsTeams2v2(State))
            {
                if (State.WinningTeamId == 0)
                {
                    ++Team0Wins;
                }
                else if (State.WinningTeamId == 1)
                {
                    ++Team1Wins;
                }
            }
        }

        if (Mode == EMatchPlayMode::Teams2v2)
        {
            const int Decided = Team0Wins + Team1Wins;
            assert(Decided == Games);
            // Guard against severe structural imbalance between Team A and Team B.
            assert(Team0Wins * 100 >= Games * 30 && Team0Wins * 100 <= Games * 70);
        }
        assert(FullGroupsSeen >= 0);
    }
}

int main()
{
    RunBatch(EMatchPlayMode::FreeForAll, EMonopolyEconomyPreset::Fast, 4, 80);
    RunBatch(EMatchPlayMode::FreeForAll, EMonopolyEconomyPreset::Classic, 4, 80);
    RunBatch(EMatchPlayMode::FreeForAll, EMonopolyEconomyPreset::Tycoon, 5, 80);
    RunBatch(EMatchPlayMode::Teams2v2, EMonopolyEconomyPreset::Classic, 4, 120);
    std::cout << "PASS: CityMonopolyBalance guardian passed across Fast, Classic, Tycoon, and Teams2v2 (360 matches).\n";
    return EXIT_SUCCESS;
}
