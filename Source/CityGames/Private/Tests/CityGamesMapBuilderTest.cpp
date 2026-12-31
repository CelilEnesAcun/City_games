#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AssetImportTask.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Board/BoardGenerator.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "FileHelpers.h"
#include "Game/CityGameMode.h"
#include "Game/CityGameState.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Pawn/CityPawn.h"
#include "UI/CityHud.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesCreateBoardMapToolTest,
    "CityGamesTools.CreateBoardMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesCreateBoardMapToolTest::RunTest(const FString&)
{
    if (!TestNotNull(TEXT("GEditor must exist"), GEditor))
    {
        return false;
    }

    UWorld* MapWorld = GEditor->NewMap(false);
    if (!TestNotNull(TEXT("New blank map created"), MapWorld))
    {
        return false;
    }

    if (AWorldSettings* WS = MapWorld->GetWorldSettings())
    {
        WS->DefaultGameMode = ACityGameMode::StaticClass();
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ABoardGenerator* Board = MapWorld->SpawnActor<ABoardGenerator>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
    if (!TestNotNull(TEXT("ABoardGenerator spawned in map"), Board))
    {
        return false;
    }
    Board->RebuildBoard();

    TestEqual(TEXT("Map board has 36 normal tiles"), Board->GetNormalTileInstanceCount(), 36);
    TestEqual(TEXT("Map board has 4 corner tiles"), Board->GetCornerTileInstanceCount(), 4);

    const FString MapsDir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Maps"));
    IFileManager::Get().MakeDirectory(*MapsDir, true);

    const FString MapFilePath = FPaths::Combine(MapsDir, TEXT("CityBoardMap.umap"));
    const bool bSaved = FEditorFileUtils::SaveMap(MapWorld, MapFilePath);
    TestTrue(TEXT("Saved /Game/Maps/CityBoardMap"), bSaved);

    TestTrue(TEXT("CityBoardMap.umap exists on disk"), FPaths::FileExists(MapFilePath));
    return bSaved;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesExportCu10ReportsToolTest,
    "CityGamesTools.ExportCu10Reports",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesExportCu10ReportsToolTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CityGamesCu10ExportWorld"));
    if (!TestNotNull(TEXT("Transient world created"), World))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
    };

    const FString EvidenceDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Docs"), TEXT("Evidence"));
    IFileManager::Get().MakeDirectory(*EvidenceDir, true);

    // 1. CU10 Board 40 tile centers + 5 pawns placement report
    ABoardGenerator* Board = World->SpawnActor<ABoardGenerator>();
    if (!TestNotNull(TEXT("ABoardGenerator spawned"), Board))
    {
        return false;
    }
    Board->TileSize = 200.0;
    Board->TileHeight = 20.0;
    Board->RebuildBoard();

    TArray<FString> BoardLines;
    BoardLines.Add(TEXT("=== CU10 Board 40 Kare Merkezleri ve 5 Piyon Yerlesim Raporu ==="));
    BoardLines.Add(FString::Printf(
        TEXT("TileSize=%.2f | TileHeight=%.2f | NormalInstances=%d | CornerInstances=%d | Framed_1280x720=%d | Framed_1920x1080=%d"),
        Board->GetTileSize(),
        Board->GetTileHeight(),
        Board->GetNormalTileInstanceCount(),
        Board->GetCornerTileInstanceCount(),
        Board->AreAllFortyTilesAndFourCornersFramed(1280.0 / 720.0) ? 1 : 0,
        Board->AreAllFortyTilesAndFourCornersFramed(1920.0 / 1080.0) ? 1 : 0));

    BoardLines.Add(TEXT("--- 40 Kare Merkezi ---"));
    for (int32 TileIdx = 0; TileIdx < 40; ++TileIdx)
    {
        FVector Center = FVector::ZeroVector;
        const bool bOk = Board->GetTileWorldCenter(TileIdx, Center);
        TestTrue(FString::Printf(TEXT("Tile %d center valid"), TileIdx), bOk);
        BoardLines.Add(FString::Printf(
            TEXT("Tile %02d | World=(%.2f, %.2f, %.2f)"),
            TileIdx,
            Center.X,
            Center.Y,
            Center.Z));
    }

    BoardLines.Add(TEXT("--- Tek Piyon (0, 1, 10, 39) ---"));
    ACityPawn* SinglePawn = World->SpawnActor<ACityPawn>();
    if (!TestNotNull(TEXT("SinglePawn spawned"), SinglePawn))
    {
        return false;
    }
    SinglePawn->ConfigureForPlayer(0);
    for (const int32 TileIdx : { 0, 1, 10, 39 })
    {
        SinglePawn->PlaceOnBoardTile(Board, TileIdx, 0, 1);
        const FVector Loc = SinglePawn->GetActorLocation();
        const double BottomZ = Loc.Z + SinglePawn->PawnMesh->GetRelativeLocation().Z - SinglePawn->PawnMesh->GetRelativeScale3D().Z * 50.0;
        BoardLines.Add(FString::Printf(
            TEXT("Player 0 (%s) @ Tile %02d | Actor=(%.2f, %.2f, %.2f) | BottomZ=%.2f"),
            *SinglePawn->ShortTag,
            TileIdx,
            Loc.X,
            Loc.Y,
            Loc.Z,
            BottomZ));
    }

    BoardLines.Add(TEXT("--- 5 Piyon Ayni Karede (Tile 10) ---"));
    for (int32 PlayerIdx = 0; PlayerIdx < 5; ++PlayerIdx)
    {
        ACityPawn* Pawn = World->SpawnActor<ACityPawn>();
        if (!TestNotNull(TEXT("Pawn spawned"), Pawn))
        {
            return false;
        }
        Pawn->ConfigureForPlayer(PlayerIdx);
        Pawn->PlaceOnBoardTile(Board, 10, PlayerIdx, 5);
        const FVector Loc = Pawn->GetActorLocation();
        const double BottomZ = Loc.Z + Pawn->PawnMesh->GetRelativeLocation().Z - Pawn->PawnMesh->GetRelativeScale3D().Z * 50.0;
        BoardLines.Add(FString::Printf(
            TEXT("Player %d (%s) | Slot=%d/5 | Tile=10 | Actor=(%.2f, %.2f, %.2f) | BottomZ=%.2f"),
            PlayerIdx,
            *Pawn->ShortTag,
            PlayerIdx,
            Loc.X,
            Loc.Y,
            Loc.Z,
            BottomZ));
    }

    const FString BoardReportPath = FPaths::Combine(EvidenceDir, TEXT("cu10-board-and-pawns-report.txt"));
    TestTrue(
        TEXT("Saved cu10-board-and-pawns-report.txt"),
        FFileHelper::SaveStringToFile(FString::Join(BoardLines, TEXT("\n")), *BoardReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));

    // 2. CU10 5-player deterministic match + disconnect + wrap-around + end-game report
    ACityGameMode* GM = NewObject<ACityGameMode>(World);
    ACityGameState* GS = NewObject<ACityGameState>(World);
    ACityHud* Hud = World->SpawnActor<ACityHud>();
    if (!TestNotNull(TEXT("GM created"), GM) || !TestNotNull(TEXT("GS created"), GS) || !TestNotNull(TEXT("Hud created"), Hud))
    {
        return false;
    }
    GM->SetOverrideGameState(GS);

    const TArray<FString> FiveNames = { TEXT("Ali"), TEXT("Ayse"), TEXT("Deniz"), TEXT("Ece"), TEXT("Mert") };
    TestTrue(TEXT("Start 5-player match"), GM->StartMatchWithPlayers(FiveNames, 500, 12));

    // Tur 1: P0 -> tile 3 (Liman Yolu, 60), buys
    TestTrue(TEXT("P0 roll (1,2)"), GM->HandleRollDiceRequest(0, 1, 2));
    TestTrue(TEXT("P0 buy tile 3"), GM->HandlePurchaseDecision(0, true));
    // Tur 2: P1 -> tile 3, pays 12 rent to P0 (452 / 488)
    TestTrue(TEXT("P1 roll (1,2)"), GM->HandleRollDiceRequest(1, 1, 2));
    // Tur 3: P2 -> tile 5, buys
    TestTrue(TEXT("P2 roll (2,3)"), GM->HandleRollDiceRequest(2, 2, 3));
    if (GS->PendingOffer.bVisible)
    {
        TestTrue(TEXT("P2 buy tile 5"), GM->HandlePurchaseDecision(2, true));
    }
    // Tur 4: P3 -> tile 3, pays 12 rent to P0
    TestTrue(TEXT("P3 roll (1,2)"), GM->HandleRollDiceRequest(3, 1, 2));
    // Non-host disconnect P4
    TestTrue(TEXT("P4 non-host disconnects"), GM->HandlePlayerDisconnect(4, false));
    // Tur 5: P0 wraps 39 -> 0 -> 1 (+200 PassStartBonus)
    TestTrue(TEXT("P0 move to 39 for wrap test"), GM->SetPlayerTileIndexForTest(0, 39));
    TestTrue(TEXT("P0 wrap roll (1,1)"), GM->HandleRollDiceRequest(0, 1, 1));
    if (GS->PendingOffer.bVisible)
    {
        TestTrue(TEXT("P0 pass tile 1"), GM->HandlePurchaseDecision(0, false));
    }

    // Complete remaining turns deterministically until MaxRoundsReached (12 turns).
    int32 Safety = 0;
    while (GS->MatchPhase == ECityMatchPhase::InGame && Safety < 30)
    {
        const int32 Active = GS->ActivePlayerId;
        if (!GM->HandleRollDiceRequest(Active, 1, 1))
        {
            break;
        }
        if (GS->PendingOffer.bVisible)
        {
            GM->HandlePurchaseDecision(Active, false);
        }
        ++Safety;
    }

    Hud->ApplyEndGameSnapshot(GS->EndReason, GS->PlayerSummaries);

    TArray<FString> EndLines;
    EndLines.Add(GS->ExportTurnLogReport());
    EndLines.Add(TEXT(""));
    EndLines.Add(TEXT("--- ACityHud EndGame Ekrani Siralamasi ---"));
    EndLines.Add(FString::Printf(
        TEXT("EndScreenVisible=%d | WinnerPlayerId=%d | Banner=%s"),
        Hud->IsEndScreenVisible() ? 1 : 0,
        Hud->GetWinnerPlayerId(),
        *Hud->GetBannerMessage()));
    const TArray<FCityPlayerSummary> Standings = Hud->GetSortedStandings();
    for (int32 RankIdx = 0; RankIdx < Standings.Num(); ++RankIdx)
    {
        const FCityPlayerSummary& S = Standings[RankIdx];
        EndLines.Add(FString::Printf(
            TEXT("#%d P%d [%s] | Nakit=%d | MulkDegeri=%d | NetDeger=%lld | Iflas=%d | Kopuk=%d"),
            RankIdx + 1,
            S.PlayerId,
            *S.DisplayName,
            S.Balance,
            S.PropertyValue,
            static_cast<long long>(S.NetWorth),
            S.bBankrupt ? 1 : 0,
            S.bDisconnected ? 1 : 0));
    }

    const FString MatchReportPath = FPaths::Combine(EvidenceDir, TEXT("cu10-5player-endgame-log.txt"));
    TestTrue(
        TEXT("Saved cu10-5player-endgame-log.txt"),
        FFileHelper::SaveStringToFile(FString::Join(EndLines, TEXT("\n")), *MatchReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesImportWorldTourCitiesToolTest,
    "CityGamesTools.ImportWorldTourCities",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesImportWorldTourCitiesToolTest::RunTest(const FString&)
{
    const FString SourceDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art"), TEXT("WorldTour"), TEXT("Cities"));
    const FString DestContentPath = TEXT("/Game/Art/WorldTour/Cities");
    const TArray<FString> AssetNames = {
        TEXT("SM_City_19_Istanbul"),
        TEXT("SM_City_32_Paris"),
        TEXT("SM_City_34_Londra")
    };

    TArray<UAssetImportTask*> Tasks;
    for (const FString& AssetName : AssetNames)
    {
        const FString FbxPath = FPaths::Combine(SourceDir, AssetName + TEXT(".fbx"));
        if (!TestTrue(*FString::Printf(TEXT("FBX exists: %s"), *FbxPath), FPaths::FileExists(FbxPath)))
        {
            return false;
        }

        UAssetImportTask* Task = NewObject<UAssetImportTask>();
        Task->Filename = FbxPath;
        Task->DestinationPath = DestContentPath;
        Task->DestinationName = AssetName;
        Task->bAutomated = true;
        Task->bReplaceExisting = true;
        Task->bReplaceExistingSettings = true;
        Task->bSave = true;

        UFbxImportUI* ImportUI = NewObject<UFbxImportUI>();
        ImportUI->bAutomatedImportShouldDetectType = false;
        ImportUI->MeshTypeToImport = FBXIT_StaticMesh;
        ImportUI->bImportMesh = true;
        ImportUI->bImportMaterials = true;
        ImportUI->bImportTextures = false;
        ImportUI->bImportAnimations = false;
        ImportUI->bImportAsSkeletal = false;
        if (ImportUI->StaticMeshImportData)
        {
            ImportUI->StaticMeshImportData->bCombineMeshes = true;
            ImportUI->StaticMeshImportData->bAutoGenerateCollision = false;
            ImportUI->StaticMeshImportData->bConvertScene = true;
            ImportUI->StaticMeshImportData->bConvertSceneUnit = true;
            ImportUI->StaticMeshImportData->ImportUniformScale = 1.0f;
            ImportUI->StaticMeshImportData->bTransformVertexToAbsolute = true;
        }
        Task->Options = ImportUI;
        Tasks.Add(Task);
    }

    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    AssetTools.ImportAssetTasks(Tasks);

    for (const FString& AssetName : AssetNames)
    {
        const FString ObjectPath = FString::Printf(TEXT("%s/%s.%s"), *DestContentPath, *AssetName, *AssetName);
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath);
        if (!TestNotNull(*FString::Printf(TEXT("Imported StaticMesh loads: %s"), *ObjectPath), Mesh))
        {
            return false;
        }

        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Size = Bounds.BoxExtent * 2.0;
        const int32 NumTris = Mesh->GetNumTriangles(0);
        const int32 NumMats = Mesh->GetStaticMaterials().Num();
        UE_LOG(LogTemp, Log, TEXT("[IMPORTED_UE] %s | Tris=%d | Mats=%d | SizeCm=(%.1f, %.1f, %.1f) | Origin=(%.1f, %.1f, %.1f)"),
            *AssetName, NumTris, NumMats, Size.X, Size.Y, Size.Z, Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z);

        TestTrue(*FString::Printf(TEXT("%s has triangles > 0"), *AssetName), NumTris > 0);
        TestTrue(*FString::Printf(TEXT("%s has materials > 0"), *AssetName), NumMats > 0);
    }

    const bool bSavedDirty = FEditorFileUtils::SaveDirtyPackages(/*bPromptUserToSave=*/false, /*bSaveMapPackages=*/false, /*bSaveContentPackages=*/true);
    TestTrue(TEXT("Saved imported WorldTour city packages"), bSavedDirty);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesImportWorldTourBatch2ToolTest,
    "CityGamesTools.ImportWorldTourBatch2",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesImportWorldTourBatch2ToolTest::RunTest(const FString&)
{
    struct FBatchImportSpec
    {
        const TCHAR* SubFolder;
        const TCHAR* DestPath;
        const TCHAR* AssetName;
    };

    const FBatchImportSpec Specs[] = {
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_01_Kahire") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_03_Kazablanka") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_06_BuenosAires") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_08_RioDeJaneiro") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_09_Santiago") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_11_Bangkok") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_13_Mumbai") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_14_Seul") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_16_Atina") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_18_Roma") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_21_Sidney") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_23_Auckland") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_24_Singapur") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_26_Toronto") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_27_Chicago") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_29_NewYork") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_31_Amsterdam") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_37_Dubai") },
        { TEXT("Cities"), TEXT("/Game/Art/WorldTour/Cities"), TEXT("SM_City_39_Tokyo") },
        { TEXT("Buildings"), TEXT("/Game/Art/WorldTour/Buildings"), TEXT("SM_Building_1_Ev") },
        { TEXT("Buildings"), TEXT("/Game/Art/WorldTour/Buildings"), TEXT("SM_Building_2_Apartman") },
        { TEXT("Buildings"), TEXT("/Game/Art/WorldTour/Buildings"), TEXT("SM_Building_3_Site") },
        { TEXT("Buildings"), TEXT("/Game/Art/WorldTour/Buildings"), TEXT("SM_Building_4_GokdelenDefault") },
    };

    TArray<UAssetImportTask*> Tasks;
    for (const FBatchImportSpec& Spec : Specs)
    {
        const FString FbxPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art"), TEXT("WorldTour"), Spec.SubFolder, FString(Spec.AssetName) + TEXT(".fbx"));
        if (!TestTrue(*FString::Printf(TEXT("FBX exists: %s"), *FbxPath), FPaths::FileExists(FbxPath)))
        {
            return false;
        }

        UAssetImportTask* Task = NewObject<UAssetImportTask>();
        Task->Filename = FbxPath;
        Task->DestinationPath = Spec.DestPath;
        Task->DestinationName = Spec.AssetName;
        Task->bAutomated = true;
        Task->bReplaceExisting = true;
        Task->bReplaceExistingSettings = true;
        Task->bSave = true;

        UFbxImportUI* ImportUI = NewObject<UFbxImportUI>();
        ImportUI->bAutomatedImportShouldDetectType = false;
        ImportUI->MeshTypeToImport = FBXIT_StaticMesh;
        ImportUI->bImportMesh = true;
        ImportUI->bImportMaterials = true;
        ImportUI->bImportTextures = false;
        ImportUI->bImportAnimations = false;
        ImportUI->bImportAsSkeletal = false;
        if (ImportUI->StaticMeshImportData)
        {
            ImportUI->StaticMeshImportData->bCombineMeshes = true;
            ImportUI->StaticMeshImportData->bAutoGenerateCollision = false;
            ImportUI->StaticMeshImportData->bConvertScene = true;
            ImportUI->StaticMeshImportData->bConvertSceneUnit = true;
            ImportUI->StaticMeshImportData->ImportUniformScale = 1.0f;
            ImportUI->StaticMeshImportData->bTransformVertexToAbsolute = true;
        }
        Task->Options = ImportUI;
        Tasks.Add(Task);
    }

    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    AssetTools.ImportAssetTasks(Tasks);

    for (const FBatchImportSpec& Spec : Specs)
    {
        const FString ObjectPath = FString::Printf(TEXT("%s/%s.%s"), Spec.DestPath, Spec.AssetName, Spec.AssetName);
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath);
        if (!TestNotNull(*FString::Printf(TEXT("Imported StaticMesh loads: %s"), *ObjectPath), Mesh))
        {
            return false;
        }
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Size = Bounds.BoxExtent * 2.0;
        const int32 NumTris = Mesh->GetNumTriangles(0);
        const int32 NumMats = Mesh->GetStaticMaterials().Num();
        UE_LOG(LogTemp, Log, TEXT("[IMPORTED_WT2] %s | Tris=%d | Mats=%d | SizeCm=(%.1f, %.1f, %.1f)"),
            Spec.AssetName, NumTris, NumMats, Size.X, Size.Y, Size.Z);
        TestTrue(*FString::Printf(TEXT("%s has triangles > 0"), Spec.AssetName), NumTris > 0);
        TestTrue(*FString::Printf(TEXT("%s has materials > 0"), Spec.AssetName), NumMats > 0);
    }

    const bool bSavedDirty = FEditorFileUtils::SaveDirtyPackages(/*bPromptUserToSave=*/false, /*bSaveMapPackages=*/false, /*bSaveContentPackages=*/true);
    TestTrue(TEXT("Saved imported WorldTour batch 2 packages"), bSavedDirty);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCityGamesImportEuropeCitiesToolTest,
    "CityGamesTools.ImportEuropeCities",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCityGamesImportEuropeCitiesToolTest::RunTest(const FString&)
{
    const FString SourceDir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art"), TEXT("Europe"), TEXT("Cities"));
    const FString DestPath = TEXT("/Game/Art/Europe/Cities");
    const TArray<FString> AssetNames = {
        TEXT("SM_EU_01_Belgrad"),
        TEXT("SM_EU_03_Sofya"),
        TEXT("SM_EU_06_Varsova"),
        TEXT("SM_EU_08_Budapeste"),
        TEXT("SM_EU_09_Prag"),
        TEXT("SM_EU_11_Lizbon"),
        TEXT("SM_EU_13_Barselona"),
        TEXT("SM_EU_14_Madrid"),
        TEXT("SM_EU_18_Milano"),
        TEXT("SM_EU_21_Kopenhag"),
        TEXT("SM_EU_23_Stockholm"),
        TEXT("SM_EU_24_Oslo"),
        TEXT("SM_EU_26_Viyana"),
        TEXT("SM_EU_27_Munih"),
        TEXT("SM_EU_29_Berlin"),
        TEXT("SM_EU_31_Bruksel"),
        TEXT("SM_EU_37_Zurih"),
    };

    TArray<UAssetImportTask*> Tasks;
    for (const FString& AssetName : AssetNames)
    {
        const FString FbxPath = FPaths::Combine(SourceDir, AssetName + TEXT(".fbx"));
        if (!TestTrue(*FString::Printf(TEXT("EU FBX exists: %s"), *FbxPath), FPaths::FileExists(FbxPath)))
        {
            return false;
        }

        UAssetImportTask* Task = NewObject<UAssetImportTask>();
        Task->Filename = FbxPath;
        Task->DestinationPath = DestPath;
        Task->DestinationName = AssetName;
        Task->bAutomated = true;
        Task->bReplaceExisting = true;
        Task->bReplaceExistingSettings = true;
        Task->bSave = true;

        UFbxImportUI* ImportUI = NewObject<UFbxImportUI>();
        ImportUI->bAutomatedImportShouldDetectType = false;
        ImportUI->MeshTypeToImport = FBXIT_StaticMesh;
        ImportUI->bImportMesh = true;
        ImportUI->bImportMaterials = true;
        ImportUI->bImportTextures = false;
        ImportUI->bImportAnimations = false;
        ImportUI->bImportAsSkeletal = false;
        if (ImportUI->StaticMeshImportData)
        {
            ImportUI->StaticMeshImportData->bCombineMeshes = true;
            ImportUI->StaticMeshImportData->bAutoGenerateCollision = false;
            ImportUI->StaticMeshImportData->bConvertScene = true;
            ImportUI->StaticMeshImportData->bConvertSceneUnit = true;
            ImportUI->StaticMeshImportData->ImportUniformScale = 1.0f;
            ImportUI->StaticMeshImportData->bTransformVertexToAbsolute = true;
        }
        Task->Options = ImportUI;
        Tasks.Add(Task);
    }

    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    AssetTools.ImportAssetTasks(Tasks);

    for (const FString& AssetName : AssetNames)
    {
        const FString ObjectPath = FString::Printf(TEXT("%s/%s.%s"), *DestPath, *AssetName, *AssetName);
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *ObjectPath);
        if (!TestNotNull(*FString::Printf(TEXT("Imported EU StaticMesh loads: %s"), *ObjectPath), Mesh))
        {
            return false;
        }
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Size = Bounds.BoxExtent * 2.0;
        const int32 NumTris = Mesh->GetNumTriangles(0);
        const int32 NumMats = Mesh->GetStaticMaterials().Num();
        UE_LOG(LogTemp, Log, TEXT("[IMPORTED_EU] %s | Tris=%d | Mats=%d | SizeCm=(%.1f, %.1f, %.1f)"),
            *AssetName, NumTris, NumMats, Size.X, Size.Y, Size.Z);
        TestTrue(*FString::Printf(TEXT("%s has triangles > 0"), *AssetName), NumTris > 0);
        TestTrue(*FString::Printf(TEXT("%s has materials > 0"), *AssetName), NumMats > 0);
    }

    const bool bSavedDirty = FEditorFileUtils::SaveDirtyPackages(/*bPromptUserToSave=*/false, /*bSaveMapPackages=*/false, /*bSaveContentPackages=*/true);
    TestTrue(TEXT("Saved imported Europe city packages"), bSavedDirty);
    return true;
}

#endif
