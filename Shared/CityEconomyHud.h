#pragma once

#include "CityRoute.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace CityGames
{
    enum class EEconomyActionRequestType
    {
        BuyProperty,
        DeclineBuy,
        AcknowledgeRent
    };

    struct FEconomyRequest
    {
        EEconomyActionRequestType Type = EEconomyActionRequestType::BuyProperty;
        int RequestingPlayerId = -1;
        int TileIndex = -1;
    };

    struct FPropertyOfferPrompt
    {
        bool bVisible = false;
        int TileIndex = -1;
        std::string TileName;
        int PurchasePrice = 0;
        int RentAmount = 0;
        int PlayerBalance = 0;
        bool bCanAfford = false;
        bool bBuyButtonEnabled = false;
        std::string Message;
    };

    struct FPlayerBalanceEntry
    {
        int PlayerId = -1;
        std::string DisplayName;
        int Balance = 0;
        int OwnedPropertyCount = 0;
        bool bIsActiveTurn = false;
    };

    struct FEconomyHudSnapshot
    {
        std::vector<FPlayerBalanceEntry> Players;
        FPropertyOfferPrompt Prompt;
        std::string LastTransactionBanner;
    };

    [[nodiscard]] inline FPropertyOfferPrompt BuildPurchasePrompt(
        int LocalPlayerId,
        int ActivePlayerId,
        int TileIndex,
        std::string_view TileName,
        int PurchasePrice,
        int RentAmount,
        int LocalBalance,
        bool bTileUnowned,
        bool bRequestPending = false)
    {
        FPropertyOfferPrompt Prompt;
        Prompt.TileIndex = TileIndex;
        Prompt.TileName = std::string(TileName);
        Prompt.PurchasePrice = PurchasePrice;
        Prompt.RentAmount = RentAmount;
        Prompt.PlayerBalance = LocalBalance;
        Prompt.bVisible =
            (LocalPlayerId >= 0) &&
            (LocalPlayerId == ActivePlayerId) &&
            (TileIndex >= 0) &&
            (TileIndex < TileCount) &&
            bTileUnowned &&
            (PurchasePrice > 0) &&
            (RentAmount >= 0) &&
            (LocalBalance >= 0);
        Prompt.bCanAfford = Prompt.bVisible && (LocalBalance >= PurchasePrice);
        Prompt.bBuyButtonEnabled = Prompt.bVisible && Prompt.bCanAfford && !bRequestPending;

        if (!Prompt.bVisible)
        {
            if (LocalPlayerId >= 0 && LocalPlayerId != ActivePlayerId)
            {
                Prompt.Message = "Satın alma işlemi yalnızca sıradaki oyuncu içindir.";
            }
            return Prompt;
        }

        if (bRequestPending)
        {
            Prompt.Message = "Satın alma isteği gönderildi, sunucu onayı bekleniyor.";
        }
        else if (!Prompt.bCanAfford)
        {
            Prompt.Message = "Yetersiz bakiye: bu mülkü satın almak için " +
                             std::to_string(PurchasePrice) + " gerekiyor.";
        }
        else
        {
            Prompt.Message = Prompt.TileName + " mülkünü " + std::to_string(PurchasePrice) +
                             " karşılığında satın alabilirsin (Kira: " +
                             std::to_string(RentAmount) + ").";
        }

        return Prompt;
    }

    [[nodiscard]] inline std::optional<FEconomyRequest> TryCreateBuyRequest(
        int LocalPlayerId,
        const FPropertyOfferPrompt& Prompt)
    {
        if (LocalPlayerId < 0 ||
            !Prompt.bVisible ||
            !Prompt.bBuyButtonEnabled ||
            !Prompt.bCanAfford ||
            Prompt.TileIndex < 0 ||
            Prompt.TileIndex >= TileCount)
        {
            return std::nullopt;
        }

        return FEconomyRequest{EEconomyActionRequestType::BuyProperty, LocalPlayerId, Prompt.TileIndex};
    }

    inline void ApplyServerEconomyUpdate(
        FEconomyHudSnapshot& Snapshot,
        int PlayerId,
        int NewBalance,
        int NewOwnedCount,
        int CounterpartyId,
        int CounterpartyNewBalance,
        std::string_view BannerMessage)
    {
        const bool bNeedsCounterparty = (CounterpartyId >= 0) && (CounterpartyId != PlayerId);
        if (NewOwnedCount < 0 || NewBalance < 0 || (bNeedsCounterparty && CounterpartyNewBalance < 0))
        {
            return;
        }

        FPlayerBalanceEntry* PrimaryEntry = nullptr;
        FPlayerBalanceEntry* CounterpartyEntry = nullptr;

        for (FPlayerBalanceEntry& Entry : Snapshot.Players)
        {
            if (Entry.PlayerId == PlayerId)
            {
                PrimaryEntry = &Entry;
            }
            else if (bNeedsCounterparty && Entry.PlayerId == CounterpartyId)
            {
                CounterpartyEntry = &Entry;
            }
        }

        if (PrimaryEntry == nullptr || (bNeedsCounterparty && CounterpartyEntry == nullptr))
        {
            return;
        }

        PrimaryEntry->Balance = NewBalance;
        PrimaryEntry->OwnedPropertyCount = NewOwnedCount;
        if (CounterpartyEntry != nullptr)
        {
            CounterpartyEntry->Balance = CounterpartyNewBalance;
        }

        Snapshot.LastTransactionBanner = std::string(BannerMessage);
        Snapshot.Prompt.bVisible = false;
        Snapshot.Prompt.bBuyButtonEnabled = false;
    }
}
