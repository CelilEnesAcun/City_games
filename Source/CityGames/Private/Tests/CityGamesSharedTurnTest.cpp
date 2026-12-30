#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CityGameRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesSharedTurnTest,
    "CityGames.Shared.PurchaseAndRent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesSharedTurnTest::RunTest(const FString&)
{
    constexpr int32 InitialCash = 500;
    auto State = CityGames::MakeInitialGameState(2, InitialCash);
    if (!State || !CityGames::ValidateTileDefinitions(CityGames::DefaultBoardTiles).bValid)
    {
        AddError(TEXT("Could not initialize the shared city rules."));
        return false;
    }

    // Two players reach the same property with a deterministic server roll.
    constexpr CityGames::FDiceRoll Roll{1, 2};
    const auto& Property = CityGames::DefaultBoardTiles[3];
    const auto Purchase = CityGames::ProcessTurn(*State, {0, Roll, true, false});
    TestTrue(TEXT("First player buys tile 3"), Purchase.bAccepted && Purchase.bPurchased);
    TestEqual(TEXT("Owner"), State->Owners[3], 0);
    TestEqual(TEXT("Purchase deducted once"), Purchase.BalanceAfter, InitialCash - Property.PurchasePrice);

    const auto Rent = CityGames::ProcessTurn(*State, {1, Roll, false, false});
    TestTrue(TEXT("Second player pays rent"), Rent.bAccepted && Rent.bPaidRent);
    TestEqual(TEXT("Visitor balance"), State->Players[1].Balance, InitialCash - Property.BaseRent);
    TestEqual(TEXT("Owner balance"), State->Players[0].Balance,
        InitialCash - Property.PurchasePrice + Property.BaseRent);
    TestEqual(TEXT("Two turns completed"), State->CompletedTurns, 2);
    return true;
}

#endif
