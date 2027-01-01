#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Board/BoardGenerator.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Pawn/CityPawn.h"

#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesBoardGeneratorBuildAndResizeTest,
    "CityGames.FU1.BoardGeneratorBuildAndResize",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesBoardGeneratorBuildAndResizeTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }

    Board->TileSize = 200.0;
    Board->RebuildBoard();
    TestEqual(TEXT("Initial normal tile count"), Board->GetNormalTileInstanceCount(), 36);
    TestEqual(TEXT("Initial corner tile count"), Board->GetCornerTileInstanceCount(), 4);

    FVector InitialTile0 = FVector::ZeroVector;
    TestTrue(TEXT("Tile 0 center valid at 200"), Board->GetTileWorldCenter(0, InitialTile0));

    Board->TileSize = 350.0;
    Board->RebuildBoard();
    TestEqual(TEXT("Normal tile count after resize to 350"), Board->GetNormalTileInstanceCount(), 36);
    TestEqual(TEXT("Corner tile count after resize to 350"), Board->GetCornerTileInstanceCount(), 4);

    Board->TileSize = 200.0;
    Board->RebuildBoard();
    TestEqual(TEXT("Normal tile count after resize back to 200"), Board->GetNormalTileInstanceCount(), 36);
    TestEqual(TEXT("Corner tile count after resize back to 200"), Board->GetCornerTileInstanceCount(), 4);

    FVector RestoredTile0 = FVector::ZeroVector;
    TestTrue(TEXT("Tile 0 center valid after restore"), Board->GetTileWorldCenter(0, RestoredTile0));
    TestTrue(TEXT("Tile 0 center unchanged after round-trip resize"), RestoredTile0.Equals(InitialTile0, 1e-3));

    FVector Tile39 = FVector::ZeroVector;
    TestTrue(TEXT("Tile 39 center valid"), Board->GetTileWorldCenter(39, Tile39));
    TestEqual(TEXT("Distance between tile 0 and tile 39 equals TileSize"), FVector::Distance(RestoredTile0, Tile39), Board->GetTileSize(), 1e-3);

    FVector InvalidPos = FVector::ZeroVector;
    TestFalse(TEXT("Tile -1 rejected"), Board->GetTileWorldCenter(-1, InvalidPos));
    TestFalse(TEXT("Tile 40 rejected"), Board->GetTileWorldCenter(40, InvalidPos));

    TestTrue(TEXT("Framed at 1280x720"), Board->AreAllFortyTilesAndFourCornersFramed(1280.0 / 720.0));
    TestTrue(TEXT("Framed at 1920x1080"), Board->AreAllFortyTilesAndFourCornersFramed(1920.0 / 1080.0));

    // Narrow/portrait viewport pulls camera farther back and restores cleanly for landscape.
    Board->UpdateCameraForViewport(1280, 720);
    const double WideCamZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    Board->UpdateCameraForViewport(720, 960);
    const double NarrowCamZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    TestTrue(TEXT("Narrow 720x960 pulls camera farther back than 1280x720"), NarrowCamZ > WideCamZ);
    Board->UpdateCameraForViewport(1280, 720);
    const double RestoredWideZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    TestEqual(TEXT("Camera Z restored on switch back to 1280x720"), RestoredWideZ, WideCamZ, 1e-3);

    // Issue #42 (2): SafeMarginRatio > 0.85 or NaN must not hit FMath::Clamp Min > Max or propagate NaN.
    Board->SafeMarginRatio = 0.95;
    Board->UpdateCameraForViewport(720, 960);
    const double ClampedNarrowZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    TestTrue(TEXT("SafeMarginRatio > 0.85 produces finite positive camera Z"), FMath::IsFinite(ClampedNarrowZ) && ClampedNarrowZ > 0.0);
    Board->SafeMarginRatio = std::numeric_limits<double>::quiet_NaN();
    Board->UpdateCameraForViewport(720, 960);
    const double NanNarrowZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    TestTrue(TEXT("NaN SafeMarginRatio (narrow) falls back to finite positive camera Z"), FMath::IsFinite(NanNarrowZ) && NanNarrowZ > 0.0);
    Board->UpdateCameraForViewport(1280, 720);
    const double NanWideZ = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation().Z : 0.0;
    TestTrue(TEXT("NaN SafeMarginRatio (wide) falls back to finite positive camera Z"), FMath::IsFinite(NanWideZ) && NanWideZ > 0.0);
    Board->SafeMarginRatio = 0.14;

    // Issue #15: invalid BaseThickness must not wipe existing 40 tiles.
    for (const double BadThickness : { 0.0, -5.0, std::numeric_limits<double>::quiet_NaN() })
    {
        Board->BaseThickness = BadThickness;
        Board->RebuildBoard();
        TestEqual(TEXT("Normal tile count preserved on invalid BaseThickness"), Board->GetNormalTileInstanceCount(), 36);
        TestEqual(TEXT("Corner tile count preserved on invalid BaseThickness"), Board->GetCornerTileInstanceCount(), 4);
    }
    Board->BaseThickness = 10.0;

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesPawnPlacementAndMultiPawnTest,
    "CityGames.FU2.PawnPlacementAndMultiPawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesPawnPlacementAndMultiPawnTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    TArray<ACityPawn*> Pawns;
    TSet<FString> UniqueTags;
    const TArray<FString> ExpectedTags = { TEXT("P1"), TEXT("P2"), TEXT("P3"), TEXT("P4"), TEXT("P5") };

    for (int32 PlayerIdx = 0; PlayerIdx < 5; ++PlayerIdx)
    {
        ACityPawn* Pawn = World->SpawnActor<ACityPawn>();
        if (!TestNotNull(FString::Printf(TEXT("Pawn %d spawned"), PlayerIdx), Pawn))
        {
            return false;
        }
        TestTrue(FString::Printf(TEXT("ConfigureForPlayer(%d)"), PlayerIdx), Pawn->ConfigureForPlayer(PlayerIdx));
        TestEqual(FString::Printf(TEXT("ShortTag for player %d"), PlayerIdx), Pawn->ShortTag, ExpectedTags[PlayerIdx]);
        UniqueTags.Add(Pawn->ShortTag);
        Pawns.Add(Pawn);
    }
    TestEqual(TEXT("Five unique ShortTags"), UniqueTags.Num(), 5);
    TestFalse(TEXT("Invalid negative player id rejected"), Pawns[0]->ConfigureForPlayer(-1));
    TestFalse(TEXT("Invalid player id 5 rejected"), Pawns[0]->ConfigureForPlayer(5));
    TestTrue(TEXT("Restore player 0 profile"), Pawns[0]->ConfigureForPlayer(0));

    const TArray<int32> SampleTiles = { 0, 1, 10, 39 };
    for (const int32 TileIndex : SampleTiles)
    {
        TestTrue(
            FString::Printf(TEXT("Place pawn 0 on tile %d"), TileIndex),
            Pawns[0]->PlaceOnBoardTile(Board, TileIndex, 0, 1));

        FVector TileCenter = FVector::ZeroVector;
        TestTrue(FString::Printf(TEXT("Tile %d center valid"), TileIndex), Board->GetTileWorldCenter(TileIndex, TileCenter));

        const FVector PawnLoc = Pawns[0]->GetActorLocation();
        TestEqual(FString::Printf(TEXT("Tile %d X matches center"), TileIndex), PawnLoc.X, TileCenter.X, 1e-3);
        TestEqual(FString::Printf(TEXT("Tile %d Y matches center"), TileIndex), PawnLoc.Y, TileCenter.Y, 1e-3);
        TestEqual(
            FString::Printf(TEXT("Tile %d Z on top surface"), TileIndex),
            PawnLoc.Z,
            Board->GetTileHeight() + Pawns[0]->PawnHeight * 0.5,
            1e-3);
    }

    // Issue #15: verify bottom Z of all 5 pawn shapes (including Player 4 / Star) rests exactly on TileHeight.
    for (int32 PlayerIdx = 0; PlayerIdx < 5; ++PlayerIdx)
    {
        TestTrue(
            FString::Printf(TEXT("Place player %d on tile 0 for bottom Z check"), PlayerIdx),
            Pawns[PlayerIdx]->PlaceOnBoardTile(Board, 0, 0, 1));
        const double BottomZ =
            Pawns[PlayerIdx]->GetActorLocation().Z +
            Pawns[PlayerIdx]->PawnMesh->GetRelativeLocation().Z -
            Pawns[PlayerIdx]->PawnMesh->GetRelativeScale3D().Z * 50.0;
        TestEqual(
            FString::Printf(TEXT("Player %d mesh bottom rests on TileHeight"), PlayerIdx),
            BottomZ,
            Board->GetTileHeight(),
            1e-3);
    }

    constexpr int32 SharedTile = 10;
    FVector SharedCenter = FVector::ZeroVector;
    TestTrue(TEXT("Tile 10 center valid"), Board->GetTileWorldCenter(SharedTile, SharedCenter));
    const double HalfTile = Board->GetTileSize() * 0.5;

    for (int32 SlotIdx = 0; SlotIdx < 5; ++SlotIdx)
    {
        TestTrue(
            FString::Printf(TEXT("Place pawn %d on shared tile 10"), SlotIdx),
            Pawns[SlotIdx]->PlaceOnBoardTile(Board, SharedTile, SlotIdx, 5));

        const FVector Loc = Pawns[SlotIdx]->GetActorLocation();
        TestTrue(
            FString::Printf(TEXT("Pawn %d inside tile 10 X bounds"), SlotIdx),
            FMath::Abs(Loc.X - SharedCenter.X) + Pawns[SlotIdx]->PawnRadius <= HalfTile + 1e-3);
        TestTrue(
            FString::Printf(TEXT("Pawn %d inside tile 10 Y bounds"), SlotIdx),
            FMath::Abs(Loc.Y - SharedCenter.Y) + Pawns[SlotIdx]->PawnRadius <= HalfTile + 1e-3);
    }

    for (int32 I = 0; I < 5; ++I)
    {
        for (int32 J = I + 1; J < 5; ++J)
        {
            const double Dist2D = FVector::Dist2D(Pawns[I]->GetActorLocation(), Pawns[J]->GetActorLocation());
            TestTrue(
                FString::Printf(TEXT("Pawns %d and %d separated by >= 2*PawnRadius"), I, J),
                Dist2D + 1e-3 >= 2.0 * Pawns[I]->PawnRadius);
        }
    }

    TestTrue(TEXT("Place pawn 0 at tile 39"), Pawns[0]->PlaceOnBoardTile(Board, 39, 0, 1));
    const TArray<int32> MovePath = Pawns[0]->StartClockwiseMoveToTile(Board, 1);
    TestEqual(TEXT("39 -> 1 path length"), MovePath.Num(), 2);
    if (MovePath.Num() == 2)
    {
        TestEqual(TEXT("39 -> 1 first step is 0"), MovePath[0], 0);
        TestEqual(TEXT("39 -> 1 second step is 1"), MovePath[1], 1);
    }

    // Issue #19: RebuildBoard() must reposition existing VisualPawns when TileSize/TileHeight changes.
    TArray<FCityPlayerSummary> SyncList;
    FCityPlayerSummary S0;
    S0.PlayerId = 0;
    S0.DisplayName = TEXT("P1");
    S0.TileIndex = 3;
    SyncList.Add(S0);
    FCityPlayerSummary S1;
    S1.PlayerId = 1;
    S1.DisplayName = TEXT("P2");
    S1.TileIndex = 3;
    SyncList.Add(S1);

    Board->SyncVisualPawnsFromSummaries(SyncList);
    TestEqual(TEXT("Two visual pawns synced"), Board->VisualPawns.Num(), 2);
    Board->TileSize = 350.0;
    Board->RebuildBoard();
    FVector ResizedTile3 = FVector::ZeroVector;
    TestTrue(TEXT("Resized tile 3 center valid"), Board->GetTileWorldCenter(3, ResizedTile3));
    if (TObjectPtr<ACityPawn>* VisualP0 = Board->VisualPawns.Find(0); VisualP0 && *VisualP0)
    {
        TestEqual(TEXT("VisualPawn 0 Y moved to resized TileSize=350"), (*VisualP0)->GetActorLocation().Y, ResizedTile3.Y, 1e-3);
        TestTrue(TEXT("VisualPawn 0 stays inside resized tile 3"), FVector::Dist2D((*VisualP0)->GetActorLocation(), ResizedTile3) < Board->GetTileSize() * 0.5);
    }
    Board->TileSize = 200.0;
    Board->ClearVisualPawns();

    // Lobby player 1 left, so the replacement has ID 5 while ID 0 is still connected.
    TArray<FCityPlayerSummary> Rejoined;
    for (const int32 Id : { 5, 0, 4, 2, 3 })
    {
        FCityPlayerSummary Member;
        Member.PlayerId = Id;
        Member.TileIndex = 10;
        Rejoined.Add(Member);
    }
    Board->SyncVisualPawnsFromSummaries(Rejoined);
    TestEqual(TEXT("Five pawns after replacement"), Board->VisualPawns.Num(), 5);
    TSet<FString> RosterTags;
    for (const auto& Pair : Board->VisualPawns)
    {
        if (TestNotNull(TEXT("Roster pawn exists"), Pair.Value.Get()))
        {
            TestEqual(TEXT("Network ID preserved"), Pair.Value->PlayerId, Pair.Key);
            RosterTags.Add(Pair.Value->ShortTag);
        }
    }
    TestEqual(TEXT("Distinct tags after replacement"), RosterTags.Num(), 5);
    Rejoined[1].bDisconnected = true;
    Rejoined.Swap(0, 4);
    Board->SyncVisualPawnsFromSummaries(Rejoined);
    TestEqual(TEXT("Disconnected pawn removed"), Board->VisualPawns.Num(), 4);
    ACityPawn* Replacement = Board->VisualPawns.FindRef(5).Get();
    if (TestNotNull(TEXT("Replacement remains visible"), Replacement))
    {
        TestEqual(TEXT("Replacement still owns vacated profile"), Replacement->ShortTag, FString(TEXT("P2")));
    }
    Board->ClearVisualPawns();

    // Issue #20: invalid TileIndex must not leave orphan pawns at (0,0,0).
    TArray<FCityPlayerSummary> InvalidList;
    FCityPlayerSummary BadTileHigh;
    BadTileHigh.PlayerId = 0;
    BadTileHigh.DisplayName = TEXT("BadHigh");
    BadTileHigh.TileIndex = 99;
    InvalidList.Add(BadTileHigh);
    FCityPlayerSummary BadTileLow;
    BadTileLow.PlayerId = 1;
    BadTileLow.DisplayName = TEXT("BadLow");
    BadTileLow.TileIndex = -1;
    InvalidList.Add(BadTileLow);
    Board->SyncVisualPawnsFromSummaries(InvalidList);
    TestEqual(TEXT("Invalid TileIndex spawns zero orphan pawns"), Board->VisualPawns.Num(), 0);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesWorldTourLandmarksTest,
    "CityGames.WorldTour.CityLandmarksPlacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesWorldTourLandmarksTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesWorldTourLandmarksWorld"));
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }

    Board->TileSize = 200.0;
    Board->TileHeight = 20.0;
    Board->RebuildBoard();

    TestEqual(TEXT("All 22 World Tour city landmarks spawned"), Board->GetCityLandmarkCount(), 22);
    const int32 ExpectedTiles[22] = {
         1,  3,  6,  8,  9,
        11, 13, 14, 16, 18, 19,
        21, 23, 24, 26, 27, 29,
        31, 32, 34, 37, 39
    };
    const double HalfTile = Board->GetTileSize() * 0.5;
    constexpr double PawnRadius = 22.0;

    for (const int32 TileIdx : ExpectedTiles)
    {
        const TObjectPtr<UStaticMeshComponent>* CompPtr = Board->CityLandmarkComponents.Find(TileIdx);
        if (!TestNotNull(*FString::Printf(TEXT("Landmark component exists for tile %d"), TileIdx), CompPtr))
        {
            continue;
        }
        UStaticMeshComponent* Comp = CompPtr->Get();
        if (!TestNotNull(*FString::Printf(TEXT("Landmark component valid for tile %d"), TileIdx), Comp))
        {
            continue;
        }
        TestNotNull(*FString::Printf(TEXT("Landmark mesh assigned for tile %d"), TileIdx), static_cast<UStaticMesh*>(Comp->GetStaticMesh()));

        FVector TileCenter = FVector::ZeroVector;
        TestTrue(*FString::Printf(TEXT("Tile %d center valid"), TileIdx), Board->GetTileWorldCenter(TileIdx, TileCenter));

        const FBox Bounds = Comp->Bounds.GetBox();
        TestTrue(
            *FString::Printf(TEXT("Tile %d landmark fits X bounds (min=%.1f max=%.1f tile=%.1f+-%.1f)"),
                TileIdx, Bounds.Min.X, Bounds.Max.X, TileCenter.X, HalfTile),
            Bounds.Min.X >= TileCenter.X - HalfTile - 1.0 && Bounds.Max.X <= TileCenter.X + HalfTile + 1.0);
        TestTrue(
            *FString::Printf(TEXT("Tile %d landmark fits Y bounds (min=%.1f max=%.1f tile=%.1f+-%.1f)"),
                TileIdx, Bounds.Min.Y, Bounds.Max.Y, TileCenter.Y, HalfTile),
            Bounds.Min.Y >= TileCenter.Y - HalfTile - 1.0 && Bounds.Max.Y <= TileCenter.Y + HalfTile + 1.0);

        // Ensure center pawn footprint (radius 22 cm) does not overlap the landmark plinth XY box.
        const double ClosestX = FMath::Clamp(TileCenter.X, Bounds.Min.X, Bounds.Max.X);
        const double ClosestY = FMath::Clamp(TileCenter.Y, Bounds.Min.Y, Bounds.Max.Y);
        const double DistSq = FMath::Square(ClosestX - TileCenter.X) + FMath::Square(ClosestY - TileCenter.Y);
        TestTrue(
            *FString::Printf(TEXT("Tile %d landmark leaves center pawn clear (dist=%.1f)"), TileIdx, FMath::Sqrt(DistSq)),
            DistSq >= FMath::Square(PawnRadius - 0.5));
    }

    // PR #39 review regression: repeated RebuildBoard() reuses existing components, and Clear+Rebuild allocates unique FNames without collision.
    UStaticMeshComponent* FirstIstanbulComp = Board->CityLandmarkComponents.FindRef(19).Get();
    const FName FirstIstanbulName = FirstIstanbulComp ? FirstIstanbulComp->GetFName() : NAME_None;
    Board->RebuildBoard();
    Board->RebuildBoard();
    TestEqual(TEXT("Repeated RebuildBoard keeps 22 landmarks"), Board->GetCityLandmarkCount(), 22);
    TestEqual(TEXT("Repeated RebuildBoard keeps 22 labels"), Board->CityLabelComponents.Num(), 22);
    TestEqual(TEXT("Repeated RebuildBoard reuses tile 19 component"), Board->CityLandmarkComponents.FindRef(19).Get(), FirstIstanbulComp);

    Board->ClearCityLandmarks();
    TestEqual(TEXT("ClearCityLandmarks empties landmarks"), Board->GetCityLandmarkCount(), 0);
    Board->RebuildBoard();
    TestEqual(TEXT("RebuildBoard after Clear recreates 22 landmarks"), Board->GetCityLandmarkCount(), 22);
    UStaticMeshComponent* RecreatedIstanbulComp = Board->CityLandmarkComponents.FindRef(19).Get();
    if (TestNotNull(TEXT("Recreated tile 19 component valid"), RecreatedIstanbulComp))
    {
        TestTrue(TEXT("Recreated tile 19 component has unique FName before GC"), RecreatedIstanbulComp->GetFName() != FirstIstanbulName);
    }

    // Issue #42 (3): non-positive TileHeight clears landmarks instead of burying models at Z <= 0.
    Board->TileHeight = 0.0;
    Board->RebuildCityLandmarks();
    TestEqual(TEXT("Non-positive TileHeight clears all 22 landmarks"), Board->GetCityLandmarkCount(), 0);
    Board->TileHeight = 20.0;
    Board->RebuildCityLandmarks();
    TestEqual(TEXT("Restored TileHeight rebuilds all 22 landmarks"), Board->GetCityLandmarkCount(), 22);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesEuropeLandmarksTest,
    "CityGames.Europe.CityLandmarksPlacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesEuropeLandmarksTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesEuropeLandmarksWorld"));
    if (!TestNotNull(TEXT("Transient EU world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("EU BoardGenerator spawned"), Board))
    {
        return false;
    }

    Board->TileSize = 200.0;
    Board->TileHeight = 20.0;
    Board->RebuildBoard();
    Board->SetBoardTheme(ECityBoardTheme::Europe);

    TestTrue(TEXT("Board switched to Europe theme"), Board->IsUsingEuropeThemeLandmarks());
    TestEqual(TEXT("All 22 Europe city landmarks spawned (17 new + 5 shared)"), Board->GetCityLandmarkCount(), 22);

    const int32 ExpectedTiles[22] = {
         1,  3,  6,  8,  9,
        11, 13, 14, 16, 18, 19,
        21, 23, 24, 26, 27, 29,
        31, 32, 34, 37, 39
    };
    const double HalfTile = Board->GetTileSize() * 0.5;
    constexpr double PawnRadius = 22.0;

    for (const int32 TileIdx : ExpectedTiles)
    {
        UStaticMeshComponent* Comp = Board->CityLandmarkComponents.FindRef(TileIdx).Get();
        if (!TestNotNull(*FString::Printf(TEXT("EU landmark valid for tile %d"), TileIdx), Comp))
        {
            continue;
        }
        TestNotNull(*FString::Printf(TEXT("EU landmark mesh valid for tile %d"), TileIdx), static_cast<UStaticMesh*>(Comp->GetStaticMesh()));
        FVector TileCenter = FVector::ZeroVector;
        Board->GetTileWorldCenter(TileIdx, TileCenter);
        const FBox Bounds = Comp->Bounds.GetBox();
        TestTrue(*FString::Printf(TEXT("EU tile %d fits X bounds"), TileIdx), Bounds.Min.X >= TileCenter.X - HalfTile - 1.0 && Bounds.Max.X <= TileCenter.X + HalfTile + 1.0);
        TestTrue(*FString::Printf(TEXT("EU tile %d fits Y bounds"), TileIdx), Bounds.Min.Y >= TileCenter.Y - HalfTile - 1.0 && Bounds.Max.Y <= TileCenter.Y + HalfTile + 1.0);
        const double ClosestX = FMath::Clamp(TileCenter.X, Bounds.Min.X, Bounds.Max.X);
        const double ClosestY = FMath::Clamp(TileCenter.Y, Bounds.Min.Y, Bounds.Max.Y);
        const double DistSq = FMath::Square(ClosestX - TileCenter.X) + FMath::Square(ClosestY - TileCenter.Y);
        TestTrue(*FString::Printf(TEXT("EU tile %d leaves center pawn clear"), TileIdx), DistSq >= FMath::Square(PawnRadius - 0.5));
    }

    // Verify shared city mappings (#16 Atina, #19 Roma, #32 Amsterdam, #34 Paris, #39 Londra).
    const auto CheckLandmark = [this, Board](int32 TileIndex, const TCHAR* MeshName)
    {
        const UStaticMeshComponent* Component = Board->CityLandmarkComponents.FindRef(TileIndex).Get();
        const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
        TestTrue(MeshName, Mesh && Mesh->GetName() == MeshName);
    };
    CheckLandmark(16, TEXT("SM_City_16_Atina"));
    CheckLandmark(19, TEXT("SM_City_18_Roma"));
    CheckLandmark(32, TEXT("SM_City_31_Amsterdam"));
    CheckLandmark(34, TEXT("SM_City_32_Paris"));
    CheckLandmark(39, TEXT("SM_City_34_Londra"));

    Board->SetBoardTheme(ECityBoardTheme::WorldTour);
    TestFalse(TEXT("Board switched back to WorldTour"), Board->IsUsingEuropeThemeLandmarks());
    TestEqual(TEXT("Switching back restores all 22 WorldTour landmarks"), Board->GetCityLandmarkCount(), 22);
    CheckLandmark(19, TEXT("SM_City_19_Istanbul"));
    CheckLandmark(39, TEXT("SM_City_39_Tokyo"));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue68IsometricCameraAndOrbitTest,
    "CityGames.Issue68.IsometricCameraAndOrbit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue68IsometricCameraAndOrbitTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue68CameraWorld"));
    if (!TestNotNull(TEXT("Issue68 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // Default FixedIsometric camera matches Shared/CityCardUiModel.h FCameraViewState (Yaw=45 deg, Pitch=40 deg, Zoom=1.0).
    TestTrue(TEXT("Default camera mode is FixedIsometric"), Board->GetCameraMode() == ECityCameraMode::FixedIsometric);
    TestEqual(TEXT("Default isometric yaw is 45 deg"), Board->GetOrbitYawDeg(), 45.0, 1e-3);
    TestEqual(TEXT("Default isometric pitch is 40 deg"), Board->GetOrbitPitchDeg(), 40.0, 1e-3);
    TestTrue(TEXT("Studio backdrop floor and walls configured"), Board->HasStudioBackdrop());

    // Orbit inputs ignored while in FixedIsometric.
    Board->AdjustOrbitCamera(30.0, 5.0, -0.2);
    TestEqual(TEXT("Yaw unchanged in FixedIsometric"), Board->GetOrbitYawDeg(), 45.0, 1e-3);
    TestEqual(TEXT("Zoom unchanged in FixedIsometric"), Board->GetOrbitZoomScale(), 1.0, 1e-3);

    // Toggle to FreeOrbit, verify yaw wrap, pitch clamp [20, 75], zoom clamp [0.6, 1.8].
    TestTrue(TEXT("Toggle enters FreeOrbit"), Board->ToggleCameraMode() == ECityCameraMode::FreeOrbit);
    Board->AdjustOrbitCamera(120.0, -10.0, -0.3);
    TestEqual(TEXT("Orbit yaw advanced to 165 deg"), Board->GetOrbitYawDeg(), 165.0, 1e-3);
    TestEqual(TEXT("Orbit pitch adjusted to 30 deg"), Board->GetOrbitPitchDeg(), 30.0, 1e-3);
    TestEqual(TEXT("Orbit zoom adjusted to 0.70"), Board->GetOrbitZoomScale(), 0.70, 1e-3);

    Board->AdjustOrbitCamera(0.0, -200.0, -5.0);
    TestEqual(TEXT("Orbit pitch clamped at min 20 deg"), Board->GetOrbitPitchDeg(), 20.0, 1e-3);
    TestEqual(TEXT("Orbit zoom clamped at min 0.60"), Board->GetOrbitZoomScale(), 0.60, 1e-3);

    Board->AdjustOrbitCamera(0.0, 200.0, 5.0);
    TestEqual(TEXT("Orbit pitch clamped at max 75 deg"), Board->GetOrbitPitchDeg(), 75.0, 1e-3);
    TestEqual(TEXT("Orbit zoom clamped at max 1.80"), Board->GetOrbitZoomScale(), 1.80, 1e-3);

    // Reset returns cleanly to FixedIsometric.
    Board->ResetCameraToIsometric();
    TestTrue(TEXT("Reset restores FixedIsometric"), Board->GetCameraMode() == ECityCameraMode::FixedIsometric);
    TestEqual(TEXT("Reset restores yaw 45 deg"), Board->GetOrbitYawDeg(), 45.0, 1e-3);
    TestEqual(TEXT("Reset restores pitch 40 deg"), Board->GetOrbitPitchDeg(), 40.0, 1e-3);
    TestEqual(TEXT("Reset restores zoom 1.0"), Board->GetOrbitZoomScale(), 1.0, 1e-3);

    // Verify finite positive framing at wide 1280x720 and narrow 720x960.
    Board->UpdateCameraForViewport(1280, 720);
    const FVector WideLoc = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation() : FVector::ZeroVector;
    Board->UpdateCameraForViewport(720, 960);
    const FVector NarrowLoc = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation() : FVector::ZeroVector;
    TestTrue(TEXT("Wide camera location finite"), FMath::IsFinite(WideLoc.X) && FMath::IsFinite(WideLoc.Y) && WideLoc.Z > 0.0);
    TestTrue(TEXT("Narrow camera pulls back farther than wide"), NarrowLoc.Z > WideLoc.Z);

    // PR #73 Bug Hunter #5: FreeOrbit camera at narrow 720x1280, pitch=20, zoom=1.8 must stay strictly inside studio walls.
    Board->ToggleCameraMode();
    Board->AdjustOrbitCamera(0.0, -200.0, 5.0);
    Board->UpdateCameraForViewport(720, 1280);
    const FVector OrbitLoc = Board->TopDownCamera ? Board->TopDownCamera->GetRelativeLocation() : FVector::ZeroVector;
    const double WallDist = FMath::Max(44000.0, static_cast<double>(11) * Board->TileSize * 18.0) * 0.46;
    TestTrue(TEXT("Narrow max FreeOrbit X stays inside studio walls"), FMath::Abs(OrbitLoc.X) < WallDist);
    TestTrue(TEXT("Narrow max FreeOrbit Y stays inside studio walls"), FMath::Abs(OrbitLoc.Y) < WallDist);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue69DiceHopAndBuildingAnimsTest,
    "CityGames.Issue69.DiceHopAndBuildingAnimations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue69DiceHopAndBuildingAnimsTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue69AnimWorld"));
    if (!TestNotNull(TEXT("Issue69 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. Verify all 6 die face-up rotations put the exact face normal pointing UP (+Z).
    const FVector LocalNormals[6] = {
        FVector(0, 0, 1),   // 1
        FVector(1, 0, 0),   // 2
        FVector(0, 1, 0),   // 3
        FVector(0, -1, 0),  // 4
        FVector(-1, 0, 0),  // 5
        FVector(0, 0, -1)   // 6
    };
    for (int32 Face = 1; Face <= 6; ++Face)
    {
        const FRotator Rot = ABoardGenerator::GetDieFaceUpRotation(Face);
        const FVector UpVec = Rot.RotateVector(LocalNormals[Face - 1]);
        TestTrue(
            *FString::Printf(TEXT("Die face %d normal rotates to +Z (got %.2f, %.2f, %.2f)"), Face, UpVec.X, UpVec.Y, UpVec.Z),
            UpVec.Equals(FVector(0, 0, 1), 1e-3));
    }

    // 2. Dice roll animation tumbles and settles onto exact server values (3, 5).
    Board->TriggerDiceRollAnimation(3, 5, 0.60);
    TestTrue(TEXT("Dice animation active right after trigger"), Board->IsDiceAnimating());
    TestEqual(TEXT("Settled die 1 matches server value 3"), Board->GetSettledDie1(), 3);
    TestEqual(TEXT("Settled die 2 matches server value 5"), Board->GetSettledDie2(), 5);
    Board->AdvanceVisualAnimationsForTest(0.25);
    TestTrue(TEXT("Dice still animating at 0.25s"), Board->IsDiceAnimating());
    Board->AdvanceVisualAnimationsForTest(0.50);
    TestFalse(TEXT("Dice finished animating after 0.75s"), Board->IsDiceAnimating());
    if (TestNotNull(TEXT("DiceRoot1 exists"), Board->DiceRoot1.Get()))
    {
        TestTrue(TEXT("Die1 settled rotation matches face 3"), Board->DiceRoot1->GetRelativeRotation().Equals(ABoardGenerator::GetDieFaceUpRotation(3), 1e-2));
    }
    if (TestNotNull(TEXT("DiceRoot2 exists"), Board->DiceRoot2.Get()))
    {
        TestTrue(TEXT("Die2 settled rotation matches face 5"), Board->DiceRoot2->GetRelativeRotation().Equals(ABoardGenerator::GetDieFaceUpRotation(5), 1e-2));
    }

    // 3. Hop-by-hop parabolic pawn movement across START (39 -> 2) triggers flash and returns cleanly to TileHeight.
    ACityPawn* Pawn = World->SpawnActor<ACityPawn>();
    if (!TestNotNull(TEXT("Pawn spawned"), Pawn))
    {
        return false;
    }
    Pawn->ConfigureForPlayer(0);
    Pawn->PlaceOnBoardTile(Board, 39, 0, 1);
    Pawn->MoveStepDurationSec = 0.20;
    TestTrue(TEXT("Start hop 39 -> 2 succeeded"), Pawn->StartHopMoveToTile(Board, 2, 0, 1));
    TestTrue(TEXT("Pawn reports hopping"), Pawn->IsHopping());
    TestTrue(TEXT("Hop 39 -> 2 flags DidLastMovePassStart"), Pawn->DidLastMovePassStart());

    Pawn->AdvanceHopAnimation(0.10); // mid-first hop
    TestTrue(TEXT("Mid-hop Z offset is positive (parabolic arc)"), Pawn->GetHopCurrentZOffset() > 10.0);

    Pawn->AdvanceHopAnimation(1.0); // finish all hops
    TestFalse(TEXT("Pawn settled after hop finishes"), Pawn->IsHopping());
    TestEqual(TEXT("Hop Z offset back to 0 at settle"), Pawn->GetHopCurrentZOffset(), 0.0, 1e-3);
    TestTrue(TEXT("Start-pass flash triggered after crossing tile 0"), Board->IsStartPassFlashing());
    Board->AdvanceVisualAnimationsForTest(1.0);
    TestFalse(TEXT("Start-pass flash expires cleanly"), Board->IsStartPassFlashing());

    // 4. Building pop-in and sell shrink-out animations complete cleanly without leaking.
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, true);
    TestTrue(TEXT("Pop-in building animation queued"), Board->GetActiveBuildingAnimCount() >= 1);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Pop-in animation completed"), Board->GetActiveBuildingAnimCount(), 0);
    TestEqual(TEXT("Tile 3 building tier is House"), Board->GetTileBuildingTier(3), ECityBuildingTier::House);

    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Land, true);
    TestEqual(TEXT("Tile 3 tier immediately Land on sell"), Board->GetTileBuildingTier(3), ECityBuildingTier::Land);
    TestTrue(TEXT("Shrink-out animation queued"), Board->GetActiveBuildingAnimCount() >= 1);
    // PR #73 Bug Hunter #4/#5: NaN delta does not lock animation; rapid rebuild destroys old shrinking component cleanly.
    Board->AdvanceVisualAnimationsForTest(std::numeric_limits<double>::quiet_NaN());
    TestTrue(TEXT("NaN delta ignored safely"), Board->GetActiveBuildingAnimCount() >= 1);
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, true);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Rebuilt pop-in animation completed cleanly"), Board->GetActiveBuildingAnimCount(), 0);
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Land, true);
    Board->ApplyMonopolyVisualEvents({ []() { FCityMonopolyVisualEvent Ev; Ev.Kind = ECityMonopolyVisualEventKind::MatchStarted; Ev.Seq = 9999; return Ev; }() });
    TestEqual(TEXT("MatchStarted cleans shrinking building anims immediately"), Board->GetActiveBuildingAnimCount(), 0);

    // PR #73 Bug Hunter #6 + Low #3/#4: single-step 39->0 returns true, resets ShadowDisc scale, active hop not cancelled by sync, jail snap doesn't flash.
    Pawn->PlaceOnBoardTile(Board, 39, 0, 1);
    Pawn->MoveStepDurationSec = 0.20;
    TestTrue(TEXT("Start 1-step hop 39->0"), Pawn->StartHopMoveToTile(Board, 0, 0, 1));
    TestTrue(TEXT("1-step hop 39->0 returns passed-start true"), Pawn->AdvanceHopAnimation(0.5));
    TestFalse(TEXT("1-step hop finished"), Pawn->IsHopping());
    if (Pawn->ShadowDisc)
    {
        const double ExpectedShadowScale = (Pawn->PawnRadius * 2.15) / 100.0;
        TestEqual(TEXT("ShadowDisc X scale reset on land"), Pawn->ShadowDisc->GetRelativeScale3D().X, ExpectedShadowScale, 1e-3);
    }

    Board->AdvanceVisualAnimationsForTest(1.5);
    FCityPlayerSummary S0; S0.PlayerId = 0; S0.DisplayName = TEXT("P0"); S0.TileIndex = 30;
    Board->SyncVisualPawnsFromSummaries({ S0 });
    S0.TileIndex = 34;
    Board->SyncVisualPawnsFromSummaries({ S0 });
    if (TObjectPtr<ACityPawn>* P0 = Board->VisualPawns.Find(0); P0 && *P0)
    {
        TestTrue(TEXT("Active 4-step hop started"), (*P0)->IsHopping());
        Board->SyncVisualPawnsFromSummaries({ S0 });
        TestTrue(TEXT("Active hop NOT cancelled by repeated sync"), (*P0)->IsHopping());
        Board->AdvanceVisualAnimationsForTest(2.0);
    }
    S0.TileIndex = 10; // 34 -> 10 = 16 clockwise steps (> 12) => jail snap, no start flash
    Board->SyncVisualPawnsFromSummaries({ S0 });
    if (TObjectPtr<ACityPawn>* P0 = Board->VisualPawns.Find(0); P0 && *P0)
    {
        TestFalse(TEXT("Long jail jump (>12 steps) snaps instead of hopping"), (*P0)->IsHopping());
    }
    TestFalse(TEXT("Jail snap does not trigger StartPassFlash"), Board->IsStartPassFlashing());

    // Issue #74 Medium #10: repeated pop-in on same tile must settle to exact full target scale (no permanent shrink).
    Board->NotifyBuildingVisualAction(5, ECityBuildingTier::Apartment, true);
    Board->NotifyBuildingVisualAction(5, ECityBuildingTier::Apartment, true);
    Board->AdvanceVisualAnimationsForTest(0.6);
    if (TObjectPtr<UStaticMeshComponent>* B5 = Board->TileBuildingComponents.Find(5); TestNotNull(TEXT("Tile 5 building exists"), B5))
    {
        const double ScaleX = (*B5)->GetRelativeScale3D().X;
        TestTrue(TEXT("Repeated pop-in settles at full target scale (not shrunk)"), ScaleX >= 0.30);
    }

    // Issue #74 High #5: newly spawned pawn on tile 10 gets exact profile scale & slot placement immediately.
    Board->ClearVisualPawns();
    FCityPlayerSummary P0Spawn; P0Spawn.PlayerId = 0; P0Spawn.DisplayName = TEXT("P0"); P0Spawn.TileIndex = 10;
    FCityPlayerSummary P4Spawn; P4Spawn.PlayerId = 4; P4Spawn.DisplayName = TEXT("P4"); P4Spawn.TileIndex = 10;
    Board->SyncVisualPawnsFromSummaries({ P0Spawn, P4Spawn });
    if (TObjectPtr<ACityPawn>* Spawn4 = Board->VisualPawns.Find(4); TestNotNull(TEXT("Spawned P4 exists"), Spawn4))
    {
        TestEqual(TEXT("Spawned P4 configured before placement (profile 4)"), (*Spawn4)->GetVisualProfileId(), 4);
        TestTrue(TEXT("Spawned P4 scale configured (not 1,1,1 default)"), (*Spawn4)->PawnMesh->GetRelativeScale3D().X < 0.9);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue89BoardPropsOwnershipAndNarrowIsoTest,
    "CityGames.Issue89.BoardPropsOwnershipAndNarrowIso",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue89BoardPropsOwnershipAndNarrowIsoTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue89World"));
    if (!TestNotNull(TEXT("Issue89 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. Narrow telephoto/isometric FOV (24..32 deg) frames all 40 tiles and 4 corners on 16:9.
    TestTrue(
        *FString::Printf(TEXT("VerticalFovDeg (%.1f) within [24, 32]"), Board->VerticalFovDeg),
        Board->VerticalFovDeg >= 24.0 && Board->VerticalFovDeg <= 32.0);
    TestTrue(TEXT("40 tiles & 4 corners framed at 16:9"), Board->AreAllFortyTilesAndFourCornersFramed(16.0 / 9.0));

    // 2. Zero pre-built landmarks visible at match start; 22 city strips + 18 special props present.
    TestEqual(TEXT("Zero prebuilt landmarks visible at match start"), Board->GetVisiblePrebuiltLandmarkCount(), 0);
    TestEqual(TEXT("22 city color strips populated"), Board->GetCityColorStripCount(), 22);
    TestEqual(TEXT("18 special & corner tile props populated"), Board->GetSpecialTilePropCount(), 18);

    // 3. All 22 CityLabelComponents stay strictly inside their own tile's HalfTile XY box.
    const double HalfTile = Board->GetTileSize() * 0.5;
    for (const auto& Pair : Board->CityLabelComponents)
    {
        if (!TestNotNull(*FString::Printf(TEXT("Label %d valid"), Pair.Key), Pair.Value.Get()))
        {
            continue;
        }
        FVector TileCenter = FVector::ZeroVector;
        TestTrue(*FString::Printf(TEXT("Tile %d center valid"), Pair.Key), Board->GetTileWorldCenter(Pair.Key, TileCenter));
        const FVector LabelLoc = Pair.Value->GetComponentLocation();
        TestTrue(
            *FString::Printf(TEXT("Label %d X inside tile (dx=%.1f)"), Pair.Key, FMath::Abs(LabelLoc.X - TileCenter.X)),
            FMath::Abs(LabelLoc.X - TileCenter.X) <= HalfTile + 1.0);
        TestTrue(
            *FString::Printf(TEXT("Label %d Y inside tile (dy=%.1f)"), Pair.Key, FMath::Abs(LabelLoc.Y - TileCenter.Y)),
            FMath::Abs(LabelLoc.Y - TileCenter.Y) <= HalfTile + 1.0);
    }

    // 4. PropertyPurchased creates ownership flag & border; Tier 1..4 upgrades cleanly; Sold/MatchStarted clear.
    FCityMonopolyVisualEvent BuyEv;
    BuyEv.Seq = 10;
    BuyEv.Kind = ECityMonopolyVisualEventKind::PropertyPurchased;
    BuyEv.PrimaryPlayerId = 0;
    BuyEv.TileIndex = 3;
    Board->ApplyMonopolyVisualEvents({ BuyEv });
    TestEqual(TEXT("Ownership marker created on purchase"), Board->GetOwnedTileMarkerCount(), 1);
    TestEqual(TEXT("Tile 3 visual owner is player 0"), Board->GetTileOwnerVisualPlayerId(3), 0);

    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, false);
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Apartment, false);
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Complex, false);
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Skyscraper, false);
    TestEqual(TEXT("Tile 3 reached Skyscraper tier"), Board->GetTileBuildingTier(3), ECityBuildingTier::Skyscraper);

    FCityMonopolyVisualEvent SellEv;
    SellEv.Seq = 11;
    SellEv.Kind = ECityMonopolyVisualEventKind::PropertySoldToBank;
    SellEv.PrimaryPlayerId = 0;
    SellEv.TileIndex = 3;
    Board->ApplyMonopolyVisualEvents({ SellEv });
    Board->AdvanceVisualAnimationsForTest(0.5);
    TestEqual(TEXT("Ownership marker cleared on PropertySoldToBank"), Board->GetOwnedTileMarkerCount(), 0);
    TestEqual(TEXT("Building tier reset to Land on PropertySoldToBank"), Board->GetTileBuildingTier(3), ECityBuildingTier::Land);

    // Re-add then verify MatchStarted clears markers immediately.
    BuyEv.Seq = 12;
    Board->ApplyMonopolyVisualEvents({ BuyEv });
    TestEqual(TEXT("Ownership marker re-created"), Board->GetOwnedTileMarkerCount(), 1);
    FCityMonopolyVisualEvent ResetEv;
    ResetEv.Seq = 1;
    ResetEv.Kind = ECityMonopolyVisualEventKind::MatchStarted;
    Board->ApplyMonopolyVisualEvents({ ResetEv });
    TestEqual(TEXT("MatchStarted cleared ownership markers"), Board->GetOwnedTileMarkerCount(), 0);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue95AudioSfxAndMuteTest,
    "CityGames.Issue95.AudioSfxAndMute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue95AudioSfxAndMuteTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue95AudioWorld"));
    if (!TestNotNull(TEXT("Issue95 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();
    TestFalse(TEXT("Audio unmuted by default"), Board->IsAudioMuted());
    TestEqual(TEXT("Zero SFX played initially"), Board->GetPlayedSfxCount(), 0);

    // Dice roll plays DiceRoll SFX.
    Board->TriggerDiceRollAnimation(2, 4, 0.4);
    TestEqual(TEXT("DiceRoll incremented played SFX count"), Board->GetPlayedSfxCount(), 1);
    TestEqual(TEXT("Last SFX kind is DiceRoll"), Board->GetLastPlayedSfxKind(), static_cast<int32>(CityGames::ECitySfxKind::DiceRoll));

    // Cooldown prevents duplicate DiceRoll burst immediately.
    Board->TriggerDiceRollAnimation(3, 5, 0.4);
    TestEqual(TEXT("Cooldown blocked duplicate DiceRoll SFX"), Board->GetPlayedSfxCount(), 1);

    // Distinct event (PropertyPurchased) plays immediately.
    FCityMonopolyVisualEvent BuyEv;
    BuyEv.Seq = 1;
    BuyEv.Kind = ECityMonopolyVisualEventKind::PropertyPurchased;
    BuyEv.PrimaryPlayerId = 0;
    BuyEv.TileIndex = 3;
    Board->ApplyMonopolyVisualEvents({ BuyEv });
    TestEqual(TEXT("PropertyPurchased played BuyProperty SFX"), Board->GetPlayedSfxCount(), 2);
    TestEqual(TEXT("Last SFX kind is BuyProperty"), Board->GetLastPlayedSfxKind(), static_cast<int32>(CityGames::ECitySfxKind::BuyProperty));

    // Mute blocks further cues.
    TestTrue(TEXT("ToggleAudioMute mutes"), Board->ToggleAudioMute());
    TestTrue(TEXT("IsAudioMuted returns true"), Board->IsAudioMuted());
    Board->TriggerStartPassFlash(0.5);
    TestEqual(TEXT("Muted board suppressed StartPass SFX"), Board->GetPlayedSfxCount(), 2);

    // Unmute allows playback again.
    TestFalse(TEXT("ToggleAudioMute unmutes"), Board->ToggleAudioMute());
    Board->TriggerStartPassFlash(0.5);
    TestEqual(TEXT("Unmuted board played StartPass SFX"), Board->GetPlayedSfxCount(), 3);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue96HoverSelectionHaloAndSpeedTest,
    "CityGames.Issue96.HoverSelectionHaloAndSpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue96HoverSelectionHaloAndSpeedTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue96World"));
    if (!TestNotNull(TEXT("Issue96 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. WorldPointToTileIndex maps all 40 perimeter tiles accurately, and rejects center & outside points.
    for (int32 TileIdx = 0; TileIdx < 40; ++TileIdx)
    {
        FVector Center = FVector::ZeroVector;
        TestTrue(*FString::Printf(TEXT("Tile %d center valid"), TileIdx), Board->GetTileWorldCenter(TileIdx, Center));
        TestEqual(*FString::Printf(TEXT("WorldPointToTileIndex matches tile %d"), TileIdx), Board->WorldPointToTileIndex(Center), TileIdx);
    }
    TestEqual(TEXT("Board center returns -1"), Board->WorldPointToTileIndex(Board->GetActorLocation()), -1);
    TestEqual(TEXT("Far outside returns -1"), Board->WorldPointToTileIndex(Board->GetActorLocation() + FVector(99999.0, 0.0, 0.0)), -1);

    // 2. Hover and selected rings toggle cleanly.
    Board->SetHoveredTileIndex(5);
    TestEqual(TEXT("Hovered tile index stored"), Board->GetHoveredTileIndex(), 5);
    TestTrue(TEXT("Hover ring visible"), Board->TileHoverRingMesh && Board->TileHoverRingMesh->IsVisible());
    Board->SetHoveredTileIndex(-1);
    TestFalse(TEXT("Hover ring hidden on -1"), Board->TileHoverRingMesh && Board->TileHoverRingMesh->IsVisible());

    Board->SetSelectedTileIndex(19);
    TestEqual(TEXT("Selected tile index stored"), Board->GetSelectedTileIndex(), 19);
    TestTrue(TEXT("Selected ring visible"), Board->TileSelectedRingMesh && Board->TileSelectedRingMesh->IsVisible());
    Board->SetSelectedTileIndex(-1);
    TestFalse(TEXT("Selected ring hidden on -1"), Board->TileSelectedRingMesh && Board->TileSelectedRingMesh->IsVisible());

    // 3. Active turn halo highlight propagates from summaries.
    FCityPlayerSummary P0; P0.PlayerId = 0; P0.DisplayName = TEXT("Cüneyt"); P0.TileIndex = 0; P0.bIsActiveTurn = true;
    FCityPlayerSummary P1; P1.PlayerId = 1; P1.DisplayName = TEXT("Celil");  P1.TileIndex = 0; P1.bIsActiveTurn = false;
    Board->SyncVisualPawnsFromSummaries({ P0, P1 }, true);
    if (TObjectPtr<ACityPawn>* Pawn0 = Board->VisualPawns.Find(0); TestNotNull(TEXT("Pawn 0 exists"), Pawn0))
    {
        TestTrue(TEXT("Active player pawn halo enabled"), (*Pawn0)->IsActiveTurnHighlighted());
    }
    if (TObjectPtr<ACityPawn>* Pawn1 = Board->VisualPawns.Find(1); TestNotNull(TEXT("Pawn 1 exists"), Pawn1))
    {
        TestFalse(TEXT("Inactive player pawn halo disabled"), (*Pawn1)->IsActiveTurnHighlighted());
    }

    // 4. 1x/2x animation speed toggle & clamping.
    TestEqual(TEXT("Default speed is 1.0"), Board->GetAnimationSpeedMultiplier(), 1.0f, 1e-3f);
    TestEqual(TEXT("Toggle switches speed to 2.0"), Board->ToggleAnimationSpeed(), 2.0f, 1e-3f);
    TestEqual(TEXT("Toggle switches speed back to 1.0"), Board->ToggleAnimationSpeed(), 1.0f, 1e-3f);
    Board->SetAnimationSpeedMultiplier(99.0f);
    TestEqual(TEXT("Speed clamped at max 3.0"), Board->GetAnimationSpeedMultiplier(), 3.0f, 1e-3f);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue97CustomPawnsAndBoardTexturesTest,
    "CityGames.Issue97.CustomPawnsAndBoardTextures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue97CustomPawnsAndBoardTexturesTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue97World"));
    if (!TestNotNull(TEXT("Issue97 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. Real #84 PNG emblem & card deck top textures applied to 3D center quads.
    TestTrue(TEXT("Center emblem quad visible with texture"), Board->CenterEmblemQuad && Board->CenterEmblemQuad->IsVisible());
    TestTrue(TEXT("Chance deck top quad visible with texture"), Board->CenterChanceTopQuad && Board->CenterChanceTopQuad->IsVisible());
    TestTrue(TEXT("Community deck top quad visible with texture"), Board->CenterCommunityTopQuad && Board->CenterCommunityTopQuad->IsVisible());

    // 2. All 5 custom Blender pawn figures load and rest strictly on TileHeight.
    TSet<FString> PawnMeshNames;
    for (int32 ProfileIdx = 0; ProfileIdx < 5; ++ProfileIdx)
    {
        ACityPawn* Pawn = World->SpawnActor<ACityPawn>();
        if (!TestNotNull(*FString::Printf(TEXT("Pawn %d spawned"), ProfileIdx), Pawn))
        {
            continue;
        }
        TestTrue(*FString::Printf(TEXT("Configure pawn %d"), ProfileIdx), Pawn->ConfigureForRosterPlayer(ProfileIdx, ProfileIdx));
        TestTrue(*FString::Printf(TEXT("Place pawn %d on tile 10"), ProfileIdx), Pawn->PlaceOnBoardTile(Board, 10, ProfileIdx, 5));
        UStaticMesh* Mesh = Pawn->PawnMesh ? Pawn->PawnMesh->GetStaticMesh() : nullptr;
        TestNotNull(*FString::Printf(TEXT("Pawn %d has mesh"), ProfileIdx), Mesh);
        if (Mesh)
        {
            PawnMeshNames.Add(Mesh->GetName());
        }
    }
    TestEqual(TEXT("All 5 pawns use 5 distinct custom Blender meshes"), PawnMeshNames.Num(), 5);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue106EnhancedAnimationsTest,
    "CityGames.Issue106.EnhancedDicePawnAndBuildingAnimations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue106EnhancedAnimationsTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue106World"));
    if (!TestNotNull(TEXT("Issue106 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. Doubles dice drop shows dynamic shadows and impact rings, then settles cleanly onto server values.
    Board->TriggerDiceRollAnimation(4, 4, 0.80);
    TestTrue(TEXT("Dice animating after doubles trigger"), Board->IsDiceAnimating());
    TestTrue(TEXT("Dice shadows visible during drop"), Board->HasDiceShadowsVisible());
    Board->AdvanceVisualAnimationsForTest(0.32); // past first bounce on die 1
    TestTrue(TEXT("Impact ring 1 visible near first bounce"), Board->DiceImpactRing1 && Board->DiceImpactRing1->IsVisible());
    Board->AdvanceVisualAnimationsForTest(0.60);
    TestFalse(TEXT("Dice finished after 0.92s"), Board->IsDiceAnimating());
    if (TestNotNull(TEXT("DiceRoot1 exists"), Board->DiceRoot1.Get()))
    {
        TestTrue(TEXT("Die1 settled on face 4"), Board->DiceRoot1->GetRelativeRotation().Equals(ABoardGenerator::GetDieFaceUpRotation(4), 1e-2));
    }
    if (TestNotNull(TEXT("DiceRoot2 exists"), Board->DiceRoot2.Get()))
    {
        TestTrue(TEXT("Die2 settled on face 4"), Board->DiceRoot2->GetRelativeRotation().Equals(ABoardGenerator::GetDieFaceUpRotation(4), 1e-2));
    }

    // 2. Pawn turns toward travel direction, triggers per-step SFX, and supports high-arc flight for jail jumps.
    ACityPawn* Pawn = World->SpawnActor<ACityPawn>();
    if (!TestNotNull(TEXT("Pawn spawned"), Pawn))
    {
        return false;
    }
    Pawn->ConfigureForRosterPlayer(0, 1); // Car pawn
    Pawn->PlaceOnBoardTile(Board, 0, 0, 1);
    const double YawEdge0 = Pawn->GetPawnHeadingYawDeg();
    Pawn->PlaceOnBoardTile(Board, 10, 0, 1);
    const double YawEdge10 = Pawn->GetPawnHeadingYawDeg();
    TestFalse(TEXT("Pawn heading yaw rotates between edge 0 and edge 10"), FMath::IsNearlyEqual(YawEdge0, YawEdge10, 1.0));

    Pawn->PlaceOnBoardTile(Board, 2, 0, 1);
    Pawn->MoveStepDurationSec = 0.20;
    const int32 SfxBefore = Board->GetPlayedSfxCount();
    TestTrue(TEXT("Start 3-step hop 2 -> 5"), Pawn->StartHopMoveToTile(Board, 5, 0, 1));
    Pawn->AdvanceHopAnimation(0.25);
    Pawn->AdvanceHopAnimation(0.25);
    Pawn->AdvanceHopAnimation(0.25);
    TestFalse(TEXT("3-step hop settled"), Pawn->IsHopping());
    TestTrue(TEXT("Per-step SFX triggered during hop"), Board->GetPlayedSfxCount() > SfxBefore);

    // High-arc flight for jail jump (no hop, no start-pass flash)
    Board->AdvanceVisualAnimationsForTest(1.5);
    TestTrue(TEXT("Start arc flight 30 -> 10"), Pawn->StartArcFlightToTile(Board, 10, 0, 1, 0.50));
    TestTrue(TEXT("Pawn reports IsArcFlying"), Pawn->IsArcFlying());
    TestFalse(TEXT("Arc flight is not IsHopping"), Pawn->IsHopping());
    Pawn->AdvanceArcFlightAnimation(0.25);
    TestTrue(TEXT("Arc flight midpoint is elevated > 100 cm"), Pawn->GetHopCurrentZOffset() > 100.0);
    Pawn->AdvanceArcFlightAnimation(0.35);
    TestFalse(TEXT("Arc flight finished cleanly"), Pawn->IsArcFlying());
    TestFalse(TEXT("Arc flight does not trigger StartPassFlash"), Board->IsStartPassFlashing());

    // 3. Construct -> Upgrade -> Downgrade (ghost demolish + debris) -> Full Demolish (debris) all clean up.
    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, true);
    TestTrue(TEXT("Construct anim active"), Board->GetActiveBuildingAnimCount() >= 1);
    TestEqual(TEXT("Construct does not spawn debris"), Board->GetActiveDebrisCubeCount(), 0);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Construct anim finished"), Board->GetActiveBuildingAnimCount(), 0);

    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Apartment, true);
    TestTrue(TEXT("Upgrade anim active"), Board->GetActiveBuildingAnimCount() >= 1);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Upgrade anim finished"), Board->GetActiveBuildingAnimCount(), 0);

    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::House, true);
    TestTrue(TEXT("Downgrade spawns ghost demolish + reveal anims"), Board->GetActiveBuildingAnimCount() >= 2);
    TestTrue(TEXT("Downgrade spawns 6 debris cubes"), Board->GetActiveDebrisCubeCount() >= 6);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Downgrade anims cleaned up"), Board->GetActiveBuildingAnimCount(), 0);
    TestEqual(TEXT("Downgrade debris cleaned up"), Board->GetActiveDebrisCubeCount(), 0);

    Board->NotifyBuildingVisualAction(3, ECityBuildingTier::Land, true);
    TestTrue(TEXT("Full demolish spawns debris cubes"), Board->GetActiveDebrisCubeCount() >= 6);
    Board->AdvanceVisualAnimationsForTest(0.6);
    TestEqual(TEXT("Full demolish anim cleaned up"), Board->GetActiveBuildingAnimCount(), 0);
    TestEqual(TEXT("Full demolish debris cleaned up"), Board->GetActiveDebrisCubeCount(), 0);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue108IconsPropsDiceTest,
    "CityGames.Issue108.TileIconsMultiColorPropsAndRoundedDice",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue108IconsPropsDiceTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue108World"));
    if (!TestNotNull(TEXT("Issue108 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. All 18 corner & special tiles have real #84 PNG icon quads.
    TestEqual(TEXT("18 corner/special tiles have #84 icon quads"), Board->GetSpecialTileIconQuadCount(), 18);

    // 2. Special tile props preserve their multi-color Blender materials (no flat override).
    int32 PropsChecked = 0;
    for (const auto& Pair : Board->SpecialTilePropComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            TestEqual(
                *FString::Printf(TEXT("Prop on tile %d has no flat override materials"), Pair.Key),
                Pair.Value->OverrideMaterials.Num(),
                0);
            ++PropsChecked;
        }
    }
    TestEqual(TEXT("Checked all 18 special tile props"), PropsChecked, 18);

    // 3. Rounded beveled 3D die mesh is active and resting dice clear the center CITY GAMES emblem.
    Board->TriggerDiceRollAnimation(1, 6, 0.40);
    Board->AdvanceVisualAnimationsForTest(0.50);
    TestTrue(TEXT("Board uses Blender rounded die mesh"), Board->IsUsingRoundedDieMesh());
    if (TestNotNull(TEXT("DiceRoot1 exists"), Board->DiceRoot1.Get()))
    {
        TestTrue(
            TEXT("Resting die 1 clears center emblem"),
            FVector2D(Board->DiceRoot1->GetRelativeLocation().X, Board->DiceRoot1->GetRelativeLocation().Y).Size() > Board->GetTileSize());
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesIssue114CrispLabelsTest,
    "CityGames.Issue114.CrispTileLabelsAndRoundedMenu",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesIssue114CrispLabelsTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesIssue114World"));
    if (!TestNotNull(TEXT("Issue114 world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("BoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    // 1. WorldTour: 22 city + 14 special + 4 corner = 40 crisp masked PNG label quads.
    TestEqual(TEXT("WorldTour has 40 crisp tile label quads"), Board->GetCrispTileLabelQuadCount(), 40);
    TestEqual(TEXT("WorldTour keeps 22 legacy CityLabelComponents for compatibility"), Board->CityLabelComponents.Num(), 22);

    // 2. Europe theme keeps all 40 crisp label quads.
    Board->SetBoardTheme(ECityBoardTheme::Europe);
    TestEqual(TEXT("Europe has 40 crisp tile label quads"), Board->GetCrispTileLabelQuadCount(), 40);

    // 3. Spot-check every city label quad sits strictly on its tile footprint.
    for (const auto& Pair : Board->CityLabelQuads)
    {
        FVector TileCenter;
        if (TestTrue(*FString::Printf(TEXT("Valid tile center for %d"), Pair.Key), Board->GetTileWorldCenter(Pair.Key, TileCenter))
            && TestNotNull(*FString::Printf(TEXT("Valid label quad for %d"), Pair.Key), Pair.Value.Get()))
        {
            const FVector Delta = Pair.Value->GetRelativeLocation() - TileCenter;
            const double HalfTile = 0.5 * Board->GetTileSize();
            TestTrue(
                *FString::Printf(TEXT("City label quad %d stays on tile"), Pair.Key),
                FMath::Abs(Delta.X) <= HalfTile && FMath::Abs(Delta.Y) <= HalfTile);
        }
    }

    return true;
}

#endif
