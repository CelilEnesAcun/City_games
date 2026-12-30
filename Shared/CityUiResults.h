#pragma once

#include "CityDiceMovement.h"
#include "CityEconomy.h"

#include <optional>
#include <string_view>

namespace CityGames
{
    enum class EUiActionType
    {
        RollDice,
        PurchaseProperty,
        PayRent,
        EndTurn,
        SpecialEvent
    };

    enum class EUiResultCode
    {
        Ok,
        RejectedInvalidTurn,
        RejectedInvalidDice,
        RejectedInsufficientFunds,
        RejectedAlreadyOwned,
        RejectedNotPurchasable,
        RejectedOwnProperty,
        RejectedNoRentDue,
        RejectedInvalidState
    };

    struct FUiActionResult
    {
        EUiActionType Action;
        EUiResultCode Code;
        bool bSucceeded;
        int ActingPlayerId;
        int CounterpartyPlayerId;
        int TileIndex;
        int Amount;
        int ActingBalanceAfter;
        std::string_view StatusKey;
    };

    [[nodiscard]] constexpr std::string_view ToStatusKey(EUiResultCode Code)
    {
        switch (Code)
        {
        case EUiResultCode::Ok:
            return "ok";
        case EUiResultCode::RejectedInvalidTurn:
            return "rejected_invalid_turn";
        case EUiResultCode::RejectedInvalidDice:
            return "rejected_invalid_dice";
        case EUiResultCode::RejectedInsufficientFunds:
            return "rejected_insufficient_funds";
        case EUiResultCode::RejectedAlreadyOwned:
            return "rejected_already_owned";
        case EUiResultCode::RejectedNotPurchasable:
            return "rejected_not_purchasable";
        case EUiResultCode::RejectedOwnProperty:
            return "rejected_own_property";
        case EUiResultCode::RejectedNoRentDue:
            return "rejected_no_rent_due";
        case EUiResultCode::RejectedInvalidState:
            return "rejected_invalid_state";
        }
        return "rejected_invalid_state";
    }

    [[nodiscard]] constexpr EUiResultCode MapEconomyStatus(EEconomyStatus Status)
    {
        switch (Status)
        {
        case EEconomyStatus::Success:
            return EUiResultCode::Ok;
        case EEconomyStatus::AlreadyOwned:
            return EUiResultCode::RejectedAlreadyOwned;
        case EEconomyStatus::InsufficientFunds:
            return EUiResultCode::RejectedInsufficientFunds;
        case EEconomyStatus::TileNotPurchasable:
            return EUiResultCode::RejectedNotPurchasable;
        case EEconomyStatus::OwnProperty:
            return EUiResultCode::RejectedOwnProperty;
        case EEconomyStatus::NoRentDue:
            return EUiResultCode::RejectedNoRentDue;
        case EEconomyStatus::InvalidPlayer:
        case EEconomyStatus::InvalidTile:
            return EUiResultCode::RejectedInvalidState;
        }
        return EUiResultCode::RejectedInvalidState;
    }

    [[nodiscard]] constexpr FUiActionResult MakeEconomyUiResult(
        EUiActionType Action,
        const FEconomyTransaction& Transaction)
    {
        const EUiResultCode Code = MapEconomyStatus(Transaction.Status);
        return FUiActionResult{
            Action,
            Code,
            Code == EUiResultCode::Ok,
            Transaction.ActingPlayerId,
            Transaction.CounterpartyPlayerId,
            Transaction.TileIndex,
            Transaction.Amount,
            Transaction.ActingBalanceAfter,
            ToStatusKey(Code)
        };
    }

    [[nodiscard]] constexpr FUiActionResult MakeDiceUiResult(
        int PlayerId,
        int CurrentBalance,
        const std::optional<FMoveOutcome>& Move)
    {
        if (!Move)
        {
            return FUiActionResult{
                EUiActionType::RollDice,
                EUiResultCode::RejectedInvalidDice,
                false,
                PlayerId,
                UnownedTile,
                -1,
                0,
                CurrentBalance,
                ToStatusKey(EUiResultCode::RejectedInvalidDice)
            };
        }
        return FUiActionResult{
            EUiActionType::RollDice,
            EUiResultCode::Ok,
            true,
            PlayerId,
            UnownedTile,
            Move->NewIndex,
            Move->TotalSteps,
            CurrentBalance,
            ToStatusKey(EUiResultCode::Ok)
        };
    }

    [[nodiscard]] constexpr FUiActionResult MakeRejectedTurnUiResult(
        EUiActionType Action,
        int PlayerId,
        int CurrentBalance,
        int TileIndex)
    {
        return FUiActionResult{
            Action,
            EUiResultCode::RejectedInvalidTurn,
            false,
            PlayerId,
            UnownedTile,
            TileIndex,
            0,
            CurrentBalance,
            ToStatusKey(EUiResultCode::RejectedInvalidTurn)
        };
    }
}
