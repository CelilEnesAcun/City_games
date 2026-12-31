#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"
#include "Game/CityPlayerState.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UI/CityHud.h"
#include "UI/CityProfileSubsystem.h"

#include <limits>

namespace
{
    TArray<FCityPlayerSummary> MakeFivePlayerSummaries()
    {
        TArray<FCityPlayerSummary> Players;
        Players.Reserve(5);

        const int32 Balances[5] = {1500, 1200, std::numeric_limits<int32>::max(), 900, 1800};
        const int32 PropertyValues[5] = {400, 300, 500, 200, 100};

        for (int32 Index = 0; Index < 5; ++Index)
        {
            FCityPlayerSummary Player;
            Player.PlayerId = Index;
            Player.DisplayName = FString::Printf(TEXT("Player_%d"), Index);
            Player.Balance = Balances[Index];
            Player.PropertyValue = PropertyValues[Index];
            Player.NetWorth = static_cast<int64>(Player.Balance) + static_cast<int64>(Player.PropertyValue);
            Player.bIsHost = (Index == 0);
            Player.bBankrupt = false;
            Player.bDisconnected = false;
            Players.Add(Player);
        }

        return Players;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesHudLayoutAndDiceTest,
    "CityGames.FU6.HudLayoutAndDicePresentation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesHudLayoutAndDiceTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesFU6HudTestWorld"));
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }

    ACityHud* Hud = World->SpawnActor<ACityHud>();
    if (!TestNotNull(TEXT("ACityHud spawned"), Hud))
    {
        World->DestroyWorld(false);
        return false;
    }

    TestTrue(TEXT("1280x720 layout valid and non-overlapping"), Hud->ComputeAndVerifyLayout(1280, 720));
    TestTrue(TEXT("1920x1080 layout valid and non-overlapping"), Hud->ComputeAndVerifyLayout(1920, 1080));
    TestTrue(TEXT("720x1280 portrait layout uses compact fallback"), Hud->ComputeAndVerifyLayout(720, 1280));
    TestFalse(TEXT("0x0 layout rejected"), Hud->ComputeAndVerifyLayout(0, 0));

    int32 DiceTotal = 0;
    TestTrue(TEXT("Valid server dice (3, 5) accepted"), Hud->FormatServerDice(3, 5, DiceTotal));
    TestEqual(TEXT("Server dice total is 8"), DiceTotal, 8);
    TestFalse(TEXT("Invalid server dice (0, 5) rejected"), Hud->FormatServerDice(0, 5, DiceTotal));
    TestFalse(TEXT("Invalid server dice (3, 7) rejected"), Hud->FormatServerDice(3, 7, DiceTotal));

    const TArray<int32> WrapPath = Hud->BuildWrapAnimationPath(39, 1);
    TestEqual(TEXT("Wrap path 39->1 has 2 steps"), WrapPath.Num(), 2);
    if (WrapPath.Num() == 2)
    {
        TestEqual(TEXT("Wrap step 0 is tile 0"), WrapPath[0], 0);
        TestEqual(TEXT("Wrap step 1 is tile 1"), WrapPath[1], 1);
    }

    TestTrue(TEXT("Roll enabled for active player"), Hud->EvaluateRollButtonEnabled(0, 0, 1, false));
    TestFalse(TEXT("Roll disabled for waiting player"), Hud->EvaluateRollButtonEnabled(1, 0, 1, false));
    TestFalse(TEXT("Roll disabled while roll in flight"), Hud->EvaluateRollButtonEnabled(0, 0, 1, true));

    // Issue #19/#25: SyncFromGameState clearing purchase modal must NOT close an open rent modal; RentModalMessage is separated from BannerMessage.
    ACityGameState* GS = World->SpawnActor<ACityGameState>();
    if (TestNotNull(TEXT("ACityGameState spawned"), GS))
    {
        World->SetGameState(GS);
        GS->MatchPhase = ECityMatchPhase::InGame;
        GS->PendingOffer.bVisible = false;
        GS->LastStatusBanner = TEXT("Sunucu durumu");

        Hud->OpenRentModal(TEXT("Kira odendi"));
        Hud->bPurchaseModalOpen = true;
        Hud->SyncFromGameState();

        TestFalse(TEXT("Purchase modal cleared when PendingOffer hidden"), Hud->IsPurchaseModalOpen());
        TestTrue(TEXT("Rent modal preserved when PendingOffer hidden"), Hud->IsRentModalOpen());
        TestEqual(TEXT("Rent modal message preserved separately"), Hud->GetRentModalMessage(), FString(TEXT("Kira odendi")));
        TestEqual(TEXT("Server banner still updates while rent modal is open"), Hud->GetBannerMessage(), FString(TEXT("Sunucu durumu")));

        // Issue #25: Purchase modal must open ONLY when LocalPlayerId == ActivePlayerId.
        Hud->CloseRentModal();
        GS->ActivePlayerId = 1;
        GS->PendingOffer.bVisible = true;
        GS->PendingOffer.TileIndex = 3;
        Hud->LocalPlayerId = 0;
        Hud->SyncFromGameState();
        TestFalse(TEXT("Purchase modal hidden for non-active player"), Hud->IsPurchaseModalOpen());

        Hud->LocalPlayerId = 1;
        Hud->SyncFromGameState();
        TestTrue(TEXT("Purchase modal shown for active player"), Hud->IsPurchaseModalOpen());

        // Issue #20/#25: Finished screen updates on late state hash change, Finished -> InGame and MainMenu transitions clear HUD.
        FCityPlayerSummary P0;
        P0.PlayerId = 0;
        P0.DisplayName = TEXT("EskiAd");
        P0.Balance = 500;
        P0.OwnedPropertyCount = 0;
        P0.PropertyValue = 0;
        P0.NetWorth = 500;
        GS->PlayerSummaries = { P0 };
        GS->MatchPhase = ECityMatchPhase::Finished;
        GS->EndReason = ECityEndReason::MaxRoundsReached;
        Hud->SyncFromGameState();
        TestTrue(TEXT("End screen shown in Finished phase"), Hud->IsEndScreenVisible());

        // Late balance update with same player count in Finished must refresh standings.
        GS->PlayerSummaries[0].Balance = 750;
        GS->PlayerSummaries[0].NetWorth = 750;
        Hud->SyncFromGameState();
        if (TestEqual(TEXT("Standings count still 1"), Hud->GetSortedStandings().Num(), 1))
        {
            TestEqual(TEXT("Finished standings refreshed late balance"), Hud->GetSortedStandings()[0].Balance, 750);
        }

        // MainMenu transition must clear end screen and modals.
        GS->MatchPhase = ECityMatchPhase::MainMenu;
        Hud->SyncFromGameState();
        TestFalse(TEXT("End screen cleared on MainMenu transition"), Hud->IsEndScreenVisible());
        TestFalse(TEXT("Purchase modal cleared on MainMenu transition"), Hud->IsPurchaseModalOpen());
        TestFalse(TEXT("Rent modal cleared on MainMenu transition"), Hud->IsRentModalOpen());

        // Finished -> InGame transition also clears end screen.
        GS->MatchPhase = ECityMatchPhase::Finished;
        GS->EndReason = ECityEndReason::MaxRoundsReached;
        Hud->SyncFromGameState();
        TestTrue(TEXT("End screen shown again in Finished phase"), Hud->IsEndScreenVisible());

        GS->MatchPhase = ECityMatchPhase::InGame;
        GS->EndReason = ECityEndReason::Ongoing;
        GS->PendingOffer.bVisible = false;
        Hud->SyncFromGameState();
        TestFalse(TEXT("End screen cleared on Finished -> InGame"), Hud->IsEndScreenVisible());
        TestFalse(TEXT("Return to menu cleared on Finished -> InGame"), Hud->IsReturnToMenuEnabled());
        TestTrue(TEXT("EndReason reset to Ongoing"), Hud->GetEndReason() == ECityEndReason::Ongoing);
        TestEqual(TEXT("Winner reset to -1"), Hud->GetWinnerPlayerId(), -1);

        GS->PlayerSummaries[0].DisplayName = TEXT("YeniAd");
        GS->PlayerSummaries[0].OwnedPropertyCount = 2;
        GS->PlayerSummaries[0].PropertyValue = 160;
        Hud->SyncFromGameState();
        const TArray<FCityPlayerSummary> UpdatedStandings = Hud->GetSortedStandings();
        TestEqual(TEXT("Updated standings count"), UpdatedStandings.Num(), 1);
        if (UpdatedStandings.Num() == 1)
        {
            TestEqual(TEXT("Hash updated DisplayName"), UpdatedStandings[0].DisplayName, FString(TEXT("YeniAd")));
            TestEqual(TEXT("Hash updated OwnedPropertyCount"), UpdatedStandings[0].OwnedPropertyCount, 2);
            TestEqual(TEXT("Hash updated PropertyValue"), UpdatedStandings[0].PropertyValue, 160);
        }
    }

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesEndGameAndDisconnectTest,
    "CityGames.FU7.FivePlayerEndGameAndDisconnectCleanup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesEndGameAndDisconnectTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesFU7EndGameTestWorld"));
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }

    const TArray<FCityPlayerSummary> Players = MakeFivePlayerSummaries();
    const int64 ExpectedTopNetWorth = static_cast<int64>(std::numeric_limits<int32>::max()) + 500LL;

    TArray<ACityHud*> Clients;
    Clients.Reserve(5);
    for (int32 Index = 0; Index < 5; ++Index)
    {
        ACityHud* ClientHud = World->SpawnActor<ACityHud>();
        if (!TestNotNull(TEXT("Client ACityHud spawned"), ClientHud))
        {
            World->DestroyWorld(false);
            return false;
        }
        ClientHud->ApplyEndGameSnapshot(ECityEndReason::MaxRoundsReached, Players);
        Clients.Add(ClientHud);
    }

    for (int32 Index = 0; Index < 5; ++Index)
    {
        TestTrue(TEXT("All 5 clients share identical end screen state"), Clients[0]->MatchesEndScreenState(Clients[Index]));
        TestTrue(TEXT("End screen visible"), Clients[Index]->IsEndScreenVisible());
        TestTrue(TEXT("Return to menu enabled"), Clients[Index]->IsReturnToMenuEnabled());
        TestFalse(TEXT("Purchase modal closed"), Clients[Index]->IsPurchaseModalOpen());
        TestFalse(TEXT("Rent modal closed"), Clients[Index]->IsRentModalOpen());
        TestFalse(TEXT("Roll button disabled"), Clients[Index]->IsRollButtonEnabled());
        TestEqual(TEXT("Winner is player 2"), Clients[Index]->GetWinnerPlayerId(), 2);
        TestTrue(TEXT("End reason is MaxRoundsReached"), Clients[Index]->GetEndReason() == ECityEndReason::MaxRoundsReached);

        const TArray<FCityPlayerSummary> Standings = Clients[Index]->GetSortedStandings();
        TestEqual(TEXT("5 players in standings"), Standings.Num(), 5);
        if (Standings.Num() > 0)
        {
            TestEqual(TEXT("Top player is ID 2"), Standings[0].PlayerId, 2);
            TestEqual(TEXT("64-bit NetWorth preserved without overflow"), Standings[0].NetWorth, ExpectedTopNetWorth);
        }
    }

    // Disconnect cleanup with open purchase and rent modals
    ACityHud* CleanupHud = World->SpawnActor<ACityHud>();
    if (!TestNotNull(TEXT("Cleanup ACityHud spawned"), CleanupHud))
    {
        World->DestroyWorld(false);
        return false;
    }

    FCityPendingOffer Offer;
    Offer.bVisible = true;
    Offer.TileIndex = 3;
    Offer.TileName = TEXT("Sample Street");
    Offer.PurchasePrice = 100;
    Offer.RentAmount = 20;
    // Mutual exclusion between purchase and rent modals (Issue #16)
    CleanupHud->OpenPurchaseModal(Offer);
    TestTrue(TEXT("Purchase modal opened"), CleanupHud->IsPurchaseModalOpen());
    TestFalse(TEXT("Rent modal remains closed when purchase opens"), CleanupHud->IsRentModalOpen());

    CleanupHud->OpenRentModal(TEXT("Kira odemesi"));
    TestFalse(TEXT("Purchase modal closed when rent modal opens"), CleanupHud->IsPurchaseModalOpen());
    TestTrue(TEXT("Rent modal opened"), CleanupHud->IsRentModalOpen());

    CleanupHud->OpenPurchaseModal(Offer);
    TestTrue(TEXT("Purchase modal reopened"), CleanupHud->IsPurchaseModalOpen());
    TestFalse(TEXT("Rent modal closed when purchase modal opens"), CleanupHud->IsRentModalOpen());

    // Unknown player disconnect must not close open modal
    TArray<FCityPlayerSummary> DisconnectPlayers = Players;
    CleanupHud->ApplyDisconnectCleanup(999, true, DisconnectPlayers);
    TestTrue(TEXT("Unknown player disconnect keeps purchase modal open"), CleanupHud->IsPurchaseModalOpen());

    CleanupHud->ApplyDisconnectCleanup(1, true, DisconnectPlayers);
    TestFalse(TEXT("Purchase modal closed on disconnect"), CleanupHud->IsPurchaseModalOpen());
    TestFalse(TEXT("Rent modal closed on disconnect"), CleanupHud->IsRentModalOpen());
    TestFalse(TEXT("Roll button disabled on disconnect"), CleanupHud->IsRollButtonEnabled());
    TestFalse(TEXT("Non-host disconnect keeps game ongoing"), CleanupHud->IsEndScreenVisible());
    TestTrue(TEXT("Banner updated on non-host disconnect"), CleanupHud->GetBannerMessage().Contains(TEXT("koptu")));

    // Duplicate disconnect on already-disconnected player 1 must not clobber subsequent modal or RentModalMessage (Issues #16 & #25).
    const FString BannerBeforeDup = CleanupHud->GetBannerMessage();
    CleanupHud->OpenRentModal(TEXT("Yeni kira bildirimi"));
    CleanupHud->ApplyDisconnectCleanup(1, false, DisconnectPlayers);
    TestTrue(TEXT("Duplicate disconnect preserves open rent modal"), CleanupHud->IsRentModalOpen());
    TestEqual(TEXT("Duplicate disconnect preserves rent modal message"), CleanupHud->GetRentModalMessage(), FString(TEXT("Yeni kira bildirimi")));
    TestEqual(TEXT("Duplicate disconnect preserves banner"), CleanupHud->GetBannerMessage(), BannerBeforeDup);

    bool bFoundDisconnected = false;
    for (const FCityPlayerSummary& Player : DisconnectPlayers)
    {
        if (Player.PlayerId == 1)
        {
            bFoundDisconnected = true;
            TestTrue(TEXT("Player 1 marked disconnected"), Player.bDisconnected);
            TestEqual(TEXT("Disconnected player PropertyValue zeroed"), Player.PropertyValue, 0);
            TestEqual(TEXT("Disconnected player OwnedPropertyCount zeroed"), Player.OwnedPropertyCount, 0);
        }
    }
    TestTrue(TEXT("Disconnected player present in list"), bFoundDisconnected);

    // Host disconnect (server/player list bIsHost=true triggers HostDisconnected even if caller passes false)
    CleanupHud->TriggerReturnToMainMenu();
    TArray<FCityPlayerSummary> HostDisconnectPlayers = Players;
    HostDisconnectPlayers[0].bIsHost = true;
    CleanupHud->ApplyDisconnectCleanup(0, false, HostDisconnectPlayers);
    TestTrue(TEXT("Host disconnect reason set"), CleanupHud->GetEndReason() == ECityEndReason::HostDisconnected);
    TestEqual(TEXT("No winner on host disconnect"), CleanupHud->GetWinnerPlayerId(), -1);
    TestTrue(TEXT("Banner mentions Kurucu"), CleanupHud->GetBannerMessage().Contains(TEXT("Kurucu")));

    // All players eliminated
    CleanupHud->TriggerReturnToMainMenu();
    TArray<FCityPlayerSummary> AllEliminated = Players;
    for (FCityPlayerSummary& Player : AllEliminated)
    {
        Player.bBankrupt = true;
    }
    CleanupHud->ApplyEndGameSnapshot(ECityEndReason::LastPlayerStanding, AllEliminated);
    TestEqual(TEXT("No winner when all eliminated"), CleanupHud->GetWinnerPlayerId(), -1);
    TestTrue(TEXT("Banner mentions kazanan yok"), CleanupHud->GetBannerMessage().Contains(TEXT("kazanan yok")));

    // Return to main menu clears everything
    CleanupHud->TriggerReturnToMainMenu();
    TestFalse(TEXT("End screen hidden after reset"), CleanupHud->IsEndScreenVisible());
    TestFalse(TEXT("Return to menu disabled after reset"), CleanupHud->IsReturnToMenuEnabled());
    TestFalse(TEXT("Purchase modal closed after reset"), CleanupHud->IsPurchaseModalOpen());
    TestFalse(TEXT("Rent modal closed after reset"), CleanupHud->IsRentModalOpen());
    TestFalse(TEXT("Roll button disabled after reset"), CleanupHud->IsRollButtonEnabled());
    TestTrue(TEXT("EndReason reset to Ongoing"), CleanupHud->GetEndReason() == ECityEndReason::Ongoing);
    TestEqual(TEXT("Winner reset to -1"), CleanupHud->GetWinnerPlayerId(), -1);
    TestTrue(TEXT("Banner cleared after reset"), CleanupHud->GetBannerMessage().IsEmpty());
    TestEqual(TEXT("Standings cleared after reset"), CleanupHud->GetSortedStandings().Num(), 0);
    TestEqual(TEXT("Die1 cleared after reset"), CleanupHud->LastServerDie1, 0);
    TestEqual(TEXT("Die2 cleared after reset"), CleanupHud->LastServerDie2, 0);
    TestEqual(TEXT("LocalPlayerId cleared after reset"), CleanupHud->LocalPlayerId, -1);
    TestEqual(TEXT("ActivePlayerId cleared after reset"), CleanupHud->ActivePlayerId, -1);

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue56HudControlsTest,
    "CityGames.Issue56.HudControlsAndCornerCards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue56HudControlsTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue56TestWorld"));
    if (!TestNotNull(TEXT("Issue56 world created"), World))
    {
        return false;
    }

    UGameInstance* GI = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
    World->SetGameInstance(GI);
    if (AWorldSettings* WS = World->GetWorldSettings())
    {
        WS->DefaultGameMode = ACityGameMode::StaticClass();
    }
    World->SetGameMode(FURL());
    ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>();
    ACityGameState* GS = World->SpawnActor<ACityGameState>();
    ACityPlayerController* HostPC = World->SpawnActor<ACityPlayerController>();
    ACityPlayerState* HostPS = World->SpawnActor<ACityPlayerState>();
    ACityPlayerController* ClientPC = World->SpawnActor<ACityPlayerController>();
    ACityPlayerState* ClientPS = World->SpawnActor<ACityPlayerState>();
    ACityHud* Hud = World->SpawnActor<ACityHud>();

    if (!TestNotNull(TEXT("GM valid"), GM) || !TestNotNull(TEXT("GS valid"), GS) ||
        !TestNotNull(TEXT("HostPC valid"), HostPC) || !TestNotNull(TEXT("HostPS valid"), HostPS) ||
        !TestNotNull(TEXT("ClientPC valid"), ClientPC) || !TestNotNull(TEXT("ClientPS valid"), ClientPS) ||
        !TestNotNull(TEXT("Hud valid"), Hud))
    {
        World->SetGameInstance(nullptr);
        World->DestroyWorld(false);
        return false;
    }

    World->SetGameState(GS);
    GM->SetOverrideGameState(GS);
    HostPS->CityPlayerId = 0; HostPS->bIsHost = true; HostPC->PlayerState = HostPS; HostPC->MyHUD = Hud; Hud->PlayerOwner = HostPC;
    ClientPS->CityPlayerId = 1; ClientPS->bIsHost = false; ClientPC->PlayerState = ClientPS;

    // 1. Corner player card layout non-overlapping and outside BoardOuter for 2 & 5 players across wide & narrow resolutions.
    const FIntPoint Resolutions[3] = { FIntPoint(1280, 720), FIntPoint(1920, 1080), FIntPoint(720, 960) };
    for (const FIntPoint& Res : Resolutions)
    {
        TestTrue(*FString::Printf(TEXT("Corner layout 2p valid at %dx%d"), Res.X, Res.Y), Hud->VerifyCornerPlayerCardsLayout(Res.X, Res.Y, 2));
        TestTrue(*FString::Printf(TEXT("Corner layout 5p valid at %dx%d"), Res.X, Res.Y), Hud->VerifyCornerPlayerCardsLayout(Res.X, Res.Y, 5));
    }

    // 2. Active-player roll gating & duplicate-click debounce (Host).
    const TArray<FString> TurkishNames = { TEXT("Furkan Ş."), TEXT("Cüneyt"), TEXT("Celil") };
    TestTrue(TEXT("Start 3p match with Turkish name"), GM->StartMatchWithPlayers(TurkishNames, 500, 40));
    TestEqual(TEXT("Server DisplayName preserved"), GS->PlayerSummaries[0].DisplayName, FString(TEXT("Furkan Ş.")));
    TestTrue(TEXT("Host can roll on turn 1"), HostPC->CanLocalPlayerRoll(GS));
    TestFalse(TEXT("Client cannot roll on Host turn"), ClientPC->CanLocalPlayerRoll(GS));

    TestTrue(TEXT("First click on Zar At succeeds"), Hud->HandleHudButtonClick(TEXT("CityHud_RollDice")));
    TestFalse(TEXT("Duplicate click on Zar At blocked by in-flight guard"), Hud->HandleHudButtonClick(TEXT("CityHud_RollDice")));

    // Reset to a deterministic 3p match so P0 lands on tile 3 (price 60) with PendingOffer open.
    TestTrue(TEXT("Restart deterministic 3p match"), GM->StartMatchWithPlayers(TurkishNames, 500, 40));
    HostPC->SyncActionGuards(GS);
    TestTrue(TEXT("Deterministic roll (1,2) -> tile 3"), GM->HandleRollDiceRequest(0, 1, 2));
    HostPC->SyncActionGuards(GS);
    TestTrue(TEXT("Pending offer open on tile 3"), GS->PendingOffer.bVisible);
    TestTrue(TEXT("Host can buy affordable tile"), HostPC->CanLocalPlayerBuy(GS));
    TestTrue(TEXT("Host can pass"), HostPC->CanLocalPlayerPass(GS));
    TestFalse(TEXT("Client cannot buy on Host offer"), ClientPC->CanLocalPlayerBuy(GS));
    TestFalse(TEXT("Client cannot pass on Host offer"), ClientPC->CanLocalPlayerPass(GS));

    TestTrue(TEXT("First click on Satın Al succeeds"), Hud->HandleHudButtonClick(TEXT("CityHud_BuyProperty")));
    TestFalse(TEXT("Duplicate click on Satın Al blocked"), Hud->HandleHudButtonClick(TEXT("CityHud_BuyProperty")));
    // Spawned headless PC has no ULocalPlayer/NetConnection so UE absorbs Server RPC wrapper; invoke server handler directly to verify exact single charge.
    HostPC->ServerRequestPurchaseDecision_Implementation(true);
    HostPC->ServerRequestPurchaseDecision_Implementation(true); // Second server call must also be a no-op
    TestEqual(TEXT("P0 charged exactly once (500 -> 440)"), GS->PlayerSummaries[0].Balance, 440);
    TestEqual(TEXT("Tile 3 owned by P0"), GS->TileOwners[3], 0);

    // 3. Insufficient balance: Buy disabled, only Pass enabled.
    ACityGameState* LowCashGS = World->SpawnActor<ACityGameState>();
    LowCashGS->MatchPhase = ECityMatchPhase::InGame;
    LowCashGS->ActivePlayerId = 1;
    LowCashGS->PendingOffer.bVisible = true;
    LowCashGS->PendingOffer.TileIndex = 39;
    LowCashGS->PendingOffer.PurchasePrice = 400;
    LowCashGS->TileOwners.Init(-1, 40);
    FCityPlayerSummary LowP1;
    LowP1.PlayerId = 1;
    LowP1.DisplayName = TEXT("Cüneyt");
    LowP1.Balance = 120;
    LowCashGS->PlayerSummaries = { LowP1 };
    TestFalse(TEXT("Client Buy disabled when balance < price"), ClientPC->CanLocalPlayerBuy(LowCashGS));
    TestTrue(TEXT("Client Pass enabled when balance < price"), ClientPC->CanLocalPlayerPass(LowCashGS));

    // Also verify Client in-flight debounce on Pass via direct button routing.
    World->SetGameState(LowCashGS);
    Hud->PlayerOwner = ClientPC;
    TestTrue(TEXT("Client first Pass click succeeds"), Hud->HandleHudButtonClick(TEXT("CityHud_PassProperty")));
    TestFalse(TEXT("Client duplicate Pass click blocked"), Hud->HandleHudButtonClick(TEXT("CityHud_PassProperty")));

    World->SetGameInstance(nullptr);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue57ProfileAndMenuTest,
    "CityGames.Issue57.ProfileAndMenuFlow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue57ProfileAndMenuTest::RunTest(const FString&)
{
    const FString TempStorePath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CityGamesTests"), TEXT("issue57_profiles_test.json"));
    IFileManager::Get().Delete(*TempStorePath, false, true);

    UGameInstance* ProfileOuter = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
    UCityProfileSubsystem* Profile = NewObject<UCityProfileSubsystem>(ProfileOuter);
    Profile->SetStoreFilePathForTest(TempStorePath);

    FString Err;
    TestTrue(TEXT("Register Furkan passwordless with Turkish display name"), Profile->RegisterProfile(TEXT("Furkan"), TEXT("Furkan Ş."), Err));
    TestTrue(TEXT("Signed in after register"), Profile->IsSignedIn());
    TestEqual(TEXT("Display name preserved"), Profile->GetSignedInDisplayName(), FString(TEXT("Furkan Ş.")));
    TestEqual(TEXT("Menu transitions to MainMenu"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::MainMenu);

    // Duplicate handle rejected (case-insensitive)
    TestFalse(TEXT("Duplicate handle rejected"), Profile->RegisterProfile(TEXT("furkan"), TEXT("Baska"), Err));
    // Invalid handle rejected
    TestFalse(TEXT("Invalid handle with spaces rejected"), Profile->RegisterProfile(TEXT("bad name"), TEXT("Baska"), Err));

    // Update display name, handle, and preferred seat
    TestTrue(TEXT("Update display name with Turkish chars"), Profile->UpdateDisplayName(TEXT("Furkan Şahin"), Err));
    TestTrue(TEXT("Update profile handle"), Profile->UpdateProfileHandle(TEXT("Furkan_19"), Err));
    TestTrue(TEXT("Update preferred seat to 3"), Profile->UpdatePreferredMatchPlayerId(3, Err));
    TestFalse(TEXT("Out-of-range seat rejected"), Profile->UpdatePreferredMatchPlayerId(5, Err));

    // Register second profile
    Profile->SignOut();
    TestEqual(TEXT("Menu transitions to Auth on SignOut"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::Auth);
    TestTrue(TEXT("Register Cuneyt"), Profile->RegisterProfile(TEXT("cuneyt"), TEXT("Cüneyt G."), Err));

    // Verify NO password/salt/hash fields exist on disk
    FString DiskJson;
    TestTrue(TEXT("Profile JSON written"), FFileHelper::LoadFileToString(DiskJson, *TempStorePath));
    TestFalse(TEXT("No password field stored"), DiskJson.Contains(TEXT("password"), ESearchCase::IgnoreCase));
    TestFalse(TEXT("No salt field stored"), DiskJson.Contains(TEXT("salt"), ESearchCase::IgnoreCase));

    // Simulate restart reload with a brand new subsystem instance
    UGameInstance* ReloadedOuter = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
    UCityProfileSubsystem* Reloaded = NewObject<UCityProfileSubsystem>(ReloadedOuter);
    Reloaded->SetStoreFilePathForTest(TempStorePath);
    TestFalse(TEXT("Unknown handle rejected"), Reloaded->LoginProfile(TEXT("unknown_user"), Err));
    TestTrue(TEXT("Login Furkan_19 case-insensitive after reload"), Reloaded->LoginProfile(TEXT("furkan_19"), Err));
    TestEqual(TEXT("Turkish display name persisted across reload"), Reloaded->GetSignedInDisplayName(), FString(TEXT("Furkan Şahin")));
    TestEqual(TEXT("Preferred seat persisted across reload"), Reloaded->GetPreferredMatchPlayerId(), 3);
    Reloaded->SignOut();
    TestTrue(TEXT("Login Cuneyt after reload"), Reloaded->LoginProfile(TEXT("cuneyt"), Err));
    TestEqual(TEXT("Second account display name persisted"), Reloaded->GetSignedInDisplayName(), FString(TEXT("Cüneyt G.")));

    // Verify ServerSetPlayerDisplayName, ChangeRegisteredPlayerSeat, and PR #50 error guards
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue57TestWorld"));
    if (TestNotNull(TEXT("Issue57 world created"), World))
    {
        UGameInstance* GI = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
        World->SetGameInstance(GI);
        if (AWorldSettings* WS = World->GetWorldSettings())
        {
            WS->DefaultGameMode = ACityGameMode::StaticClass();
        }
        World->SetGameMode(FURL());
        ACityGameMode* GM = World->GetAuthGameMode<ACityGameMode>();
        ACityGameState* GS = World->SpawnActor<ACityGameState>();
        ACityPlayerController* PC = World->SpawnActor<ACityPlayerController>();
        if (TestNotNull(TEXT("GM valid"), GM) && TestNotNull(TEXT("GS valid"), GS) && TestNotNull(TEXT("PC valid"), PC))
        {
            World->SetGameState(GS);
            GM->SetOverrideGameState(GS);
            int32 P0Id = -1;
            int32 P1Id = -1;
            TestTrue(TEXT("Register player 0 in lobby"), GM->RegisterLanPlayer(TEXT("Initial"), true, P0Id, Err));
            TestTrue(TEXT("Register player 1 in lobby"), GM->RegisterLanPlayer(TEXT("Cüneyt"), false, P1Id, Err));
            TestTrue(TEXT("Server updates display name"), GM->SetRegisteredPlayerDisplayName(P0Id, TEXT("Furkan Ş.?&=")));
            TestEqual(TEXT("Sanitized Turkish name replicated in PlayerSummaries"), GS->PlayerSummaries[0].DisplayName, FString(TEXT("Furkan Ş.")));

            // Seat change: P0 -> 3 succeeds, P1 -> 3 fails (occupied), P0 -> 5 fails (out of range)
            TestTrue(TEXT("P0 moves to free seat 3"), GM->ChangeRegisteredPlayerSeat(P0Id, 3, Err));
            TestFalse(TEXT("P1 cannot take occupied seat 3"), GM->ChangeRegisteredPlayerSeat(P1Id, 3, Err));
            TestFalse(TEXT("Out-of-range seat rejected on server"), GM->ChangeRegisteredPlayerSeat(P1Id, 5, Err));

            // PR #50 review fix: SyncLobbyRosterFromGameState clears stale connection error
            PC->NotifyConnectionFailed(TEXT("Gecici baglanti hatasi"));
            TestTrue(TEXT("Connection error flagged"), PC->IsInConnectionError());
            TestTrue(TEXT("SyncLobbyRoster succeeds"), PC->SyncLobbyRosterFromGameState(GS));
            TestFalse(TEXT("Connection error cleared on valid roster"), PC->IsInConnectionError());
            TestTrue(TEXT("LastLanError cleared on valid roster"), PC->GetLastLanError().IsEmpty());

            // Seat change locked after match starts
            TestTrue(TEXT("Start match locks seats"), GM->StartRegisteredLanMatch(500, 40));
            TestFalse(TEXT("Seat change rejected after match starts"), GM->ChangeRegisteredPlayerSeat(3, 2, Err));

            // PR #50 review fix: HandleHostNetworkFailure is a no-op outside NM_Client
            GS->MatchPhase = ECityMatchPhase::Finished;
            PC->HandleHostNetworkFailure(TEXT("Late failure"));
            TestFalse(TEXT("No spurious connection error on standalone/server"), PC->IsInConnectionError());
        }
        World->SetGameInstance(nullptr);
        World->DestroyWorld(false);
    }

    IFileManager::Get().Delete(*TempStorePath, false, true);
    return true;
}

#endif
