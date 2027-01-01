#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Board/BoardGenerator.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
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
    TestFalse(TEXT("Empty/control-char name rejected"), Profile->EnterWithDisplayName(TEXT("  ?&=;#\t\n  "), Err));
    TestTrue(TEXT("EnterWithDisplayName with Turkish chars"), Profile->EnterWithDisplayName(TEXT("  Furkan Ş.?&=;#\t "), Err));
    TestTrue(TEXT("Signed in after name entry"), Profile->IsSignedIn());
    TestEqual(TEXT("Sanitized Turkish display name preserved"), Profile->GetSignedInDisplayName(), FString(TEXT("Furkan Ş.")));
    TestEqual(TEXT("Menu transitions to MainMenu"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::MainMenu);

    // Update display name
    TestTrue(TEXT("Update display name with Turkish chars"), Profile->UpdateDisplayName(TEXT("Furkan Şahin"), Err));
    TestEqual(TEXT("Updated display name active"), Profile->GetSignedInDisplayName(), FString(TEXT("Furkan Şahin")));

    // Sign out and enter with a second name
    Profile->SignOut();
    TestEqual(TEXT("Menu transitions to Auth on SignOut"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::Auth);
    TestTrue(TEXT("EnterWithDisplayName second player"), Profile->EnterWithDisplayName(TEXT("Cüneyt G."), Err));

    // Verify NO password/salt/handle fields exist on disk (schema v3 name-only)
    FString DiskJson;
    TestTrue(TEXT("Profile JSON written"), FFileHelper::LoadFileToString(DiskJson, *TempStorePath));
    TestFalse(TEXT("No password field stored"), DiskJson.Contains(TEXT("password"), ESearchCase::IgnoreCase));
    TestFalse(TEXT("No salt field stored"), DiskJson.Contains(TEXT("salt"), ESearchCase::IgnoreCase));
    TestFalse(TEXT("No profile_handle field stored"), DiskJson.Contains(TEXT("profile_handle"), ESearchCase::IgnoreCase));
    TestTrue(TEXT("Uses local_players array"), DiskJson.Contains(TEXT("local_players")));

    // Simulate restart reload with a brand new subsystem instance
    UGameInstance* ReloadedOuter = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
    UCityProfileSubsystem* Reloaded = NewObject<UCityProfileSubsystem>(ReloadedOuter);
    Reloaded->SetStoreFilePathForTest(TempStorePath);
    TestTrue(TEXT("Case-insensitive reload of Furkan Şahin"), Reloaded->EnterWithDisplayName(TEXT("furkan şahin"), Err));
    TestEqual(TEXT("Original casing preserved across reload"), Reloaded->GetSignedInDisplayName(), FString(TEXT("Furkan Şahin")));
    Reloaded->SignOut();
    TestTrue(TEXT("Reload second player"), Reloaded->EnterWithDisplayName(TEXT("Cüneyt G."), Err));
    TestEqual(TEXT("Second player display name persisted"), Reloaded->GetSignedInDisplayName(), FString(TEXT("Cüneyt G.")));

    // Verify SetRegisteredPlayerDisplayName phase guard, F5 auth guard, shuffle start, and PR #50 error guards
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

            // Bug Hunter #4: F5/TriggerHostLanAction blocked while not signed in
            GS->MatchPhase = ECityMatchPhase::MainMenu;
            TestFalse(TEXT("Host LAN blocked before display name entry"), PC->TriggerHostLanAction());

            int32 P0Id = -1;
            int32 P1Id = -1;
            TestTrue(TEXT("Register player 0 in lobby"), GM->RegisterLanPlayer(TEXT("Initial"), true, P0Id, Err));
            TestTrue(TEXT("Register player 1 in lobby"), GM->RegisterLanPlayer(TEXT("Cüneyt"), false, P1Id, Err));
            TestTrue(TEXT("Server updates display name in Lobby"), GM->SetRegisteredPlayerDisplayName(P0Id, TEXT("Furkan Ş.?&=;#")));
            TestEqual(TEXT("Sanitized Turkish name replicated in PlayerSummaries"), GS->PlayerSummaries[0].DisplayName, FString(TEXT("Furkan Ş.")));

            // PR #50 review fix: SyncLobbyRosterFromGameState clears stale connection error
            PC->NotifyConnectionFailed(TEXT("Gecici baglanti hatasi"));
            TestTrue(TEXT("Connection error flagged"), PC->IsInConnectionError());
            TestTrue(TEXT("SyncLobbyRoster succeeds"), PC->SyncLobbyRosterFromGameState(GS));
            TestFalse(TEXT("Connection error cleared on valid roster"), PC->IsInConnectionError());
            TestTrue(TEXT("LastLanError cleared on valid roster"), PC->GetLastLanError().IsEmpty());

            // PR #62: Shuffled start with 2 players preserves host authority
            TestTrue(TEXT("Start match with shuffled turn order"), GM->StartRegisteredLanMatch(500, 40, true));
            TestTrue(TEXT("Host authority preserved for P0 after shuffle"), GM->IsPlayerAuthorizedHost(P0Id));
            TestFalse(TEXT("Non-host remains non-host after shuffle"), GM->IsPlayerAuthorizedHost(P1Id));

            // Bug Hunter #2: Display name cannot change during InGame or Finished
            TestFalse(TEXT("Rename rejected during InGame"), GM->SetRegisteredPlayerDisplayName(P0Id, TEXT("YeniAd")));
            GS->MatchPhase = ECityMatchPhase::Finished;
            PC->HandleHostNetworkFailure(TEXT("Late failure"));
            TestFalse(TEXT("No spurious connection error after Finished"), PC->IsInConnectionError());
        }
        World->SetGameInstance(nullptr);
        World->DestroyWorld(false);
    }

    IFileManager::Get().Delete(*TempStorePath, false, true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue70CardsToastsAndNarrowEndScreenTest,
    "CityGames.Issue70.CardModalsToastsAndNarrowEndScreen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue70CardsToastsAndNarrowEndScreenTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue70UiWorld"));
    if (!TestNotNull(TEXT("Issue70 world created"), World))
    {
        return false;
    }

    ACityHud* Hud = World->SpawnActor<ACityHud>();
    if (!TestNotNull(TEXT("ACityHud spawned"), Hud))
    {
        World->DestroyWorld(false);
        return false;
    }

    // 1. Property tier rows: 5 tiers (Arsa, Ev, Apartman, Site, Gökdelen) with strictly increasing rent.
    const TArray<FCityPropertyTierRow> Tiers = ACityHud::BuildPropertyTierRows(300, 26, ECityBuildingTier::House);
    TestEqual(TEXT("Tier table has 5 rows"), Tiers.Num(), 5);
    if (Tiers.Num() == 5)
    {
        TestEqual(TEXT("Tier 0 is Arsa"), Tiers[0].Label, FString(TEXT("Arsa")));
        TestEqual(TEXT("Tier 1 is Ev"), Tiers[1].Label, FString(TEXT("Ev")));
        TestEqual(TEXT("Tier 2 is Apartman"), Tiers[2].Label, FString(TEXT("Apartman")));
        TestEqual(TEXT("Tier 3 is Site"), Tiers[3].Label, FString(TEXT("Site")));
        TestEqual(TEXT("Tier 4 is Gökdelen"), Tiers[4].Label, FString(TEXT("Gökdelen")));
        TestTrue(TEXT("Tier 0 achieved"), Tiers[0].bAchieved);
        TestTrue(TEXT("Tier 1 achieved and current"), Tiers[1].bAchieved && Tiers[1].bIsCurrent);
        TestTrue(TEXT("Tier 2 is next upgrade"), Tiers[2].bIsNext);
        for (int32 i = 1; i < 5; ++i)
        {
            TestTrue(*FString::Printf(TEXT("Rent strictly increases at tier %d"), i), Tiers[i].Rent > Tiers[i - 1].Rent);
        }
    }

    // 2. Mutual exclusion across Upgrade, Sell/Mortgage, Chance, and Purchase modals.
    Hud->OpenUpgradeModal(19, TEXT("İstanbul"), ECityBuildingTier::House, 150, 50, 110, 180, true);
    TestTrue(TEXT("Upgrade modal active"), Hud->GetActiveCardModalKind() == ECityCardModalKind::Upgrade);
    TestFalse(TEXT("Purchase modal closed when Upgrade opens"), Hud->IsPurchaseModalOpen());

    Hud->OpenSellMortgageModal(34, TEXT("Londra"), ECityBuildingTier::Apartment, 260, 160, false, true, true);
    TestTrue(TEXT("SellMortgage modal active"), Hud->GetActiveCardModalKind() == ECityCardModalKind::SellMortgage);

    Hud->OpenChanceCardModal(TEXT("Tebrikler!"), TEXT("+150 kazandınız."), false);
    TestTrue(TEXT("ChanceCard modal active"), Hud->GetActiveCardModalKind() == ECityCardModalKind::ChanceCard);

    FCityPendingOffer Offer;
    Offer.bVisible = true;
    Offer.TileIndex = 32;
    Offer.TileName = TEXT("Paris");
    Offer.PurchasePrice = 300;
    Offer.RentAmount = 26;
    Hud->OpenPurchaseModal(Offer);
    TestTrue(TEXT("Purchase modal opened"), Hud->IsPurchaseModalOpen());
    TestTrue(TEXT("Extra card modal cleared when Purchase opens"), Hud->GetActiveCardModalKind() == ECityCardModalKind::None);

    // 3. Toast queue uses Shared/CityCardUiModel.h FToastQueue (caps at MaxToastNotifications = 4) and expires cleanly.
    Hud->PushToastNotification(TEXT("T1"), ECityToastKind::Dice, 2.0);
    Hud->PushToastNotification(TEXT("T2"), ECityToastKind::Rent, 3.0);
    Hud->PushToastNotification(TEXT("T3"), ECityToastKind::Tax, 4.0);
    Hud->PushToastNotification(TEXT("T4"), ECityToastKind::StartBonus, 5.0);
    Hud->PushToastNotification(TEXT("T5"), ECityToastKind::Card, 6.0);
    TestEqual(TEXT("Toast queue capped at MaxToastNotifications (4)"), Hud->GetToastCount(), CityGames::MaxToastNotifications);
    TestEqual(TEXT("Newest toast at index 0"), Hud->GetToastText(0), FString(TEXT("T5")));
    Hud->TickToasts(3.5);
    TestEqual(TEXT("T2 expired, T3/T4/T5 remain"), Hud->GetToastCount(), 3);
    Hud->TickToasts(3.0);
    TestEqual(TEXT("All toasts expired"), Hud->GetToastCount(), 0);

    // 3b. Verify all 13 split 512x512 PNG icons from art-card-icons-v1 exist under Content/UI/Icons/.
    const TCHAR* ExpectedIcons[13] = {
        TEXT("icon_tier0_arsa.png"),
        TEXT("icon_tier1_ev.png"),
        TEXT("icon_tier2_apartman.png"),
        TEXT("icon_tier3_site.png"),
        TEXT("icon_tier4_gokdelen.png"),
        TEXT("icon_notif_buy.png"),
        TEXT("icon_notif_upgrade.png"),
        TEXT("icon_notif_sell_mortgage.png"),
        TEXT("icon_notif_rent.png"),
        TEXT("icon_notif_chance.png"),
        TEXT("icon_notif_tax.png"),
        TEXT("icon_notif_jail.png"),
        TEXT("icon_notif_dice.png")
    };
    for (const TCHAR* IconName : ExpectedIcons)
    {
        const FString IconPath = ACityHud::ResolveUiIconFilePath(IconName);
        TestTrue(*FString::Printf(TEXT("Icon PNG exists: %s"), IconName), IFileManager::Get().FileExists(*IconPath));
    }

    // 4. Issue #66 regression fix: 640x420 end screen fits ALL 5 standings strictly above return button.
    const FIntPoint EndResList[2] = { FIntPoint(640, 420), FIntPoint(1280, 720) };
    for (const FIntPoint& Res : EndResList)
    {
        FBox2D ModalBox;
        TArray<FBox2D> RowBoxes;
        FBox2D ReturnBtnBox;
        ACityHud::ComputeEndScreenLayout(Res.X, Res.Y, 5, ModalBox, RowBoxes, ReturnBtnBox);

        TestEqual(*FString::Printf(TEXT("5 end-screen rows at %dx%d"), Res.X, Res.Y), RowBoxes.Num(), 5);
        TestTrue(*FString::Printf(TEXT("Modal inside screen at %dx%d"), Res.X, Res.Y),
            ModalBox.Min.X >= 0.0 && ModalBox.Min.Y >= 0.0 && ModalBox.Max.X <= Res.X && ModalBox.Max.Y <= Res.Y);
        TestTrue(*FString::Printf(TEXT("Return button inside modal at %dx%d"), Res.X, Res.Y),
            ReturnBtnBox.Min.X >= ModalBox.Min.X && ReturnBtnBox.Max.X <= ModalBox.Max.X &&
            ReturnBtnBox.Min.Y >= ModalBox.Min.Y && ReturnBtnBox.Max.Y <= ModalBox.Max.Y);

        for (int32 i = 0; i < RowBoxes.Num(); ++i)
        {
            TestTrue(*FString::Printf(TEXT("Row %d strictly above return button at %dx%d (rowMaxY=%.1f btnMinY=%.1f)"),
                i + 1, Res.X, Res.Y, RowBoxes[i].Max.Y, ReturnBtnBox.Min.Y),
                RowBoxes[i].Max.Y <= ReturnBtnBox.Min.Y + 0.01);
            if (i > 0)
            {
                TestTrue(*FString::Printf(TEXT("Row %d does not overlap row %d at %dx%d"), i + 1, i, Res.X, Res.Y),
                    RowBoxes[i].Min.Y >= RowBoxes[i - 1].Max.Y - 0.01);
            }
        }
    }

    // 5. Camera toggle and reset button rects stay inside screen and don't overlap each other.
    const FBox2D ToggleRect = ACityHud::ComputeCameraToggleRect(1280, 720);
    const FBox2D ResetRect = ACityHud::ComputeCameraResetRect(1280, 720);
    TestTrue(TEXT("Camera toggle and reset do not overlap"), ToggleRect.Max.X <= ResetRect.Min.X);
    TestTrue(TEXT("Camera reset inside 1280x720"), ResetRect.Max.X <= 1280.0 && ResetRect.Min.Y >= 0.0);

    // 6. PR #73 Bug Hunter regression checks: NaN toast guard, ApplyEndGameSnapshot closes card modal,
    // bCanUnmortgage + TileIndex < 0 guards, Monopoly Purchase routing, and CanUseBoardCameraInput guard.
    Hud->PushToastNotification(TEXT("NaNTest"), ECityToastKind::Info, std::numeric_limits<double>::quiet_NaN());
    TestEqual(TEXT("NaN duration toast accepted safely"), Hud->GetToastCount(), 1);
    Hud->TickToasts(std::numeric_limits<double>::quiet_NaN());
    TestEqual(TEXT("NaN tick does not expire toast"), Hud->GetToastCount(), 1);

    Hud->OpenChanceCardModal(TEXT("EndTest"), TEXT("Should close on end screen"), false);
    TestTrue(TEXT("Card modal open before end game"), Hud->IsAnyCardModalOpen());
    Hud->ApplyEndGameSnapshot(ECityEndReason::MaxRoundsReached, MakeFivePlayerSummaries());
    TestTrue(TEXT("End screen closes active card modal"), Hud->GetActiveCardModalKind() == ECityCardModalKind::None);

    Hud->TriggerReturnToMainMenu();
    ACityPlayerController* PC = World->SpawnActor<ACityPlayerController>();
    ACityGameState* GS = World->SpawnActor<ACityGameState>();
    if (TestNotNull(TEXT("PC spawned"), PC) && TestNotNull(TEXT("GS spawned"), GS))
    {
        World->SetGameState(GS);
        PC->MyHUD = Hud;
        Hud->PlayerOwner = PC;

        GS->MatchPhase = ECityMatchPhase::Lobby;
        TestFalse(TEXT("Camera input blocked in Lobby"), PC->CanUseBoardCameraInput());
        GS->MatchPhase = ECityMatchPhase::InGame;
        TestTrue(TEXT("Camera input allowed in clean InGame"), PC->CanUseBoardCameraInput());
        Hud->OpenChanceCardModal(TEXT("ModalOpen"), TEXT("Blocks camera input"), false);
        TestFalse(TEXT("Camera input blocked while card modal open"), PC->CanUseBoardCameraInput());
        Hud->CloseCardModal();
        GS->MatchPhase = ECityMatchPhase::Finished;
        TestFalse(TEXT("Camera input blocked in Finished"), PC->CanUseBoardCameraInput());
        GS->MatchPhase = ECityMatchPhase::InGame;

        // Monopoly Purchase CloseX / Pass / Buy routing and bCanUnmortgage / TileIndex < 0 guards
        Hud->OpenSellMortgageModal(-1, TEXT("Invalid"), ECityBuildingTier::Land, 100, 50, true, false, false, true);
        TestFalse(TEXT("Unmortgage blocked when TileIndex < 0"), Hud->HandleHudButtonClick(TEXT("CityHud_UnmortgageConfirm")));
        Hud->OpenSellMortgageModal(5, TEXT("Valid"), ECityBuildingTier::Land, 100, 50, true, false, false, false);
        TestFalse(TEXT("Unmortgage blocked when bCanUnmortgage == false"), Hud->HandleHudButtonClick(TEXT("CityHud_UnmortgageConfirm")));

        Hud->ActiveMonopolySnapshot.bActive = true;
        Hud->ActiveMonopolySnapshot.LocalActions.bCanPassPendingTile = true;
        TestTrue(TEXT("Monopoly Purchase CloseX routes cleanly"), Hud->HandleHudButtonClick(TEXT("CityHud_PassPropertyCloseX")));

        // Issue #74 Critical #1: MatchStarted staying in RecentVisualEvents must NOT close open card modal or clear toasts.
        GS->bMonopolyModeActive = true;
        GS->MonopolySnapshot.bActive = true;
        GS->MonopolySnapshot.Phase = ECityMatchPhase::InGame;
        GS->MonopolySnapshot.ActivePlayerId = 0;
        GS->RecentVisualEvents.Reset();
        FCityMonopolyVisualEvent StartEv;
        StartEv.Seq = 1;
        StartEv.Kind = ECityMonopolyVisualEventKind::MatchStarted;
        GS->RecentVisualEvents.Add(StartEv);
        Hud->SyncFromGameState(); // processes MatchStarted Seq=1 once
        Hud->OpenChanceCardModal(TEXT("KeepOpen"), TEXT("Must stay open on next frame"), false);
        Hud->PushToastNotification(TEXT("KeepToast"), ECityToastKind::Info, 5.0);
        Hud->SyncFromGameState(); // MatchStarted Seq=1 still in array -> must be skipped!
        TestTrue(TEXT("MatchStarted does not close card modal on subsequent frames"), Hud->GetActiveCardModalKind() == ECityCardModalKind::ChanceCard);
        TestEqual(TEXT("MatchStarted does not wipe toasts on subsequent frames"), Hud->GetToastCount(), 1);

        // Issue #74 High #4: ViewerId < 0 in Monopoly SyncFromGameState must NOT impersonate ActivePlayerId.
        PC->PlayerState = nullptr;
        GS->MonopolySnapshot.SubPhase = ECityMonopolySubPhase::WaitingForRoll;
        GS->MonopolySnapshot.ActivePlayerId = 0;
        FCityMonopolyPlayerState M0; M0.PlayerId = 0; M0.Balance = 1500; M0.bIsActiveTurn = true;
        GS->MonopolySnapshot.Players = { M0 };
        Hud->SyncFromGameState();
        TestEqual(TEXT("LocalPlayerId stays -1 when PlayerState missing"), Hud->LocalPlayerId, -1);
        TestFalse(TEXT("Unidentified viewer cannot roll"), Hud->IsRollButtonEnabled());

        // Issue #74 High #3: TriggerReturnToLobbyAction works in Monopoly Finished phase too.
        GS->MatchPhase = ECityMatchPhase::Finished;
        GS->MonopolySnapshot.Phase = ECityMatchPhase::Finished;
        TestTrue(TEXT("Return to menu allowed in Monopoly Finished phase"), PC->TriggerReturnToLobbyAction());
    }

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue112SettingsToastAntiGlareTest,
    "CityGames.Issue112.SettingsSlidersToastAndAntiGlare",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue112SettingsToastAntiGlareTest::RunTest(const FString&)
{
    // 1. Persistent audio settings and Settings open/close round-trip.
    UGameInstance* GI = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
    GI->Init();
    UCityProfileSubsystem* Profile = GI->GetSubsystem<UCityProfileSubsystem>();
    if (!TestNotNull(TEXT("ProfileSubsystem initialized"), Profile))
    {
        return false;
    }
    const FString TmpPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TempTests"), TEXT("issue112_settings_profiles.json"));
    IFileManager::Get().Delete(*TmpPath, false, true, true);
    Profile->SetStoreFilePathForTest(TmpPath);
    FString Err;
    TestTrue(TEXT("Sign in test user"), Profile->EnterWithDisplayName(TEXT("Cüneyt"), Err));
    TestEqual(TEXT("In MainMenu"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::MainMenu);
    Profile->OpenSettingsFromCurrentScreen();
    TestEqual(TEXT("Opened Settings"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::Settings);
    Profile->SetMasterVolume(0.42f);
    Profile->SetSfxVolume(0.65f);
    Profile->SetAudioMuted(true);
    Profile->CloseSettingsScreen();
    TestEqual(TEXT("Returned to MainMenu"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::MainMenu);

    Profile->SetCurrentMenuScreen(ECityMenuScreen::Hidden);
    Profile->OpenSettingsFromCurrentScreen();
    TestEqual(TEXT("Opened Settings from InGame"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::Settings);
    Profile->CloseSettingsScreen();
    TestEqual(TEXT("Returned to Hidden InGame"), Profile->GetCurrentMenuScreen(), ECityMenuScreen::Hidden);

    TestTrue(TEXT("Reload persisted audio settings"), Profile->ReloadAccountsFromDisk());
    TestTrue(TEXT("MasterVolume persisted"), FMath::IsNearlyEqual(Profile->GetMasterVolume(), 0.42f, 0.01f));
    TestTrue(TEXT("SfxVolume persisted"), FMath::IsNearlyEqual(Profile->GetSfxVolume(), 0.65f, 0.01f));
    TestTrue(TEXT("Muted persisted"), Profile->IsAudioMuted());
    IFileManager::Get().Delete(*TmpPath, false, true, true);

    // 2. Toast anti-spam deduplication + runtime anti-glare clamp + audio volume clamp.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue112World"));
    if (!TestNotNull(TEXT("Issue112 world created"), World))
    {
        return false;
    }
    ACityHud* Hud = World->SpawnActor<ACityHud>();
    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>();
    if (Hud && Board && PPV)
    {
        Hud->PushToastNotification(TEXT("Kamera: Serbest Döndürme"), ECityToastKind::Info, 1.6);
        Hud->PushToastNotification(TEXT("Kamera: Sabit İzometrik"), ECityToastKind::Info, 1.6);
        Hud->PushToastNotification(TEXT("Kamera sıfırlandı: Sabit İzometrik"), ECityToastKind::Info, 1.6);
        TestEqual(TEXT("Camera toasts deduplicated to 1"), Hud->GetToastCount(), 1);

        PPV->Settings.bOverride_AutoExposureBias = true;
        PPV->Settings.AutoExposureBias = 1.5f;
        PPV->Settings.bOverride_BloomIntensity = true;
        PPV->Settings.BloomIntensity = 0.6f;
        World->SpawnActor<ADirectionalLight>();
        Board->RebuildBoard();
        TestTrue(TEXT("AutoExposureBias clamped <= 0.22"), PPV->Settings.AutoExposureBias <= 0.221f);
        TestTrue(TEXT("BloomIntensity clamped <= 0.12"), PPV->Settings.BloomIntensity <= 0.121f);

        Board->SetMasterVolume(1.7f);
        Board->SetSfxVolume(-0.3f);
        TestTrue(TEXT("MasterVolume clamped to 1.0"), FMath::IsNearlyEqual(Board->GetMasterVolume(), 1.0f, 0.001f));
        TestTrue(TEXT("SfxVolume clamped to 0.0"), FMath::IsNearlyEqual(Board->GetSfxVolume(), 0.0f, 0.001f));
    }

    World->DestroyWorld(false);
    return true;
}

#endif
