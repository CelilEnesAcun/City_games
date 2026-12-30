#include "../Shared/CityGameRules.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
    using CityGames::ChanceReward;
    using CityGames::CommunityCost;
    using CityGames::ComputeNetWorth;
    using CityGames::CountActivePlayers;
    using CityGames::EGameEndReason;
    using CityGames::FDiceRoll;
    using CityGames::FTurnInput;
    using CityGames::MakeInitialGameState;
    using CityGames::PassStartBonus;
    using CityGames::PenaltyFine;
    using CityGames::PenaltyTileIndex;
    using CityGames::ProcessTurn;
    using CityGames::TaxAmount;
    using CityGames::UnownedTile;

    bool CheckRejectedState()
    {
        auto State = MakeInitialGameState(2, 500).value();
        const FTurnInput Roll{0, {1, 2}, true, false};
        State.Owners[3] = 99;
        if (ProcessTurn(State, Roll).bAccepted || State.CompletedTurns != 0 ||
            State.Players[0].Balance != 500 || State.Players[0].TileIndex != 0)
        {
            std::cerr << "Missing property owner consumed a turn or cash\n";
            return false;
        }

        State.Owners[3] = UnownedTile;
        auto Tiles = CityGames::DefaultBoardTiles;
        Tiles[3].PurchasePrice = -10;
        if (ProcessTurn(State, Roll, Tiles).bAccepted || State.Players[0].Balance != 500 ||
            State.Owners[3] != UnownedTile || State.CompletedTurns != 0)
        {
            std::cerr << "Invalid property price changed the game state\n";
            return false;
        }

        for (const int Slot : {-1, 2})
        {
            State.ActivePlayerSlot = Slot;
            if (ProcessTurn(State, Roll).bAccepted || State.CompletedTurns != 0)
            {
                std::cerr << "Invalid active slot accepted\n";
                return false;
            }
        }
        return true;
    }

    bool CheckSpecialEventsAndBoundaries()
    {
        if (MakeInitialGameState(1) || MakeInitialGameState(6))
        {
            std::cerr << "Accepted invalid player count\n";
            return false;
        }

        // Tax, Chance, Community, GoToPenalty + SkipTurn, PassStartBonus.
        auto OptState = MakeInitialGameState(2, 1000, 20);
        if (!OptState)
        {
            return false;
        }
        auto& State = *OptState;

        // Out-of-turn player rejected.
        if (ProcessTurn(State, FTurnInput{1, FDiceRoll{1, 1}, false, false}).bAccepted)
        {
            std::cerr << "Accepted out-of-turn action\n";
            return false;
        }

        // Player 0 moves 0 -> 4 (Tax, -150).
        const auto TaxTurn = ProcessTurn(State, FTurnInput{0, FDiceRoll{2, 2}, false, false});
        if (!TaxTurn.bAccepted || TaxTurn.NewTileIndex != 4 || TaxTurn.BalanceAfter != 1000 - TaxAmount)
        {
            std::cerr << "Tax tile event failed\n";
            return false;
        }

        // Player 1 moves 0 -> 7 (Chance, +100).
        const auto ChanceTurn = ProcessTurn(State, FTurnInput{1, FDiceRoll{3, 4}, false, false});
        if (!ChanceTurn.bAccepted || ChanceTurn.NewTileIndex != 7 || ChanceTurn.BalanceAfter != 1000 + ChanceReward)
        {
            std::cerr << "Chance tile event failed\n";
            return false;
        }

        // Player 0 lands on tile 2 (Community, -50) from tile 39.
        State.Players[0].TileIndex = 39;
        const auto CommTurn = ProcessTurn(State, FTurnInput{0, FDiceRoll{1, 2}, false, false});
        if (!CommTurn.bAccepted || !CommTurn.bPassedStart || CommTurn.NewTileIndex != 2 ||
            CommTurn.BalanceAfter != (1000 - TaxAmount) + PassStartBonus - CommunityCost)
        {
            std::cerr << "PassStart + Community event failed\n";
            return false;
        }

        // Player 1 moves from 25 -> 30 (GoToPenalty -> tile 10, -100, skip 1 turn).
        State.Players[1].TileIndex = 25;
        const auto PenTurn = ProcessTurn(State, FTurnInput{1, FDiceRoll{2, 3}, false, false});
        if (!PenTurn.bAccepted || !PenTurn.bSentToPenalty || PenTurn.NewTileIndex != PenaltyTileIndex ||
            PenTurn.BalanceAfter != (1000 + ChanceReward) - PenaltyFine ||
            State.Players[1].SkipTurns != 1)
        {
            std::cerr << "GoToPenalty event failed\n";
            return false;
        }

        // Player 0 buys tile 3 (price 60) -> exact 0 balance must NOT bankupt.
        State.Players[0].TileIndex = 1;
        State.Players[0].Balance = 60;
        const auto ExactZero = ProcessTurn(State, FTurnInput{0, FDiceRoll{1, 1}, true, false});
        if (!ExactZero.bAccepted || !ExactZero.bPurchased || ExactZero.bBankrupted ||
            ExactZero.BalanceAfter != 0 || State.Owners[3] != 0)
        {
            std::cerr << "Exact zero balance boundary failed\n";
            return false;
        }

        // Player 1 skips turn due to penalty.
        const auto SkipTurn = ProcessTurn(State, FTurnInput{1, FDiceRoll{6, 6}, false, false});
        if (!SkipTurn.bAccepted || !SkipTurn.bSkippedTurn || SkipTurn.NewTileIndex != PenaltyTileIndex ||
            State.Players[1].SkipTurns != 0)
        {
            std::cerr << "Penalty skip turn failed\n";
            return false;
        }

        return true;
    }

    CityGames::FGameState RunRecorded4PlayerGame()
    {
        auto State = *MakeInitialGameState(4, 150, 40);
        const std::vector<FTurnInput> Log = {
            // P0: 0 -> 3 (buys tile 3 for 60, balance 90).
            {0, {1, 2}, true, false},
            // P1: 0 -> 4 (Tax -150, balance 0, survives).
            {1, {2, 2}, false, false},
            // P2 disconnects on its turn.
            {2, {1, 1}, false, true},
            // P3: 0 -> 4 (Tax -150, balance 0).
            {3, {2, 2}, false, false},
            // P0: 3 -> 15 (Dogu Istasyonu, no buy, balance 90).
            {0, {6, 6}, false, false},
            // P1: 4 -> 16 (Palmiye Sokagi, no buy, balance 0).
            {1, {6, 6}, false, false},
            // P3 disconnects on its turn.
            {3, {1, 1}, false, true},
            // P0: 15 -> 27 (Cicekci Yolu, no buy, balance 90).
            {0, {6, 6}, false, false}
        };
        for (const auto& Input : Log)
        {
            (void)ProcessTurn(State, Input);
        }
        // Invalid roll for P1 must be rejected without advancing turn.
        if (ProcessTurn(State, FTurnInput{1, FDiceRoll{0, 0}, false, false}).bAccepted)
        {
            return State;
        }
        // P1 moves from 15 -> 17 (Community -50) with 0 balance -> bankrupt, P0 wins.
        State.Players[1].TileIndex = 15;
        (void)ProcessTurn(State, FTurnInput{1, FDiceRoll{1, 1}, false, false});
        return State;
    }

    bool Check4PlayerLastStandingReplay()
    {
        const auto RunA = RunRecorded4PlayerGame();
        const auto RunB = RunRecorded4PlayerGame();
        if (!RunA.bFinished || RunA.EndReason != EGameEndReason::LastPlayerStanding ||
            RunA.WinnerPlayerId != 0 || CountActivePlayers(RunA) != 1 ||
            !RunA.Players[1].bBankrupt || !RunA.Players[2].bDisconnected || !RunA.Players[3].bDisconnected)
        {
            std::cerr << "4-player LastPlayerStanding game ended unexpectedly\n";
            return false;
        }
        if (RunA.WinnerPlayerId != RunB.WinnerPlayerId ||
            RunA.CompletedTurns != RunB.CompletedTurns ||
            RunA.EndReason != RunB.EndReason ||
            RunA.Players[0].Balance != RunB.Players[0].Balance)
        {
            std::cerr << "4-player replay is not deterministic\n";
            return false;
        }
        // Turn after game ended must be rejected.
        auto Copy = RunA;
        if (ProcessTurn(Copy, FTurnInput{0, FDiceRoll{1, 1}, false, false}).bAccepted)
        {
            std::cerr << "Accepted turn after game finished\n";
            return false;
        }
        // Verify disconnected/bankrupt players own no tiles.
        for (int Owner : RunA.Owners)
        {
            if (Owner == 1 || Owner == 2 || Owner == 3)
            {
                std::cerr << "Inactive player retained property ownership\n";
                return false;
            }
        }
        return true;
    }

    bool Check5PlayerMaxRoundsReplay()
    {
        auto Run = []()
        {
            auto State = *MakeInitialGameState(5, 1000, 10);
            const std::vector<FTurnInput> Log = {
                {0, {1, 2}, true,  false}, // P0 buys tile 3 (60)
                {1, {3, 3}, true,  false}, // P1 buys tile 6 (100)
                {2, {3, 4}, false, false}, // P2 Chance (+100)
                {3, {2, 2}, false, false}, // P3 Tax (-150)
                {4, {4, 5}, true,  false}, // P4 buys tile 9 (120)
                {0, {1, 3}, false, false}, // P0 Chance (+100)
                {1, {1, 1}, false, false}, // P1 tile 8
                {2, {2, 3}, false, false}, // P2 tile 12
                {3, {1, 2}, false, false}, // P3 Chance (+100)
                {4, {1, 1}, false, false}  // P4 tile 11 -> 10 turns completed
            };
            for (const auto& Input : Log)
            {
                (void)ProcessTurn(State, Input);
            }
            return State;
        };

        const auto RunA = Run();
        const auto RunB = Run();
        if (!RunA.bFinished || RunA.EndReason != EGameEndReason::MaxRoundsReached ||
            RunA.CompletedTurns != 10 || RunA.WinnerPlayerId != 0)
        {
            std::cerr << "5-player MaxRoundsReached game ended unexpectedly (winner="
                      << RunA.WinnerPlayerId << ")\n";
            return false;
        }
        if (ComputeNetWorth(RunA, 0) != ComputeNetWorth(RunB, 0) ||
            RunA.WinnerPlayerId != RunB.WinnerPlayerId)
        {
            std::cerr << "5-player replay is not deterministic\n";
            return false;
        }
        return true;
    }

    bool CheckCu8PurchaseAndRentScenario()
    {
        auto State = *MakeInitialGameState(2, 500, 10);
        const auto Turn0 = ProcessTurn(State, FTurnInput{0, FDiceRoll{1, 2}, true, false});
        if (!Turn0.bAccepted || !Turn0.bPurchased || Turn0.NewTileIndex != 3 ||
            Turn0.BalanceAfter != 440 || State.Owners[3] != 0)
        {
            std::cerr << "CU8 GameRules buy turn failed\n";
            return false;
        }
        const auto Turn1 = ProcessTurn(State, FTurnInput{1, FDiceRoll{1, 2}, false, false});
        if (!Turn1.bAccepted || !Turn1.bPaidRent || Turn1.NewTileIndex != 3 ||
            State.Players[0].Balance != 452 || State.Players[1].Balance != 488)
        {
            std::cerr << "CU8 GameRules rent turn failed\n";
            return false;
        }
        return true;
    }

    bool CheckZeroBalanceRentBankruptcy()
    {
        auto State = *MakeInitialGameState(2, 500, 10);
        State.Owners[3] = 0;
        State.Players[1].Balance = 0;
        // Skip P0 turn cleanly.
        (void)ProcessTurn(State, FTurnInput{0, FDiceRoll{1, 1}, false, false});
        const int OwnerBefore = State.Players[0].Balance;
        const auto RentTurn = ProcessTurn(State, FTurnInput{1, FDiceRoll{1, 2}, false, false});
        if (!RentTurn.bAccepted || !RentTurn.bBankrupted || RentTurn.bPaidRent ||
            State.Players[0].Balance != OwnerBefore)
        {
            std::cerr << "Zero-balance rent bankruptcy reported bPaidRent incorrectly\n";
            return false;
        }
        return true;
    }

    bool CheckOverflowSafety()
    {
        constexpr int IntMax = std::numeric_limits<int>::max();
        auto State = *MakeInitialGameState(2, IntMax, 10);
        State.Players[0].TileIndex = 39;
        // Cross start (+PassStartBonus).
        const auto StartTurn = ProcessTurn(State, FTurnInput{0, FDiceRoll{1, 1}, false, false});
        if (!StartTurn.bAccepted || !StartTurn.bPassedStart || StartTurn.BalanceAfter != IntMax)
        {
            std::cerr << "PassStartBonus overflow guard failed\n";
            return false;
        }
        // Chance (+ChanceReward).
        State.Players[1].TileIndex = 5;
        const auto ChanceTurn = ProcessTurn(State, FTurnInput{1, FDiceRoll{1, 1}, false, false});
        if (!ChanceTurn.bAccepted || ChanceTurn.BalanceAfter != IntMax)
        {
            std::cerr << "ChanceReward overflow guard failed\n";
            return false;
        }
        State.Owners[3] = 0;
        if (ComputeNetWorth(State, 0) != IntMax)
        {
            std::cerr << "ComputeNetWorth overflow guard failed\n";
            return false;
        }
        // Tie-break at INT_MAX must compare true 64-bit net worth (P1 owns +400 > P0 +60).
        auto TieState = *MakeInitialGameState(2, IntMax, 1);
        TieState.Owners[1] = 0;  // +60
        TieState.Owners[39] = 1; // +400
        TieState.CompletedTurns = 1;
        CityGames::EvaluateGameEnd(TieState);
        if (!TieState.bFinished || TieState.WinnerPlayerId != 1)
        {
            std::cerr << "64-bit net worth tie-break at INT_MAX failed\n";
            return false;
        }
        // Rent saturation must conserve money (owner gains headroom 5, visitor loses 5).
        auto CapState = *MakeInitialGameState(2, 100, 10);
        CapState.Owners[3] = 0; // rent 12
        CapState.Players[0].TileIndex = 18;
        CapState.Players[0].Balance = IntMax - 5;
        (void)ProcessTurn(CapState, FTurnInput{0, FDiceRoll{1, 1}, false, false}); // lands on 20 (FreeParking)
        const auto CapRent = ProcessTurn(CapState, FTurnInput{1, FDiceRoll{1, 2}, false, false});
        if (!CapRent.bAccepted || !CapRent.bPaidRent ||
            CapState.Players[0].Balance != IntMax || CapState.Players[1].Balance != 95)
        {
            std::cerr << "Rent headroom conservation failed\n";
            return false;
        }
        // Corrupted negative balance must never subtract money from rent recipient.
        auto NegState = *MakeInitialGameState(2, 100, 10);
        NegState.Owners[3] = 0;
        NegState.Players[0].TileIndex = 18;
        NegState.Players[1].Balance = -50;
        (void)ProcessTurn(NegState, FTurnInput{0, FDiceRoll{1, 1}, false, false}); // lands on 20 (FreeParking)
        const auto NegRent = ProcessTurn(NegState, FTurnInput{1, FDiceRoll{1, 2}, false, false});
        if (!NegRent.bAccepted || !NegRent.bBankrupted || NegRent.bPaidRent ||
            NegState.Players[0].Balance != 100 || NegState.Players[1].Balance != 0)
        {
            std::cerr << "Negative balance rent corrupted owner balance\n";
            return false;
        }
        return true;
    }
}

int main()
{
    if (!CheckRejectedState() ||
        !CheckSpecialEventsAndBoundaries() ||
        !Check4PlayerLastStandingReplay() ||
        !Check5PlayerMaxRoundsReplay() ||
        !CheckCu8PurchaseAndRentScenario() ||
        !CheckZeroBalanceRentBankruptcy() ||
        !CheckOverflowSafety())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: special events, boundary rules, and 4-5 player deterministic end-game logs verified.\n";
    return EXIT_SUCCESS;
}
