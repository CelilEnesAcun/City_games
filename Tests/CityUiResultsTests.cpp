#include "../Shared/CityUiResults.h"

#include <cstdlib>
#include <iostream>

namespace
{
    using CityGames::AdvanceTileIndex;
    using CityGames::EUiActionType;
    using CityGames::EUiResultCode;
    using CityGames::FDiceRoll;
    using CityGames::FUiActionResult;
    using CityGames::MakeDiceUiResult;
    using CityGames::MakeEconomyState;
    using CityGames::MakeEconomyUiResult;
    using CityGames::MakeRejectedTurnUiResult;
    using CityGames::PayRent;
    using CityGames::PurchaseProperty;

    bool CheckResultWellFormed(const FUiActionResult& Result, bool ExpectedSuccess, int ExpectedAmount)
    {
        return Result.bSucceeded == ExpectedSuccess &&
            Result.Amount == ExpectedAmount &&
            !Result.StatusKey.empty() &&
            ((Result.Code == EUiResultCode::Ok) == ExpectedSuccess);
    }

    bool CheckEconomyUiResults()
    {
        auto State = MakeEconomyState(2, 100);
        const auto BuyOk = MakeEconomyUiResult(EUiActionType::PurchaseProperty, PurchaseProperty(State, 0, 1));
        if (!CheckResultWellFormed(BuyOk, true, 60) || BuyOk.ActingBalanceAfter != 40 ||
            BuyOk.StatusKey != "ok")
        {
            std::cerr << "BuyOk UI result mismatch\n";
            return false;
        }

        const auto BuyDup = MakeEconomyUiResult(EUiActionType::PurchaseProperty, PurchaseProperty(State, 1, 1));
        if (!CheckResultWellFormed(BuyDup, false, 0) ||
            BuyDup.Code != EUiResultCode::RejectedAlreadyOwned ||
            BuyDup.ActingBalanceAfter != 100)
        {
            std::cerr << "BuyDup UI result mismatch\n";
            return false;
        }

        const auto BuyPoor = MakeEconomyUiResult(EUiActionType::PurchaseProperty, PurchaseProperty(State, 1, 39));
        if (!CheckResultWellFormed(BuyPoor, false, 400) ||
            BuyPoor.Code != EUiResultCode::RejectedInsufficientFunds)
        {
            std::cerr << "BuyPoor UI result mismatch\n";
            return false;
        }

        const auto OwnTile = MakeEconomyUiResult(EUiActionType::PayRent, PayRent(State, 0, 1));
        if (!CheckResultWellFormed(OwnTile, false, 0) ||
            OwnTile.Code != EUiResultCode::RejectedOwnProperty)
        {
            std::cerr << "OwnTile UI result mismatch\n";
            return false;
        }

        const auto RentOk = MakeEconomyUiResult(EUiActionType::PayRent, PayRent(State, 1, 1));
        if (!CheckResultWellFormed(RentOk, true, 10) || RentOk.ActingBalanceAfter != 90 ||
            RentOk.CounterpartyPlayerId != 0)
        {
            std::cerr << "RentOk UI result mismatch\n";
            return false;
        }

        return true;
    }

    bool CheckDiceAndTurnUiResults()
    {
        const auto DiceOk = MakeDiceUiResult(0, 1500, AdvanceTileIndex(39, FDiceRoll{1, 1}));
        if (!CheckResultWellFormed(DiceOk, true, 2) || DiceOk.TileIndex != 1)
        {
            std::cerr << "DiceOk UI result mismatch\n";
            return false;
        }

        const auto DiceBad = MakeDiceUiResult(0, 1500, AdvanceTileIndex(0, FDiceRoll{0, 7}));
        if (!CheckResultWellFormed(DiceBad, false, 0) ||
            DiceBad.Code != EUiResultCode::RejectedInvalidDice)
        {
            std::cerr << "DiceBad UI result mismatch\n";
            return false;
        }

        const auto BadTurn = MakeRejectedTurnUiResult(EUiActionType::RollDice, 1, 1400, 5);
        if (!CheckResultWellFormed(BadTurn, false, 0) ||
            BadTurn.Code != EUiResultCode::RejectedInvalidTurn ||
            BadTurn.ActingBalanceAfter != 1400)
        {
            std::cerr << "BadTurn UI result mismatch\n";
            return false;
        }

        return true;
    }
}

int main()
{
    if (!CheckEconomyUiResults() || !CheckDiceAndTurnUiResults())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: UI result types carry amount and status for all accepted and rejected actions.\n";
    return EXIT_SUCCESS;
}
