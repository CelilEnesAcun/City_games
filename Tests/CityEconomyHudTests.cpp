#include "../Shared/CityEconomyHud.h"

#include <cstdlib>
#include <iostream>

namespace
{
    using CityGames::ApplyServerEconomyUpdate;
    using CityGames::BuildPurchasePrompt;
    using CityGames::EEconomyActionRequestType;
    using CityGames::FEconomyHudSnapshot;
    using CityGames::FEconomyRequest;
    using CityGames::FPlayerBalanceEntry;
    using CityGames::FPropertyOfferPrompt;
    using CityGames::TileCount;
    using CityGames::TryCreateBuyRequest;

    bool CheckPurchasePromptAndRequestOnly()
    {
        FEconomyHudSnapshot Snapshot;
        Snapshot.Players = {
            FPlayerBalanceEntry{1, "Oyuncu 1", 1500, 1, true},
            FPlayerBalanceEntry{2, "Oyuncu 2", 1500, 2, false}
        };

        const int InitialBalance = Snapshot.Players[0].Balance;
        Snapshot.Prompt = BuildPurchasePrompt(1, 1, 5, "Kadikoy", 400, 50, InitialBalance, true, false);
        if (!Snapshot.Prompt.bVisible || !Snapshot.Prompt.bCanAfford ||
            !Snapshot.Prompt.bBuyButtonEnabled || Snapshot.Prompt.Message.empty())
        {
            std::cerr << "Valid purchase prompt should be visible and enabled\n";
            return false;
        }

        const auto Request = TryCreateBuyRequest(1, Snapshot.Prompt);
        if (!Request || Request->Type != EEconomyActionRequestType::BuyProperty ||
            Request->RequestingPlayerId != 1 || Request->TileIndex != 5)
        {
            std::cerr << "Failed to create valid BuyProperty request\n";
            return false;
        }

        if (Snapshot.Players[0].Balance != InitialBalance ||
            Snapshot.Prompt.PlayerBalance != InitialBalance)
        {
            std::cerr << "Request creation must not mutate local balance\n";
            return false;
        }

        return true;
    }

    bool CheckInsufficientBalance()
    {
        const FPropertyOfferPrompt Prompt = BuildPurchasePrompt(1, 1, 6, "Besiktas", 600, 80, 250, true, false);
        if (!Prompt.bVisible || Prompt.bCanAfford || Prompt.bBuyButtonEnabled || Prompt.Message.empty())
        {
            std::cerr << "Insufficient balance prompt should be visible with buy disabled\n";
            return false;
        }

        if (TryCreateBuyRequest(1, Prompt).has_value())
        {
            std::cerr << "Insufficient balance must not produce a buy request\n";
            return false;
        }

        return true;
    }

    bool CheckWaitingPlayerAndPendingRequest()
    {
        const FPropertyOfferPrompt WaitingPrompt = BuildPurchasePrompt(2, 1, 5, "Kadikoy", 400, 50, 1500, true, false);
        if (WaitingPrompt.bVisible || WaitingPrompt.bBuyButtonEnabled)
        {
            std::cerr << "Waiting player prompt must be hidden and disabled\n";
            return false;
        }
        if (TryCreateBuyRequest(2, WaitingPrompt).has_value())
        {
            std::cerr << "Waiting player must not create a buy request\n";
            return false;
        }

        const FPropertyOfferPrompt PendingPrompt = BuildPurchasePrompt(1, 1, 5, "Kadikoy", 400, 50, 1500, true, true);
        if (!PendingPrompt.bVisible || !PendingPrompt.bCanAfford || PendingPrompt.bBuyButtonEnabled)
        {
            std::cerr << "Pending request must disable buy button\n";
            return false;
        }
        if (TryCreateBuyRequest(1, PendingPrompt).has_value())
        {
            std::cerr << "Pending request must block duplicate buy request\n";
            return false;
        }

        const FPropertyOfferPrompt OwnedPrompt = BuildPurchasePrompt(1, 1, 5, "Kadikoy", 400, 50, 1500, false, false);
        const FPropertyOfferPrompt BadTileLow = BuildPurchasePrompt(1, 1, -1, "X", 400, 50, 1500, true, false);
        const FPropertyOfferPrompt BadTileHigh = BuildPurchasePrompt(1, 1, TileCount, "X", 400, 50, 1500, true, false);
        const FPropertyOfferPrompt ZeroPrice = BuildPurchasePrompt(1, 1, 5, "X", 0, 50, 1500, true, false);
        const FPropertyOfferPrompt NegPrice = BuildPurchasePrompt(1, 1, 5, "X", -100, 50, 0, true, false);
        const FPropertyOfferPrompt NegRent = BuildPurchasePrompt(1, 1, 5, "X", 100, -50, 500, true, false);
        const FPropertyOfferPrompt NegBalance = BuildPurchasePrompt(1, 1, 5, "X", 100, 20, -200, true, false);
        const FPropertyOfferPrompt BadPlayer = BuildPurchasePrompt(-1, -1, 5, "X", 400, 50, 1500, true, false);
        if (OwnedPrompt.bVisible || BadTileLow.bVisible || BadTileHigh.bVisible ||
            ZeroPrice.bVisible || ZeroPrice.bCanAfford ||
            NegPrice.bVisible || NegPrice.bCanAfford ||
            NegRent.bVisible || NegBalance.bVisible ||
            BadPlayer.bVisible || BadPlayer.bCanAfford)
        {
            std::cerr << "Invalid prompt conditions must remain hidden\n";
            return false;
        }

        if (TryCreateBuyRequest(-1, PendingPrompt).has_value())
        {
            std::cerr << "Negative player id must not create buy request\n";
            return false;
        }

        return true;
    }

    bool CheckServerRentSync()
    {
        FEconomyHudSnapshot Snapshot;
        Snapshot.Players = {
            FPlayerBalanceEntry{1, "Oyuncu 1", 1500, 1, true},
            FPlayerBalanceEntry{2, "Oyuncu 2", 1500, 2, false}
        };
        Snapshot.Prompt = BuildPurchasePrompt(1, 1, 5, "Kadikoy", 400, 50, 1500, true, false);

        const int TotalBefore = Snapshot.Players[0].Balance + Snapshot.Players[1].Balance;
        ApplyServerEconomyUpdate(
            Snapshot,
            1, 1250, 1,
            2, 1750,
            "Oyuncu 1, Oyuncu 2'ye 250 kira odedi.");
        const int TotalAfter = Snapshot.Players[0].Balance + Snapshot.Players[1].Balance;

        if (TotalBefore != TotalAfter ||
            Snapshot.Players[0].Balance != 1250 ||
            Snapshot.Players[0].OwnedPropertyCount != 1 ||
            Snapshot.Players[1].Balance != 1750 ||
            Snapshot.Players[1].OwnedPropertyCount != 2)
        {
            std::cerr << "Server rent update mismatch or total money not conserved\n";
            return false;
        }

        if (Snapshot.Prompt.bVisible || Snapshot.Prompt.bBuyButtonEnabled)
        {
            std::cerr << "Server economy update must close open prompt\n";
            return false;
        }

        if (Snapshot.LastTransactionBanner != "Oyuncu 1, Oyuncu 2'ye 250 kira odedi.")
        {
            std::cerr << "Server economy banner mismatch\n";
            return false;
        }

        // Bank update (CounterpartyId < 0) should not alter player 2's balance.
        ApplyServerEconomyUpdate(
            Snapshot,
            1, 850, 2,
            -1, 0,
            "Oyuncu 1 yeni mulk satin aldi.");
        if (Snapshot.Players[0].Balance != 850 ||
            Snapshot.Players[0].OwnedPropertyCount != 2 ||
            Snapshot.Players[1].Balance != 1750)
        {
            std::cerr << "Bank update altered unexpected player fields\n";
            return false;
        }

        // Unknown player update must not mutate counterparty, close an open prompt, or overwrite the banner.
        Snapshot.Prompt = BuildPurchasePrompt(1, 1, 5, "Kadikoy", 400, 50, 850, true, false);
        const std::string PrevBanner = Snapshot.LastTransactionBanner;
        const int PrevPrimaryBalance = Snapshot.Players[0].Balance;
        const int PrevPrimaryOwned = Snapshot.Players[0].OwnedPropertyCount;
        const int PrevCounterpartyBalance = Snapshot.Players[1].Balance;
        const int PrevCounterpartyOwned = Snapshot.Players[1].OwnedPropertyCount;

        ApplyServerEconomyUpdate(Snapshot, 99, 0, 0, 2, 9999, "Gecersiz oyuncu");
        if (Snapshot.Players[1].Balance != PrevCounterpartyBalance ||
            Snapshot.Players[1].OwnedPropertyCount != PrevCounterpartyOwned ||
            !Snapshot.Prompt.bVisible ||
            !Snapshot.Prompt.bBuyButtonEnabled ||
            Snapshot.LastTransactionBanner != PrevBanner)
        {
            std::cerr << "Unknown primary player update must not alter counterparty, prompt, or banner\n";
            return false;
        }

        // Valid primary player with unknown counterparty must also leave everything unchanged.
        ApplyServerEconomyUpdate(Snapshot, 1, 100, 5, 99, 200, "Gecersiz karsi taraf");
        if (Snapshot.Players[0].Balance != PrevPrimaryBalance ||
            Snapshot.Players[0].OwnedPropertyCount != PrevPrimaryOwned ||
            Snapshot.Players[1].Balance != PrevCounterpartyBalance ||
            Snapshot.Players[1].OwnedPropertyCount != PrevCounterpartyOwned ||
            !Snapshot.Prompt.bVisible ||
            !Snapshot.Prompt.bBuyButtonEnabled ||
            Snapshot.LastTransactionBanner != PrevBanner)
        {
            std::cerr << "Unknown counterparty update must not alter balances, prompt, or banner\n";
            return false;
        }

        // Issue #9: negative balances or owned property counts must be rejected without mutating HUD state.
        ApplyServerEconomyUpdate(Snapshot, 1, -100, -5, -1, 0, "Negatif bakiye ve mulk");
        ApplyServerEconomyUpdate(Snapshot, 1, 800, -1, -1, 0, "Negatif mulk");
        ApplyServerEconomyUpdate(Snapshot, 1, 800, 2, 2, -50, "Negatif karsi bakiye");
        if (Snapshot.Players[0].Balance != PrevPrimaryBalance ||
            Snapshot.Players[0].OwnedPropertyCount != PrevPrimaryOwned ||
            Snapshot.Players[1].Balance != PrevCounterpartyBalance ||
            Snapshot.Players[1].OwnedPropertyCount != PrevCounterpartyOwned ||
            !Snapshot.Prompt.bVisible ||
            !Snapshot.Prompt.bBuyButtonEnabled ||
            Snapshot.LastTransactionBanner != PrevBanner)
        {
            std::cerr << "Negative economy update must not alter balances, prompt, or banner\n";
            return false;
        }

        return true;
    }
}

int main()
{
    if (!CheckPurchasePromptAndRequestOnly() ||
        !CheckInsufficientBalance() ||
        !CheckWaitingPlayerAndPendingRequest() ||
        !CheckServerRentSync())
    {
        return EXIT_FAILURE;
    }

    std::cout << "PASS: FU4 economy HUD prompts, request-only buttons, and server sync verified.\n";
    return EXIT_SUCCESS;
}
