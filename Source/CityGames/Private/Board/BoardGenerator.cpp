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

    struct FWorldTourCitySpec
    {
        int32 TileIndex;
        const TCHAR* LabelText;
        const TCHAR* MeshPath;
    };

    const FWorldTourCitySpec GWorldTourCitySpecs[22] = {
        {  1, TEXT("KAHİRE"),          TEXT("/Game/Art/WorldTour/Cities/SM_City_01_Kahire.SM_City_01_Kahire") },
        {  3, TEXT("KAZABLANKA"),      TEXT("/Game/Art/WorldTour/Cities/SM_City_03_Kazablanka.SM_City_03_Kazablanka") },
        {  6, TEXT("BUENOS AIRES"),    TEXT("/Game/Art/WorldTour/Cities/SM_City_06_BuenosAires.SM_City_06_BuenosAires") },
        {  8, TEXT("RIO"),             TEXT("/Game/Art/WorldTour/Cities/SM_City_08_RioDeJaneiro.SM_City_08_RioDeJaneiro") },
        {  9, TEXT("SANTIAGO"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_09_Santiago.SM_City_09_Santiago") },
        { 11, TEXT("BANGKOK"),         TEXT("/Game/Art/WorldTour/Cities/SM_City_11_Bangkok.SM_City_11_Bangkok") },
        { 13, TEXT("MUMBAI"),          TEXT("/Game/Art/WorldTour/Cities/SM_City_13_Mumbai.SM_City_13_Mumbai") },
        { 14, TEXT("SEUL"),            TEXT("/Game/Art/WorldTour/Cities/SM_City_14_Seul.SM_City_14_Seul") },
        { 16, TEXT("ATİNA"),           TEXT("/Game/Art/WorldTour/Cities/SM_City_16_Atina.SM_City_16_Atina") },
        { 18, TEXT("ROMA"),            TEXT("/Game/Art/WorldTour/Cities/SM_City_18_Roma.SM_City_18_Roma") },
        { 19, TEXT("İSTANBUL"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_19_Istanbul.SM_City_19_Istanbul") },
        { 21, TEXT("SİDNEY"),          TEXT("/Game/Art/WorldTour/Cities/SM_City_21_Sidney.SM_City_21_Sidney") },
        { 23, TEXT("AUCKLAND"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_23_Auckland.SM_City_23_Auckland") },
        { 24, TEXT("SİNGAPUR"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_24_Singapur.SM_City_24_Singapur") },
        { 26, TEXT("TORONTO"),         TEXT("/Game/Art/WorldTour/Cities/SM_City_26_Toronto.SM_City_26_Toronto") },
        { 27, TEXT("CHICAGO"),         TEXT("/Game/Art/WorldTour/Cities/SM_City_27_Chicago.SM_City_27_Chicago") },
        { 29, TEXT("NEW YORK"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_29_NewYork.SM_City_29_NewYork") },
        { 31, TEXT("AMSTERDAM"),       TEXT("/Game/Art/WorldTour/Cities/SM_City_31_Amsterdam.SM_City_31_Amsterdam") },
        { 32, TEXT("PARIS"),           TEXT("/Game/Art/WorldTour/Cities/SM_City_32_Paris.SM_City_32_Paris") },
        { 34, TEXT("LONDRA"),          TEXT("/Game/Art/WorldTour/Cities/SM_City_34_Londra.SM_City_34_Londra") },
        { 37, TEXT("DUBAI"),           TEXT("/Game/Art/WorldTour/Cities/SM_City_37_Dubai.SM_City_37_Dubai") },
        { 39, TEXT("TOKYO"),           TEXT("/Game/Art/WorldTour/Cities/SM_City_39_Tokyo.SM_City_39_Tokyo") },
    };

    const TCHAR* GBuildingTierPaths[4] = {
        TEXT("/Game/Art/WorldTour/Buildings/SM_Building_1_Ev.SM_Building_1_Ev"),
        TEXT("/Game/Art/WorldTour/Buildings/SM_Building_2_Apartman.SM_Building_2_Apartman"),
        TEXT("/Game/Art/WorldTour/Buildings/SM_Building_3_Site.SM_Building_3_Site"),
        TEXT("/Game/Art/WorldTour/Buildings/SM_Building_4_GokdelenDefault.SM_Building_4_GokdelenDefault"),
    };

    static ConstructorHelpers::FObjectFinder<UStaticMesh> LondraFinder(LondraMeshPath);
    if (LondraFinder.Succeeded())
    {
        CachedCityMeshLondra = LondraFinder.Object;
    }

    // Populate cooking-safe references for all 22 World Tour cities + 4 shared building tiers.
    if (CachedCityMeshIstanbul) CachedWorldTourCityMeshes.Add(19, CachedCityMeshIstanbul);
    if (CachedCityMeshParis)    CachedWorldTourCityMeshes.Add(32, CachedCityMeshParis);
    if (CachedCityMeshLondra)   CachedWorldTourCityMeshes.Add(34, CachedCityMeshLondra);

    auto RegisterCityMesh = [this](int32 TileIdx, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(Path);
        if (Finder.Succeeded())
        {
            CachedWorldTourCityMeshes.Add(TileIdx, Finder.Object);
        }
    };
    RegisterCityMesh( 1, GWorldTourCitySpecs[ 0].MeshPath);
    RegisterCityMesh( 3, GWorldTourCitySpecs[ 1].MeshPath);
    RegisterCityMesh( 6, GWorldTourCitySpecs[ 2].MeshPath);
    RegisterCityMesh( 8, GWorldTourCitySpecs[ 3].MeshPath);
    RegisterCityMesh( 9, GWorldTourCitySpecs[ 4].MeshPath);
    RegisterCityMesh(11, GWorldTourCitySpecs[ 5].MeshPath);
    RegisterCityMesh(13, GWorldTourCitySpecs[ 6].MeshPath);
    RegisterCityMesh(14, GWorldTourCitySpecs[ 7].MeshPath);
    RegisterCityMesh(16, GWorldTourCitySpecs[ 8].MeshPath);
    RegisterCityMesh(18, GWorldTourCitySpecs[ 9].MeshPath);
    RegisterCityMesh(21, GWorldTourCitySpecs[11].MeshPath);
    RegisterCityMesh(23, GWorldTourCitySpecs[12].MeshPath);
    RegisterCityMesh(24, GWorldTourCitySpecs[13].MeshPath);
    RegisterCityMesh(26, GWorldTourCitySpecs[14].MeshPath);
    RegisterCityMesh(27, GWorldTourCitySpecs[15].MeshPath);
    RegisterCityMesh(29, GWorldTourCitySpecs[16].MeshPath);
    RegisterCityMesh(31, GWorldTourCitySpecs[17].MeshPath);
    RegisterCityMesh(37, GWorldTourCitySpecs[20].MeshPath);
    RegisterCityMesh(39, GWorldTourCitySpecs[21].MeshPath);

    for (int32 TierIdx = 0; TierIdx < 4; ++TierIdx)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> BldFinder(GBuildingTierPaths[TierIdx]);
        if (BldFinder.Succeeded())
        {
            CachedBuildingTierMeshes.Add(TierIdx + 1, BldFinder.Object);
        }
    }

    auto RegisterEuropeMesh = [this](int32 TileIdx, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(Path);
        if (Finder.Succeeded())
        {
            CachedEuropeCityMeshes.Add(TileIdx, Finder.Object);
        }
    };
    RegisterEuropeMesh( 1, TEXT("/Game/Art/Europe/Cities/SM_EU_01_Belgrad.SM_EU_01_Belgrad"));
    RegisterEuropeMesh( 3, TEXT("/Game/Art/Europe/Cities/SM_EU_03_Sofya.SM_EU_03_Sofya"));
    RegisterEuropeMesh( 6, TEXT("/Game/Art/Europe/Cities/SM_EU_06_Varsova.SM_EU_06_Varsova"));
    RegisterEuropeMesh( 8, TEXT("/Game/Art/Europe/Cities/SM_EU_08_Budapeste.SM_EU_08_Budapeste"));
    RegisterEuropeMesh( 9, TEXT("/Game/Art/Europe/Cities/SM_EU_09_Prag.SM_EU_09_Prag"));
    RegisterEuropeMesh(11, TEXT("/Game/Art/Europe/Cities/SM_EU_11_Lizbon.SM_EU_11_Lizbon"));
    RegisterEuropeMesh(13, TEXT("/Game/Art/Europe/Cities/SM_EU_13_Barselona.SM_EU_13_Barselona"));
    RegisterEuropeMesh(14, TEXT("/Game/Art/Europe/Cities/SM_EU_14_Madrid.SM_EU_14_Madrid"));
    RegisterEuropeMesh(18, TEXT("/Game/Art/Europe/Cities/SM_EU_18_Milano.SM_EU_18_Milano"));
    RegisterEuropeMesh(21, TEXT("/Game/Art/Europe/Cities/SM_EU_21_Kopenhag.SM_EU_21_Kopenhag"));
    RegisterEuropeMesh(23, TEXT("/Game/Art/Europe/Cities/SM_EU_23_Stockholm.SM_EU_23_Stockholm"));
    RegisterEuropeMesh(24, TEXT("/Game/Art/Europe/Cities/SM_EU_24_Oslo.SM_EU_24_Oslo"));
    RegisterEuropeMesh(26, TEXT("/Game/Art/Europe/Cities/SM_EU_26_Viyana.SM_EU_26_Viyana"));
    RegisterEuropeMesh(27, TEXT("/Game/Art/Europe/Cities/SM_EU_27_Munih.SM_EU_27_Munih"));
    RegisterEuropeMesh(29, TEXT("/Game/Art/Europe/Cities/SM_EU_29_Berlin.SM_EU_29_Berlin"));
    RegisterEuropeMesh(31, TEXT("/Game/Art/Europe/Cities/SM_EU_31_Bruksel.SM_EU_31_Bruksel"));
    RegisterEuropeMesh(37, TEXT("/Game/Art/Europe/Cities/SM_EU_37_Zurih.SM_EU_37_Zurih"));
    // 5 shared European cities reused from WorldTour asset folder.
    if (UStaticMesh* Atina = CachedWorldTourCityMeshes.FindRef(16).Get())     CachedEuropeCityMeshes.Add(16, Atina);
    if (UStaticMesh* Roma = CachedWorldTourCityMeshes.FindRef(18).Get())      CachedEuropeCityMeshes.Add(19, Roma);
    if (UStaticMesh* Amsterdam = CachedWorldTourCityMeshes.FindRef(31).Get()) CachedEuropeCityMeshes.Add(32, Amsterdam);
    if (UStaticMesh* Paris = CachedWorldTourCityMeshes.FindRef(32).Get())     CachedEuropeCityMeshes.Add(34, Paris);
    if (UStaticMesh* Londra = CachedWorldTourCityMeshes.FindRef(34).Get())    CachedEuropeCityMeshes.Add(39, Londra);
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
    const double FiniteBaseMargin = FMath::IsFinite(SafeMarginRatio) ? FMath::Clamp(SafeMarginRatio, 0.0, 0.85) : 0.14;
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.CameraPitchDeg = CameraPitchDeg;
    Config.VerticalFovDeg = VerticalFovDeg;
    Config.SafeMarginRatio = FiniteBaseMargin;
    Config.AspectRatio = ViewportAspect;

    if (static_cast<double>(ViewportWidth) <= 0.90 * static_cast<double>(ViewportHeight))
    {
        // Keep the full 40-tile board inside the unobstructed middle band between top/bottom HUD panels.
        const double MaxNdc = FMath::Min(1.0 - FiniteBaseMargin, 0.52 / FMath::Max(ViewportAspect, 0.1));
        Config.SafeMarginRatio = FMath::Clamp(FMath::Max(FiniteBaseMargin, 1.0 - MaxNdc), 0.0, 0.85);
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

void ABoardGenerator::SetUseEuropeThemeLandmarks(bool bInUseEuropeTheme)
{
    SetBoardTheme(bInUseEuropeTheme ? ECityBoardTheme::Europe : ECityBoardTheme::WorldTour);
}

void ABoardGenerator::RebuildCityLandmarks()
{
    if (!(TileSize > 0.0) || !std::isfinite(TileSize) || !(TileHeight > 0.0) || !std::isfinite(TileHeight))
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
        const TCHAR* MeshPath;
    };

    const FCityLandmarkSpec WorldTourSpecs[22] = {
        {  1, TEXT("KAHİRE"),       TEXT("/Game/Art/WorldTour/Cities/SM_City_01_Kahire.SM_City_01_Kahire") },
        {  3, TEXT("KAZABLANKA"),   TEXT("/Game/Art/WorldTour/Cities/SM_City_03_Kazablanka.SM_City_03_Kazablanka") },
        {  6, TEXT("BUENOS AIRES"), TEXT("/Game/Art/WorldTour/Cities/SM_City_06_BuenosAires.SM_City_06_BuenosAires") },
        {  8, TEXT("RIO"),          TEXT("/Game/Art/WorldTour/Cities/SM_City_08_RioDeJaneiro.SM_City_08_RioDeJaneiro") },
        {  9, TEXT("SANTIAGO"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_09_Santiago.SM_City_09_Santiago") },
        { 11, TEXT("BANGKOK"),      TEXT("/Game/Art/WorldTour/Cities/SM_City_11_Bangkok.SM_City_11_Bangkok") },
        { 13, TEXT("MUMBAI"),       TEXT("/Game/Art/WorldTour/Cities/SM_City_13_Mumbai.SM_City_13_Mumbai") },
        { 14, TEXT("SEUL"),         TEXT("/Game/Art/WorldTour/Cities/SM_City_14_Seul.SM_City_14_Seul") },
        { 16, TEXT("ATİNA"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_16_Atina.SM_City_16_Atina") },
        { 18, TEXT("ROMA"),         TEXT("/Game/Art/WorldTour/Cities/SM_City_18_Roma.SM_City_18_Roma") },
        { 19, TEXT("İSTANBUL"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_19_Istanbul.SM_City_19_Istanbul") },
        { 21, TEXT("SİDNEY"),       TEXT("/Game/Art/WorldTour/Cities/SM_City_21_Sidney.SM_City_21_Sidney") },
        { 23, TEXT("AUCKLAND"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_23_Auckland.SM_City_23_Auckland") },
        { 24, TEXT("SİNGAPUR"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_24_Singapur.SM_City_24_Singapur") },
        { 26, TEXT("TORONTO"),      TEXT("/Game/Art/WorldTour/Cities/SM_City_26_Toronto.SM_City_26_Toronto") },
        { 27, TEXT("CHICAGO"),      TEXT("/Game/Art/WorldTour/Cities/SM_City_27_Chicago.SM_City_27_Chicago") },
        { 29, TEXT("NEW YORK"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_29_NewYork.SM_City_29_NewYork") },
        { 31, TEXT("AMSTERDAM"),    TEXT("/Game/Art/WorldTour/Cities/SM_City_31_Amsterdam.SM_City_31_Amsterdam") },
        { 32, TEXT("PARIS"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_32_Paris.SM_City_32_Paris") },
        { 34, TEXT("LONDRA"),       TEXT("/Game/Art/WorldTour/Cities/SM_City_34_Londra.SM_City_34_Londra") },
        { 37, TEXT("DUBAI"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_37_Dubai.SM_City_37_Dubai") },
        { 39, TEXT("TOKYO"),        TEXT("/Game/Art/WorldTour/Cities/SM_City_39_Tokyo.SM_City_39_Tokyo") },
    };

    const FCityLandmarkSpec EuropeSpecs[22] = {
        {  1, TEXT("BELGRAD"),   TEXT("/Game/Art/Europe/Cities/SM_EU_01_Belgrad.SM_EU_01_Belgrad") },
        {  3, TEXT("SOFYA"),     TEXT("/Game/Art/Europe/Cities/SM_EU_03_Sofya.SM_EU_03_Sofya") },
        {  6, TEXT("VARŞOVA"),   TEXT("/Game/Art/Europe/Cities/SM_EU_06_Varsova.SM_EU_06_Varsova") },
        {  8, TEXT("BUDAPEŞTE"), TEXT("/Game/Art/Europe/Cities/SM_EU_08_Budapeste.SM_EU_08_Budapeste") },
        {  9, TEXT("PRAG"),      TEXT("/Game/Art/Europe/Cities/SM_EU_09_Prag.SM_EU_09_Prag") },
        { 11, TEXT("LİZBON"),    TEXT("/Game/Art/Europe/Cities/SM_EU_11_Lizbon.SM_EU_11_Lizbon") },
        { 13, TEXT("BARSELONA"), TEXT("/Game/Art/Europe/Cities/SM_EU_13_Barselona.SM_EU_13_Barselona") },
        { 14, TEXT("MADRİD"),    TEXT("/Game/Art/Europe/Cities/SM_EU_14_Madrid.SM_EU_14_Madrid") },
        { 16, TEXT("ATİNA"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_16_Atina.SM_City_16_Atina") },
        { 18, TEXT("MİLANO"),    TEXT("/Game/Art/Europe/Cities/SM_EU_18_Milano.SM_EU_18_Milano") },
        { 19, TEXT("ROMA"),      TEXT("/Game/Art/WorldTour/Cities/SM_City_18_Roma.SM_City_18_Roma") },
        { 21, TEXT("KOPENHAG"),  TEXT("/Game/Art/Europe/Cities/SM_EU_21_Kopenhag.SM_EU_21_Kopenhag") },
        { 23, TEXT("STOCKHOLM"), TEXT("/Game/Art/Europe/Cities/SM_EU_23_Stockholm.SM_EU_23_Stockholm") },
        { 24, TEXT("OSLO"),      TEXT("/Game/Art/Europe/Cities/SM_EU_24_Oslo.SM_EU_24_Oslo") },
        { 26, TEXT("VİYANA"),    TEXT("/Game/Art/Europe/Cities/SM_EU_26_Viyana.SM_EU_26_Viyana") },
        { 27, TEXT("MÜNİH"),     TEXT("/Game/Art/Europe/Cities/SM_EU_27_Munih.SM_EU_27_Munih") },
        { 29, TEXT("BERLİN"),    TEXT("/Game/Art/Europe/Cities/SM_EU_29_Berlin.SM_EU_29_Berlin") },
        { 31, TEXT("BRÜKSEL"),   TEXT("/Game/Art/Europe/Cities/SM_EU_31_Bruksel.SM_EU_31_Bruksel") },
        { 32, TEXT("AMSTERDAM"), TEXT("/Game/Art/WorldTour/Cities/SM_City_31_Amsterdam.SM_City_31_Amsterdam") },
        { 34, TEXT("PARIS"),     TEXT("/Game/Art/WorldTour/Cities/SM_City_32_Paris.SM_City_32_Paris") },
        { 37, TEXT("ZÜRİH"),     TEXT("/Game/Art/Europe/Cities/SM_EU_37_Zurih.SM_EU_37_Zurih") },
        { 39, TEXT("LONDRA"),    TEXT("/Game/Art/WorldTour/Cities/SM_City_34_Londra.SM_City_34_Londra") },
    };

    const FCityLandmarkSpec* Specs = IsUsingEuropeThemeLandmarks() ? EuropeSpecs : WorldTourSpecs;
    TMap<int32, TObjectPtr<UStaticMesh>>& MeshCache = IsUsingEuropeThemeLandmarks() ? CachedEuropeCityMeshes : CachedWorldTourCityMeshes;
    TSet<int32>& AttemptedSet = IsUsingEuropeThemeLandmarks() ? AttemptedEuropeCityFallbacks : AttemptedCityMeshFallbacks;

    const double ScaleRatio = 0.86 * (TileSize / 200.0);
    const double LandmarkOffset = 0.305 * TileSize;
    TSet<int32> ActiveTiles;

    for (int32 SpecIdx = 0; SpecIdx < 22; ++SpecIdx)
    {
        const FCityLandmarkSpec& Spec = Specs[SpecIdx];
        UStaticMesh* Mesh = MeshCache.FindRef(Spec.TileIndex).Get();
        if (!Mesh && !AttemptedSet.Contains(Spec.TileIndex))
        {
            AttemptedSet.Add(Spec.TileIndex);
            Mesh = LoadObject<UStaticMesh>(nullptr, Spec.MeshPath);
            if (Mesh)
            {
                MeshCache.Add(Spec.TileIndex, Mesh);
            }
        }
        if (!Mesh)
        {
            continue;
        }

        const auto CenterOpt = CityGames::TileIndexToWorldCenter(Spec.TileIndex, Config);
        const auto GridOpt = CityGames::GetTilePosition(Spec.TileIndex);
        if (!CenterOpt.has_value() || !GridOpt.has_value())
        {
            continue;
        }

        // Determine outward rim vector and inward-facing yaw for all 4 board edges.
        double OutDirX = 0.0;
        double OutDirY = 0.0;
        float YawDeg = 0.0f;
        double LabelOffset = 0.90 * TileSize;
        if (GridOpt->Y == 0)
        {
            OutDirY = -1.0; YawDeg = 90.0f; LabelOffset = 0.72 * TileSize;
        }
        else if (GridOpt->X == 10)
        {
            OutDirX = 1.0; YawDeg = 180.0f; LabelOffset = 0.92 * TileSize;
        }
        else if (GridOpt->Y == 10)
        {
            OutDirY = 1.0; YawDeg = -90.0f; LabelOffset = 0.72 * TileSize;
        }
        else
        {
            OutDirX = -1.0; YawDeg = 0.0f; LabelOffset = 0.92 * TileSize;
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
            MeshComp->SetRelativeLocation(FVector(
                CenterOpt->X + OutDirX * LandmarkOffset,
                CenterOpt->Y + OutDirY * LandmarkOffset,
                TileHeight));
            MeshComp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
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
            LabelComp->SetWorldSize(static_cast<float>(20.0 * (TileSize / 200.0)));
            LabelComp->SetText(FText::FromString(Spec.LabelText));
            LabelComp->SetRelativeLocation(FVector(
                CenterOpt->X - OutDirX * LabelOffset,
                CenterOpt->Y - OutDirY * LabelOffset,
                TileHeight + 2.5));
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
    if (IsUsingEuropeThemeLandmarks())
    {
        return CachedEuropeCityMeshes.FindRef(TileIndex).Get();
    }
    return CachedWorldTourCityMeshes.FindRef(TileIndex).Get();
}

void ABoardGenerator::SetBoardTheme(ECityBoardTheme NewTheme)
{
    if (CurrentTheme == NewTheme)
    {
        return;
    }
    const bool bWasUsingEuropeLandmarks = IsUsingEuropeThemeLandmarks();
    CurrentTheme = NewTheme;
    if (bWasUsingEuropeLandmarks != IsUsingEuropeThemeLandmarks())
    {
        RebuildCityLandmarks();
    }
    for (const auto& Pair : TileBuildingTiers)
    {
        if (Pair.Value == ECityBuildingTier::Skyscraper)
        {
            UpdateTileBuildingVisual(Pair.Key, Pair.Value);
        }
    }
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
    UStaticMesh* BuildingMesh = LandmarkMesh ? LandmarkMesh : CachedBuildingTierMeshes.FindRef(static_cast<int32>(NewTier)).Get();
    UStaticMesh* ChosenMesh = BuildingMesh ? BuildingMesh : CachedCubeMesh.Get();
    if (!ChosenMesh)
    {
        ChosenMesh = LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    }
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

    if (BuildingMesh)
    {
        const double ScaleRatio = 0.85 * (TileSize / 200.0);
        const float YawDeg = (DirX > 0.0) ? 180.0f : ((DirX < 0.0) ? 0.0f : ((DirY > 0.0) ? -90.0f : 90.0f));
        Comp->SetRelativeLocation(FVector(CenterOpt->X + DirX * RimOffset, CenterOpt->Y + DirY * RimOffset, TileHeight));
        Comp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
        Comp->SetRelativeScale3D(FVector(ScaleRatio));
        Comp->EmptyOverrideMaterials();
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(!LandmarkMesh);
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
