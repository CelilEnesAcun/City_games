#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Board/BoardGenerator.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/WorldSettings.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Game/CityPlayerController.h"
#include "Game/CityPlayerState.h"
#include "Pawn/CityPawn.h"
#include "Misc/ScopeExit.h"
#include "UI/CityHud.h"

namespace
{
    struct FMonopolyTestHarness
    {
        UWorld* World = nullptr;
        UGameInstance* GameInstance = nullptr;
        ACityGameMode* GameMode = nullptr;
        ACityGameState* GameState = nullptr;
        ABoardGenerator* Board = nullptr;
        ACityHud* Hud = nullptr;

        bool Initialize(const FName WorldName)
        {
            World = UWorld::CreateWorld(EWorldType::Game, false, WorldName);
            if (!World)
            {
                return false;
            }
            GameInstance = NewObject<UGameInstance>(GEngine ? static_cast<UObject*>(GEngine) : static_cast<UObject*>(GetTransientPackage()));
            World->SetGameInstance(GameInstance);
            if (AWorldSettings* WS = World->GetWorldSettings())
            {
                WS->DefaultGameMode = ACityGameMode::StaticClass();
            }
            World->SetGameMode(FURL());
            GameMode = World->GetAuthGameMode<ACityGameMode>();
            if (GameMode && !GameMode->GameSession)
            {
                GameMode->GameSession = World->SpawnActor<AGameSession>();
            }
            GameState = World->SpawnActor<ACityGameState>();
            Board = World->SpawnActor<ABoardGenerator>();
            Hud = World->SpawnActor<ACityHud>();
            if (!GameMode || !GameState || !Board || !Hud)
            {
                return false;
            }
            World->SetGameState(GameState);
            GameMode->SetOverrideGameState(GameState);
            return true;
        }

        ~FMonopolyTestHarness()
        {
            if (World)
            {
                World->SetGameInstance(nullptr);
                World->DestroyWorld(false);
                World = nullptr;
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesMonopolyWorldTourDemoTest,
    "CityGames.Monopoly.WorldTourFourPlayerDemo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesMonopolyWorldTourDemoTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("WorldTour harness initialized"), H.Initialize(TEXT("CityGamesMonopolyWorldTour"))))
    {
        return false;
    }

    // Turkey theme must be rejected when bAllowUpcomingThemes == false.
    FCityMonopolyLobbyConfig LockedTurkey;
    LockedTurkey.Theme = ECityBoardTheme::Turkey;
    LockedTurkey.bAllowUpcomingThemes = false;
    FString Err;
    TestFalse(TEXT("Turkey theme locked in v1 release"), H.GameMode->ConfigureMonopolyLobby(LockedTurkey, Err));

    // Start 4-player WorldTour match with auctions enabled.
    TestTrue(TEXT("Start 4p WorldTour Monopoly demo"), H.GameMode->StartMonopolyDemoMatch(ECityBoardTheme::WorldTour, 4, true, ECityMatchPlayMode::FreeForAll, Err));
    TestTrue(TEXT("Monopoly mode active"), H.GameMode->IsMonopolyModeActive());
    TestTrue(TEXT("GameState marked Monopoly"), H.GameState->bMonopolyModeActive);
    TestEqual(TEXT("4 players registered"), H.GameState->MonopolySnapshot.Players.Num(), 4);
    TestEqual(TEXT("40 tiles in snapshot"), H.GameState->MonopolySnapshot.Tiles.Num(), 40);

    // UTF-8 Turkish city names preserved intact.
    TestEqual(TEXT("WorldTour tile #19 is İstanbul"), H.GameState->MonopolySnapshot.Tiles[19].Name, FString(TEXT("İstanbul")));
    TestEqual(TEXT("WorldTour tile #32 is Paris"), H.GameState->MonopolySnapshot.Tiles[32].Name, FString(TEXT("Paris")));
    TestEqual(TEXT("WorldTour tile #34 is Londra"), H.GameState->MonopolySnapshot.Tiles[34].Name, FString(TEXT("Londra")));

    // Roll into an unowned property and pass -> triggers auction; verify LocalActions per viewer.
    const int32 Active0 = H.GameState->ActivePlayerId;
    TestTrue(TEXT("P0 rolls (1,2) -> tile 3"), H.GameMode->HandleMonopolyRollDice(Active0, 1, 2, Err));
    const FCityMonopolyHudSnapshot ActiveView = H.GameMode->BuildMonopolyHudSnapshotForPlayer(Active0);
    const int32 OtherId = (Active0 == 0) ? 1 : 0;
    const FCityMonopolyHudSnapshot OtherView = H.GameMode->BuildMonopolyHudSnapshotForPlayer(OtherId);
    TestTrue(TEXT("Active player can buy or pass"), ActiveView.LocalActions.bCanBuyPendingTile && ActiveView.LocalActions.bCanPassPendingTile);
    TestFalse(TEXT("Non-active player cannot buy"), OtherView.LocalActions.bCanBuyPendingTile);

    // Pass -> Auction starts; verify other player bids and wins.
    TestTrue(TEXT("Active player passes -> auction"), H.GameMode->HandleMonopolyPurchaseDecision(Active0, false, Err));
    TestEqual(TEXT("SubPhase is AwaitingAuctionBids"), H.GameState->MonopolySnapshot.SubPhase, ECityMonopolySubPhase::AwaitingAuctionBids);
    TestTrue(TEXT("Other player bids 70"), H.GameMode->HandleMonopolyAuctionBid(OtherId, 70, Err));
    for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
    {
        if (P.PlayerId != OtherId)
        {
            H.GameMode->HandleMonopolyAuctionPass(P.PlayerId, Err);
        }
    }
    TestEqual(TEXT("Auction winner owns tile 3"), H.GameState->MonopolySnapshot.Tiles[3].OwnerPlayerId, OtherId);

    // Verify HUD snapshot applies cleanly to ACityHud.
    H.Hud->ApplyMonopolySnapshot(H.GameState->BuildLocalMonopolyHudSnapshot(Active0));
    TestTrue(TEXT("HUD reports active Monopoly snapshot"), H.Hud->ActiveMonopolySnapshot.bActive);

    // Verify ABoardGenerator visual events: BuildingConstructed (House -> Skyscraper), BuildingDestroyed, PropertyMortgaged, CardDrawn.
    H.Board->SetBoardTheme(ECityBoardTheme::WorldTour);
    TArray<FCityMonopolyVisualEvent> Events;
    {
        FCityMonopolyVisualEvent E1;
        E1.Seq = 1001;
        E1.Kind = ECityMonopolyVisualEventKind::BuildingConstructed;
        E1.TileIndex = 19;
        E1.NewTier = ECityBuildingTier::House;
        Events.Add(E1);

        FCityMonopolyVisualEvent E2;
        E2.Seq = 1002;
        E2.Kind = ECityMonopolyVisualEventKind::BuildingConstructed;
        E2.TileIndex = 19;
        E2.NewTier = ECityBuildingTier::Skyscraper;
        Events.Add(E2);

        FCityMonopolyVisualEvent E3;
        E3.Seq = 1003;
        E3.Kind = ECityMonopolyVisualEventKind::PropertyMortgaged;
        E3.TileIndex = 3;
        Events.Add(E3);

        FCityMonopolyVisualEvent E4;
        E4.Seq = 1004;
        E4.Kind = ECityMonopolyVisualEventKind::CardDrawn;
        E4.CardId = 7;
        E4.Message = TEXT("Şans: Başlangıçtan geç ve ödül al!");
        Events.Add(E4);
    }
    H.Board->ApplyMonopolyVisualEvents(Events);
    TestEqual(TEXT("Tile 19 reached Skyscraper tier"), H.Board->GetTileBuildingTier(19), ECityBuildingTier::Skyscraper);
    TestTrue(TEXT("Tile 3 marked mortgaged"), H.Board->IsTileMortgaged(3));
    TestEqual(TEXT("LastDrawnCardId updated"), H.Board->GetLastDrawnCardId(), 7);
    if (TObjectPtr<UStaticMeshComponent>* IstBldg = H.Board->TileBuildingComponents.Find(19); TestNotNull(TEXT("Istanbul building component exists"), IstBldg))
    {
        TestTrue(TEXT("Istanbul Skyscraper uses SM_City_19_Istanbul"), (*IstBldg)->GetStaticMesh() && (*IstBldg)->GetStaticMesh()->GetName().Contains(TEXT("Istanbul")));
    }

    // Downgrade / destroy returns tile 19 to Land cleanly.
    FCityMonopolyVisualEvent DestroyEv;
    DestroyEv.Seq = 1005;
    DestroyEv.Kind = ECityMonopolyVisualEventKind::BuildingDestroyed;
    DestroyEv.TileIndex = 19;
    DestroyEv.NewTier = ECityBuildingTier::Land;
    H.Board->ApplyMonopolyVisualEvents({ DestroyEv });
    TestEqual(TEXT("Tile 19 returned to Land"), H.Board->GetTileBuildingTier(19), ECityBuildingTier::Land);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesMonopolyEuropeDemoTest,
    "CityGames.Monopoly.EuropeFourPlayerDemo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesMonopolyEuropeDemoTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("Europe harness initialized"), H.Initialize(TEXT("CityGamesMonopolyEurope"))))
    {
        return false;
    }

    FString Err;
    TestTrue(TEXT("Start 4p Europe 2v2 Monopoly demo"), H.GameMode->StartMonopolyDemoMatch(ECityBoardTheme::Europe, 4, true, ECityMatchPlayMode::Teams2v2, Err));
    TestEqual(TEXT("Theme is Europe"), H.GameState->MonopolySnapshot.Theme, ECityBoardTheme::Europe);
    TestEqual(TEXT("PlayMode is Teams2v2"), H.GameState->MonopolySnapshot.PlayMode, ECityMatchPlayMode::Teams2v2);

    // UTF-8 Turkish/European city names check.
    TestEqual(TEXT("Europe tile #8 is Budapeşte"), H.GameState->MonopolySnapshot.Tiles[8].Name, FString(TEXT("Budapeşte")));
    TestEqual(TEXT("Europe tile #27 is Münih"), H.GameState->MonopolySnapshot.Tiles[27].Name, FString(TEXT("Münih")));
    TestEqual(TEXT("Europe tile #34 is Paris"), H.GameState->MonopolySnapshot.Tiles[34].Name, FString(TEXT("Paris")));
    TestEqual(TEXT("Europe tile #37 is Zürih"), H.GameState->MonopolySnapshot.Tiles[37].Name, FString(TEXT("Zürih")));
    TestEqual(TEXT("Europe tile #39 is Londra"), H.GameState->MonopolySnapshot.Tiles[39].Name, FString(TEXT("Londra")));

    // Verify 2v2 teammate transfer works in PostMoveManagement.
    const int32 Active0 = H.GameState->ActivePlayerId;
    int32 ActiveTeam = -1;
    for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
    {
        if (P.PlayerId == Active0) { ActiveTeam = P.TeamId; break; }
    }
    int32 TeammateId = -1;
    for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
    {
        if (P.PlayerId != Active0 && P.TeamId == ActiveTeam) { TeammateId = P.PlayerId; break; }
    }
    TestTrue(TEXT("Found teammate in 2v2"), TeammateId >= 0);
    TestTrue(TEXT("Active player rolls (1,2)"), H.GameMode->HandleMonopolyRollDice(Active0, 1, 2, Err));
    TestTrue(TEXT("Active player buys tile 3"), H.GameMode->HandleMonopolyPurchaseDecision(Active0, true, Err));
    TestTrue(TEXT("Teammate cash transfer succeeds"), H.GameMode->HandleMonopolyTransferCashToTeammate(Active0, TeammateId, 50, Err));
    TestTrue(TEXT("Active player ends turn"), H.GameMode->HandleMonopolyEndTurn(Active0, Err));

    // Verify Europe Skyscraper theme mapping (#34 Paris, #39 Londra).
    TestTrue(TEXT("Starting a Europe match selects Europe landmarks"), H.Board->IsUsingEuropeThemeLandmarks());
    TestEqual(TEXT("Starting a Europe match places all 22 landmarks"), H.Board->GetCityLandmarkCount(), 22);

    H.Board->SetBoardTheme(ECityBoardTheme::WorldTour);
    H.GameState->OnRep_MonopolySnapshot();
    TestTrue(TEXT("Replicated Europe snapshot selects Europe landmarks"), H.Board->IsUsingEuropeThemeLandmarks());
    TestEqual(TEXT("Replicated Europe snapshot places all 22 landmarks"), H.Board->GetCityLandmarkCount(), 22);
    FCityMonopolyVisualEvent ParisSky;
    ParisSky.Seq = 2001;
    ParisSky.Kind = ECityMonopolyVisualEventKind::BuildingConstructed;
    ParisSky.TileIndex = 34;
    ParisSky.NewTier = ECityBuildingTier::Skyscraper;
    FCityMonopolyVisualEvent LondraSky;
    LondraSky.Seq = 2002;
    LondraSky.Kind = ECityMonopolyVisualEventKind::BuildingConstructed;
    LondraSky.TileIndex = 39;
    LondraSky.NewTier = ECityBuildingTier::Skyscraper;
    H.Board->ApplyMonopolyVisualEvents({ ParisSky, LondraSky });

    if (TObjectPtr<UStaticMeshComponent>* ParisComp = H.Board->TileBuildingComponents.Find(34); TestNotNull(TEXT("Europe Paris skyscraper exists"), ParisComp))
    {
        TestTrue(TEXT("Europe #34 uses SM_City_32_Paris"), (*ParisComp)->GetStaticMesh() && (*ParisComp)->GetStaticMesh()->GetName().Contains(TEXT("Paris")));
    }
    if (TObjectPtr<UStaticMeshComponent>* LonComp = H.Board->TileBuildingComponents.Find(39); TestNotNull(TEXT("Europe Londra skyscraper exists"), LonComp))
    {
        TestTrue(TEXT("Europe #39 uses SM_City_34_Londra"), (*LonComp)->GetStaticMesh() && (*LonComp)->GetStaticMesh()->GetName().Contains(TEXT("Londra")));
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesMonopolyReviewFixesTest,
    "CityGames.Monopoly.Issue47ReviewFixes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesMonopolyReviewFixesTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("ReviewFixes harness initialized"), H.Initialize(TEXT("CityGamesMonopolyReviewFixes"))))
    {
        return false;
    }

    H.Board->RebuildCityLandmarks();
    FString Err;

    // 1. Non-zero random seeds when TurnOrderSeed/CardDeckSeed are 0.
    FCityMonopolyLobbyConfig ZeroSeedCfg;
    ZeroSeedCfg.Theme = ECityBoardTheme::WorldTour;
    ZeroSeedCfg.PlayMode = ECityMatchPlayMode::FreeForAll;
    ZeroSeedCfg.TurnOrderSeed = 0;
    ZeroSeedCfg.CardDeckSeed = 0;
    ZeroSeedCfg.bAllowUpcomingThemes = false;
    TestTrue(TEXT("Configure lobby with 0 seeds succeeds"), H.GameMode->ConfigureMonopolyLobby(ZeroSeedCfg, Err));
    TestTrue(TEXT("Server replaced TurnOrderSeed 0 with non-zero"), H.GameState->MonopolyLobbyConfig.TurnOrderSeed > 0);
    TestTrue(TEXT("Server replaced CardDeckSeed 0 with non-zero"), H.GameState->MonopolyLobbyConfig.CardDeckSeed > 0);

    // 2. Monopoly PreLogin / PostLogin / IsPlayerAuthorizedHost / Logout disconnect.
    int32 HostId = -1;
    int32 GuestId = -1;
    TestTrue(TEXT("Register host"), H.GameMode->RegisterMonopolyPlayer(TEXT("Host"), true, HostId, Err));
    TestTrue(TEXT("Register guest"), H.GameMode->RegisterMonopolyPlayer(TEXT("Guest"), false, GuestId, Err));
    TestTrue(TEXT("Host authorized in Monopoly mode"), H.GameMode->IsPlayerAuthorizedHost(HostId));
    TestFalse(TEXT("Guest not authorized host in Monopoly mode"), H.GameMode->IsPlayerAuthorizedHost(GuestId));

    // Lobby bCanStartMatch checks theme lock & Teams2v2 4-player requirement.
    {
        H.GameState->MonopolySnapshot.Phase = ECityMatchPhase::Lobby;
        H.GameState->MonopolySnapshot.Theme = ECityBoardTheme::Turkey;
        TestFalse(TEXT("bCanStartMatch rejects locked Turkey theme"), H.GameState->BuildLocalMonopolyHudSnapshot(HostId).LocalActions.bCanStartMatch);
        H.GameState->MonopolySnapshot.Theme = ECityBoardTheme::WorldTour;
        H.GameState->MonopolySnapshot.PlayMode = ECityMatchPlayMode::Teams2v2;
        TestFalse(TEXT("bCanStartMatch rejects Teams2v2 with 2 players"), H.GameState->BuildLocalMonopolyHudSnapshot(HostId).LocalActions.bCanStartMatch);
        H.GameState->MonopolySnapshot.PlayMode = ECityMatchPlayMode::FreeForAll;
        TestTrue(TEXT("bCanStartMatch accepts FreeForAll WorldTour with 2 players"), H.GameState->BuildLocalMonopolyHudSnapshot(HostId).LocalActions.bCanStartMatch);
    }

    // ServerConfigureMonopolyLobby forces bAllowUpcomingThemes = false (cannot unlock Turkey).
    ACityPlayerController* HostPC = H.World->SpawnActor<ACityPlayerController>();
    ACityPlayerState* HostPS = H.World->SpawnActor<ACityPlayerState>();
    if (TestNotNull(TEXT("HostPC spawned"), HostPC) && TestNotNull(TEXT("HostPS spawned"), HostPS))
    {
        HostPS->CityPlayerId = HostId;
        HostPS->bIsHost = true;
        HostPC->PlayerState = HostPS;

        FCityMonopolyLobbyConfig SneakyTurkey;
        SneakyTurkey.Theme = ECityBoardTheme::Turkey;
        SneakyTurkey.bAllowUpcomingThemes = true;
        HostPC->ServerConfigureMonopolyLobby_Implementation(SneakyTurkey);
        TestEqual(TEXT("ServerConfigureMonopolyLobby refused Turkey unlock"), H.GameState->MonopolySnapshot.Theme, ECityBoardTheme::WorldTour);

        FCityMonopolyLobbyConfig ValidEurope;
        ValidEurope.Theme = ECityBoardTheme::Europe;
        ValidEurope.PlayMode = ECityMatchPlayMode::FreeForAll;
        ValidEurope.bAllowUpcomingThemes = false;
        HostPC->ServerConfigureMonopolyLobby_Implementation(ValidEurope);
        TestEqual(TEXT("ServerConfigureMonopolyLobby applied valid Europe theme via AuthGameMode"), H.GameState->MonopolySnapshot.Theme, ECityBoardTheme::Europe);

        FCityMonopolyLobbyConfig RestoreWorldTour;
        RestoreWorldTour.Theme = ECityBoardTheme::WorldTour;
        RestoreWorldTour.PlayMode = ECityMatchPlayMode::FreeForAll;
        RestoreWorldTour.bAllowUpcomingThemes = false;
        HostPC->ServerConfigureMonopolyLobby_Implementation(RestoreWorldTour);
        TestEqual(TEXT("ServerConfigureMonopolyLobby restored WorldTour theme"), H.GameState->MonopolySnapshot.Theme, ECityBoardTheme::WorldTour);
    }

    // Start match and verify PreLogin rejects mid-game join.
    TestTrue(TEXT("Start 2-player Monopoly match"), H.GameMode->StartMonopolyMatch(HostId, Err));
    FString PreLoginErr;
    H.GameMode->PreLogin(TEXT(""), TEXT("127.0.0.1"), FUniqueNetIdRepl(), PreLoginErr);
    TestTrue(TEXT("PreLogin rejects joining active Monopoly match"), !PreLoginErr.IsEmpty());

    // 3. PassedStart does NOT teleport pawn to tile 0.
    TArray<FCityPlayerSummary> FakeSummaries;
    FCityPlayerSummary P0Sum;
    P0Sum.PlayerId = HostId;
    P0Sum.DisplayName = TEXT("Host");
    P0Sum.TileIndex = 7;
    FakeSummaries.Add(P0Sum);
    H.Board->SyncVisualPawnsFromSummaries(FakeSummaries);
    if (TObjectPtr<ACityPawn>* PawnPtr = H.Board->VisualPawns.Find(HostId); TestNotNull(TEXT("Visual pawn spawned"), PawnPtr))
    {
        const FVector BeforePos = (*PawnPtr)->GetActorLocation();
        FCityMonopolyVisualEvent PassEv;
        PassEv.Seq = 5000;
        PassEv.Kind = ECityMonopolyVisualEventKind::PassedStart;
        PassEv.PrimaryPlayerId = HostId;
        PassEv.TileIndex = 0;
        H.Board->ApplyMonopolyVisualEvents({ PassEv });
        const FVector AfterPos = (*PawnPtr)->GetActorLocation();
        TestTrue(TEXT("PassedStart did not teleport pawn to tile 0"), AfterPos.Equals(BeforePos, 1e-2));
    }

    // 4. MatchStarted resets LastProcessedVisualEventSeq and clears stale buildings/mortgages/cards.
    {
        FCityMonopolyVisualEvent BldgEv;
        BldgEv.Seq = 6000;
        BldgEv.Kind = ECityMonopolyVisualEventKind::BuildingConstructed;
        BldgEv.TileIndex = 19;
        BldgEv.NewTier = ECityBuildingTier::Skyscraper;
        FCityMonopolyVisualEvent MortEv;
        MortEv.Seq = 6001;
        MortEv.Kind = ECityMonopolyVisualEventKind::PropertyMortgaged;
        MortEv.TileIndex = 3;
        FCityMonopolyVisualEvent CardEv;
        CardEv.Seq = 6002;
        CardEv.Kind = ECityMonopolyVisualEventKind::CardDrawn;
        CardEv.CardId = 12;
        H.Board->ApplyMonopolyVisualEvents({ BldgEv, MortEv, CardEv });
        TestEqual(TEXT("Pre-reset skyscraper present"), H.Board->GetTileBuildingTier(19), ECityBuildingTier::Skyscraper);
        if (TObjectPtr<UStaticMeshComponent>* Base19 = H.Board->CityLandmarkComponents.Find(19); Base19 && *Base19)
        {
            TestFalse(TEXT("Base landmark #19 hidden under Skyscraper"), (*Base19)->IsVisible());
        }

        FCityMonopolyVisualEvent ResetEv;
        ResetEv.Seq = 1;
        ResetEv.Kind = ECityMonopolyVisualEventKind::MatchStarted;
        H.Board->ApplyMonopolyVisualEvents({ ResetEv });
        TestEqual(TEXT("MatchStarted cleared skyscraper tier"), H.Board->GetTileBuildingTier(19), ECityBuildingTier::Land);
        TestFalse(TEXT("MatchStarted cleared mortgage marker"), H.Board->IsTileMortgaged(3));
        TestEqual(TEXT("MatchStarted reset LastDrawnCardId"), H.Board->GetLastDrawnCardId(), -1);
        if (TObjectPtr<UStaticMeshComponent>* Base19 = H.Board->CityLandmarkComponents.Find(19); Base19 && *Base19)
        {
            TestFalse(TEXT("Base landmark #19 stays hidden until Tier 4 (#89)"), (*Base19)->IsVisible());
        }

        // Subsequent low-seq event (Seq=2) must be processed after MatchStarted reset seq to 1.
        FCityMonopolyVisualEvent PostResetCard;
        PostResetCard.Seq = 2;
        PostResetCard.Kind = ECityMonopolyVisualEventKind::CardDrawn;
        PostResetCard.CardId = 5;
        H.Board->ApplyMonopolyVisualEvents({ PostResetCard });
        TestEqual(TEXT("Seq=2 processed after MatchStarted reset"), H.Board->GetLastDrawnCardId(), 5);
    }

    // 5. bCanBidAuction respects MinFloor and HighestBid+1; non-active bCanBuild/bCanDowngrade cleared; PostMoveManagement transfer active-only.
    {
        ACityGameState* ProbeGS = NewObject<ACityGameState>(H.World);
        ProbeGS->bMonopolyModeActive = true;
        ProbeGS->MonopolySnapshot.Phase = ECityMatchPhase::InGame;
        ProbeGS->MonopolySnapshot.SubPhase = ECityMonopolySubPhase::AwaitingAuctionBids;
        ProbeGS->MonopolySnapshot.PlayMode = ECityMatchPlayMode::Teams2v2;
        ProbeGS->MonopolySnapshot.ActivePlayerId = 0;
        ProbeGS->MonopolySnapshot.ActiveAuction.bActive = true;
        ProbeGS->MonopolySnapshot.ActiveAuction.TileIndex = 1;
        ProbeGS->MonopolySnapshot.ActiveAuction.HighestBidderId = -1;
        ProbeGS->MonopolySnapshot.ActiveAuction.HighestBid = 0;
        ProbeGS->MonopolySnapshot.ActiveAuction.EligibleBidderIds = { 0, 1 };

        FCityMonopolyTileState Tile1;
        Tile1.TileIndex = 1;
        Tile1.PurchasePrice = 100;
        Tile1.OwnerPlayerId = 0;
        Tile1.bCanBuild = true;
        Tile1.bCanDowngrade = true;
        ProbeGS->MonopolySnapshot.Tiles = { Tile1 };

        FCityMonopolyPlayerState P0;
        P0.PlayerId = 0; P0.TeamId = 0; P0.Balance = 49; // below MinFloor (50)
        FCityMonopolyPlayerState P1;
        P1.PlayerId = 1; P1.TeamId = 0; P1.Balance = 50; // meets MinFloor (50)
        ProbeGS->MonopolySnapshot.Players = { P0, P1 };

        const FCityMonopolyHudSnapshot View0 = ProbeGS->BuildLocalMonopolyHudSnapshot(0);
        const FCityMonopolyHudSnapshot View1 = ProbeGS->BuildLocalMonopolyHudSnapshot(1);
        TestFalse(TEXT("bCanBidAuction false when balance < MinFloor"), View0.LocalActions.bCanBidAuction);
        TestTrue(TEXT("bCanBidAuction true when balance >= MinFloor"), View1.LocalActions.bCanBidAuction);
        TestFalse(TEXT("Non-owner/auction phase clears bCanBuild"), View1.Tiles[0].bCanBuild);
        TestFalse(TEXT("Non-owner/auction phase clears bCanDowngrade"), View1.Tiles[0].bCanDowngrade);

        ProbeGS->MonopolySnapshot.ActiveAuction.HighestBid = 50;
        ProbeGS->MonopolySnapshot.ActiveAuction.HighestBidderId = 0;
        TestFalse(TEXT("bCanBidAuction false when balance == HighestBid (needs HighestBid+1)"), ProbeGS->BuildLocalMonopolyHudSnapshot(1).LocalActions.bCanBidAuction);

        // PostMoveManagement teammate cash transfer is active-player only.
        ProbeGS->MonopolySnapshot.SubPhase = ECityMonopolySubPhase::PostMoveManagement;
        TestTrue(TEXT("Active player can transfer cash in PostMoveManagement"), ProbeGS->BuildLocalMonopolyHudSnapshot(0).LocalActions.bCanTransferCashToTeammate);
        TestFalse(TEXT("Non-active teammate cannot transfer cash in PostMoveManagement"), ProbeGS->BuildLocalMonopolyHudSnapshot(1).LocalActions.bCanTransferCashToTeammate);
    }

    // 6. Purchase modal opens when bCanPassPendingTile is true even if bCanBuyPendingTile is false.
    {
        FCityMonopolyHudSnapshot InsufficientSnap;
        InsufficientSnap.bActive = true;
        InsufficientSnap.Phase = ECityMatchPhase::InGame;
        InsufficientSnap.SubPhase = ECityMonopolySubPhase::AwaitingBuyDecision;
        InsufficientSnap.PendingBuyTileIndex = 39;
        InsufficientSnap.PendingBuyPrice = 400;
        InsufficientSnap.LocalActions.bCanBuyPendingTile = false;
        InsufficientSnap.LocalActions.bCanPassPendingTile = true;
        H.Hud->ApplyMonopolySnapshot(InsufficientSnap);
        TestTrue(TEXT("Purchase modal opens for Pass when cash is insufficient"), H.Hud->bPurchaseModalOpen);
    }

    // 7. OnRep_MonopolySnapshot updates board theme; SetUseEuropeThemeLandmarks wrapper works.
    H.GameState->MonopolySnapshot.Theme = ECityBoardTheme::Europe;
    H.GameState->OnRep_MonopolySnapshot();
    TestEqual(TEXT("OnRep_MonopolySnapshot applied Europe theme to board"), H.Board->GetBoardTheme(), ECityBoardTheme::Europe);
    TestTrue(TEXT("IsUsingEuropeThemeLandmarks reflects Europe"), H.Board->IsUsingEuropeThemeLandmarks());
    H.Board->SetUseEuropeThemeLandmarks(false);
    TestEqual(TEXT("SetUseEuropeThemeLandmarks(false) switched to WorldTour"), H.Board->GetBoardTheme(), ECityBoardTheme::WorldTour);

    // 8. Logout disconnects via HandleMonopolyDisconnect and ends 2-player match with real EndReason.
    ACityPlayerController* GuestPC = H.World->SpawnActor<ACityPlayerController>();
    ACityPlayerState* GuestPS = H.World->SpawnActor<ACityPlayerState>();
    if (TestNotNull(TEXT("GuestPC spawned"), GuestPC) && TestNotNull(TEXT("GuestPS spawned"), GuestPS))
    {
        GuestPS->CityPlayerId = GuestId;
        GuestPS->bIsHost = false;
        GuestPC->PlayerState = GuestPS;

        // ServerMonopolyTrade overrides spoofed FromPlayerId with caller's effective ID.
        const int32 ActiveId = H.GameState->ActivePlayerId;
        if (ActiveId == HostId)
        {
            H.GameMode->HandleMonopolyRollDice(HostId, 1, 2, Err);
            H.GameMode->HandleMonopolyPurchaseDecision(HostId, true, Err);
            FCityMonopolyTradeOffer Spoofed;
            Spoofed.FromPlayerId = HostId; // spoofed as host
            Spoofed.ToPlayerId = GuestId;
            Spoofed.CashFromTo = 100;
            const int32 HostBalBefore = H.GameState->MonopolySnapshot.Players[0].Balance;
            GuestPC->ServerMonopolyTrade_Implementation(Spoofed);
            int32 HostBalAfter = -1;
            for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
            {
                if (P.PlayerId == HostId) { HostBalAfter = P.Balance; break; }
            }
            TestEqual(TEXT("Spoofed ServerMonopolyTrade rejected (host balance unchanged)"), HostBalAfter, HostBalBefore);
        }

        H.GameMode->Logout(GuestPC);
    }
    TestEqual(TEXT("2-player match finished after Logout disconnect"), H.GameState->MatchPhase, ECityMatchPhase::Finished);
    TestEqual(TEXT("MonopolySnapshot.EndReason replicated as LastPlayerStanding"), H.GameState->MonopolySnapshot.EndReason, ECityEndReason::LastPlayerStanding);
    TestEqual(TEXT("GameState.EndReason matches LastPlayerStanding"), H.GameState->EndReason, ECityEndReason::LastPlayerStanding);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue74TwoStepTradeAndSyncTest,
    "CityGames.Monopoly.Issue74TwoStepTradeAndSync",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue74TwoStepTradeAndSyncTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("Issue74 harness initialized"), H.Initialize(TEXT("CityGamesIssue74TradeAndSync"))))
    {
        return false;
    }

    FString Err;
    FCityMonopolyLobbyConfig Cfg;
    Cfg.Theme = ECityBoardTheme::WorldTour;
    Cfg.PlayMode = ECityMatchPlayMode::FreeForAll;
    Cfg.InitialBalance = 1500;
    Cfg.MaxRounds = 40;
    Cfg.TurnOrderSeed = 42;
    Cfg.CardDeckSeed = 99;
    TestTrue(TEXT("Configure Monopoly lobby"), H.GameMode->ConfigureMonopolyLobby(Cfg, Err));

    int32 P0 = -1, P1 = -1;
    TestTrue(TEXT("Register P0 host"), H.GameMode->RegisterMonopolyPlayer(TEXT("Initial0"), true, P0, Err));
    TestTrue(TEXT("Register P1 guest"), H.GameMode->RegisterMonopolyPlayer(TEXT("Initial1"), false, P1, Err));

    // Issue #74 Medium #8: SetRegisteredPlayerDisplayName works in Monopoly Lobby.
    TestTrue(TEXT("Rename P0 in Monopoly lobby"), H.GameMode->SetRegisteredPlayerDisplayName(P0, TEXT("Furkan Ş.?&")));
    TestEqual(TEXT("Sanitized Monopoly name replicated"), H.GameState->PlayerSummaries[0].DisplayName, FString(TEXT("Furkan Ş.")));

    // Issue #74 Medium #7: SyncMonopolyToGameState updates ACityPlayerState fields.
    ACityPlayerState* PS0 = H.World->SpawnActor<ACityPlayerState>();
    if (TestNotNull(TEXT("PS0 spawned"), PS0))
    {
        PS0->CityPlayerId = P0;
        H.GameState->PlayerArray.Add(PS0);
    }

    TestTrue(TEXT("Start 2-player Monopoly match"), H.GameMode->StartMonopolyMatch(P0, Err));
    TestFalse(TEXT("Rename rejected after Monopoly match starts"), H.GameMode->SetRegisteredPlayerDisplayName(P0, TEXT("LateName")));
    if (PS0)
    {
        TestEqual(TEXT("PlayerState Balance synced"), PS0->Balance, 1500);
        TestTrue(TEXT("PlayerState bIsHost synced"), PS0->bIsHost);
        TestEqual(TEXT("PlayerState NetWorth64 synced"), PS0->NetWorth64, 1500LL);
    }

    // Issue #74 Critical #2: Two-step trade consent.
    const int32 ActiveId = H.GameState->ActivePlayerId;
    const int32 OtherId = (ActiveId == P0) ? P1 : P0;
    TestTrue(TEXT("Active player rolls (1,2)"), H.GameMode->HandleMonopolyRollDice(ActiveId, 1, 2, Err));
    TestTrue(TEXT("Active player buys tile 3"), H.GameMode->HandleMonopolyPurchaseDecision(ActiveId, true, Err));

    auto GetBal = [&](int32 Id) -> int32
    {
        for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
        {
            if (P.PlayerId == Id) return P.Balance;
        }
        return -1;
    };
    const int32 ActiveBalBefore = GetBal(ActiveId);
    const int32 OtherBalBefore = GetBal(OtherId);

    FCityMonopolyTradeOffer Offer;
    Offer.FromPlayerId = ActiveId;
    Offer.ToPlayerId = OtherId;
    Offer.CashFromTo = 50;
    Offer.CashToFrom = 100;

    // Legacy HandleMonopolyTrade must propose (NOT execute unilaterally).
    TestTrue(TEXT("HandleMonopolyTrade queues proposal without executing"), H.GameMode->HandleMonopolyTrade(Offer, Err));
    TestTrue(TEXT("PendingMonopolyTrade replicated active"), H.GameState->PendingMonopolyTrade.bActive);
    TestEqual(TEXT("Active balance unchanged pending consent"), GetBal(ActiveId), ActiveBalBefore);
    TestEqual(TEXT("Other balance unchanged pending consent"), GetBal(OtherId), OtherBalBefore);

    // Wrong responder (proposer) cannot accept own trade.
    TestFalse(TEXT("Proposer cannot accept own trade"), H.GameMode->HandleMonopolyRespondTrade(ActiveId, true, Err));
    TestTrue(TEXT("Pending trade still active after wrong responder"), H.GameState->PendingMonopolyTrade.bActive);

    // Target declining clears pending trade with zero balance change.
    TestTrue(TEXT("Target declines trade"), H.GameMode->HandleMonopolyRespondTrade(OtherId, false, Err));
    TestFalse(TEXT("Pending trade cleared on decline"), H.GameState->PendingMonopolyTrade.bActive);
    TestEqual(TEXT("Active balance unchanged after decline"), GetBal(ActiveId), ActiveBalBefore);

    // Re-propose and accept executes trade atomically.
    TestTrue(TEXT("Re-propose trade"), H.GameMode->HandleMonopolyProposeTrade(ActiveId, Offer, Err));
    TestTrue(TEXT("Target accepts trade"), H.GameMode->HandleMonopolyRespondTrade(OtherId, true, Err));
    TestFalse(TEXT("Pending trade cleared on accept"), H.GameState->PendingMonopolyTrade.bActive);
    TestEqual(TEXT("Active gained net +50"), GetBal(ActiveId), ActiveBalBefore + 50);
    TestEqual(TEXT("Other paid net -50"), GetBal(OtherId), OtherBalBefore - 50);

    // EndTurn clears any unresponded pending trade.
    TestTrue(TEXT("Propose second trade before EndTurn"), H.GameMode->HandleMonopolyProposeTrade(ActiveId, Offer, Err));
    TestTrue(TEXT("Active ends turn"), H.GameMode->HandleMonopolyEndTurn(ActiveId, Err));
    TestFalse(TEXT("Pending trade cleared on EndTurn"), H.GameState->PendingMonopolyTrade.bActive);

    // Issue #74 High #6: BuildLocalMonopolyHudSnapshot masks bCanDowngrade for non-debtors.
    H.GameState->MonopolySnapshot.SubPhase = ECityMonopolySubPhase::AwaitingDebtLiquidation;
    H.GameState->MonopolySnapshot.PendingDebt.bActive = true;
    H.GameState->MonopolySnapshot.PendingDebt.DebtorPlayerId = OtherId;
    H.GameState->MonopolySnapshot.ActivePlayerId = ActiveId;
    H.GameState->MonopolySnapshot.Tiles[3].OwnerPlayerId = OtherId;
    H.GameState->MonopolySnapshot.Tiles[3].bCanDowngrade = true;
    const FCityMonopolyHudSnapshot DebtorView = H.GameState->BuildLocalMonopolyHudSnapshot(OtherId);
    const FCityMonopolyHudSnapshot ActiveNonDebtorView = H.GameState->BuildLocalMonopolyHudSnapshot(ActiveId);
    TestTrue(TEXT("Non-active debtor retains bCanDowngrade"), DebtorView.Tiles[3].bCanDowngrade);
    TestFalse(TEXT("Non-debtor active player has bCanDowngrade masked"), ActiveNonDebtorView.Tiles[3].bCanDowngrade);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesMonopolyLanLobbyAndContractsTest,
    "CityGames.Monopoly.LanLobbyAndContracts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesMonopolyLanLobbyAndContractsTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("LAN lobby harness initialized"), H.Initialize(TEXT("CityGamesMonopolyLanLobby"))))
    {
        return false;
    }

    FString Err;
    int32 HostId = -1;
    int32 GuestId = -1;
    TestTrue(TEXT("Register classic host"), H.GameMode->RegisterLanPlayer(TEXT("Cüneyt"), true, HostId, Err));
    TestTrue(TEXT("Register classic guest"), H.GameMode->RegisterLanPlayer(TEXT("Celil"), false, GuestId, Err));
    TestFalse(TEXT("Starts outside Monopoly mode"), H.GameMode->IsMonopolyModeActive());

    // Upgrade lobby into real Monopoly mode preserving registered players.
    TestTrue(TEXT("Enable Monopoly lobby mode"), H.GameMode->EnableMonopolyLobbyMode(Err));
    TestTrue(TEXT("Monopoly mode now active"), H.GameMode->IsMonopolyModeActive());
    TestEqual(TEXT("Two players migrated to Monopoly lobby"), H.GameState->MonopolySnapshot.Players.Num(), 2);
    TestEqual(TEXT("1-based PlayerNumber for host"), H.GameState->MonopolySnapshot.Players[0].PlayerNumber, 1);
    TestEqual(TEXT("1-based PlayerNumber for guest"), H.GameState->MonopolySnapshot.Players[1].PlayerNumber, 2);

    // Team selection rejected in FreeForAll.
    TestFalse(TEXT("Team selection blocked in FreeForAll"), H.GameMode->SetMonopolyLobbyPlayerTeam(0, 0, Err));

    // Configuring Teams2v2 with only 2 players must succeed, but starting remains blocked until 4 players join.
    FCityMonopolyLobbyConfig Cfg2v2 = H.GameState->MonopolyLobbyConfig;
    Cfg2v2.PlayMode = ECityMatchPlayMode::Teams2v2;
    Cfg2v2.TurnOrderSeed = 11;
    TestTrue(TEXT("Configure Teams2v2 with 2 players"), H.GameMode->ConfigureMonopolyLobby(Cfg2v2, Err));
    TestFalse(TEXT("bCanStartMatch false for Teams2v2 with 2 players"), H.GameState->BuildLocalMonopolyHudSnapshot(0).LocalActions.bCanStartMatch);
    TestFalse(TEXT("StartMonopolyMatch blocked for Teams2v2 with 2 players"), H.GameMode->StartMonopolyMatch(0, Err));
    TestTrue(TEXT("Move guest to Team 0 while 2 players in lobby"), H.GameMode->SetMonopolyLobbyPlayerTeam(1, 0, Err));

    // Register 2 more guests (auto-assigned to Team 1) -> ready to start.
    int32 Guest2Id = -1;
    int32 Guest3Id = -1;
    TestTrue(TEXT("Register guest 2"), H.GameMode->RegisterMonopolyPlayer(TEXT("Ayşe"), false, Guest2Id, Err));
    TestTrue(TEXT("Register guest 3"), H.GameMode->RegisterMonopolyPlayer(TEXT("Mehmet"), false, Guest3Id, Err));
    TestTrue(TEXT("bCanStartMatch true for Teams2v2 with 4 players"), H.GameState->BuildLocalMonopolyHudSnapshot(0).LocalActions.bCanStartMatch);

    // 3rd player joining full Team 0 rejected, and invalid team index rejected.
    TestFalse(TEXT("3rd player joining full Team 0 rejected"), H.GameMode->SetMonopolyLobbyPlayerTeam(2, 0, Err));
    TestFalse(TEXT("Team 2 invalid rejected"), H.GameMode->SetMonopolyLobbyPlayerTeam(0, 2, Err));

    // Switch back to FreeForAll for match start.
    FCityMonopolyLobbyConfig CfgFfa = H.GameState->MonopolyLobbyConfig;
    CfgFfa.PlayMode = ECityMatchPlayMode::FreeForAll;
    CfgFfa.TurnOrderSeed = 11;
    TestTrue(TEXT("Configure FreeForAll"), H.GameMode->ConfigureMonopolyLobby(CfgFfa, Err));
    TestTrue(TEXT("Start Monopoly match"), H.GameMode->StartMonopolyMatch(0, Err));

    const int32 ActiveId = H.GameState->ActivePlayerId;
    TestTrue(TEXT("Active player rolls to tile 3"), H.GameMode->HandleMonopolyRollDice(ActiveId, 1, 2, Err));
    TestTrue(TEXT("Active player buys tile 3"), H.GameMode->HandleMonopolyPurchaseDecision(ActiveId, true, Err));

    const FCityMonopolyTileState& Tile3 = H.GameState->MonopolySnapshot.Tiles[3];
    TestEqual(TEXT("Tile 3 owned by active"), Tile3.OwnerPlayerId, ActiveId);
    TestEqual(TEXT("Tile 3 OwnerPlayerNumber is 1-based"), Tile3.OwnerPlayerNumber, ActiveId + 1);
    TestTrue(TEXT("Tile 3 OwnerProfileIndex in 0..4"), Tile3.OwnerProfileIndex >= 0 && Tile3.OwnerProfileIndex < 5);

    bool bSawPurchaseEvent = false;
    for (const FCityMonopolyVisualEvent& Ev : H.GameState->RecentVisualEvents)
    {
        if (Ev.Kind == ECityMonopolyVisualEventKind::PropertyPurchased && Ev.TileIndex == 3 && Ev.PrimaryPlayerId == ActiveId)
        {
            bSawPurchaseEvent = true;
            break;
        }
    }
    TestTrue(TEXT("PropertyPurchased event replicated"), bSawPurchaseEvent);

    // PlayerController Monopoly action gating check.
    ACityPlayerController* ActivePC = H.World->SpawnActor<ACityPlayerController>();
    ACityPlayerState* ActivePS = H.World->SpawnActor<ACityPlayerState>();
    if (ActivePC && ActivePS)
    {
        ActivePS->CityPlayerId = ActiveId;
        ActivePC->PlayerState = ActivePS;
        ActivePC->LocalCityPlayerId = ActiveId;
        TestFalse(TEXT("Cannot roll in PostMoveManagement"), ActivePC->CanLocalPlayerRoll(H.GameState));
        TestFalse(TEXT("Cannot buy in PostMoveManagement"), ActivePC->CanLocalPlayerBuy(H.GameState));
        TestFalse(TEXT("Cannot pass in PostMoveManagement"), ActivePC->CanLocalPlayerPass(H.GameState));
    }

    // Trade rejection banner should never leak 0-based "P0"/"P1" labels.
    TestTrue(TEXT("End turn after purchase"), H.GameMode->HandleMonopolyEndTurn(ActiveId, Err));
    const int32 NextActive = H.GameState->ActivePlayerId;
    TestTrue(TEXT("Next player rolls to tile 2"), H.GameMode->HandleMonopolyRollDice(NextActive, 1, 1, Err));
    for (const FCityPlayerSummary& S : H.GameState->PlayerSummaries)
    {
        TestEqual(TEXT("PlayerNumber is always PlayerId + 1"), S.PlayerNumber, S.PlayerId + 1);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesMatchEndAnalyticsAndRematchTest,
    "CityGames.Monopoly.MatchEndAnalyticsAndRematch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesMatchEndAnalyticsAndRematchTest::RunTest(const FString&)
{
    FMonopolyTestHarness H;
    if (!TestTrue(TEXT("Analytics harness initialized"), H.Initialize(TEXT("CityGamesAnalyticsRematch"))))
    {
        return false;
    }

    H.GameMode->SetWriteMatchAnalyticsArchiveForTest(false);
    FString Err;
    TestTrue(TEXT("Enable Monopoly lobby"), H.GameMode->EnableMonopolyLobbyMode(Err));

    FCityMonopolyLobbyConfig Cfg;
    Cfg.Theme = ECityBoardTheme::WorldTour;
    Cfg.PlayMode = ECityMatchPlayMode::FreeForAll;
    Cfg.InitialBalance = 1500;
    Cfg.PassStartBonus = 200;
    Cfg.MaxRounds = 2;
    Cfg.bEnablePropertyAuctions = false;
    Cfg.TurnOrderSeed = 7;
    Cfg.CardDeckSeed = 13;
    TestTrue(TEXT("Configure lobby"), H.GameMode->ConfigureMonopolyLobby(Cfg, Err));

    int32 HostId = -1;
    int32 GuestId = -1;
    TestTrue(TEXT("Register host"), H.GameMode->RegisterMonopolyPlayer(TEXT("Cüneyt"), true, HostId, Err));
    TestTrue(TEXT("Register guest"), H.GameMode->RegisterMonopolyPlayer(TEXT("Celil"), false, GuestId, Err));
    TestTrue(TEXT("Start match"), H.GameMode->StartMonopolyMatch(HostId, Err));

    const int64 FirstMatchId = H.GameState->MatchEndAnalytics.MatchId;
    TestTrue(TEXT("First MatchId > 0"), FirstMatchId > 0);

    // Round 1: First rolls (1,2) -> tile 3 & buys; Second rolls (1,2) -> tile 3 & pays rent.
    const int32 First = H.GameState->ActivePlayerId;
    TestTrue(TEXT("First rolls (1,2)"), H.GameMode->HandleMonopolyRollDice(First, 1, 2, Err));
    TestTrue(TEXT("First buys tile 3"), H.GameMode->HandleMonopolyPurchaseDecision(First, true, Err));
    TestTrue(TEXT("First ends turn"), H.GameMode->HandleMonopolyEndTurn(First, Err));

    const int32 Second = H.GameState->ActivePlayerId;
    TestTrue(TEXT("Second rolls (1,2) onto tile 3"), H.GameMode->HandleMonopolyRollDice(Second, 1, 2, Err));
    if (H.GameState->MonopolySnapshot.SubPhase == ECityMonopolySubPhase::AwaitingBuyDecision)
    {
        H.GameMode->HandleMonopolyPurchaseDecision(Second, false, Err);
    }
    TestTrue(TEXT("Second ends turn"), H.GameMode->HandleMonopolyEndTurn(Second, Err));

    // Round 2: drive active turns deterministically until MaxRounds=2 finishes the match.
    int32 ExtraRollCount = 0;
    for (int32 Step = 0; Step < 20 && H.GameState->MatchPhase == ECityMatchPhase::InGame; ++Step)
    {
        const int32 CurId = H.GameState->ActivePlayerId;
        const ECityMonopolySubPhase Sub = H.GameState->MonopolySnapshot.SubPhase;
        if (Sub == ECityMonopolySubPhase::WaitingForRoll)
        {
            const bool bRollDouble = (ExtraRollCount == 0 && CurId == Second);
            const int32 D1 = 1;
            const int32 D2 = bRollDouble ? 1 : 2;
            if (bRollDouble)
            {
                ++ExtraRollCount;
            }
            TestTrue(TEXT("Round 2+ deterministic roll"), H.GameMode->HandleMonopolyRollDice(CurId, D1, D2, Err));
        }
        else if (Sub == ECityMonopolySubPhase::AwaitingBuyDecision)
        {
            H.GameMode->HandleMonopolyPurchaseDecision(CurId, true, Err);
        }
        else if (Sub == ECityMonopolySubPhase::PostMoveManagement)
        {
            TestTrue(TEXT("PostMoveManagement end turn"), H.GameMode->HandleMonopolyEndTurn(CurId, Err));
        }
        else
        {
            break;
        }
    }

    TestEqual(TEXT("Match finished at MaxRounds=2"), H.GameState->MatchPhase, ECityMatchPhase::Finished);
    const FCityMatchEndAnalytics& A = H.GameState->MatchEndAnalytics;
    TestTrue(TEXT("MatchEndAnalytics is valid"), A.bValid);
    TestEqual(TEXT("MatchId matches start"), A.MatchId, FirstMatchId);
    TestEqual(TEXT("GlobalDiceHistogram has 13 slots"), A.GlobalDiceHistogram.Num(), 13);
    TestTrue(TEXT("GlobalDiceHistogram[3] >= 3"), A.GlobalDiceHistogram[3] >= 3);
    TestEqual(TEXT("GlobalDiceHistogram[2] == 1"), A.GlobalDiceHistogram[2], 1);
    TestTrue(TEXT("TotalRentTransferred > 0"), A.TotalRentTransferred > 0);
    TestTrue(TEXT("HighestRentAmount > 0"), A.HighestRentAmount > 0);
    TestTrue(TEXT("TotalTilesMoved >= 11"), A.TotalTilesMoved >= 11);
    TestTrue(TEXT("PairwisePayments populated"), A.PairwisePayments.Num() >= 1);
    TestEqual(TEXT("2 players in analytics"), A.Players.Num(), 2);
    TestEqual(TEXT("Top player rank 1"), A.Players[0].FinalRank == 1 || A.Players[1].FinalRank == 1, true);
    TestEqual(TEXT("Second player rank 2"), A.Players[0].FinalRank == 2 || A.Players[1].FinalRank == 2, true);

    int32 DoublesSum = 0;
    int32 OwnedSum = 0;
    for (const FCityPlayerMatchAnalytics& P : A.Players)
    {
        DoublesSum += P.DoublesCount;
        OwnedSum += P.OwnedPropertiesCount;
    }
    TestEqual(TEXT("Exactly 1 double rolled"), DoublesSum, 1);
    TestTrue(TEXT("At least 1 property owned"), OwnedSum >= 1);

    // Rematch authorization checks.
    TestTrue(TEXT("Host can request rematch"), H.GameState->BuildLocalMonopolyHudSnapshot(HostId).LocalActions.bCanRequestRematch);
    TestFalse(TEXT("Guest cannot request rematch"), H.GameState->BuildLocalMonopolyHudSnapshot(GuestId).LocalActions.bCanRequestRematch);
    TestFalse(TEXT("Non-host HandleMonopolyRematch rejected"), H.GameMode->HandleMonopolyRematch(GuestId, false, Err));

    // Host requests rematch back to Lobby.
    TestTrue(TEXT("Host rematch to Lobby"), H.GameMode->HandleMonopolyRematch(HostId, false, Err));
    TestEqual(TEXT("Rematch returns to Lobby"), H.GameState->MatchPhase, ECityMatchPhase::Lobby);
    TestEqual(TEXT("2 players preserved in Lobby"), H.GameState->MonopolySnapshot.Players.Num(), 2);
    TestFalse(TEXT("MatchEndAnalytics reset on rematch"), H.GameState->MatchEndAnalytics.bValid);
    TestEqual(TEXT("RecentVisualEvents cleared on rematch"), H.GameState->RecentVisualEvents.Num(), 0);

    // Host starts new match -> strictly higher MatchId.
    int32 NewHostId = -1;
    for (const FCityMonopolyPlayerState& P : H.GameState->MonopolySnapshot.Players)
    {
        if (P.bIsHost)
        {
            NewHostId = P.PlayerId;
            break;
        }
    }
    TestTrue(TEXT("NewHostId valid"), NewHostId >= 0);
    TestTrue(TEXT("Start fresh match after rematch"), H.GameMode->StartMonopolyMatch(NewHostId, Err));
    TestEqual(TEXT("Phase is InGame"), H.GameState->MatchPhase, ECityMatchPhase::InGame);
    TestTrue(TEXT("Second MatchId > FirstMatchId"), H.GameState->MatchEndAnalytics.MatchId > FirstMatchId);

    return true;
}

#endif
