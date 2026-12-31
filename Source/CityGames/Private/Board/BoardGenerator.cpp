#include "Board/BoardGenerator.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Pawn/CityPawn.h"
#include "UObject/ConstructorHelpers.h"

#include "CityBoardView.h"
#include "CityPawnVisual.h"

namespace
{
    constexpr double BasicCubeSizeCm = 100.0;
    constexpr double TileVisualInsetScale = 0.98;
    const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
    const TCHAR* BasicMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
    const TCHAR* IstanbulMeshPath = TEXT("/Game/Art/WorldTour/Cities/SM_City_19_Istanbul.SM_City_19_Istanbul");
    const TCHAR* ParisMeshPath = TEXT("/Game/Art/WorldTour/Cities/SM_City_32_Paris.SM_City_32_Paris");
    const TCHAR* LondraMeshPath = TEXT("/Game/Art/WorldTour/Cities/SM_City_34_Londra.SM_City_34_Londra");

    UMaterialInstanceDynamic* EnsureDynamicMaterial(
        UObject* Outer,
        TObjectPtr<UMaterialInstanceDynamic>& Slot,
        UMaterialInterface* BaseShapeMat,
        const CityGames::FColorRgb& Color)
    {
        if (!Slot && BaseShapeMat)
        {
            Slot = UMaterialInstanceDynamic::Create(BaseShapeMat, Outer);
        }

        if (Slot)
        {
            Slot->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color.R, Color.G, Color.B));
        }

        return Slot.Get();
    }
}

ABoardGenerator::ABoardGenerator()
{
    PrimaryActorTick.bCanEverTick = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    BaseMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMeshComponent"));
    BaseMeshComponent->SetupAttachment(SceneRoot);
    BaseMeshComponent->SetMobility(EComponentMobility::Movable);

    NormalTilesISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("NormalTilesISM"));
    NormalTilesISM->SetupAttachment(SceneRoot);
    NormalTilesISM->SetMobility(EComponentMobility::Movable);

    CornerTilesISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CornerTilesISM"));
    CornerTilesISM->SetupAttachment(SceneRoot);
    CornerTilesISM->SetMobility(EComponentMobility::Movable);

    StartCornerISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("StartCornerISM"));
    StartCornerISM->SetupAttachment(SceneRoot);
    StartCornerISM->SetMobility(EComponentMobility::Movable);

    TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
    TopDownCamera->SetupAttachment(SceneRoot);

    KeyLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("KeyLight"));
    KeyLight->SetupAttachment(SceneRoot);
    KeyLight->SetMobility(EComponentMobility::Movable);
    KeyLight->SetForwardShadingPriority(1);

    FillLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("FillLight"));
    FillLight->SetupAttachment(SceneRoot);
    FillLight->SetMobility(EComponentMobility::Movable);

    BounceFillLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("BounceFillLight"));
    BounceFillLight->SetupAttachment(SceneRoot);
    BounceFillLight->SetMobility(EComponentMobility::Movable);
    BounceFillLight->SetCastShadows(false);
    BounceFillLight->SetForwardShadingPriority(0);
    BounceFillLight->SetLightColor(FLinearColor(0.84f, 0.90f, 1.0f));
    BounceFillLight->SetIntensity(1.65f);

    auto InitCornerLabel = [this](const TCHAR* Name, const FColor& TextColor) -> TObjectPtr<UTextRenderComponent>
    {
        UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(Name);
        Label->SetupAttachment(SceneRoot);
        Label->SetMobility(EComponentMobility::Movable);
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetVerticalAlignment(EVRTA_TextCenter);
        Label->SetWorldSize(50.0f);
        Label->SetTextRenderColor(TextColor);
        Label->SetRelativeRotation(FRotator(90.0, 90.0, 0.0));
        return Label;
    };

    CornerLabel0 = InitCornerLabel(TEXT("CornerLabel0"), FColor::White);
    CornerLabel10 = InitCornerLabel(TEXT("CornerLabel10"), FColor(20, 24, 30));
    CornerLabel20 = InitCornerLabel(TEXT("CornerLabel20"), FColor(20, 24, 30));
    CornerLabel30 = InitCornerLabel(TEXT("CornerLabel30"), FColor(20, 24, 30));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(CubeMeshPath);
    if (CubeMeshFinder.Succeeded())
    {
        CachedCubeMesh = CubeMeshFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(BasicMaterialPath);
    if (BaseMatFinder.Succeeded())
    {
        CachedBaseShapeMaterial = BaseMatFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> IstanbulFinder(IstanbulMeshPath);
    if (IstanbulFinder.Succeeded())
    {
        CachedCityMeshIstanbul = IstanbulFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ParisFinder(ParisMeshPath);
    if (ParisFinder.Succeeded())
    {
        CachedCityMeshParis = ParisFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> LondraFinder(LondraMeshPath);
    if (LondraFinder.Succeeded())
    {
        CachedCityMeshLondra = LondraFinder.Object;
    }
}

void ABoardGenerator::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RebuildBoard();
}

void ABoardGenerator::BeginPlay()
{
    Super::BeginPlay();
    RebuildBoard();
}

void ABoardGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearTileBuildingsAndMarkers();
    ClearCityLandmarks();
    ClearVisualPawns();
    Super::EndPlay(EndPlayReason);
}

void ABoardGenerator::Destroyed()
{
    ClearTileBuildingsAndMarkers();
    ClearCityLandmarks();
    ClearVisualPawns();
    Super::Destroyed();
}

void ABoardGenerator::RebuildBoard()
{
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = SafeMarginRatio;
    Config.AspectRatio = AspectRatio;

    if (!(BaseThickness > 0.0) || !std::isfinite(BaseThickness))
    {
        // Intentionally preserves the existing 40 tile instances on invalid input (Issue #15).
        UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::RebuildBoard skipped: invalid BaseThickness."));
        return;
    }

    const std::vector<CityGames::FTileVisualTransform> Layout = CityGames::BuildBoardVisualLayout(Config);
    if (Layout.empty())
    {
        UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::RebuildBoard skipped: invalid board layout config."));
        return;
    }

    if (NormalTilesISM)
    {
        NormalTilesISM->ClearInstances();
    }
    if (CornerTilesISM)
    {
        CornerTilesISM->ClearInstances();
    }
    if (StartCornerISM)
    {
        StartCornerISM->ClearInstances();
    }

    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);

    UMaterialInstanceDynamic* BaseDynMat = EnsureDynamicMaterial(
        this,
        BaseMaterial,
        BaseShapeMat,
        CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::Base));
    UMaterialInstanceDynamic* NormalDynMat = EnsureDynamicMaterial(
        this,
        NormalTileMaterial,
        BaseShapeMat,
        CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::NormalTile));
    UMaterialInstanceDynamic* CornerDynMat = EnsureDynamicMaterial(
        this,
        CornerTileMaterial,
        BaseShapeMat,
        CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::CornerTile));
    UMaterialInstanceDynamic* StartDynMat = EnsureDynamicMaterial(
        this,
        StartCornerMaterial,
        BaseShapeMat,
        CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::StartCorner));

    if (BaseMeshComponent)
    {
        if (CubeMesh)
        {
            BaseMeshComponent->SetStaticMesh(CubeMesh);
        }
        if (BaseDynMat)
        {
            BaseMeshComponent->SetMaterial(0, BaseDynMat);
        }

        const double BoardSpan = static_cast<double>(CityGames::GridWidth) * TileSize;
        BaseMeshComponent->SetRelativeLocation(FVector(0.0, 0.0, -BaseThickness * 0.5));
        BaseMeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
        BaseMeshComponent->SetRelativeScale3D(FVector(
            BoardSpan / BasicCubeSizeCm,
            BoardSpan / BasicCubeSizeCm,
            BaseThickness / BasicCubeSizeCm));
    }

    auto ConfigureISM = [CubeMesh](UInstancedStaticMeshComponent* ISM, UMaterialInstanceDynamic* Mat)
    {
        if (!ISM)
        {
            return;
        }
        if (CubeMesh)
        {
            ISM->SetStaticMesh(CubeMesh);
        }
        if (Mat)
        {
            ISM->SetMaterial(0, Mat);
        }
    };

    ConfigureISM(NormalTilesISM, NormalDynMat);
    ConfigureISM(CornerTilesISM, CornerDynMat);
    ConfigureISM(StartCornerISM, StartDynMat);

    const FVector TileScale(
        (TileSize * TileVisualInsetScale) / BasicCubeSizeCm,
        (TileSize * TileVisualInsetScale) / BasicCubeSizeCm,
        TileHeight / BasicCubeSizeCm);

    for (const CityGames::FTileVisualTransform& Tile : Layout)
    {
        const FVector InstanceLocation(Tile.WorldCenter.X, Tile.WorldCenter.Y, Tile.TopSurfaceZ * 0.5);
        const FTransform InstanceTransform(FRotator::ZeroRotator, InstanceLocation, TileScale);

        if (Tile.TileIndex == 0)
        {
            if (StartCornerISM)
            {
                StartCornerISM->AddInstance(InstanceTransform, /*bWorldSpace=*/false);
            }
        }
        else if (Tile.bIsCorner)
        {
            if (CornerTilesISM)
            {
                CornerTilesISM->AddInstance(InstanceTransform, /*bWorldSpace=*/false);
            }
        }
        else
        {
            if (NormalTilesISM)
            {
                NormalTilesISM->AddInstance(InstanceTransform, /*bWorldSpace=*/false);
            }
        }
    }

    if (TopDownCamera)
    {
        LastCameraViewportWidth = 0;
        LastCameraViewportHeight = 0;
        const CityGames::FCameraFrameSetup Frame = CityGames::ComputeTopDownCameraFrame(Config);
        if (Frame.VerticalFovDeg > 0.0 && Frame.VerticalFovDeg < 180.0 && Config.AspectRatio > 0.0)
        {
            const FVector CamLocation(Frame.Location.X, Frame.Location.Y, Frame.Location.Z);
            const FRotator CamRotation(-Frame.PitchDeg, -90.0, 0.0);

            TopDownCamera->SetRelativeLocation(CamLocation);
            TopDownCamera->SetRelativeRotation(CamRotation);

            const double HalfVFovRad = FMath::DegreesToRadians(Frame.VerticalFovDeg * 0.5);
            const double TanHalfHFov = FMath::Tan(HalfVFovRad) * Config.AspectRatio;
            const double HorizontalFovDeg = FMath::RadiansToDegrees(2.0 * FMath::Atan(TanHalfHFov));
            TopDownCamera->SetFieldOfView(static_cast<float>(FMath::Clamp(HorizontalFovDeg, 5.0, 170.0)));
            TopDownCamera->SetAspectRatio(static_cast<float>(Config.AspectRatio));
            TopDownCamera->SetConstraintAspectRatio(false);
        }
    }

    const CityGames::FLightingPreset Lighting = CityGames::GetDefaultBoardLighting();
    if (KeyLight)
    {
        KeyLight->SetRelativeRotation(FRotator(-Lighting.KeyLightPitchDeg, Lighting.KeyLightYawDeg, 0.0));
        KeyLight->SetIntensity(static_cast<float>(Lighting.KeyIntensity));
        KeyLight->SetCastShadows(Lighting.bSoftShadows);
    }

    if (FillLight)
    {
        FillLight->SetIntensity(static_cast<float>(Lighting.FillIntensity));
    }

    if (BounceFillLight)
    {
        BounceFillLight->SetRelativeRotation(FRotator(-34.0, Lighting.KeyLightYawDeg + 180.0, 0.0));
        BounceFillLight->SetIntensity(1.65f);
        BounceFillLight->SetCastShadows(false);
    }

    auto UpdateCornerLabel = [&Config](UTextRenderComponent* Label, int32 TileIndex, const TCHAR* Text)
    {
        if (!Label)
        {
            return;
        }
        if (const auto Center = CityGames::TileIndexToWorldCenter(TileIndex, Config); Center.has_value())
        {
            Label->SetRelativeLocation(FVector(Center->X, Center->Y, Config.TileHeight + 3.0));
            Label->SetText(FText::FromString(Text));
            Label->SetRelativeRotation(FRotator(90.0, 90.0, 0.0));
        }
    };

    UpdateCornerLabel(CornerLabel0, 0, TEXT("0 START"));
    UpdateCornerLabel(CornerLabel10, 10, TEXT("10"));
    UpdateCornerLabel(CornerLabel20, 20, TEXT("20"));
    UpdateCornerLabel(CornerLabel30, 30, TEXT("30"));

    RebuildCityLandmarks();

    UE_LOG(LogTemp, Log, TEXT("ABoardGenerator rebuilt: %d normal tiles, %d corners, %d city landmarks."),
        GetNormalTileInstanceCount(),
        GetCornerTileInstanceCount(),
        GetCityLandmarkCount());

    if (VisualPawns.Num() > 0)
    {
        if (bHasShowcasePawns)
        {
            SpawnShowcasePawns(bShowcaseFiveOnSameTile);
        }
        else if (LastSyncedSummaries.Num() > 0)
        {
            SyncVisualPawnsFromSummaries(LastSyncedSummaries);
        }
        else
        {
            for (auto& Pair : VisualPawns)
            {
                if (Pair.Value && IsValid(Pair.Value))
                {
                    Pair.Value->PlaceOnBoardTile(this, Pair.Value->CurrentTileIndex, 0, 1);
                }
            }
        }
    }
}

int32 ABoardGenerator::GetNormalTileInstanceCount() const
{
    return NormalTilesISM ? NormalTilesISM->GetInstanceCount() : 0;
}

int32 ABoardGenerator::GetCornerTileInstanceCount() const
{
    const int32 CornerCount = CornerTilesISM ? CornerTilesISM->GetInstanceCount() : 0;
    const int32 StartCount = StartCornerISM ? StartCornerISM->GetInstanceCount() : 0;
    return CornerCount + StartCount;
}

bool ABoardGenerator::GetTileWorldCenter(int32 TileIndex, FVector& OutWorldLocation) const
{
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = SafeMarginRatio;
    Config.AspectRatio = AspectRatio;

    const auto Center = CityGames::TileIndexToWorldCenter(TileIndex, Config);
    if (!Center.has_value())
    {
        return false;
    }

    OutWorldLocation = GetActorTransform().TransformPosition(FVector(Center->X, Center->Y, Center->Z));
    return true;
}

bool ABoardGenerator::AreAllFortyTilesAndFourCornersFramed(double InAspectRatio) const
{
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = SafeMarginRatio;
    Config.AspectRatio = (InAspectRatio > 0.0) ? InAspectRatio : AspectRatio;

    const CityGames::FCameraFrameSetup Frame = CityGames::ComputeTopDownCameraFrame(Config);
    return Frame.bAllFortyTilesVisible && Frame.bAllFourCornersVisible;
}

FVector ABoardGenerator::GetRecommendedCameraWorldLocation() const
{
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = SafeMarginRatio;
    Config.AspectRatio = AspectRatio;

    const CityGames::FCameraFrameSetup Frame = CityGames::ComputeTopDownCameraFrame(Config);
    return GetActorTransform().TransformPosition(FVector(Frame.Location.X, Frame.Location.Y, Frame.Location.Z));
}

void ABoardGenerator::UpdateCameraForViewport(int32 ViewportWidth, int32 ViewportHeight)
{
    if (!TopDownCamera || ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return;
    }

    if (ViewportWidth == LastCameraViewportWidth && ViewportHeight == LastCameraViewportHeight)
    {
        return;
    }

    const double ViewportAspect = static_cast<double>(ViewportWidth) / static_cast<double>(ViewportHeight);
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = SafeMarginRatio;
    Config.AspectRatio = ViewportAspect;

    if (static_cast<double>(ViewportWidth) <= 0.90 * static_cast<double>(ViewportHeight))
    {
        // Keep the full 40-tile board inside the unobstructed middle band between top/bottom HUD panels.
        const double MaxNdc = FMath::Min(1.0 - Config.SafeMarginRatio, 0.52 / FMath::Max(ViewportAspect, 0.1));
        Config.SafeMarginRatio = FMath::Clamp(1.0 - MaxNdc, Config.SafeMarginRatio, 0.85);
    }

    const CityGames::FCameraFrameSetup Frame = CityGames::ComputeTopDownCameraFrame(Config);
    if (Frame.VerticalFovDeg > 0.0 && Frame.VerticalFovDeg < 180.0 && Config.AspectRatio > 0.0)
    {
        TopDownCamera->SetRelativeLocation(FVector(Frame.Location.X, Frame.Location.Y, Frame.Location.Z));
        TopDownCamera->SetRelativeRotation(FRotator(-Frame.PitchDeg, -90.0, 0.0));

        const double HalfVFovRad = FMath::DegreesToRadians(Frame.VerticalFovDeg * 0.5);
        const double TanHalfHFov = FMath::Tan(HalfVFovRad) * Config.AspectRatio;
        const double HorizontalFovDeg = FMath::RadiansToDegrees(2.0 * FMath::Atan(TanHalfHFov));
        TopDownCamera->SetFieldOfView(static_cast<float>(FMath::Clamp(HorizontalFovDeg, 5.0, 170.0)));
        TopDownCamera->SetAspectRatio(static_cast<float>(Config.AspectRatio));
        TopDownCamera->SetConstraintAspectRatio(false);

        LastCameraViewportWidth = ViewportWidth;
        LastCameraViewportHeight = ViewportHeight;
    }
}

void ABoardGenerator::ClearVisualPawns()
{
    for (auto& Pair : VisualPawns)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->Destroy();
        }
    }
    VisualPawns.Empty();
    LastSyncedSummaries.Empty();
    bHasShowcasePawns = false;
}

void ABoardGenerator::ClearCityLandmarks()
{
    for (auto& Pair : CityLandmarkComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->DestroyComponent();
        }
    }
    CityLandmarkComponents.Empty();

    for (auto& Pair : CityLabelComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->DestroyComponent();
        }
    }
    CityLabelComponents.Empty();
}

void ABoardGenerator::RebuildCityLandmarks()
{
    if (!(TileSize > 0.0) || !std::isfinite(TileSize) || !std::isfinite(TileHeight))
    {
        ClearCityLandmarks();
        return;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.AspectRatio = AspectRatio;

    struct FCityLandmarkSpec
    {
        int32 TileIndex;
        const TCHAR* LabelText;
        TObjectPtr<UStaticMesh>& CachedMesh;
        const TCHAR* MeshPath;
        double SideSign;   // +1: landmark on +X (outer Edge 1), -1: landmark on -X (outer Edge 3)
        float YawDeg;      // front (+X) faces inward toward board center
    };

    FCityLandmarkSpec Specs[3] = {
        { 19, TEXT("ISTANBUL"), CachedCityMeshIstanbul, IstanbulMeshPath,  1.0, 180.0f },
        { 32, TEXT("PARIS"),    CachedCityMeshParis,    ParisMeshPath,    -1.0,   0.0f },
        { 34, TEXT("LONDRA"),   CachedCityMeshLondra,   LondraMeshPath,   -1.0,   0.0f },
    };

    const double ScaleRatio = 0.94 * (TileSize / 200.0);
    const double LandmarkOffsetX = 0.30 * TileSize;
    // Place city name just inside the board's inner rim with generous clearance so neither landmark nor center pawn occludes it.
    const double LabelOffsetX = 0.95 * TileSize;
    TSet<int32> ActiveTiles;

    for (int32 SpecIdx = 0; SpecIdx < 3; ++SpecIdx)
    {
        FCityLandmarkSpec& Spec = Specs[SpecIdx];
        UStaticMesh* Mesh = Spec.CachedMesh.Get();
        if (!Mesh && !bCityMeshFallbackAttempted[SpecIdx])
        {
            bCityMeshFallbackAttempted[SpecIdx] = true;
            Mesh = LoadObject<UStaticMesh>(nullptr, Spec.MeshPath);
            if (Mesh)
            {
                Spec.CachedMesh = Mesh;
            }
        }
        if (!Mesh)
        {
            continue;
        }

        const auto CenterOpt = CityGames::TileIndexToWorldCenter(Spec.TileIndex, Config);
        if (!CenterOpt.has_value())
        {
            continue;
        }

        ActiveTiles.Add(Spec.TileIndex);

        UStaticMeshComponent* MeshComp = nullptr;
        if (TObjectPtr<UStaticMeshComponent>* ExistingMesh = CityLandmarkComponents.Find(Spec.TileIndex))
        {
            if (*ExistingMesh && IsValid(*ExistingMesh))
            {
                MeshComp = ExistingMesh->Get();
            }
        }
        if (!MeshComp)
        {
            const FName BaseMeshName(*FString::Printf(TEXT("CityLandmark_%d"), Spec.TileIndex));
            const FName UniqueMeshName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseMeshName);
            MeshComp = NewObject<UStaticMeshComponent>(this, UniqueMeshName);
            if (MeshComp)
            {
                MeshComp->SetupAttachment(SceneRoot);
                MeshComp->SetMobility(EComponentMobility::Movable);
                MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                MeshComp->RegisterComponent();
                CityLandmarkComponents.Add(Spec.TileIndex, MeshComp);
            }
        }
        if (MeshComp)
        {
            MeshComp->SetStaticMesh(Mesh);
            MeshComp->SetRelativeLocation(FVector(CenterOpt->X + Spec.SideSign * LandmarkOffsetX, CenterOpt->Y, TileHeight));
            MeshComp->SetRelativeRotation(FRotator(0.0f, Spec.YawDeg, 0.0f));
            MeshComp->SetRelativeScale3D(FVector(ScaleRatio));
            const bool bCoveredBySkyscraper =
                (TileBuildingTiers.FindRef(Spec.TileIndex) == ECityBuildingTier::Skyscraper) &&
                TileBuildingComponents.Contains(Spec.TileIndex);
            MeshComp->SetVisibility(!bCoveredBySkyscraper);
        }

        UTextRenderComponent* LabelComp = nullptr;
        if (TObjectPtr<UTextRenderComponent>* ExistingLabel = CityLabelComponents.Find(Spec.TileIndex))
        {
            if (*ExistingLabel && IsValid(*ExistingLabel))
            {
                LabelComp = ExistingLabel->Get();
            }
        }
        if (!LabelComp)
        {
            const FName BaseLabelName(*FString::Printf(TEXT("CityLabel_%d"), Spec.TileIndex));
            const FName UniqueLabelName = MakeUniqueObjectName(this, UTextRenderComponent::StaticClass(), BaseLabelName);
            LabelComp = NewObject<UTextRenderComponent>(this, UniqueLabelName);
            if (LabelComp)
            {
                LabelComp->SetupAttachment(SceneRoot);
                LabelComp->SetMobility(EComponentMobility::Movable);
                LabelComp->SetHorizontalAlignment(EHTA_Center);
                LabelComp->SetVerticalAlignment(EVRTA_TextCenter);
                LabelComp->SetTextRenderColor(FColor(248, 250, 252));
                LabelComp->RegisterComponent();
                CityLabelComponents.Add(Spec.TileIndex, LabelComp);
            }
        }
        if (LabelComp)
        {
            LabelComp->SetWorldSize(static_cast<float>(28.0 * (TileSize / 200.0)));
            LabelComp->SetText(FText::FromString(Spec.LabelText));
            LabelComp->SetRelativeLocation(FVector(CenterOpt->X - Spec.SideSign * LabelOffsetX, CenterOpt->Y, TileHeight + 2.5));
            LabelComp->SetRelativeRotation(FRotator(90.0f, 90.0f, 0.0f));
        }
    }

    TArray<int32> StaleMeshes;
    for (const auto& Pair : CityLandmarkComponents)
    {
        if (!ActiveTiles.Contains(Pair.Key) || !Pair.Value || !IsValid(Pair.Value))
        {
            if (Pair.Value && IsValid(Pair.Value))
            {
                Pair.Value->DestroyComponent();
            }
            StaleMeshes.Add(Pair.Key);
        }
    }
    for (const int32 Key : StaleMeshes)
    {
        CityLandmarkComponents.Remove(Key);
    }

    TArray<int32> StaleLabels;
    for (const auto& Pair : CityLabelComponents)
    {
        if (!ActiveTiles.Contains(Pair.Key) || !Pair.Value || !IsValid(Pair.Value))
        {
            if (Pair.Value && IsValid(Pair.Value))
            {
                Pair.Value->DestroyComponent();
            }
            StaleLabels.Add(Pair.Key);
        }
    }
    for (const int32 Key : StaleLabels)
    {
        CityLabelComponents.Remove(Key);
    }
}

void ABoardGenerator::ClearTileBuildingsAndMarkers()
{
    for (auto& Pair : TileBuildingComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->DestroyComponent();
        }
    }
    TileBuildingComponents.Empty();
    TileBuildingMaterials.Empty();
    TileBuildingTiers.Empty();

    for (auto& Pair : CityLandmarkComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->SetVisibility(true);
        }
    }

    for (auto& Pair : TileMortgageMarkers)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->DestroyComponent();
        }
    }
    TileMortgageMarkers.Empty();
    MortgagedTiles.Empty();
}

UStaticMesh* ABoardGenerator::ResolveCityLandmarkForThemeTile(int32 TileIndex) const
{
    if (CurrentTheme == ECityBoardTheme::WorldTour)
    {
        if (TileIndex == 19) return CachedCityMeshIstanbul.Get();
        if (TileIndex == 32) return CachedCityMeshParis.Get();
        if (TileIndex == 34) return CachedCityMeshLondra.Get();
    }
    else if (CurrentTheme == ECityBoardTheme::Europe)
    {
        if (TileIndex == 34) return CachedCityMeshParis.Get();
        if (TileIndex == 39) return CachedCityMeshLondra.Get();
    }
    return nullptr;
}

void ABoardGenerator::SetBoardTheme(ECityBoardTheme NewTheme)
{
    if (CurrentTheme == NewTheme)
    {
        return;
    }
    CurrentTheme = NewTheme;
    RebuildCityLandmarks();
    for (const auto& Pair : TileBuildingTiers)
    {
        if (Pair.Value == ECityBuildingTier::Skyscraper)
        {
            UpdateTileBuildingVisual(Pair.Key, Pair.Value);
        }
    }
}

void ABoardGenerator::SetUseEuropeThemeLandmarks(bool bEnable)
{
    SetBoardTheme(bEnable ? ECityBoardTheme::Europe : ECityBoardTheme::WorldTour);
}

bool ABoardGenerator::IsUsingEuropeThemeLandmarks() const
{
    return CurrentTheme == ECityBoardTheme::Europe;
}

ECityBuildingTier ABoardGenerator::GetTileBuildingTier(int32 TileIndex) const
{
    if (const ECityBuildingTier* Found = TileBuildingTiers.Find(TileIndex))
    {
        return *Found;
    }
    return ECityBuildingTier::Land;
}

bool ABoardGenerator::IsTileMortgaged(int32 TileIndex) const
{
    return MortgagedTiles.Contains(TileIndex);
}

void ABoardGenerator::UpdateTileBuildingVisual(int32 TileIndex, ECityBuildingTier NewTier)
{
    TileBuildingTiers.Add(TileIndex, NewTier);
    if (NewTier == ECityBuildingTier::Land)
    {
        if (TObjectPtr<UStaticMeshComponent>* Existing = TileBuildingComponents.Find(TileIndex))
        {
            if (*Existing && IsValid(*Existing))
            {
                (*Existing)->DestroyComponent();
            }
            TileBuildingComponents.Remove(TileIndex);
        }
        TileBuildingMaterials.Remove(TileIndex);
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(true);
        }
        return;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.AspectRatio = AspectRatio;
    const auto CenterOpt = CityGames::TileIndexToWorldCenter(TileIndex, Config);
    const auto GridOpt = CityGames::GetTilePosition(TileIndex);
    if (!CenterOpt.has_value() || !GridOpt.has_value())
    {
        return;
    }

    UStaticMesh* LandmarkMesh = (NewTier == ECityBuildingTier::Skyscraper) ? ResolveCityLandmarkForThemeTile(TileIndex) : nullptr;
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UStaticMesh* ChosenMesh = LandmarkMesh ? LandmarkMesh : CubeMesh;
    if (!ChosenMesh)
    {
        return;
    }

    UStaticMeshComponent* Comp = nullptr;
    if (TObjectPtr<UStaticMeshComponent>* Existing = TileBuildingComponents.Find(TileIndex))
    {
        if (*Existing && IsValid(*Existing))
        {
            Comp = Existing->Get();
        }
    }
    if (!Comp)
    {
        const FName BaseName(*FString::Printf(TEXT("TileBuilding_%d"), TileIndex));
        const FName UniqueName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName);
        Comp = NewObject<UStaticMeshComponent>(this, UniqueName);
        if (Comp)
        {
            Comp->SetupAttachment(SceneRoot);
            Comp->SetMobility(EComponentMobility::Movable);
            Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Comp->RegisterComponent();
            TileBuildingComponents.Add(TileIndex, Comp);
        }
    }
    if (!Comp)
    {
        return;
    }

    // Offset to the outer rim of the tile so the center pawn footprint (radius 22 cm) remains unobstructed.
    double DirX = 0.0;
    double DirY = 0.0;
    if (GridOpt->X == 0) DirX = -1.0;
    else if (GridOpt->X == 10) DirX = 1.0;
    if (GridOpt->Y == 0) DirY = -1.0;
    else if (GridOpt->Y == 10) DirY = 1.0;
    if (DirX == 0.0 && DirY == 0.0) DirX = 1.0;

    const double RimOffset = 0.31 * TileSize;
    Comp->SetStaticMesh(ChosenMesh);

    if (LandmarkMesh)
    {
        const double ScaleRatio = 0.85 * (TileSize / 200.0);
        const float YawDeg = (DirX > 0.0) ? 180.0f : ((DirX < 0.0) ? 0.0f : ((DirY > 0.0) ? -90.0f : 90.0f));
        Comp->SetRelativeLocation(FVector(CenterOpt->X + DirX * RimOffset, CenterOpt->Y + DirY * RimOffset, TileHeight));
        Comp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
        Comp->SetRelativeScale3D(FVector(ScaleRatio));
        Comp->EmptyOverrideMaterials();
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(false);
        }
    }
    else
    {
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(true);
        }
        double SizeXY = 0.24 * (TileSize / 200.0);
        double HeightZ = 0.28 * (TileSize / 200.0);
        FLinearColor TierColor(0.18f, 0.72f, 0.36f); // House: emerald
        if (NewTier == ECityBuildingTier::Apartment)
        {
            SizeXY = 0.32 * (TileSize / 200.0);
            HeightZ = 0.50 * (TileSize / 200.0);
            TierColor = FLinearColor(0.22f, 0.52f, 0.88f); // Apartment: cobalt
        }
        else if (NewTier == ECityBuildingTier::Complex)
        {
            SizeXY = 0.40 * (TileSize / 200.0);
            HeightZ = 0.72 * (TileSize / 200.0);
            TierColor = FLinearColor(0.84f, 0.46f, 0.18f); // Complex: amber
        }
        else if (NewTier == ECityBuildingTier::Skyscraper)
        {
            SizeXY = 0.42 * (TileSize / 200.0);
            HeightZ = 1.05 * (TileSize / 200.0);
            TierColor = FLinearColor(0.92f, 0.78f, 0.28f); // Fallback skyscraper: gold
        }

        const double HalfHeightCm = HeightZ * BasicCubeSizeCm * 0.5;
        Comp->SetRelativeLocation(FVector(CenterOpt->X + DirX * RimOffset, CenterOpt->Y + DirY * RimOffset, TileHeight + HalfHeightCm));
        Comp->SetRelativeRotation(FRotator::ZeroRotator);
        Comp->SetRelativeScale3D(FVector(SizeXY, SizeXY, HeightZ));

        if (UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath))
        {
            TObjectPtr<UMaterialInstanceDynamic>& Slot = TileBuildingMaterials.FindOrAdd(TileIndex);
            if (!Slot)
            {
                Slot = UMaterialInstanceDynamic::Create(BaseShapeMat, this);
            }
            if (Slot)
            {
                Slot->SetVectorParameterValue(TEXT("Color"), TierColor);
                Comp->SetMaterial(0, Slot);
            }
        }
    }
}

void ABoardGenerator::UpdateTileMortgageVisual(int32 TileIndex, bool bMortgaged)
{
    if (!bMortgaged)
    {
        MortgagedTiles.Remove(TileIndex);
        if (TObjectPtr<UStaticMeshComponent>* Existing = TileMortgageMarkers.Find(TileIndex))
        {
            if (*Existing && IsValid(*Existing))
            {
                (*Existing)->DestroyComponent();
            }
            TileMortgageMarkers.Remove(TileIndex);
        }
        return;
    }

    MortgagedTiles.Add(TileIndex);
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.AspectRatio = AspectRatio;
    const auto CenterOpt = CityGames::TileIndexToWorldCenter(TileIndex, Config);
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    if (!CenterOpt.has_value() || !CubeMesh)
    {
        return;
    }

    UStaticMeshComponent* Marker = nullptr;
    if (TObjectPtr<UStaticMeshComponent>* Existing = TileMortgageMarkers.Find(TileIndex))
    {
        if (*Existing && IsValid(*Existing))
        {
            Marker = Existing->Get();
        }
    }
    if (!Marker)
    {
        const FName BaseName(*FString::Printf(TEXT("MortgageMarker_%d"), TileIndex));
        const FName UniqueName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName);
        Marker = NewObject<UStaticMeshComponent>(this, UniqueName);
        if (Marker)
        {
            Marker->SetupAttachment(SceneRoot);
            Marker->SetMobility(EComponentMobility::Movable);
            Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Marker->SetStaticMesh(CubeMesh);
            if (UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath))
            {
                if (UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(BaseShapeMat, this))
                {
                    Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.36f, 0.40f));
                    Marker->SetMaterial(0, Mat);
                }
            }
            Marker->RegisterComponent();
            TileMortgageMarkers.Add(TileIndex, Marker);
        }
    }
    if (Marker)
    {
        Marker->SetRelativeLocation(FVector(CenterOpt->X, CenterOpt->Y, TileHeight + 1.5));
        Marker->SetRelativeScale3D(FVector(0.86 * (TileSize / 200.0), 0.86 * (TileSize / 200.0), 0.02));
    }
}

void ABoardGenerator::ApplyMonopolyVisualEvents(const TArray<FCityMonopolyVisualEvent>& Events)
{
    for (const FCityMonopolyVisualEvent& Ev : Events)
    {
        if (Ev.Kind == ECityMonopolyVisualEventKind::MatchStarted)
        {
            ClearTileBuildingsAndMarkers();
            LastDrawnCardId = -1;
            LastProcessedVisualEventSeq = Ev.Seq;
            continue;
        }

        if (Ev.Seq > 0 && Ev.Seq <= LastProcessedVisualEventSeq)
        {
            continue;
        }
        if (Ev.Seq > LastProcessedVisualEventSeq)
        {
            LastProcessedVisualEventSeq = Ev.Seq;
        }

        switch (Ev.Kind)
        {
        case ECityMonopolyVisualEventKind::BuildingConstructed:
            UpdateTileBuildingVisual(Ev.TileIndex, Ev.NewTier);
            break;
        case ECityMonopolyVisualEventKind::BuildingDestroyed:
            UpdateTileBuildingVisual(Ev.TileIndex, Ev.NewTier);
            break;
        case ECityMonopolyVisualEventKind::PropertyMortgaged:
            UpdateTileMortgageVisual(Ev.TileIndex, true);
            break;
        case ECityMonopolyVisualEventKind::PropertyUnmortgaged:
        case ECityMonopolyVisualEventKind::PropertySoldToBank:
            UpdateTileMortgageVisual(Ev.TileIndex, false);
            if (Ev.Kind == ECityMonopolyVisualEventKind::PropertySoldToBank)
            {
                UpdateTileBuildingVisual(Ev.TileIndex, ECityBuildingTier::Land);
            }
            break;
        case ECityMonopolyVisualEventKind::CardDrawn:
            LastDrawnCardId = Ev.CardId;
            UE_LOG(LogTemp, Log, TEXT("ABoardGenerator CardDrawn id=%d msg=%s"), Ev.CardId, *Ev.Message);
            break;
        case ECityMonopolyVisualEventKind::PawnMoved:
        case ECityMonopolyVisualEventKind::PlayerJailed:
            if (TObjectPtr<ACityPawn>* PawnPtr = VisualPawns.Find(Ev.PrimaryPlayerId); PawnPtr && *PawnPtr && IsValid(*PawnPtr))
            {
                (*PawnPtr)->PlaceOnBoardTile(this, Ev.TileIndex, 0, 1);
            }
            break;
        default:
            break;
        }
    }
}

void ABoardGenerator::SyncVisualPawnsFromSummaries(const TArray<FCityPlayerSummary>& Summaries)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Include disconnected players so a departure in-game never recolors the survivors.
    std::vector<int> Roster;
    for (const FCityPlayerSummary& Summary : Summaries)
    {
        if (Summary.PlayerId >= 0)
        {
            Roster.push_back(Summary.PlayerId);
        }
    }
    const auto Owners = CityGames::AssignPawnProfiles(MoveTemp(Roster));
    if (!Owners)
    {
        UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::SyncVisualPawnsFromSummaries skipped: AssignPawnProfiles failed (roster=%d)."), static_cast<int32>(Summaries.Num()));
        return;
    }
    TMap<int32, int32> ProfileById;
    for (int32 Index = 0; Index < CityGames::MaxPawnPlayers; ++Index)
    {
        const int32 Id = (*Owners)[static_cast<std::size_t>(Index)];
        if (Id >= 0)
        {
            ProfileById.Add(Id, Index);
        }
    }

    LastSyncedSummaries = Summaries;
    bHasShowcasePawns = false;

    TSet<int32> ActivePlayerIds;
    TMap<int32, TArray<int32>> PlayersByTile;

    for (const FCityPlayerSummary& Summary : Summaries)
    {
        if (Summary.bDisconnected || Summary.PlayerId < 0)
        {
            continue;
        }
        FVector ValidCenter = FVector::ZeroVector;
        if (!GetTileWorldCenter(Summary.TileIndex, ValidCenter))
        {
            UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::SyncVisualPawnsFromSummaries skipped player %d: invalid TileIndex %d."), Summary.PlayerId, Summary.TileIndex);
            continue;
        }
        ActivePlayerIds.Add(Summary.PlayerId);
        PlayersByTile.FindOrAdd(Summary.TileIndex).Add(Summary.PlayerId);
    }

    // Remove pawns for players that disconnected or are no longer listed.
    TArray<int32> ToRemove;
    for (const auto& Pair : VisualPawns)
    {
        if (!ActivePlayerIds.Contains(Pair.Key) || !IsValid(Pair.Value))
        {
            ToRemove.Add(Pair.Key);
        }
    }
    for (const int32 Id : ToRemove)
    {
        if (TObjectPtr<ACityPawn>* Existing = VisualPawns.Find(Id))
        {
            if (*Existing && IsValid(*Existing))
            {
                (*Existing)->Destroy();
            }
        }
        VisualPawns.Remove(Id);
    }

    // Spawn and deterministically place active pawns per tile.
    for (auto& Group : PlayersByTile)
    {
        const int32 TileIndex = Group.Key;
        TArray<int32>& Occupants = Group.Value;
        Occupants.Sort();
        const int32 TotalOnTile = Occupants.Num();

        for (int32 SlotIdx = 0; SlotIdx < TotalOnTile; ++SlotIdx)
        {
            const int32 PlayerId = Occupants[SlotIdx];
            ACityPawn* Pawn = nullptr;
            bool bNewlySpawned = false;
            if (TObjectPtr<ACityPawn>* Existing = VisualPawns.Find(PlayerId))
            {
                Pawn = Existing->Get();
            }
            if (!Pawn || !IsValid(Pawn))
            {
                FActorSpawnParameters SpawnParams;
                SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                Pawn = World->SpawnActor<ACityPawn>(GetActorLocation(), GetActorRotation(), SpawnParams);
                if (!Pawn)
                {
                    continue;
                }
                bNewlySpawned = true;
            }

            const int32 ProfileId = ProfileById.FindChecked(PlayerId);
            const bool bNeedsProfile = bNewlySpawned || Pawn->PlayerId != PlayerId || Pawn->GetVisualProfileId() != ProfileId;
            if ((bNeedsProfile && !Pawn->ConfigureForRosterPlayer(PlayerId, ProfileId)) ||
                !Pawn->PlaceOnBoardTile(this, TileIndex, SlotIdx, TotalOnTile))
            {
                UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::SyncVisualPawnsFromSummaries failed to place player %d on tile %d."), PlayerId, TileIndex);
                Pawn->Destroy();
                if (!bNewlySpawned)
                {
                    VisualPawns.Remove(PlayerId);
                }
                continue;
            }

            if (bNewlySpawned)
            {
                VisualPawns.Add(PlayerId, Pawn);
            }
        }
    }
}

void ABoardGenerator::SpawnShowcasePawns(bool bFiveOnSameTile)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ClearVisualPawns();
    bHasShowcasePawns = true;
    bShowcaseFiveOnSameTile = bFiveOnSameTile;

    auto SpawnOne = [this, World](int32 PlayerId, int32 TileIndex, int32 SlotInTile, int32 TotalOnTile)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ACityPawn* Pawn = World->SpawnActor<ACityPawn>(GetActorLocation(), GetActorRotation(), SpawnParams);
        if (!Pawn)
        {
            return;
        }
        Pawn->ConfigureForPlayer(PlayerId);
        Pawn->PlaceOnBoardTile(this, TileIndex, SlotInTile, TotalOnTile);
        VisualPawns.Add(PlayerId, Pawn);
    };

    if (bFiveOnSameTile)
    {
        for (int32 Id = 0; Id < 5; ++Id)
        {
            SpawnOne(Id, 10, Id, 5);
        }
    }
    else
    {
        const int32 CornerTiles[4] = { 0, 1, 10, 39 };
        for (int32 Id = 0; Id < 4; ++Id)
        {
            SpawnOne(Id, CornerTiles[Id], 0, 1);
        }
    }
}
