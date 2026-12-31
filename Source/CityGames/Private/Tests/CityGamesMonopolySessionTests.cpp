#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Board/BoardGenerator.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "Misc/ScopeExit.h"
#include "UI/CityHud.h"

namespace
{
    struct FMonopolyTestHarness
    {
        UWorld* World = nullptr;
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
            GameMode = NewObject<ACityGameMode>(World);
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

#endif
