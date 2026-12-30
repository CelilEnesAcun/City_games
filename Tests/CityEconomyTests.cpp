#include "../Shared/CityEconomy.h"

#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{
    using CityGames::DefaultBoardTiles;
    using CityGames::EEconomyStatus;
    using CityGames::MakeEconomyState;
    using CityGames::PayRent;
    using CityGames::PurchaseProperty;
    using CityGames::UnownedTile;

    bool CheckPurchaseAndDuplicate()
    {
        auto State = MakeEconomyState(2, 100);
        const int TileIndex = 1; // Kiyi Sokagi: price 60, rent 10.
        const auto FirstBuy = PurchaseProperty(State, 0, TileIndex);
        if (FirstBuy.Status != EEconomyStatus::Success || FirstBuy.Amount != 60 ||
            FirstBuy.ActingBalanceAfter != 40 || State.Owners[TileIndex] != 0)
        {
            std::cerr << "First valid purchase failed\n";
            return false;
        }

        // Second purchase of the same tile must fail without charging.
        const auto SecondBuy = PurchaseProperty(State, 1, TileIndex);
        if (SecondBuy.Status != EEconomyStatus::AlreadyOwned ||
            State.FindPlayer(1)->Balance != 100 || State.Owners[TileIndex] != 0)
        {
            std::cerr << "Duplicate purchase was not rejected properly\n";
            return false;
        }

        // Non-purchasable tile (Start, index 0).
        const auto StartBuy = PurchaseProperty(State, 1, 0);
        if (StartBuy.Status != EEconomyStatus::TileNotPurchasable ||
            PayRent(State, 1, 0).Status != EEconomyStatus::NoRentDue)
        {
            std::cerr << "Start tile economy check failed\n";
            return false;
        }

        return true;
    }

    bool CheckInsufficientFundsAndOwnTile()
    {
        auto State = MakeEconomyState(2, 50);
        // Insufficient funds to buy Panorama Tepesi (index 39, price 400).
        const auto PoorBuy = PurchaseProperty(State, 0, 39);
        if (PoorBuy.Status != EEconomyStatus::InsufficientFunds ||
            State.FindPlayer(0)->Balance != 50 || State.Owners[39] != UnownedTile)
        {
            std::cerr << "Insufficient funds purchase was not rejected properly\n";
            return false;
        }

        // Give player 0 enough money to buy tile 39, then land on own property.
        State.FindPlayer(0)->Balance = 500;
        const auto Buy = PurchaseProperty(State, 0, 39);
        if (Buy.Status != EEconomyStatus::Success || State.FindPlayer(0)->Balance != 100)
        {
            std::cerr << "Purchase of tile 39 failed\n";
            return false;
        }
        const auto OwnRent = PayRent(State, 0, 39);
        if (OwnRent.Status != EEconomyStatus::OwnProperty || OwnRent.Amount != 0 ||
            State.FindPlayer(0)->Balance != 100)
        {
            std::cerr << "Own property rent check failed\n";
            return false;
        }

        // Player 1 has 50, rent on tile 39 is 80 -> InsufficientFunds, total money preserved.
        const int TotalBefore = State.TotalMoney();
        const auto PoorRent = PayRent(State, 1, 39);
        if (PoorRent.Status != EEconomyStatus::InsufficientFunds || State.TotalMoney() != TotalBefore)
        {
            std::cerr << "Insufficient funds rent check failed\n";
            return false;
        }

        return true;
    }

    bool CheckRentConservation()
    {
        auto State = MakeEconomyState(3, 500);
        const int TileIndex = 39; // price 400, rent 80.
        if (PurchaseProperty(State, 0, TileIndex).Status != EEconomyStatus::Success)
        {
            std::cerr << "Setup purchase failed\n";
            return false;
        }
        const int TotalBefore = State.TotalMoney();
        const int RentAmount = DefaultBoardTiles[TileIndex].BaseRent;
        const auto RentTx = PayRent(State, 1, TileIndex);
        if (RentTx.Status != EEconomyStatus::Success ||
            RentTx.Amount != RentAmount ||
            State.FindPlayer(1)->Balance != 500 - RentAmount ||
            State.FindPlayer(0)->Balance != 100 + RentAmount ||
            State.TotalMoney() != TotalBefore)
        {
            std::cerr << "Rent transfer did not conserve total money\n";
            return false;
        }
        return true;
    }

    bool CheckCu8PurchaseAndRentScenario()
    {
        auto State = MakeEconomyState(2, 500);
        const auto Buy = PurchaseProperty(State, 0, 3); // Liman Yolu: price 60, rent 12.
        if (Buy.Status != EEconomyStatus::Success || Buy.Amount != 60 ||
            State.FindPlayer(0)->Balance != 440 || State.FindPlayer(1)->Balance != 500)
        {
            std::cerr << "CU8 scenario purchase failed\n";
            return false;
        }
        const auto Rent = PayRent(State, 1, 3);
        if (Rent.Status != EEconomyStatus::Success || Rent.Amount != 12 ||
            State.FindPlayer(0)->Balance != 452 || State.FindPlayer(1)->Balance != 488 ||
            State.TotalMoney() != 940)
        {
            std::cerr << "CU8 scenario rent failed\n";
            return false;
        }
        return true;
    }

    bool CheckOverflowSafety()
    {
        constexpr int IntMax = std::numeric_limits<int>::max();
        auto State = MakeEconomyState(2, IntMax);
        if (State.TotalMoney() != IntMax)
        {
            std::cerr << "TotalMoney overflow clamp failed\n";
            return false;
        }
        State.Owners[1] = 0;
        State.FindPlayer(0)->Balance = IntMax - 5;
        State.FindPlayer(1)->Balance = 100;
        const auto Rent = PayRent(State, 1, 1);
        if (Rent.Status != EEconomyStatus::Success ||
            Rent.Amount != 5 ||
            State.FindPlayer(0)->Balance != IntMax ||
            State.FindPlayer(1)->Balance != 95)
        {
            std::cerr << "PayRent overflow conservation guard failed\n";
            return false;
        }
        const auto NegativeInit = MakeEconomyState(2, -50);
        if (NegativeInit.FindPlayer(0)->Balance != 0 || NegativeInit.FindPlayer(1)->Balance != 0)
        {
            std::cerr << "MakeEconomyState did not clamp negative initial balance\n";
            return false;
        }
        return true;
    }
}

int main()
{
    if (!CheckPurchaseAndDuplicate() ||
        !CheckInsufficientFundsAndOwnTile() ||
        !CheckRentConservation() ||
        !CheckCu8PurchaseAndRentScenario() ||
        !CheckOverflowSafety())
    {
        return EXIT_FAILURE;
    }
    std::cout << "PASS: property purchase, duplicate buy, insufficient funds, own tile, and rent conservation verified.\n";
    return EXIT_SUCCESS;
}
