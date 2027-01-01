#include "Board/BoardGenerator.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Pawn/CityPawn.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

#include "CityAnimationEffects.h"
#include "CityBoardView.h"
#include "CityPawnVisual.h"
#include "CityTileData.h"

namespace
{
    constexpr double BasicCubeSizeCm = 100.0;
    constexpr double TileVisualInsetScale = 0.98;
    const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
    const TCHAR* BasicMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
    const TCHAR* MatBoardBasePath = TEXT("/Game/Art/Materials/M_Board_Base.M_Board_Base");
    const TCHAR* MatBoardRimPath = TEXT("/Game/Art/Materials/M_Board_Rim.M_Board_Rim");
    const TCHAR* MatBoardTileNormalPath = TEXT("/Game/Art/Materials/M_Board_TileNormal.M_Board_TileNormal");
    const TCHAR* MatBoardTileCornerPath = TEXT("/Game/Art/Materials/M_Board_TileCorner.M_Board_TileCorner");
    const TCHAR* MatBoardTileStartPath = TEXT("/Game/Art/Materials/M_Board_TileStart.M_Board_TileStart");
    const TCHAR* MatBoardStudioFloorPath = TEXT("/Game/Art/Materials/M_Board_StudioFloor.M_Board_StudioFloor");
    const TCHAR* MatBoardDiePath = TEXT("/Game/Art/Materials/M_Board_Die.M_Board_Die");
    const TCHAR* MatBoardPawnPath = TEXT("/Game/Art/Materials/M_Board_Pawn.M_Board_Pawn");

    FLinearColor HexToLinear(std::uint32_t Hex)
    {
        const uint8 R = static_cast<uint8>((Hex >> 16) & 0xFFu);
        const uint8 G = static_cast<uint8>((Hex >> 8) & 0xFFu);
        const uint8 B = static_cast<uint8>(Hex & 0xFFu);
        return FLinearColor::FromSRGBColor(FColor(R, G, B, 255));
    }

    FString FormatSpecialTileLabel(const CityGames::FBoardTileSurfaceSpec& Spec)
    {
        switch (Spec.IconKind)
        {
        case CityGames::EBoardTileIconKind::Airport:   return FString::Printf(TEXT("HAVALIMANI\n$%d"), Spec.DisplayPrice);
        case CityGames::EBoardTileIconKind::Beach:     return FString::Printf(TEXT("PLAJ\n$%d"), Spec.DisplayPrice);
        case CityGames::EBoardTileIconKind::Chance:    return TEXT("SANS ?");
        case CityGames::EBoardTileIconKind::Community: return TEXT("TOPLULUK");
        case CityGames::EBoardTileIconKind::IncomeTax: return FString::Printf(TEXT("GELIR VERGI\n$%d"), Spec.DisplayPrice);
        case CityGames::EBoardTileIconKind::LuxuryTax: return FString::Printf(TEXT("LUKS VERGI\n$%d"), Spec.DisplayPrice);
        default:                                       return FString(UTF8_TO_TCHAR(std::string(Spec.ShortTitle).c_str()));
        }
    }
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
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    BaseMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMeshComponent"));
    BaseMeshComponent->SetupAttachment(SceneRoot);
    BaseMeshComponent->SetMobility(EComponentMobility::Movable);

    BoardRimTrim = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardRimTrim"));
    BoardRimTrim->SetupAttachment(SceneRoot);
    BoardRimTrim->SetMobility(EComponentMobility::Movable);
    BoardRimTrim->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    StudioFloorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StudioFloorMesh"));
    StudioFloorMesh->SetupAttachment(SceneRoot);
    StudioFloorMesh->SetMobility(EComponentMobility::Movable);
    StudioFloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StudioFloorMesh->SetCastShadow(false);

    auto InitStudioWall = [this](const TCHAR* Name) -> TObjectPtr<UStaticMeshComponent>
    {
        UStaticMeshComponent* Wall = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Wall->SetupAttachment(SceneRoot);
        Wall->SetMobility(EComponentMobility::Movable);
        Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wall->SetCastShadow(false);
        return Wall;
    };
    StudioBackdropWallN = InitStudioWall(TEXT("StudioBackdropWallN"));
    StudioBackdropWallS = InitStudioWall(TEXT("StudioBackdropWallS"));
    StudioBackdropWallE = InitStudioWall(TEXT("StudioBackdropWallE"));
    StudioBackdropWallW = InitStudioWall(TEXT("StudioBackdropWallW"));

    auto InitCenterMesh = [this](const TCHAR* Name, bool bCastShadow) -> TObjectPtr<UStaticMeshComponent>
    {
        UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Comp->SetupAttachment(SceneRoot);
        Comp->SetMobility(EComponentMobility::Movable);
        Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Comp->SetCastShadow(bCastShadow);
        return Comp;
    };
    CenterTrimMesh = InitCenterMesh(TEXT("CenterTrimMesh"), false);
    CenterInlayMesh = InitCenterMesh(TEXT("CenterInlayMesh"), false);
    CenterChanceDeckMesh = InitCenterMesh(TEXT("CenterChanceDeckMesh"), true);
    CenterCommunityDeckMesh = InitCenterMesh(TEXT("CenterCommunityDeckMesh"), true);

    auto InitCenterText = [this](const TCHAR* Name, float WorldSz, const FColor& TextCol) -> TObjectPtr<UTextRenderComponent>
    {
        UTextRenderComponent* Txt = CreateDefaultSubobject<UTextRenderComponent>(Name);
        Txt->SetupAttachment(SceneRoot);
        Txt->SetMobility(EComponentMobility::Movable);
        Txt->SetHorizontalAlignment(EHTA_Center);
        Txt->SetVerticalAlignment(EVRTA_TextCenter);
        Txt->SetWorldSize(WorldSz);
        Txt->SetTextRenderColor(TextCol);
        Txt->SetRelativeRotation(FRotator(90.0, 135.0, 0.0));
        return Txt;
    };
    CenterLogoLabel = InitCenterText(TEXT("CenterLogoLabel"), 118.0f, FColor(248, 208, 88));
    CenterSubtitleLabel = InitCenterText(TEXT("CenterSubtitleLabel"), 44.0f, FColor(228, 238, 246));
    CenterChanceLabel = InitCenterText(TEXT("CenterChanceLabel"), 44.0f, FColor(255, 244, 214));
    CenterCommunityLabel = InitCenterText(TEXT("CenterCommunityLabel"), 36.0f, FColor(232, 242, 255));

    CenterEmblemQuad = InitCenterMesh(TEXT("CenterEmblemQuad"), false);
    CenterEmblemQuad->SetVisibility(false);
    CenterChanceTopQuad = InitCenterMesh(TEXT("CenterChanceTopQuad"), false);
    CenterChanceTopQuad->SetVisibility(false);
    CenterCommunityTopQuad = InitCenterMesh(TEXT("CenterCommunityTopQuad"), false);
    CenterCommunityTopQuad->SetVisibility(false);

    TileHoverRingMesh = InitCenterMesh(TEXT("TileHoverRingMesh"), false);
    TileHoverRingMesh->SetVisibility(false);
    TileSelectedRingMesh = InitCenterMesh(TEXT("TileSelectedRingMesh"), false);
    TileSelectedRingMesh->SetVisibility(false);

    DiceRoot1 = CreateDefaultSubobject<USceneComponent>(TEXT("DiceRoot1"));
    DiceRoot1->SetupAttachment(SceneRoot);
    DiceRoot1->SetMobility(EComponentMobility::Movable);
    DieMesh1 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DieMesh1"));
    DieMesh1->SetupAttachment(DiceRoot1);
    DieMesh1->SetMobility(EComponentMobility::Movable);
    DieMesh1->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DiceRoot1->SetVisibility(false, true);

    DiceRoot2 = CreateDefaultSubobject<USceneComponent>(TEXT("DiceRoot2"));
    DiceRoot2->SetupAttachment(SceneRoot);
    DiceRoot2->SetMobility(EComponentMobility::Movable);
    DieMesh2 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DieMesh2"));
    DieMesh2->SetupAttachment(DiceRoot2);
    DieMesh2->SetMobility(EComponentMobility::Movable);
    DieMesh2->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DiceRoot2->SetVisibility(false, true);

    auto MakeDiceVfxDisc = [this](const TCHAR* Name) -> TObjectPtr<UStaticMeshComponent>
    {
        UStaticMeshComponent* Disc = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Disc->SetupAttachment(SceneRoot);
        Disc->SetMobility(EComponentMobility::Movable);
        Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Disc->SetCastShadow(false);
        Disc->SetVisibility(false);
        return Disc;
    };
    DieShadow1 = MakeDiceVfxDisc(TEXT("DieShadow1"));
    DieShadow2 = MakeDiceVfxDisc(TEXT("DieShadow2"));
    DiceImpactRing1 = MakeDiceVfxDisc(TEXT("DiceImpactRing1"));
    DiceImpactRing2 = MakeDiceVfxDisc(TEXT("DiceImpactRing2"));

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
    BounceFillLight->SetLightColor(FLinearColor(0.82f, 0.90f, 1.0f));
    BounceFillLight->SetIntensity(0.75f);

    KeyLight->SetLightColor(FLinearColor(1.0f, 0.95f, 0.86f));
    FillLight->SetLightColor(FLinearColor(0.72f, 0.84f, 1.0f));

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

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereMeshFinder.Succeeded())
    {
        CachedSphereMesh = SphereMeshFinder.Object;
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

    auto RegisterBoardProp = [this](CityGames::EBoardTileIconKind Kind, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(Path);
        if (Finder.Succeeded())
        {
            CachedBoardPropMeshes.Add(static_cast<int32>(Kind), Finder.Object);
        }
    };
    RegisterBoardProp(CityGames::EBoardTileIconKind::Start,       TEXT("/Game/Art/BoardProps/SM_Prop_StartArrow.SM_Prop_StartArrow"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::Airport,     TEXT("/Game/Art/BoardProps/SM_Prop_Airport.SM_Prop_Airport"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::Beach,       TEXT("/Game/Art/BoardProps/SM_Prop_Beach.SM_Prop_Beach"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::Chance,      TEXT("/Game/Art/BoardProps/SM_Prop_Chance.SM_Prop_Chance"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::Community,   TEXT("/Game/Art/BoardProps/SM_Prop_CommunityChest.SM_Prop_CommunityChest"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::IncomeTax,   TEXT("/Game/Art/BoardProps/SM_Prop_Tax.SM_Prop_Tax"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::LuxuryTax,   TEXT("/Game/Art/BoardProps/SM_Prop_Tax.SM_Prop_Tax"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::Jail,        TEXT("/Game/Art/BoardProps/SM_Prop_Jail.SM_Prop_Jail"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::FreeParking, TEXT("/Game/Art/BoardProps/SM_Prop_FreeParking.SM_Prop_FreeParking"));
    RegisterBoardProp(CityGames::EBoardTileIconKind::GoToJail,    TEXT("/Game/Art/BoardProps/SM_Prop_GoToJail.SM_Prop_GoToJail"));

    auto RegisterTileIconMat = [this](CityGames::EBoardTileIconKind Kind, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Finder(Path);
        if (Finder.Succeeded())
        {
            CachedTileIconMaterials.Add(static_cast<int32>(Kind), Finder.Object);
        }
    };
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Start,       TEXT("/Game/Art/BoardProps/M_TileIcon_Start.M_TileIcon_Start"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Jail,        TEXT("/Game/Art/BoardProps/M_TileIcon_Jail.M_TileIcon_Jail"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::FreeParking, TEXT("/Game/Art/BoardProps/M_TileIcon_FreeParking.M_TileIcon_FreeParking"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::GoToJail,    TEXT("/Game/Art/BoardProps/M_TileIcon_GoToJail.M_TileIcon_GoToJail"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Chance,      TEXT("/Game/Art/BoardProps/M_TileIcon_Chance.M_TileIcon_Chance"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Community,   TEXT("/Game/Art/BoardProps/M_TileIcon_Community.M_TileIcon_Community"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Airport,     TEXT("/Game/Art/BoardProps/M_TileIcon_Airport.M_TileIcon_Airport"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::Beach,       TEXT("/Game/Art/BoardProps/M_TileIcon_Beach.M_TileIcon_Beach"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::IncomeTax,   TEXT("/Game/Art/BoardProps/M_TileIcon_TaxIncome.M_TileIcon_TaxIncome"));
    RegisterTileIconMat(CityGames::EBoardTileIconKind::LuxuryTax,   TEXT("/Game/Art/BoardProps/M_TileIcon_TaxLuxury.M_TileIcon_TaxLuxury"));

    // Issue #114: Cooking-safe preload of 62 crisp Turkish tile label materials (22 WT + 22 EU + 14 SP + 4 CR).
    auto RegisterMatInto = [](TMap<int32, TObjectPtr<UMaterialInterface>>& Map, int32 TileIdx, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Finder(Path);
        if (Finder.Succeeded())
        {
            Map.Add(TileIdx, Finder.Object);
        }
    };
    RegisterMatInto(CachedWorldTourLabelMats,  1, TEXT("/Game/UI/TileLabels/M_Label_WT_1.M_Label_WT_1"));
    RegisterMatInto(CachedWorldTourLabelMats,  3, TEXT("/Game/UI/TileLabels/M_Label_WT_3.M_Label_WT_3"));
    RegisterMatInto(CachedWorldTourLabelMats,  6, TEXT("/Game/UI/TileLabels/M_Label_WT_6.M_Label_WT_6"));
    RegisterMatInto(CachedWorldTourLabelMats,  8, TEXT("/Game/UI/TileLabels/M_Label_WT_8.M_Label_WT_8"));
    RegisterMatInto(CachedWorldTourLabelMats,  9, TEXT("/Game/UI/TileLabels/M_Label_WT_9.M_Label_WT_9"));
    RegisterMatInto(CachedWorldTourLabelMats, 11, TEXT("/Game/UI/TileLabels/M_Label_WT_11.M_Label_WT_11"));
    RegisterMatInto(CachedWorldTourLabelMats, 13, TEXT("/Game/UI/TileLabels/M_Label_WT_13.M_Label_WT_13"));
    RegisterMatInto(CachedWorldTourLabelMats, 14, TEXT("/Game/UI/TileLabels/M_Label_WT_14.M_Label_WT_14"));
    RegisterMatInto(CachedWorldTourLabelMats, 16, TEXT("/Game/UI/TileLabels/M_Label_WT_16.M_Label_WT_16"));
    RegisterMatInto(CachedWorldTourLabelMats, 18, TEXT("/Game/UI/TileLabels/M_Label_WT_18.M_Label_WT_18"));
    RegisterMatInto(CachedWorldTourLabelMats, 19, TEXT("/Game/UI/TileLabels/M_Label_WT_19.M_Label_WT_19"));
    RegisterMatInto(CachedWorldTourLabelMats, 21, TEXT("/Game/UI/TileLabels/M_Label_WT_21.M_Label_WT_21"));
    RegisterMatInto(CachedWorldTourLabelMats, 23, TEXT("/Game/UI/TileLabels/M_Label_WT_23.M_Label_WT_23"));
    RegisterMatInto(CachedWorldTourLabelMats, 24, TEXT("/Game/UI/TileLabels/M_Label_WT_24.M_Label_WT_24"));
    RegisterMatInto(CachedWorldTourLabelMats, 26, TEXT("/Game/UI/TileLabels/M_Label_WT_26.M_Label_WT_26"));
    RegisterMatInto(CachedWorldTourLabelMats, 27, TEXT("/Game/UI/TileLabels/M_Label_WT_27.M_Label_WT_27"));
    RegisterMatInto(CachedWorldTourLabelMats, 29, TEXT("/Game/UI/TileLabels/M_Label_WT_29.M_Label_WT_29"));
    RegisterMatInto(CachedWorldTourLabelMats, 31, TEXT("/Game/UI/TileLabels/M_Label_WT_31.M_Label_WT_31"));
    RegisterMatInto(CachedWorldTourLabelMats, 32, TEXT("/Game/UI/TileLabels/M_Label_WT_32.M_Label_WT_32"));
    RegisterMatInto(CachedWorldTourLabelMats, 34, TEXT("/Game/UI/TileLabels/M_Label_WT_34.M_Label_WT_34"));
    RegisterMatInto(CachedWorldTourLabelMats, 37, TEXT("/Game/UI/TileLabels/M_Label_WT_37.M_Label_WT_37"));
    RegisterMatInto(CachedWorldTourLabelMats, 39, TEXT("/Game/UI/TileLabels/M_Label_WT_39.M_Label_WT_39"));

    RegisterMatInto(CachedEuropeLabelMats,  1, TEXT("/Game/UI/TileLabels/M_Label_EU_1.M_Label_EU_1"));
    RegisterMatInto(CachedEuropeLabelMats,  3, TEXT("/Game/UI/TileLabels/M_Label_EU_3.M_Label_EU_3"));
    RegisterMatInto(CachedEuropeLabelMats,  6, TEXT("/Game/UI/TileLabels/M_Label_EU_6.M_Label_EU_6"));
    RegisterMatInto(CachedEuropeLabelMats,  8, TEXT("/Game/UI/TileLabels/M_Label_EU_8.M_Label_EU_8"));
    RegisterMatInto(CachedEuropeLabelMats,  9, TEXT("/Game/UI/TileLabels/M_Label_EU_9.M_Label_EU_9"));
    RegisterMatInto(CachedEuropeLabelMats, 11, TEXT("/Game/UI/TileLabels/M_Label_EU_11.M_Label_EU_11"));
    RegisterMatInto(CachedEuropeLabelMats, 13, TEXT("/Game/UI/TileLabels/M_Label_EU_13.M_Label_EU_13"));
    RegisterMatInto(CachedEuropeLabelMats, 14, TEXT("/Game/UI/TileLabels/M_Label_EU_14.M_Label_EU_14"));
    RegisterMatInto(CachedEuropeLabelMats, 16, TEXT("/Game/UI/TileLabels/M_Label_EU_16.M_Label_EU_16"));
    RegisterMatInto(CachedEuropeLabelMats, 18, TEXT("/Game/UI/TileLabels/M_Label_EU_18.M_Label_EU_18"));
    RegisterMatInto(CachedEuropeLabelMats, 19, TEXT("/Game/UI/TileLabels/M_Label_EU_19.M_Label_EU_19"));
    RegisterMatInto(CachedEuropeLabelMats, 21, TEXT("/Game/UI/TileLabels/M_Label_EU_21.M_Label_EU_21"));
    RegisterMatInto(CachedEuropeLabelMats, 23, TEXT("/Game/UI/TileLabels/M_Label_EU_23.M_Label_EU_23"));
    RegisterMatInto(CachedEuropeLabelMats, 24, TEXT("/Game/UI/TileLabels/M_Label_EU_24.M_Label_EU_24"));
    RegisterMatInto(CachedEuropeLabelMats, 26, TEXT("/Game/UI/TileLabels/M_Label_EU_26.M_Label_EU_26"));
    RegisterMatInto(CachedEuropeLabelMats, 27, TEXT("/Game/UI/TileLabels/M_Label_EU_27.M_Label_EU_27"));
    RegisterMatInto(CachedEuropeLabelMats, 29, TEXT("/Game/UI/TileLabels/M_Label_EU_29.M_Label_EU_29"));
    RegisterMatInto(CachedEuropeLabelMats, 31, TEXT("/Game/UI/TileLabels/M_Label_EU_31.M_Label_EU_31"));
    RegisterMatInto(CachedEuropeLabelMats, 32, TEXT("/Game/UI/TileLabels/M_Label_EU_32.M_Label_EU_32"));
    RegisterMatInto(CachedEuropeLabelMats, 34, TEXT("/Game/UI/TileLabels/M_Label_EU_34.M_Label_EU_34"));
    RegisterMatInto(CachedEuropeLabelMats, 37, TEXT("/Game/UI/TileLabels/M_Label_EU_37.M_Label_EU_37"));
    RegisterMatInto(CachedEuropeLabelMats, 39, TEXT("/Game/UI/TileLabels/M_Label_EU_39.M_Label_EU_39"));

    RegisterMatInto(CachedSpecialLabelMats,  2, TEXT("/Game/UI/TileLabels/M_Label_SP_2.M_Label_SP_2"));
    RegisterMatInto(CachedSpecialLabelMats,  4, TEXT("/Game/UI/TileLabels/M_Label_SP_4.M_Label_SP_4"));
    RegisterMatInto(CachedSpecialLabelMats,  5, TEXT("/Game/UI/TileLabels/M_Label_SP_5.M_Label_SP_5"));
    RegisterMatInto(CachedSpecialLabelMats,  7, TEXT("/Game/UI/TileLabels/M_Label_SP_7.M_Label_SP_7"));
    RegisterMatInto(CachedSpecialLabelMats, 12, TEXT("/Game/UI/TileLabels/M_Label_SP_12.M_Label_SP_12"));
    RegisterMatInto(CachedSpecialLabelMats, 15, TEXT("/Game/UI/TileLabels/M_Label_SP_15.M_Label_SP_15"));
    RegisterMatInto(CachedSpecialLabelMats, 17, TEXT("/Game/UI/TileLabels/M_Label_SP_17.M_Label_SP_17"));
    RegisterMatInto(CachedSpecialLabelMats, 22, TEXT("/Game/UI/TileLabels/M_Label_SP_22.M_Label_SP_22"));
    RegisterMatInto(CachedSpecialLabelMats, 25, TEXT("/Game/UI/TileLabels/M_Label_SP_25.M_Label_SP_25"));
    RegisterMatInto(CachedSpecialLabelMats, 28, TEXT("/Game/UI/TileLabels/M_Label_SP_28.M_Label_SP_28"));
    RegisterMatInto(CachedSpecialLabelMats, 33, TEXT("/Game/UI/TileLabels/M_Label_SP_33.M_Label_SP_33"));
    RegisterMatInto(CachedSpecialLabelMats, 35, TEXT("/Game/UI/TileLabels/M_Label_SP_35.M_Label_SP_35"));
    RegisterMatInto(CachedSpecialLabelMats, 36, TEXT("/Game/UI/TileLabels/M_Label_SP_36.M_Label_SP_36"));
    RegisterMatInto(CachedSpecialLabelMats, 38, TEXT("/Game/UI/TileLabels/M_Label_SP_38.M_Label_SP_38"));

    RegisterMatInto(CachedCornerLabelMats,  0, TEXT("/Game/UI/TileLabels/M_Label_CR_0.M_Label_CR_0"));
    RegisterMatInto(CachedCornerLabelMats, 10, TEXT("/Game/UI/TileLabels/M_Label_CR_10.M_Label_CR_10"));
    RegisterMatInto(CachedCornerLabelMats, 20, TEXT("/Game/UI/TileLabels/M_Label_CR_20.M_Label_CR_20"));
    RegisterMatInto(CachedCornerLabelMats, 30, TEXT("/Game/UI/TileLabels/M_Label_CR_30.M_Label_CR_30"));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> RoundedDieFinder(TEXT("/Game/Art/BoardProps/SM_Board_Die_Rounded.SM_Board_Die_Rounded"));
    if (RoundedDieFinder.Succeeded())
    {
        CachedRoundedDieMesh = RoundedDieFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> OwnerFlagFinder(TEXT("/Game/Art/BoardProps/SM_Prop_OwnerFlag.SM_Prop_OwnerFlag"));
    if (OwnerFlagFinder.Succeeded())
    {
        CachedOwnerFlagMesh = OwnerFlagFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CardDeckFinder(TEXT("/Game/Art/BoardProps/SM_Prop_CardDeck.SM_Prop_CardDeck"));
    if (CardDeckFinder.Succeeded())
    {
        CachedCardDeckMesh = CardDeckFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (PlaneFinder.Succeeded())
    {
        CachedPlaneMesh = PlaneFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> EmblemMatFinder(TEXT("/Game/Art/BoardProps/M_Board_CenterEmblem.M_Board_CenterEmblem"));
    if (EmblemMatFinder.Succeeded())
    {
        CachedCenterEmblemMat = EmblemMatFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> ChanceTopFinder(TEXT("/Game/Art/BoardProps/M_Board_ChanceCardTop.M_Board_ChanceCardTop"));
    if (ChanceTopFinder.Succeeded())
    {
        CachedChanceCardTopMat = ChanceTopFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> CommTopFinder(TEXT("/Game/Art/BoardProps/M_Board_CommunityCardTop.M_Board_CommunityCardTop"));
    if (CommTopFinder.Succeeded())
    {
        CachedCommunityCardTopMat = CommTopFinder.Object;
    }

    auto RegisterSfx = [this](CityGames::ECitySfxKind Kind, const TCHAR* Path)
    {
        ConstructorHelpers::FObjectFinder<USoundWave> Finder(Path);
        if (Finder.Succeeded())
        {
            CachedSfxSounds.Add(static_cast<int32>(Kind), Finder.Object);
        }
    };
    RegisterSfx(CityGames::ECitySfxKind::DiceRoll,       TEXT("/Game/Audio/SFX/SFX_DiceRoll.SFX_DiceRoll"));
    RegisterSfx(CityGames::ECitySfxKind::PawnHop,        TEXT("/Game/Audio/SFX/SFX_PawnHop.SFX_PawnHop"));
    RegisterSfx(CityGames::ECitySfxKind::BuyProperty,    TEXT("/Game/Audio/SFX/SFX_BuyProperty.SFX_BuyProperty"));
    RegisterSfx(CityGames::ECitySfxKind::RentPay,        TEXT("/Game/Audio/SFX/SFX_RentPay.SFX_RentPay"));
    RegisterSfx(CityGames::ECitySfxKind::BuildUpgrade,   TEXT("/Game/Audio/SFX/SFX_BuildUpgrade.SFX_BuildUpgrade"));
    RegisterSfx(CityGames::ECitySfxKind::BuildDowngrade, TEXT("/Game/Audio/SFX/SFX_BuildUpgrade.SFX_BuildUpgrade"));
    RegisterSfx(CityGames::ECitySfxKind::CardDraw,       TEXT("/Game/Audio/SFX/SFX_CardDraw.SFX_CardDraw"));
    RegisterSfx(CityGames::ECitySfxKind::AuctionBid,     TEXT("/Game/Audio/SFX/SFX_AuctionBid.SFX_AuctionBid"));
    RegisterSfx(CityGames::ECitySfxKind::AuctionWin,     TEXT("/Game/Audio/SFX/SFX_BuyProperty.SFX_BuyProperty"));
    RegisterSfx(CityGames::ECitySfxKind::JailBuzzer,     TEXT("/Game/Audio/SFX/SFX_JailBuzzer.SFX_JailBuzzer"));
    RegisterSfx(CityGames::ECitySfxKind::Bankrupt,       TEXT("/Game/Audio/SFX/SFX_Bankrupt.SFX_Bankrupt"));
    RegisterSfx(CityGames::ECitySfxKind::Victory,        TEXT("/Game/Audio/SFX/SFX_Victory.SFX_Victory"));
    RegisterSfx(CityGames::ECitySfxKind::StartPass,      TEXT("/Game/Audio/SFX/SFX_BuyProperty.SFX_BuyProperty"));
    RegisterSfx(CityGames::ECitySfxKind::UiClick,        TEXT("/Game/Audio/SFX/SFX_PawnHop.SFX_PawnHop"));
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

void ABoardGenerator::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const double RawDt = static_cast<double>(DeltaTime);
    if (FMath::IsFinite(RawDt) && RawDt > 0.0)
    {
        AudioClockSec += RawDt;
    }
    const double Dt = RawDt * static_cast<double>(AnimationSpeedMultiplier);
    TickDiceAnimation(Dt);
    TickBuildingAnimations(Dt);
    TickStartPassFlash(Dt);
}

void ABoardGenerator::AdvanceVisualAnimationsForTest(double DeltaTime)
{
    if (!FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return;
    }
    TickDiceAnimation(DeltaTime);
    TickBuildingAnimations(DeltaTime);
    TickStartPassFlash(DeltaTime);
    for (auto& Pair : VisualPawns)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            if (Pair.Value->IsHopping())
            {
                Pair.Value->AdvanceHopAnimation(DeltaTime);
            }
            else if (Pair.Value->IsArcFlying())
            {
                Pair.Value->AdvanceArcFlightAnimation(DeltaTime);
            }
        }
    }
}

void ABoardGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearTileOwnershipMarkers();
    ClearSpecialTilePropsAndStrips();
    ClearTileBuildingsAndMarkers();
    ClearCityLandmarks();
    ClearVisualPawns();
    Super::EndPlay(EndPlayReason);
}

void ABoardGenerator::Destroyed()
{
    ClearTileOwnershipMarkers();
    ClearSpecialTilePropsAndStrips();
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

    UMaterialInstanceDynamic* BaseDynMat = EnsureDynamicMaterial(
        this,
        BaseMaterial,
        ResolveOptionalBoardMaterial(MatBoardBasePath),
        CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::Base));
    UMaterialInstanceDynamic* NormalDynMat = EnsureDynamicMaterial(
        this,
        NormalTileMaterial,
        ResolveOptionalBoardMaterial(MatBoardTileNormalPath),
        CityGames::FColorRgb{ 0.56f, 0.53f, 0.47f });
    UMaterialInstanceDynamic* CornerDynMat = EnsureDynamicMaterial(
        this,
        CornerTileMaterial,
        ResolveOptionalBoardMaterial(MatBoardTileCornerPath),
        CityGames::FColorRgb{ 0.50f, 0.47f, 0.41f });
    UMaterialInstanceDynamic* StartDynMat = EnsureDynamicMaterial(
        this,
        StartCornerMaterial,
        ResolveOptionalBoardMaterial(MatBoardTileStartPath),
        CityGames::FColorRgb{ 0.24f, 0.54f, 0.34f });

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

    SetupStudioEnvironment();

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
        bCameraDirty = true;
        LastCameraViewportWidth = 0;
        LastCameraViewportHeight = 0;
        const int32 InitW = (AspectRatio > 0.0 && std::isfinite(AspectRatio)) ? FMath::RoundToInt(720.0 * AspectRatio) : 1280;
        ApplyBoardCameraTransform(InitW, 720);
    }

    const CityGames::FLightingPreset Lighting = CityGames::GetDefaultBoardLighting();
    if (KeyLight)
    {
        KeyLight->SetRelativeRotation(FRotator(-50.0, -35.0, 0.0));
        KeyLight->SetLightColor(FLinearColor(1.0f, 0.95f, 0.86f));
        KeyLight->SetIntensity(2.6f);
        KeyLight->SetCastShadows(Lighting.bSoftShadows);
    }

    if (FillLight)
    {
        FillLight->SetLightColor(FLinearColor(0.72f, 0.84f, 1.0f));
        FillLight->SetIntensity(0.65f);
    }

    if (BounceFillLight)
    {
        BounceFillLight->SetRelativeRotation(FRotator(-30.0, 145.0, 0.0));
        BounceFillLight->SetLightColor(FLinearColor(0.82f, 0.90f, 1.0f));
        BounceFillLight->SetIntensity(0.75f);
        BounceFillLight->SetCastShadows(false);
    }

    ApplyExternalLightingPolicy();

    auto UpdateCornerLabel = [&Config](UTextRenderComponent* Label, int32 TileIndex, const TCHAR* Text, double OffsetX, double OffsetY)
    {
        if (!Label)
        {
            return;
        }
        if (const auto Center = CityGames::TileIndexToWorldCenter(TileIndex, Config); Center.has_value())
        {
            Label->SetWorldSize(static_cast<float>(20.0 * (Config.TileSize / 200.0)));
            Label->SetRelativeLocation(FVector(
                Center->X + OffsetX * Config.TileSize,
                Center->Y + OffsetY * Config.TileSize,
                Config.TileHeight + 3.0));
            Label->SetText(FText::FromString(Text));
            Label->SetRelativeRotation(FRotator(90.0, 90.0, 0.0));
        }
    };

    UpdateCornerLabel(CornerLabel0,  0,  TEXT("START\n+200"),     0.18,  0.18);
    UpdateCornerLabel(CornerLabel10, 10, TEXT("HAPISHANE"),       -0.18,  0.18);
    UpdateCornerLabel(CornerLabel20, 20, TEXT("UCRETSIZ\nPARK"),  -0.18, -0.18);
    UpdateCornerLabel(CornerLabel30, 30, TEXT("HAPISE\nGIT"),      0.18, -0.18);

    RebuildCityLandmarks();
    RebuildBoardSurfaceDetails();
    SetupCenterAreaDecor();
    UpdateLabelsForCamera();
    UpdateDiceRestingTransform();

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
            SyncVisualPawnsFromSummaries(LastSyncedSummaries, /*bSnapImmediate=*/true);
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

    if (!bCameraDirty && ViewportWidth == LastCameraViewportWidth && ViewportHeight == LastCameraViewportHeight)
    {
        return;
    }

    ApplyBoardCameraTransform(ViewportWidth, ViewportHeight);
}

void ABoardGenerator::SetCameraMode(ECityCameraMode NewMode)
{
    if (CameraMode == NewMode)
    {
        return;
    }
    CameraMode = NewMode;
    SharedCameraState.Mode = (NewMode == ECityCameraMode::FreeOrbit)
        ? CityGames::ECameraViewMode::FreeOrbit
        : CityGames::ECameraViewMode::FixedIsometric;
    bCameraDirty = true;
    const int32 W = LastCameraViewportWidth > 0 ? LastCameraViewportWidth : 1280;
    const int32 H = LastCameraViewportHeight > 0 ? LastCameraViewportHeight : 720;
    ApplyBoardCameraTransform(W, H);
    UpdateLabelsForCamera();
}

ECityCameraMode ABoardGenerator::ToggleCameraMode()
{
    SharedCameraState.ToggleMode();
    CameraMode = (SharedCameraState.Mode == CityGames::ECameraViewMode::FreeOrbit)
        ? ECityCameraMode::FreeOrbit
        : ECityCameraMode::FixedIsometric;
    bCameraDirty = true;
    const int32 W = LastCameraViewportWidth > 0 ? LastCameraViewportWidth : 1280;
    const int32 H = LastCameraViewportHeight > 0 ? LastCameraViewportHeight : 720;
    ApplyBoardCameraTransform(W, H);
    UpdateLabelsForCamera();
    return CameraMode;
}

void ABoardGenerator::AdjustOrbitCamera(double DeltaYawDeg, double DeltaPitchDeg, double DeltaZoom)
{
    if (SharedCameraState.Mode != CityGames::ECameraViewMode::FreeOrbit)
    {
        return;
    }

    const float DY = FMath::IsFinite(DeltaYawDeg) ? static_cast<float>(DeltaYawDeg) : 0.0f;
    // SharedCameraState stores negative pitch ([-75, -20]); caller passes positive-up delta matching BoardGenerator API.
    const float DP = FMath::IsFinite(DeltaPitchDeg) ? static_cast<float>(-DeltaPitchDeg) : 0.0f;
    const float DZ = FMath::IsFinite(DeltaZoom) ? static_cast<float>(DeltaZoom) : 0.0f;
    SharedCameraState.ApplyOrbitDelta(DY, DP, DZ);

    OrbitYawDeg = static_cast<double>(SharedCameraState.YawDeg);
    OrbitPitchDeg = static_cast<double>(-SharedCameraState.PitchDeg);
    OrbitZoomScale = static_cast<double>(SharedCameraState.Zoom);

    bCameraDirty = true;
    const int32 W = LastCameraViewportWidth > 0 ? LastCameraViewportWidth : 1280;
    const int32 H = LastCameraViewportHeight > 0 ? LastCameraViewportHeight : 720;
    ApplyBoardCameraTransform(W, H);
    UpdateLabelsForCamera();
}

void ABoardGenerator::ResetCameraToIsometric()
{
    SharedCameraState.ResetToIsometric();
    CameraMode = ECityCameraMode::FixedIsometric;
    IsometricYawDeg = static_cast<double>(SharedCameraState.YawDeg);
    IsometricPitchDeg = static_cast<double>(-SharedCameraState.PitchDeg);
    OrbitYawDeg = IsometricYawDeg;
    OrbitPitchDeg = IsometricPitchDeg;
    OrbitZoomScale = static_cast<double>(SharedCameraState.Zoom);
    bCameraDirty = true;
    const int32 W = LastCameraViewportWidth > 0 ? LastCameraViewportWidth : 1280;
    const int32 H = LastCameraViewportHeight > 0 ? LastCameraViewportHeight : 720;
    ApplyBoardCameraTransform(W, H);
    UpdateLabelsForCamera();
}

bool ABoardGenerator::HasStudioBackdrop() const
{
    return StudioFloorMesh && StudioFloorMesh->GetStaticMesh() != nullptr &&
           StudioBackdropWallN && StudioBackdropWallN->GetStaticMesh() != nullptr;
}

void ABoardGenerator::ApplyBoardCameraTransform(int32 ViewportWidth, int32 ViewportHeight)
{
    if (!TopDownCamera || ViewportWidth <= 0 || ViewportHeight <= 0)
    {
        return;
    }

    const double ViewportAspect = static_cast<double>(ViewportWidth) / static_cast<double>(ViewportHeight);
    if (!FMath::IsFinite(ViewportAspect) || ViewportAspect <= 0.0)
    {
        return;
    }

    const double SafeTileSize = (TileSize > 0.0 && FMath::IsFinite(TileSize)) ? TileSize : 200.0;
    const double SafeTileHeight = (TileHeight > 0.0 && FMath::IsFinite(TileHeight)) ? TileHeight : 20.0;
    const double FiniteBaseMargin = FMath::IsFinite(SafeMarginRatio) ? FMath::Clamp(SafeMarginRatio, 0.0, 0.85) : 0.14;
    double EffectiveMargin = FiniteBaseMargin;
    if (static_cast<double>(ViewportWidth) <= 0.90 * static_cast<double>(ViewportHeight))
    {
        const double MaxNdcNarrow = FMath::Min(1.0 - FiniteBaseMargin, 0.52 / FMath::Max(ViewportAspect, 0.1));
        EffectiveMargin = FMath::Clamp(FMath::Max(FiniteBaseMargin, 1.0 - MaxNdcNarrow), 0.0, 0.85);
    }

    const double MaxNdc = FMath::Max(0.10, 1.0 - EffectiveMargin);
    const double SafeVFov = (VerticalFovDeg > 1.0 && VerticalFovDeg < 170.0 && FMath::IsFinite(VerticalFovDeg)) ? VerticalFovDeg : 50.0;
    const double HalfVFovRad = FMath::DegreesToRadians(SafeVFov * 0.5);
    const double TanHalfVFov = FMath::Tan(HalfVFovRad);
    const double TanHalfHFov = TanHalfVFov * ViewportAspect;

    // SharedCameraState uses 45 deg diagonal; add 180 deg offset so green 0 START sits in the bottom foreground.
    const double LogicalYawDeg = (SharedCameraState.Mode == CityGames::ECameraViewMode::FreeOrbit)
        ? static_cast<double>(SharedCameraState.YawDeg)
        : static_cast<double>(CityGames::FCameraViewState::DefaultIsometricYawDeg);
    const double ActiveYawDeg = LogicalYawDeg + 180.0;
    const double ActivePitchDeg = (SharedCameraState.Mode == CityGames::ECameraViewMode::FreeOrbit)
        ? FMath::Clamp(static_cast<double>(-SharedCameraState.PitchDeg), 20.0, 75.0)
        : static_cast<double>(-CityGames::FCameraViewState::DefaultIsometricPitchDeg);
    const double ActiveZoom = (SharedCameraState.Mode == CityGames::ECameraViewMode::FreeOrbit)
        ? FMath::Clamp(static_cast<double>(SharedCameraState.Zoom), static_cast<double>(CityGames::FCameraViewState::MinZoom), static_cast<double>(CityGames::FCameraViewState::MaxZoom))
        : static_cast<double>(CityGames::FCameraViewState::DefaultZoom);

    const double YawRad = FMath::DegreesToRadians(ActiveYawDeg);
    const double PitchRad = FMath::DegreesToRadians(ActivePitchDeg);
    const double CosPitch = FMath::Cos(PitchRad);
    const double SinPitch = FMath::Sin(PitchRad);

    // Direction from look-at target toward camera (offset from +Y so Yaw=0 matches legacy top-down orientation).
    const FVector DirToCam(
        FMath::Sin(YawRad) * CosPitch,
        FMath::Cos(YawRad) * CosPitch,
        SinPitch);
    const FVector Forward = (-DirToCam).GetSafeNormal();
    const FVector WorldUp(0.0, 0.0, 1.0);
    const FVector Right = FVector::CrossProduct(WorldUp, Forward).GetSafeNormal();
    const FVector Up = FVector::CrossProduct(Forward, Right).GetSafeNormal();

    const FVector Target(0.0, 0.0, SafeTileHeight);
    const double HalfExtent = 5.5 * SafeTileSize;
    const double MaxZ = SafeTileHeight + 0.35 * SafeTileSize;
    double RequiredDistance = HalfExtent * 1.5;

    for (int32 sx = -1; sx <= 1; sx += 2)
    {
        for (int32 sy = -1; sy <= 1; sy += 2)
        {
            for (int32 iz = 0; iz <= 1; ++iz)
            {
                const FVector Corner(sx * HalfExtent, sy * HalfExtent, iz == 0 ? 0.0 : MaxZ);
                const FVector Rel = Corner - Target;
                const double CamX = FMath::Abs(FVector::DotProduct(Rel, Right));
                const double CamY = FMath::Abs(FVector::DotProduct(Rel, Up));
                const double DepthOffset = FVector::DotProduct(Rel, Forward);
                const double NeedX = CamX / FMath::Max(1e-4, MaxNdc * TanHalfHFov);
                const double NeedY = CamY / FMath::Max(1e-4, MaxNdc * TanHalfVFov);
                RequiredDistance = FMath::Max(RequiredDistance, -DepthOffset + FMath::Max(NeedX, NeedY));
            }
        }
    }

    double FinalDistance = RequiredDistance * 1.04 * ActiveZoom;
    const double BoardSpan = static_cast<double>(CityGames::GridWidth) * SafeTileSize;
    const double WallDist = FMath::Max(44000.0, BoardSpan * 18.0) * 0.46;
    const double MaxAllowedXY = FMath::Max(500.0, WallDist - 800.0);
    const double HorizDirMax = FMath::Max(FMath::Abs(Forward.X), FMath::Abs(Forward.Y));
    if (HorizDirMax > KINDA_SMALL_NUMBER && FinalDistance * HorizDirMax > MaxAllowedXY)
    {
        FinalDistance = MaxAllowedXY / HorizDirMax;
    }
    const FVector CamLocation = Target - Forward * FinalDistance;
    const FRotator CamRotation = Forward.Rotation();

    TopDownCamera->SetRelativeLocation(CamLocation);
    TopDownCamera->SetRelativeRotation(CamRotation);

    const double HorizontalFovDeg = FMath::RadiansToDegrees(2.0 * FMath::Atan(TanHalfHFov));
    TopDownCamera->SetFieldOfView(static_cast<float>(FMath::Clamp(HorizontalFovDeg, 5.0, 170.0)));
    TopDownCamera->SetAspectRatio(static_cast<float>(ViewportAspect));
    TopDownCamera->SetConstraintAspectRatio(false);

    LastCameraViewportWidth = ViewportWidth;
    LastCameraViewportHeight = ViewportHeight;
    bCameraDirty = false;
}

void ABoardGenerator::SetupStudioEnvironment()
{
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    if (!CubeMesh)
    {
        return;
    }

    const double BoardSpan = static_cast<double>(CityGames::GridWidth) * TileSize;
    const double SafeThickness = FMath::Max(4.0, BaseThickness);

    if (BoardRimTrim)
    {
        BoardRimTrim->SetStaticMesh(CubeMesh);
        UMaterialInstanceDynamic* RimMat = EnsureDynamicMaterial(
            this, RimTrimMaterial, ResolveOptionalBoardMaterial(MatBoardRimPath), CityGames::FColorRgb{ 0.045f, 0.022f, 0.012f });
        if (RimMat)
        {
            BoardRimTrim->SetMaterial(0, RimMat);
        }
        const double RimSpan = BoardSpan + TileSize * 0.45;
        BoardRimTrim->SetRelativeLocation(FVector(0.0, 0.0, -SafeThickness - 8.0));
        BoardRimTrim->SetRelativeRotation(FRotator::ZeroRotator);
        BoardRimTrim->SetRelativeScale3D(FVector(RimSpan / BasicCubeSizeCm, RimSpan / BasicCubeSizeCm, 0.16));
    }

    const double FloorExtent = FMath::Max(44000.0, BoardSpan * 18.0);
    if (StudioFloorMesh)
    {
        StudioFloorMesh->SetStaticMesh(CubeMesh);
        UMaterialInstanceDynamic* FloorMat = EnsureDynamicMaterial(
            this, StudioFloorMaterial, ResolveOptionalBoardMaterial(MatBoardStudioFloorPath), CityGames::FColorRgb{ 0.022f, 0.040f, 0.068f });
        if (FloorMat)
        {
            StudioFloorMesh->SetMaterial(0, FloorMat);
        }
        StudioFloorMesh->SetRelativeLocation(FVector(0.0, 0.0, -SafeThickness - 22.0));
        StudioFloorMesh->SetRelativeRotation(FRotator::ZeroRotator);
        StudioFloorMesh->SetRelativeScale3D(FVector(FloorExtent / BasicCubeSizeCm, FloorExtent / BasicCubeSizeCm, 0.12));
    }

    UMaterialInstanceDynamic* WallMat = EnsureDynamicMaterial(
        this, StudioWallMaterial, BaseShapeMat, CityGames::FColorRgb{ 0.028f, 0.050f, 0.082f });
    const double WallDist = FloorExtent * 0.46;
    const double WallH = FMath::Max(16000.0, BoardSpan * 7.5);
    const double WallZ = WallH * 0.42;
    auto ConfigureWall = [CubeMesh, WallMat, FloorExtent, WallH, WallZ](UStaticMeshComponent* Wall, const FVector& Loc, const FRotator& Rot)
    {
        if (!Wall)
        {
            return;
        }
        Wall->SetStaticMesh(CubeMesh);
        if (WallMat)
        {
            Wall->SetMaterial(0, WallMat);
        }
        Wall->SetRelativeLocation(Loc);
        Wall->SetRelativeRotation(Rot);
        Wall->SetRelativeScale3D(FVector(FloorExtent / BasicCubeSizeCm, 1.0, WallH / BasicCubeSizeCm));
    };

    ConfigureWall(StudioBackdropWallN, FVector(0.0, -WallDist, WallZ), FRotator::ZeroRotator);
    ConfigureWall(StudioBackdropWallS, FVector(0.0,  WallDist, WallZ), FRotator::ZeroRotator);
    ConfigureWall(StudioBackdropWallE, FVector( WallDist, 0.0, WallZ), FRotator(0.0f, 90.0f, 0.0f));
    ConfigureWall(StudioBackdropWallW, FVector(-WallDist, 0.0, WallZ), FRotator(0.0f, 90.0f, 0.0f));
}

void ABoardGenerator::UpdateLabelsForCamera()
{
    const double ActiveYaw = (CameraMode == ECityCameraMode::FreeOrbit) ? OrbitYawDeg : IsometricYawDeg;
    const double TextYaw = (TopDownCamera ? TopDownCamera->GetRelativeRotation().Yaw : (ActiveYaw - 180.0)) + 180.0;
    const FRotator BillboardRot(48.0, TextYaw, 0.0);

    for (auto& Pair : CityLabelComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->SetRelativeRotation(FRotator(90.0, TextYaw, 0.0));
        }
    }
    for (auto& Pair : SpecialTileLabelComponents)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->SetRelativeRotation(FRotator(90.0, TextYaw, 0.0));
        }
    }

    auto OrientCorner = [TextYaw](UTextRenderComponent* Label)
    {
        if (Label)
        {
            Label->SetRelativeRotation(FRotator(90.0, TextYaw, 0.0));
        }
    };
    OrientCorner(CornerLabel0);
    OrientCorner(CornerLabel10);
    OrientCorner(CornerLabel20);
    OrientCorner(CornerLabel30);
    OrientCorner(CenterLogoLabel);
    OrientCorner(CenterSubtitleLabel);
    OrientCorner(CenterChanceLabel);
    OrientCorner(CenterCommunityLabel);

    for (auto& Pair : VisualPawns)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->OrientLabelTowardYaw(TextYaw);
        }
    }
    (void)BillboardRot;
}

FRotator ABoardGenerator::GetDieFaceUpRotation(int32 FaceValue)
{
    switch (FaceValue)
    {
    case 1:  return FRotator(0.0, 0.0, 0.0);     // +Z up
    case 2:  return FRotator(90.0, 0.0, 0.0);    // +X up
    case 3:  return FRotator(0.0, 0.0, -90.0);   // +Y up
    case 4:  return FRotator(0.0, 0.0, 90.0);    // -Y up
    case 5:  return FRotator(-90.0, 0.0, 0.0);   // -X up
    case 6:  return FRotator(180.0, 0.0, 0.0);   // -Z up
    default: return FRotator(0.0, 0.0, 0.0);
    }
}

void ABoardGenerator::BuildDicePips(UStaticMeshComponent* DieMesh, const TCHAR* Prefix)
{
    if (!DieMesh)
    {
        return;
    }

    const FString CheckTag = FString::Printf(TEXT("%s_Pip_0"), Prefix);
    for (const TObjectPtr<UStaticMeshComponent>& Existing : DiePipComponents)
    {
        if (Existing && IsValid(Existing) && Existing->GetName().StartsWith(Prefix))
        {
            return;
        }
    }

    UStaticMesh* SphereMesh = CachedSphereMesh ? CachedSphereMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    if (!SphereMesh)
    {
        return;
    }

    UMaterialInstanceDynamic* PipMat = EnsureDynamicMaterial(
        this, DiePipMaterial, BaseShapeMat, CityGames::FColorRgb{ 0.08f, 0.10f, 0.14f });

    // Local coordinates on unit cube of size 100 (half-extent = 50), slight protrude so pips render crisply.
    constexpr double H = 50.5;
    constexpr double O = 24.0;
    const auto AddPip = [this, DieMesh, SphereMesh, PipMat, Prefix](int32 Index, const FVector& LocalPos)
    {
        const FName BaseName(*FString::Printf(TEXT("%s_Pip_%d"), Prefix, Index));
        UStaticMeshComponent* Pip = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
        if (!Pip)
        {
            return;
        }
        Pip->SetupAttachment(DieMesh);
        Pip->SetMobility(EComponentMobility::Movable);
        Pip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Pip->SetCastShadow(false);
        Pip->SetStaticMesh(SphereMesh);
        if (PipMat)
        {
            Pip->SetMaterial(0, PipMat);
        }
        Pip->SetRelativeLocation(LocalPos);
        Pip->SetRelativeScale3D(FVector(0.18, 0.18, 0.18));
        Pip->RegisterComponent();
        DiePipComponents.Add(Pip);
    };

    int32 PIdx = 0;
    // Face 1 (+Z)
    AddPip(PIdx++, FVector(0, 0, H));
    // Face 6 (-Z)
    for (double x : { -O, O }) { for (double y : { -O, 0.0, O }) { AddPip(PIdx++, FVector(x, y, -H)); } }
    // Face 2 (+X)
    AddPip(PIdx++, FVector(H, -O, -O)); AddPip(PIdx++, FVector(H, O, O));
    // Face 5 (-X)
    AddPip(PIdx++, FVector(-H, 0, 0));
    for (double y : { -O, O }) { for (double z : { -O, O }) { AddPip(PIdx++, FVector(-H, y, z)); } }
    // Face 3 (+Y)
    AddPip(PIdx++, FVector(-O, H, -O)); AddPip(PIdx++, FVector(0, H, 0)); AddPip(PIdx++, FVector(O, H, O));
    // Face 4 (-Y)
    for (double x : { -O, O }) { for (double z : { -O, O }) { AddPip(PIdx++, FVector(x, -H, z)); } }
}

bool ABoardGenerator::IsUsingRoundedDieMesh() const
{
    return CachedRoundedDieMesh != nullptr && DieMesh1 != nullptr && DieMesh1->GetStaticMesh() == CachedRoundedDieMesh.Get();
}

void ABoardGenerator::UpdateDiceRestingTransform()
{
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    UStaticMesh* DieMesh = CachedRoundedDieMesh ? CachedRoundedDieMesh.Get() : CubeMesh;
    if (!DieMesh)
    {
        return;
    }

    const bool bRounded = (CachedRoundedDieMesh != nullptr && DieMesh == CachedRoundedDieMesh.Get());
    UMaterialInstanceDynamic* BodyMat = bRounded
        ? nullptr
        : EnsureDynamicMaterial(this, DieBodyMaterial, ResolveOptionalBoardMaterial(MatBoardDiePath), CityGames::FColorRgb{ 0.98f, 0.96f, 0.91f });
    const double DieScale = FMath::Max(0.55, 0.96 * (TileSize / 200.0));
    const double DieHalfH = 50.0 * DieScale;

    auto SetupDie = [this, DieMesh, bRounded, BodyMat, DieScale](USceneComponent* Root, UStaticMeshComponent* Mesh, const TCHAR* Prefix)
    {
        if (!Root || !Mesh)
        {
            return;
        }
        Mesh->SetStaticMesh(DieMesh);
        if (bRounded)
        {
            Mesh->EmptyOverrideMaterials();
        }
        else if (BodyMat)
        {
            Mesh->SetMaterial(0, BodyMat);
        }
        Mesh->SetRelativeScale3D(FVector(DieScale));
        if (!bRounded)
        {
            BuildDicePips(Mesh, Prefix);
        }
        Root->SetVisibility(bDiceVisible, true);
    };

    SetupDie(DiceRoot1, DieMesh1, TEXT("Die1"));
    SetupDie(DiceRoot2, DieMesh2, TEXT("Die2"));

    // Place resting dice cleanly below the center CITY GAMES emblem & subtitle so both stay 100% unobstructed.
    const FVector Rest1(-2.45 * TileSize, -1.65 * TileSize, TileHeight + DieHalfH + 6.0);
    const FVector Rest2(-1.65 * TileSize, -2.45 * TileSize, TileHeight + DieHalfH + 6.0);
    if (DiceRoot1)
    {
        DiceRoot1->SetRelativeLocation(Rest1);
        if (!bDiceAnimating && TargetDie1 >= 1 && TargetDie1 <= 6)
        {
            DiceRoot1->SetRelativeRotation(GetDieFaceUpRotation(TargetDie1));
        }
    }
    if (DiceRoot2)
    {
        DiceRoot2->SetRelativeLocation(Rest2);
        if (!bDiceAnimating && TargetDie2 >= 1 && TargetDie2 <= 6)
        {
            DiceRoot2->SetRelativeRotation(GetDieFaceUpRotation(TargetDie2));
        }
    }
}

void ABoardGenerator::TriggerDiceRollAnimation(int32 FinalDie1, int32 FinalDie2, double DurationSec)
{
    if (FinalDie1 < 1 || FinalDie1 > 6 || FinalDie2 < 1 || FinalDie2 > 6)
    {
        return;
    }

    const float SafeDur = FMath::IsFinite(DurationSec) ? static_cast<float>(FMath::Clamp(DurationSec, 0.25, 2.0)) : 0.75f;
    SharedDiceState.Start(FinalDie1, FinalDie2, SafeDur);
    TargetDie1 = SharedDiceState.FinalDie1;
    TargetDie2 = SharedDiceState.FinalDie2;
    DiceAnimDurationSec = static_cast<double>(SharedDiceState.Duration);
    DiceAnimElapsedSec = 0.0;
    bDiceAnimating = SharedDiceState.bPlaying;
    bDiceVisible = true;
    LastDie1BounceCount = 0;
    LastDie2BounceCount = 0;
    bDiceDoublesGlow = (TargetDie1 == TargetDie2);
    DiceImpactRingTimer1 = 0.0;
    DiceImpactRingTimer2 = 0.0;

    DiceTargetRot1 = GetDieFaceUpRotation(TargetDie1);
    DiceTargetRot2 = GetDieFaceUpRotation(TargetDie2);
    DiceStartRot1 = DiceTargetRot1 + FRotator(720.0, 480.0, 900.0);
    DiceStartRot2 = DiceTargetRot2 + FRotator(-900.0, 620.0, 540.0);

    // Ensure shadow and impact ring discs use Cylinder mesh + dynamic materials.
    UStaticMesh* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    if (CylMesh)
    {
        UMaterialInstanceDynamic* ShadowMat = EnsureDynamicMaterial(
            this, DieShadowMaterial, BaseShapeMat, CityGames::FColorRgb{ 0.02f, 0.03f, 0.05f });
        const FLinearColor RingCol = bDiceDoublesGlow ? FLinearColor(1.0f, 0.84f, 0.22f) : FLinearColor(0.95f, 0.96f, 0.98f);
        UMaterialInstanceDynamic* RingMat1 = EnsureDynamicMaterial(this, DiceRingMaterial1, BaseShapeMat, CityGames::FColorRgb{ RingCol.R, RingCol.G, RingCol.B });
        UMaterialInstanceDynamic* RingMat2 = EnsureDynamicMaterial(this, DiceRingMaterial2, BaseShapeMat, CityGames::FColorRgb{ RingCol.R, RingCol.G, RingCol.B });
        for (UStaticMeshComponent* Shadow : { DieShadow1.Get(), DieShadow2.Get() })
        {
            if (Shadow)
            {
                Shadow->SetStaticMesh(CylMesh);
                if (ShadowMat) { Shadow->SetMaterial(0, ShadowMat); }
                Shadow->SetVisibility(true);
            }
        }
        if (DiceImpactRing1)
        {
            DiceImpactRing1->SetStaticMesh(CylMesh);
            if (RingMat1) { RingMat1->SetVectorParameterValue(TEXT("Color"), RingCol); DiceImpactRing1->SetMaterial(0, RingMat1); }
            DiceImpactRing1->SetVisibility(false);
        }
        if (DiceImpactRing2)
        {
            DiceImpactRing2->SetStaticMesh(CylMesh);
            if (RingMat2) { RingMat2->SetVectorParameterValue(TEXT("Color"), RingCol); DiceImpactRing2->SetMaterial(0, RingMat2); }
            DiceImpactRing2->SetVisibility(false);
        }
    }

    UpdateDiceRestingTransform();
    TickDiceAnimation(0.0);
    PlayBoardSfx(static_cast<int32>(CityGames::ECitySfxKind::DiceRoll));
}

bool ABoardGenerator::HasDiceShadowsVisible() const
{
    return (DieShadow1 && DieShadow1->IsVisible()) || (DieShadow2 && DieShadow2->IsVisible());
}

int32 ABoardGenerator::GetActiveDebrisCubeCount() const
{
    int32 Count = 0;
    for (const auto& Pair : BuildingAnims)
    {
        Count += Pair.Value.DebrisCubes.Num();
    }
    for (const FCityBuildingAnimState& Aux : AuxiliaryDemolishAnims)
    {
        Count += Aux.DebrisCubes.Num();
    }
    return Count;
}

double ABoardGenerator::GetDiceAnimProgress() const
{
    if (!bDiceAnimating && !bDiceVisible)
    {
        return 0.0;
    }
    return static_cast<double>(SharedDiceState.GetNormalizedProgress());
}

void ABoardGenerator::TickDiceAnimation(double DeltaTime)
{
    if (!FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return;
    }

    const double DieScale = FMath::Max(0.55, 0.96 * (TileSize / 200.0));
    const double DieHalfH = 50.0 * DieScale;
    const double BaseZ = TileHeight + DieHalfH + 6.0;
    const double DropHeight = TileSize * 1.85;
    const FVector Rest1(-2.45 * TileSize, -1.65 * TileSize, BaseZ);
    const FVector Rest2(-1.65 * TileSize, -2.45 * TileSize, BaseZ);

    auto UpdateImpactRing = [this, DieScale](UStaticMeshComponent* Ring, double& Timer, double Dt, const FVector& RestPos)
    {
        if (!Ring) { return; }
        if (Timer > 0.0)
        {
            Timer = FMath::Max(0.0, Timer - Dt);
            if (Timer <= 0.0)
            {
                Ring->SetVisibility(false);
            }
            else
            {
                const double Alpha = 1.0 - (Timer / 0.28);
                const double RingScale = DieScale * (1.05 + 1.15 * Alpha);
                Ring->SetRelativeLocation(FVector(RestPos.X, RestPos.Y, TileHeight + 1.8));
                Ring->SetRelativeScale3D(FVector(RingScale, RingScale, 0.016));
                Ring->SetVisibility(true);
            }
        }
    };

    if (!bDiceAnimating && !SharedDiceState.bPlaying)
    {
        UpdateImpactRing(DiceImpactRing1, DiceImpactRingTimer1, DeltaTime, Rest1);
        UpdateImpactRing(DiceImpactRing2, DiceImpactRingTimer2, DeltaTime, Rest2);
        return;
    }

    SharedDiceState.Tick(static_cast<float>(FMath::Max(0.0, DeltaTime)));
    DiceAnimElapsedSec = static_cast<double>(SharedDiceState.Elapsed);
    bDiceAnimating = SharedDiceState.bPlaying;
    const float RawT = SharedDiceState.GetNormalizedProgress();

    const CityGames::FDiceDropSample S1 = CityGames::EvaluateDiceDropBounce(RawT, static_cast<float>(DropHeight), 0.0f);
    const CityGames::FDiceDropSample S2 = CityGames::EvaluateDiceDropBounce(RawT, static_cast<float>(DropHeight), 0.06f);

    const FVector Pos1(
        Rest1.X + (1.0 - S1.LateralProgress) * (-TileSize * 1.15),
        Rest1.Y + (1.0 - S1.LateralProgress) * (TileSize * 0.90),
        BaseZ + S1.HeightZ);
    const FVector Pos2(
        Rest2.X + (1.0 - S2.LateralProgress) * (TileSize * 1.05),
        Rest2.Y + (1.0 - S2.LateralProgress) * (TileSize * 1.10),
        BaseZ + S2.HeightZ);

    if (DiceRoot1)
    {
        DiceRoot1->SetRelativeLocation(Pos1);
        DiceRoot1->SetRelativeRotation(FMath::Lerp(DiceStartRot1, DiceTargetRot1, static_cast<double>(S1.SpinProgress)));
        DiceRoot1->SetVisibility(true, true);
    }
    if (DiceRoot2)
    {
        DiceRoot2->SetRelativeLocation(Pos2);
        DiceRoot2->SetRelativeRotation(FMath::Lerp(DiceStartRot2, DiceTargetRot2, static_cast<double>(S2.SpinProgress)));
        DiceRoot2->SetVisibility(true, true);
    }

    if (DieShadow1)
    {
        const double ShScale = DieScale * 1.15 * static_cast<double>(S1.ShadowScale);
        DieShadow1->SetRelativeLocation(FVector(Pos1.X, Pos1.Y, TileHeight + 1.4));
        DieShadow1->SetRelativeScale3D(FVector(ShScale, ShScale, 0.015));
        DieShadow1->SetVisibility(true);
    }
    if (DieShadow2)
    {
        const double ShScale = DieScale * 1.15 * static_cast<double>(S2.ShadowScale);
        DieShadow2->SetRelativeLocation(FVector(Pos2.X, Pos2.Y, TileHeight + 1.4));
        DieShadow2->SetRelativeScale3D(FVector(ShScale, ShScale, 0.015));
        DieShadow2->SetVisibility(true);
    }

    const bool bJustTriggered1 = (S1.BounceCount == 1 && LastDie1BounceCount == 0);
    const bool bJustTriggered2 = (S2.BounceCount == 1 && LastDie2BounceCount == 0);
    if (bJustTriggered1)
    {
        DiceImpactRingTimer1 = 0.28;
    }
    if (bJustTriggered2)
    {
        DiceImpactRingTimer2 = 0.28;
    }
    LastDie1BounceCount = S1.BounceCount;
    LastDie2BounceCount = S2.BounceCount;

    UpdateImpactRing(DiceImpactRing1, DiceImpactRingTimer1, bJustTriggered1 ? 0.01 : DeltaTime, Pos1);
    UpdateImpactRing(DiceImpactRing2, DiceImpactRingTimer2, bJustTriggered2 ? 0.01 : DeltaTime, Pos2);

    if (!SharedDiceState.bPlaying)
    {
        bDiceAnimating = false;
        if (DiceRoot1)
        {
            DiceRoot1->SetRelativeLocation(Rest1);
            DiceRoot1->SetRelativeRotation(DiceTargetRot1);
        }
        if (DiceRoot2)
        {
            DiceRoot2->SetRelativeLocation(Rest2);
            DiceRoot2->SetRelativeRotation(DiceTargetRot2);
        }
        if (DieShadow1)
        {
            DieShadow1->SetRelativeLocation(FVector(Rest1.X, Rest1.Y, TileHeight + 1.4));
            DieShadow1->SetRelativeScale3D(FVector(DieScale * 1.15, DieScale * 1.15, 0.015));
        }
        if (DieShadow2)
        {
            DieShadow2->SetRelativeLocation(FVector(Rest2.X, Rest2.Y, TileHeight + 1.4));
            DieShadow2->SetRelativeScale3D(FVector(DieScale * 1.15, DieScale * 1.15, 0.015));
        }
        if (bDiceDoublesGlow)
        {
            DiceImpactRingTimer1 = 0.28;
            DiceImpactRingTimer2 = 0.28;
            UpdateImpactRing(DiceImpactRing1, DiceImpactRingTimer1, 0.01, Rest1);
            UpdateImpactRing(DiceImpactRing2, DiceImpactRingTimer2, 0.01, Rest2);
        }
    }
}

void ABoardGenerator::TriggerStartPassFlash(double DurationSec)
{
    const double SafeDur = FMath::IsFinite(DurationSec) ? DurationSec : 0.75;
    StartFlashDurationSec = FMath::Clamp(SafeDur, 0.2, 2.5);
    StartFlashRemainingSec = StartFlashDurationSec;
    TickStartPassFlash(0.0);
    PlayBoardSfx(static_cast<int32>(CityGames::ECitySfxKind::StartPass));
}

void ABoardGenerator::TickStartPassFlash(double DeltaTime)
{
    if (StartFlashRemainingSec <= 0.0 || !FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return;
    }

    StartFlashRemainingSec = FMath::Max(0.0, StartFlashRemainingSec - FMath::Max(0.0, DeltaTime));
    if (StartCornerMaterial)
    {
        const CityGames::FColorRgb BaseCol = CityGames::GetMaterialColor(CityGames::EBoardSurfaceMaterial::StartCorner);
        const FLinearColor BaseLin(BaseCol.R, BaseCol.G, BaseCol.B);
        const FLinearColor GoldLin(1.0f, 0.86f, 0.22f);
        const double Alpha = StartFlashRemainingSec / FMath::Max(0.01, StartFlashDurationSec);
        const float Pulse = static_cast<float>(FMath::Sin(Alpha * PI * 3.0) * 0.5 + 0.5) * static_cast<float>(Alpha);
        StartCornerMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(BaseLin, GoldLin, FMath::Clamp(Pulse, 0.0f, 1.0f)));
    }
}

void ABoardGenerator::CleanupBuildingAnimVfx(FCityBuildingAnimState& Anim)
{
    if (Anim.EffectRingComponent && IsValid(Anim.EffectRingComponent))
    {
        Anim.EffectRingComponent->DestroyComponent();
    }
    Anim.EffectRingComponent = nullptr;
    Anim.EffectRingMaterial = nullptr;

    for (TObjectPtr<UStaticMeshComponent>& Cube : Anim.DebrisCubes)
    {
        if (Cube && IsValid(Cube))
        {
            Cube->DestroyComponent();
        }
    }
    Anim.DebrisCubes.Empty();
    Anim.DebrisVelocities.Empty();

    if ((Anim.bDestroyComponentOnFinish || Anim.bShrinkingToDestroy) && Anim.Component && IsValid(Anim.Component))
    {
        Anim.Component->DestroyComponent();
        Anim.Component = nullptr;
    }
}

void ABoardGenerator::AttachEffectRingToAnim(FCityBuildingAnimState& Anim, const FLinearColor& RingColor)
{
    UStaticMesh* CylMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    if (!CylMesh)
    {
        return;
    }
    UStaticMeshComponent* Ring = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("BuildingEffectRing")));
    if (!Ring)
    {
        return;
    }
    Ring->SetupAttachment(SceneRoot);
    Ring->SetMobility(EComponentMobility::Movable);
    Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ring->SetCastShadow(false);
    Ring->SetStaticMesh(CylMesh);
    UMaterialInstanceDynamic* RingMat = BaseShapeMat ? UMaterialInstanceDynamic::Create(BaseShapeMat, this) : nullptr;
    if (RingMat)
    {
        RingMat->SetVectorParameterValue(TEXT("Color"), RingColor);
        Ring->SetMaterial(0, RingMat);
    }
    Ring->SetRelativeLocation(FVector(Anim.BaseLocation.X, Anim.BaseLocation.Y, TileHeight + 2.0));
    Ring->SetRelativeScale3D(FVector(0.25, 0.25, 0.02));
    Ring->RegisterComponent();
    Anim.EffectRingComponent = Ring;
    Anim.EffectRingMaterial = RingMat;
}

void ABoardGenerator::AttachDebrisToAnim(FCityBuildingAnimState& Anim, const FLinearColor& DebrisColor)
{
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseShapeMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
    if (!CubeMesh)
    {
        return;
    }
    UMaterialInstanceDynamic* DebrisMat = BaseShapeMat ? UMaterialInstanceDynamic::Create(BaseShapeMat, this) : nullptr;
    if (DebrisMat)
    {
        DebrisMat->SetVectorParameterValue(TEXT("Color"), DebrisColor);
    }
    constexpr int32 DebrisCount = 6;
    Anim.DebrisCubes.Reserve(DebrisCount);
    Anim.DebrisVelocities.Reserve(DebrisCount);
    for (int32 Idx = 0; Idx < DebrisCount; ++Idx)
    {
        UStaticMeshComponent* Debris = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("DemolishDebris")));
        if (!Debris)
        {
            continue;
        }
        Debris->SetupAttachment(SceneRoot);
        Debris->SetMobility(EComponentMobility::Movable);
        Debris->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Debris->SetCastShadow(false);
        Debris->SetStaticMesh(CubeMesh);
        if (DebrisMat)
        {
            Debris->SetMaterial(0, DebrisMat);
        }
        const double Angle = (2.0 * PI * static_cast<double>(Idx)) / static_cast<double>(DebrisCount) + 0.3;
        const double SpeedXY = 140.0 + 35.0 * static_cast<double>(Idx % 3);
        const double SpeedZ = 210.0 + 45.0 * static_cast<double>(Idx % 2);
        Debris->SetRelativeLocation(FVector(Anim.BaseLocation.X, Anim.BaseLocation.Y, TileHeight + 18.0));
        Debris->SetRelativeScale3D(FVector(0.11 * (TileSize / 200.0)));
        Debris->RegisterComponent();
        Anim.DebrisCubes.Add(Debris);
        Anim.DebrisVelocities.Add(FVector(FMath::Cos(Angle) * SpeedXY, FMath::Sin(Angle) * SpeedXY, SpeedZ));
    }
}

void ABoardGenerator::TickSingleBuildingAnim(FCityBuildingAnimState& Anim, double DeltaTime, bool& bOutFinished)
{
    bOutFinished = false;
    if (!Anim.Component || !IsValid(Anim.Component))
    {
        bOutFinished = true;
        return;
    }

    Anim.ElapsedSec += FMath::Max(0.0, DeltaTime);
    const double T = FMath::Clamp(Anim.ElapsedSec / FMath::Max(0.01, Anim.DurationSec), 0.0, 1.0);
    const CityGames::EBuildingAnimKind CoreKind = static_cast<CityGames::EBuildingAnimKind>(static_cast<uint8>(Anim.AnimKind));
    const CityGames::FBuildingAnimSample S = CityGames::EvaluateBuildingActionSample(
        CoreKind,
        static_cast<float>(T),
        static_cast<float>(TileSize * 0.55),
        static_cast<float>(TileSize * 0.06));

    Anim.Component->SetRelativeLocation(FVector(
        Anim.BaseLocation.X + S.ShakeX,
        Anim.BaseLocation.Y + S.ShakeY,
        Anim.BaseLocation.Z + S.OffsetZ));
    Anim.Component->SetRelativeScale3D(FVector(
        Anim.TargetScale.X * S.ScaleX,
        Anim.TargetScale.Y * S.ScaleY,
        Anim.TargetScale.Z * S.ScaleZ));

    if (Anim.Material && Anim.bHasBaseColor)
    {
        const FLinearColor FlashCol = (Anim.AnimKind == ECityBuildingAnimKind::Demolish)
            ? FLinearColor(0.95f, 0.28f, 0.16f)
            : ((Anim.AnimKind == ECityBuildingAnimKind::Upgrade)
                ? FLinearColor(1.0f, 0.88f, 0.28f)
                : FLinearColor(1.0f, 0.96f, 0.65f));
        Anim.Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Anim.BaseColor, FlashCol, S.FlashAlpha * 0.65f));
    }

    if (Anim.EffectRingComponent && IsValid(Anim.EffectRingComponent))
    {
        const double BaseRingScale = (TileSize * 0.55) / BasicCubeSizeCm;
        const double RScale = BaseRingScale * FMath::Max(0.05, static_cast<double>(S.RingRadiusFactor));
        const double HeightZ = TileHeight + 2.0 + static_cast<double>(S.RingHeightFactor) * TileSize * 0.72;
        Anim.EffectRingComponent->SetRelativeLocation(FVector(Anim.BaseLocation.X, Anim.BaseLocation.Y, HeightZ));
        Anim.EffectRingComponent->SetRelativeScale3D(FVector(RScale, RScale, 0.025));
        Anim.EffectRingComponent->SetVisibility(S.RingAlpha > 0.02f);
    }

    if (Anim.DebrisCubes.Num() > 0 && S.DebrisProgress > 0.0f)
    {
        const double P = static_cast<double>(S.DebrisProgress);
        const double BaseDebrisScale = 0.11 * (TileSize / 200.0) * FMath::Max(0.0, 1.0 - P);
        const double TimeSec = P * 0.45;
        for (int32 Idx = 0; Idx < Anim.DebrisCubes.Num(); ++Idx)
        {
            UStaticMeshComponent* Cube = Anim.DebrisCubes[Idx];
            if (!Cube || !IsValid(Cube)) { continue; }
            const FVector Vel = Anim.DebrisVelocities.IsValidIndex(Idx) ? Anim.DebrisVelocities[Idx] : FVector::ZeroVector;
            const double Z = FMath::Max(TileHeight + 3.0, TileHeight + 18.0 + Vel.Z * TimeSec - 490.0 * TimeSec * TimeSec);
            Cube->SetRelativeLocation(FVector(
                Anim.BaseLocation.X + Vel.X * TimeSec,
                Anim.BaseLocation.Y + Vel.Y * TimeSec,
                Z));
            Cube->SetRelativeRotation(FRotator(TimeSec * 360.0, TimeSec * 240.0 + Idx * 45.0, TimeSec * 180.0));
            Cube->SetRelativeScale3D(FVector(BaseDebrisScale));
        }
    }

    if (T >= 1.0)
    {
        if (!Anim.bDestroyComponentOnFinish && !Anim.bShrinkingToDestroy)
        {
            Anim.Component->SetRelativeLocation(Anim.BaseLocation);
            Anim.Component->SetRelativeScale3D(Anim.TargetScale);
            if (Anim.Material && Anim.bHasBaseColor)
            {
                Anim.Material->SetVectorParameterValue(TEXT("Color"), Anim.BaseColor);
            }
        }
        bOutFinished = true;
    }
}

void ABoardGenerator::TickBuildingAnimations(double DeltaTime)
{
    if (!FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return;
    }
    TArray<int32> FinishedKeys;
    for (auto& Pair : BuildingAnims)
    {
        bool bDone = false;
        TickSingleBuildingAnim(Pair.Value, DeltaTime, bDone);
        if (bDone)
        {
            CleanupBuildingAnimVfx(Pair.Value);
            FinishedKeys.Add(Pair.Key);
        }
    }
    for (const int32 Key : FinishedKeys)
    {
        BuildingAnims.Remove(Key);
    }

    for (int32 Idx = AuxiliaryDemolishAnims.Num() - 1; Idx >= 0; --Idx)
    {
        bool bDone = false;
        TickSingleBuildingAnim(AuxiliaryDemolishAnims[Idx], DeltaTime, bDone);
        if (bDone)
        {
            CleanupBuildingAnimVfx(AuxiliaryDemolishAnims[Idx]);
            AuxiliaryDemolishAnims.RemoveAt(Idx);
        }
    }

    TArray<int32> FinishedFlags;
    for (auto& Pair : FlagAnims)
    {
        FCityBuildingAnimState& Anim = Pair.Value;
        if (!Anim.Component || !IsValid(Anim.Component))
        {
            FinishedFlags.Add(Pair.Key);
            continue;
        }
        Anim.ElapsedSec += FMath::Max(0.0, DeltaTime);
        const double T = FMath::Clamp(Anim.ElapsedSec / FMath::Max(0.01, Anim.DurationSec), 0.0, 1.0);
        double ScaleFactor = 1.0;
        if (T < 0.65)
        {
            const double U = T / 0.65;
            ScaleFactor = 0.2 + 0.98 * (1.0 - FMath::Pow(1.0 - U, 2.0));
        }
        else
        {
            const double U = (T - 0.65) / 0.35;
            ScaleFactor = 1.18 - 0.18 * U;
        }
        Anim.Component->SetRelativeScale3D(Anim.TargetScale * ScaleFactor);
        if (T >= 1.0)
        {
            Anim.Component->SetRelativeScale3D(Anim.TargetScale);
            FinishedFlags.Add(Pair.Key);
        }
    }
    for (const int32 Key : FinishedFlags)
    {
        FlagAnims.Remove(Key);
    }
}

void ABoardGenerator::NotifyBuildingVisualAction(int32 TileIndex, ECityBuildingTier NewTier, bool bAnimate)
{
    UpdateTileBuildingVisual(TileIndex, NewTier, bAnimate);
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

    for (auto& Pair : CityLabelQuads)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->DestroyComponent();
        }
    }
    CityLabelQuads.Empty();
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
        if (GridOpt->Y == 0)
        {
            OutDirY = -1.0; YawDeg = 90.0f;
        }
        else if (GridOpt->X == 10)
        {
            OutDirX = 1.0; YawDeg = 180.0f;
        }
        else if (GridOpt->Y == 10)
        {
            OutDirY = 1.0; YawDeg = -90.0f;
        }
        else
        {
            OutDirX = -1.0; YawDeg = 0.0f;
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
            // Issue #89: Unowned tiles must NOT show prebuilt city landmarks at match start.
            MeshComp->SetVisibility(bShowPrebuiltLandmarks && !bCoveredBySkyscraper);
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
                LabelComp->SetTextRenderColor(FColor(18, 24, 34));
                LabelComp->RegisterComponent();
                CityLabelComponents.Add(Spec.TileIndex, LabelComp);
            }
        }
        if (LabelComp)
        {
            const CityGames::EBoardTheme SharedTheme = IsUsingEuropeThemeLandmarks() ? CityGames::EBoardTheme::Europe : CityGames::EBoardTheme::WorldTour;
            const auto& BoardTiles = CityGames::GetBoardTilesForTheme(SharedTheme);
            const int32 Price = (Spec.TileIndex >= 0 && Spec.TileIndex < CityGames::TileCount)
                ? BoardTiles[static_cast<std::size_t>(Spec.TileIndex)].PurchasePrice
                : 0;
            const FString FormattedLabel = (Price > 0)
                ? FString::Printf(TEXT("%s\n$%d"), Spec.LabelText, Price)
                : FString(Spec.LabelText);
            LabelComp->SetTextRenderColor(FColor(4, 6, 12));
            LabelComp->SetWorldSize(static_cast<float>(26.0 * (TileSize / 200.0)));
            LabelComp->SetText(FText::FromString(FormattedLabel));
            // Keep label strictly ON its own tile surface (inside [-0.5*TileSize, +0.5*TileSize]).
            const double OnTileOffset = 0.10 * TileSize;
            LabelComp->SetRelativeLocation(FVector(
                CenterOpt->X - OutDirX * OnTileOffset,
                CenterOpt->Y - OutDirY * OnTileOffset,
                TileHeight + 2.5));
            LabelComp->SetRelativeRotation(FRotator(90.0f, 90.0f, 0.0f));
        }

        // Issue #114: Crisp high-contrast masked PNG label plate (bold segoeuib.ttf + full Turkish UTF-8).
        const TMap<int32, TObjectPtr<UMaterialInterface>>& LabelMatMap = IsUsingEuropeThemeLandmarks()
            ? CachedEuropeLabelMats
            : CachedWorldTourLabelMats;
        UMaterialInterface* LabelMat = LabelMatMap.FindRef(Spec.TileIndex).Get();
        UStaticMesh* PlaneMesh = CachedPlaneMesh ? CachedPlaneMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        if (LabelMat && PlaneMesh)
        {
            UStaticMeshComponent* LabelQuad = CityLabelQuads.FindRef(Spec.TileIndex).Get();
            if (!LabelQuad || !IsValid(LabelQuad))
            {
                const FName BaseName(*FString::Printf(TEXT("CityLabelQuad_%d"), Spec.TileIndex));
                LabelQuad = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                if (LabelQuad)
                {
                    LabelQuad->SetupAttachment(SceneRoot);
                    LabelQuad->SetMobility(EComponentMobility::Movable);
                    LabelQuad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    LabelQuad->SetCastShadow(false);
                    LabelQuad->RegisterComponent();
                    CityLabelQuads.Add(Spec.TileIndex, LabelQuad);
                }
            }
            if (LabelQuad)
            {
                LabelQuad->SetStaticMesh(PlaneMesh);
                LabelQuad->SetMaterial(0, LabelMat);
                const bool bHorizEdge = (GridOpt->Y == 0 || GridOpt->Y == 10);
                // Keep text strictly upright from FixedIsometric (camera yaw 45 deg, CenterEmblemQuad yaw = 135 deg).
                const float LabelYawDeg = bHorizEdge ? 180.0f : 90.0f;
                const double PlateW = 0.90 * TileSize;
                const double PlateH = 0.45 * TileSize;
                LabelQuad->SetRelativeLocation(FVector(
                    CenterOpt->X - OutDirX * (0.03 * TileSize),
                    CenterOpt->Y - OutDirY * (0.03 * TileSize),
                    TileHeight + 2.45));
                LabelQuad->SetRelativeRotation(FRotator(0.0f, LabelYawDeg, 0.0f));
                // Plane UV runs +U along Y when Yaw=90 and +U along X when Yaw=0/180; keep exact 2:1 aspect ratio.
                LabelQuad->SetRelativeScale3D(FVector(PlateW / BasicCubeSizeCm, PlateH / BasicCubeSizeCm, 1.0));
                LabelQuad->SetVisibility(true);
            }
            if (LabelComp)
            {
                LabelComp->SetVisibility(false);
            }
        }
        else if (LabelComp)
        {
            LabelComp->SetVisibility(true);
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

    TArray<int32> StaleLabelQuads;
    for (const auto& Pair : CityLabelQuads)
    {
        if (!ActiveTiles.Contains(Pair.Key) || !Pair.Value || !IsValid(Pair.Value))
        {
            if (Pair.Value && IsValid(Pair.Value))
            {
                Pair.Value->DestroyComponent();
            }
            StaleLabelQuads.Add(Pair.Key);
        }
    }
    for (const int32 Key : StaleLabelQuads)
    {
        CityLabelQuads.Remove(Key);
    }
}

void ABoardGenerator::ClearTileBuildingsAndMarkers()
{
    for (auto& Pair : BuildingAnims)
    {
        CleanupBuildingAnimVfx(Pair.Value);
    }
    BuildingAnims.Empty();
    for (FCityBuildingAnimState& Aux : AuxiliaryDemolishAnims)
    {
        CleanupBuildingAnimVfx(Aux);
    }
    AuxiliaryDemolishAnims.Empty();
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
            Pair.Value->SetVisibility(bShowPrebuiltLandmarks);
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
    RebuildBoardSurfaceDetails();
    SetupCenterAreaDecor();
    UpdateLabelsForCamera();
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

void ABoardGenerator::UpdateTileBuildingVisual(int32 TileIndex, ECityBuildingTier NewTier, bool bAnimate)
{
    const ECityBuildingTier PrevTier = TileBuildingTiers.FindRef(TileIndex);
    TileBuildingTiers.Add(TileIndex, NewTier);
    if (NewTier == ECityBuildingTier::Land)
    {
        if (TObjectPtr<UStaticMeshComponent>* Existing = TileBuildingComponents.Find(TileIndex))
        {
            UStaticMeshComponent* OldComp = Existing->Get();
            UMaterialInstanceDynamic* OldMat = TileBuildingMaterials.FindRef(TileIndex).Get();
            TileBuildingComponents.Remove(TileIndex);
            TileBuildingMaterials.Remove(TileIndex);
            if (OldComp && IsValid(OldComp))
            {
                if (bAnimate)
                {
                    if (FCityBuildingAnimState* Prev = BuildingAnims.Find(TileIndex))
                    {
                        if (Prev->Component == OldComp)
                        {
                            Prev->bDestroyComponentOnFinish = false;
                            Prev->bShrinkingToDestroy = false;
                        }
                        CleanupBuildingAnimVfx(*Prev);
                        BuildingAnims.Remove(TileIndex);
                    }
                    FCityBuildingAnimState Demolish;
                    Demolish.AnimKind = ECityBuildingAnimKind::Demolish;
                    Demolish.Component = OldComp;
                    Demolish.Material = OldMat;
                    Demolish.BaseLocation = OldComp->GetRelativeLocation();
                    Demolish.BaseRotation = OldComp->GetRelativeRotation();
                    Demolish.TargetScale = OldComp->GetRelativeScale3D();
                    Demolish.ElapsedSec = 0.0;
                    Demolish.DurationSec = 0.42;
                    Demolish.bShrinkingToDestroy = true;
                    Demolish.bDestroyComponentOnFinish = true;
                    if (Demolish.Material)
                    {
                        FLinearColor ReadCol = FLinearColor::White;
                        if (Demolish.Material->GetVectorParameterValue(TEXT("Color"), ReadCol))
                        {
                            Demolish.BaseColor = ReadCol;
                            Demolish.bHasBaseColor = true;
                        }
                    }
                    AttachEffectRingToAnim(Demolish, FLinearColor(0.82f, 0.36f, 0.24f));
                    AttachDebrisToAnim(Demolish, FLinearColor(0.76f, 0.48f, 0.32f));
                    BuildingAnims.Add(TileIndex, Demolish);
                }
                else
                {
                    if (FCityBuildingAnimState* Prev = BuildingAnims.Find(TileIndex))
                    {
                        CleanupBuildingAnimVfx(*Prev);
                        BuildingAnims.Remove(TileIndex);
                    }
                    OldComp->DestroyComponent();
                }
            }
        }
        else
        {
            TileBuildingMaterials.Remove(TileIndex);
        }
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(bShowPrebuiltLandmarks);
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
    // Spawn a ghost-mesh demolition anim when downgrading between non-Land tiers (e.g. Apartment -> House).
    if (bAnimate && Comp && PrevTier != ECityBuildingTier::Land && NewTier < PrevTier)
    {
        UStaticMeshComponent* Ghost = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("DemolishGhost")));
        if (Ghost)
        {
            Ghost->SetupAttachment(SceneRoot);
            Ghost->SetMobility(EComponentMobility::Movable);
            Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Ghost->SetStaticMesh(Comp->GetStaticMesh());
            if (UMaterialInterface* Mat = Comp->GetMaterial(0))
            {
                Ghost->SetMaterial(0, Mat);
            }
            Ghost->SetRelativeLocation(Comp->GetRelativeLocation());
            Ghost->SetRelativeRotation(Comp->GetRelativeRotation());
            Ghost->SetRelativeScale3D(Comp->GetRelativeScale3D());
            Ghost->RegisterComponent();
            FCityBuildingAnimState GhostAnim;
            GhostAnim.AnimKind = ECityBuildingAnimKind::Demolish;
            GhostAnim.Component = Ghost;
            GhostAnim.BaseLocation = Ghost->GetRelativeLocation();
            GhostAnim.BaseRotation = Ghost->GetRelativeRotation();
            GhostAnim.TargetScale = Ghost->GetRelativeScale3D();
            GhostAnim.ElapsedSec = 0.0;
            GhostAnim.DurationSec = 0.42;
            GhostAnim.bShrinkingToDestroy = true;
            GhostAnim.bDestroyComponentOnFinish = true;
            AttachEffectRingToAnim(GhostAnim, FLinearColor(0.82f, 0.36f, 0.24f));
            AttachDebrisToAnim(GhostAnim, FLinearColor(0.76f, 0.48f, 0.32f));
            AuxiliaryDemolishAnims.Add(MoveTemp(GhostAnim));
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
    FVector DesiredTargetScale = FVector::OneVector;

    if (BuildingMesh)
    {
        const double ScaleRatio = 0.85 * (TileSize / 200.0);
        const float YawDeg = (DirX > 0.0) ? 180.0f : ((DirX < 0.0) ? 0.0f : ((DirY > 0.0) ? -90.0f : 90.0f));
        DesiredTargetScale = FVector(ScaleRatio);
        Comp->SetRelativeLocation(FVector(CenterOpt->X + DirX * RimOffset, CenterOpt->Y + DirY * RimOffset, TileHeight));
        Comp->SetRelativeRotation(FRotator(0.0f, YawDeg, 0.0f));
        Comp->SetRelativeScale3D(DesiredTargetScale);
        Comp->EmptyOverrideMaterials();
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(bShowPrebuiltLandmarks && !LandmarkMesh);
        }
    }
    else
    {
        if (TObjectPtr<UStaticMeshComponent>* BaseLandmark = CityLandmarkComponents.Find(TileIndex); BaseLandmark && *BaseLandmark && IsValid(*BaseLandmark))
        {
            (*BaseLandmark)->SetVisibility(bShowPrebuiltLandmarks);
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
        DesiredTargetScale = FVector(SizeXY, SizeXY, HeightZ);
        Comp->SetRelativeLocation(FVector(CenterOpt->X + DirX * RimOffset, CenterOpt->Y + DirY * RimOffset, TileHeight + HalfHeightCm));
        Comp->SetRelativeRotation(FRotator::ZeroRotator);
        Comp->SetRelativeScale3D(DesiredTargetScale);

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

    if (bAnimate && Comp)
    {
        if (FCityBuildingAnimState* Prev = BuildingAnims.Find(TileIndex))
        {
            if (Prev->Component == Comp)
            {
                Prev->bDestroyComponentOnFinish = false;
                Prev->bShrinkingToDestroy = false;
            }
            CleanupBuildingAnimVfx(*Prev);
            BuildingAnims.Remove(TileIndex);
        }
        const bool bIsUpgrade = (PrevTier != ECityBuildingTier::Land && NewTier > PrevTier);
        FCityBuildingAnimState ActionAnim;
        ActionAnim.AnimKind = bIsUpgrade ? ECityBuildingAnimKind::Upgrade : ECityBuildingAnimKind::Construct;
        ActionAnim.Component = Comp;
        ActionAnim.Material = TileBuildingMaterials.FindRef(TileIndex).Get();
        ActionAnim.BaseLocation = Comp->GetRelativeLocation();
        ActionAnim.BaseRotation = Comp->GetRelativeRotation();
        ActionAnim.TargetScale = DesiredTargetScale;
        ActionAnim.ElapsedSec = 0.0;
        ActionAnim.DurationSec = bIsUpgrade ? 0.46 : 0.44;
        ActionAnim.bShrinkingToDestroy = false;
        ActionAnim.bDestroyComponentOnFinish = false;
        if (ActionAnim.Material)
        {
            FLinearColor ReadCol = FLinearColor::White;
            if (ActionAnim.Material->GetVectorParameterValue(TEXT("Color"), ReadCol))
            {
                ActionAnim.BaseColor = ReadCol;
                ActionAnim.bHasBaseColor = true;
            }
        }
        AttachEffectRingToAnim(
            ActionAnim,
            bIsUpgrade ? FLinearColor(1.0f, 0.84f, 0.22f) : FLinearColor(0.92f, 0.90f, 0.82f));
        if (ActionAnim.AnimKind == ECityBuildingAnimKind::Construct)
        {
            Comp->SetRelativeLocation(ActionAnim.BaseLocation + FVector(0.0, 0.0, TileSize * 0.55));
            Comp->SetRelativeScale3D(ActionAnim.TargetScale * 0.45);
        }
        else
        {
            Comp->SetRelativeScale3D(ActionAnim.TargetScale);
        }
        BuildingAnims.Add(TileIndex, MoveTemp(ActionAnim));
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
            ClearTileOwnershipMarkers();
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

        const CityGames::ECitySfxKind MappedSfx = CityGames::MapVisualEventToSfx(
            static_cast<CityGames::EMonopolyVisualEventKind>(static_cast<uint8>(Ev.Kind)));
        if (MappedSfx != CityGames::ECitySfxKind::None)
        {
            PlayBoardSfx(static_cast<int32>(MappedSfx));
        }

        switch (Ev.Kind)
        {
        case ECityMonopolyVisualEventKind::PropertyPurchased:
        {
            int32 ProfileIdx = (Ev.PrimaryPlayerId >= 0) ? (Ev.PrimaryPlayerId % CityGames::MaxPawnPlayers) : 0;
            if (TObjectPtr<ACityPawn>* PawnPtr = VisualPawns.Find(Ev.PrimaryPlayerId); PawnPtr && *PawnPtr && IsValid(*PawnPtr))
            {
                ProfileIdx = (*PawnPtr)->GetVisualProfileId();
            }
            UpdateTileOwnershipVisual(Ev.TileIndex, Ev.PrimaryPlayerId, ProfileIdx, true);
            break;
        }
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
                UpdateTileOwnershipVisual(Ev.TileIndex, -1, -1, false);
                UpdateTileBuildingVisual(Ev.TileIndex, ECityBuildingTier::Land);
            }
            break;
        case ECityMonopolyVisualEventKind::CardDrawn:
            LastDrawnCardId = Ev.CardId;
            UE_LOG(LogTemp, Log, TEXT("ABoardGenerator CardDrawn id=%d msg=%s"), Ev.CardId, *Ev.Message);
            break;
        case ECityMonopolyVisualEventKind::PassedStart:
            TriggerStartPassFlash();
            break;
        case ECityMonopolyVisualEventKind::PawnMoved:
        case ECityMonopolyVisualEventKind::PlayerJailed:
            if (TObjectPtr<ACityPawn>* PawnPtr = VisualPawns.Find(Ev.PrimaryPlayerId); PawnPtr && *PawnPtr && IsValid(*PawnPtr))
            {
                TArray<int32> Occupants;
                for (const auto& Pair : VisualPawns)
                {
                    if (!Pair.Value || !IsValid(Pair.Value))
                    {
                        continue;
                    }
                    const int32 EffTile = (Pair.Key == Ev.PrimaryPlayerId) ? Ev.TileIndex : Pair.Value->CurrentTileIndex;
                    if (EffTile == Ev.TileIndex)
                    {
                        Occupants.Add(Pair.Key);
                    }
                }
                Occupants.Sort();
                const int32 SlotIdx = FMath::Max(0, Occupants.IndexOfByKey(Ev.PrimaryPlayerId));
                const int32 TotalOnTile = FMath::Max(1, Occupants.Num());
                if (Ev.Kind == ECityMonopolyVisualEventKind::PawnMoved)
                {
                    const int32 Steps = (Ev.TileIndex - (*PawnPtr)->CurrentTileIndex + CityGames::TileCount) % CityGames::TileCount;
                    if (Steps >= 1 && Steps <= 12)
                    {
                        (*PawnPtr)->StartHopMoveToTile(this, Ev.TileIndex, SlotIdx, TotalOnTile);
                    }
                    else if (Steps > 12)
                    {
                        (*PawnPtr)->StartArcFlightToTile(this, Ev.TileIndex, SlotIdx, TotalOnTile);
                    }
                    else
                    {
                        (*PawnPtr)->PlaceOnBoardTile(this, Ev.TileIndex, SlotIdx, TotalOnTile);
                    }
                }
                else
                {
                    (*PawnPtr)->StartArcFlightToTile(this, Ev.TileIndex, SlotIdx, TotalOnTile);
                }
            }
            break;
        default:
            break;
        }
    }
}

void ABoardGenerator::SyncVisualPawnsFromSummaries(const TArray<FCityPlayerSummary>& Summaries, bool bSnapImmediate)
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
            if (bNeedsProfile && !Pawn->ConfigureForRosterPlayer(PlayerId, ProfileId))
            {
                UE_LOG(LogTemp, Warning, TEXT("ABoardGenerator::SyncVisualPawnsFromSummaries failed to configure player %d (profile %d)."), PlayerId, ProfileId);
                Pawn->Destroy();
                if (!bNewlySpawned)
                {
                    VisualPawns.Remove(PlayerId);
                }
                continue;
            }

            bool bMovedOk = true;
            if (bNewlySpawned || bSnapImmediate)
            {
                bMovedOk = Pawn->PlaceOnBoardTile(this, TileIndex, SlotIdx, TotalOnTile);
            }
            else if (Pawn->CurrentTileIndex == TileIndex && Pawn->IsHopping())
            {
                bMovedOk = Pawn->UpdateActiveHopFinalSlot(this, TileIndex, SlotIdx, TotalOnTile);
            }
            else if (Pawn->CurrentTileIndex != TileIndex)
            {
                const int32 Steps = (TileIndex - Pawn->CurrentTileIndex + CityGames::TileCount) % CityGames::TileCount;
                bMovedOk = (Steps >= 1 && Steps <= 12)
                    ? Pawn->StartHopMoveToTile(this, TileIndex, SlotIdx, TotalOnTile)
                    : Pawn->PlaceOnBoardTile(this, TileIndex, SlotIdx, TotalOnTile);
            }
            else
            {
                bMovedOk = Pawn->PlaceOnBoardTile(this, TileIndex, SlotIdx, TotalOnTile);
            }
            if (!bMovedOk)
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
            const bool bActiveTurn = [&]()
            {
                for (const FCityPlayerSummary& S : Summaries)
                {
                    if (S.PlayerId == PlayerId) { return S.bIsActiveTurn; }
                }
                return false;
            }();
            Pawn->SetActiveTurnHighlight(bActiveTurn);
            Pawn->SetAnimationSpeedMultiplier(AnimationSpeedMultiplier);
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

UMaterialInterface* ABoardGenerator::ResolveOptionalBoardMaterial(const TCHAR* AssetPath) const
{
    if (bPreferExternalBoardMaterials && AssetPath && AssetPath[0] != TEXT('\0'))
    {
        const FString PkgName = FPackageName::ObjectPathToPackageName(FString(AssetPath));
        if (!PkgName.IsEmpty() && FPackageName::DoesPackageExist(PkgName))
        {
            if (UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, AssetPath))
            {
                return Loaded;
            }
        }
    }
    return CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
}

void ABoardGenerator::ApplyExternalLightingPolicy()
{
    bool bHasExternalLighting = false;
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<ADirectionalLight> It(World); It; ++It)
        {
            if (*It && IsValid(*It))
            {
                bHasExternalLighting = true;
                break;
            }
        }
        if (!bHasExternalLighting)
        {
            for (TActorIterator<ASkyLight> It(World); It; ++It)
            {
                if (*It && IsValid(*It))
                {
                    bHasExternalLighting = true;
                    break;
                }
            }
        }
    }

    if (bHasExternalLighting)
    {
        if (UWorld* World = GetWorld())
        {
            // Issue #112: Runtime anti-glare clamp without modifying CityBoardMap.umap.
            for (TActorIterator<APostProcessVolume> It(World); It; ++It)
            {
                if (APostProcessVolume* PPV = *It; PPV && IsValid(PPV))
                {
                    if (PPV->Settings.bOverride_AutoExposureBias && PPV->Settings.AutoExposureBias > 0.22f)
                    {
                        PPV->Settings.AutoExposureBias = 0.22f;
                    }
                    if (PPV->Settings.bOverride_BloomIntensity && PPV->Settings.BloomIntensity > 0.12f)
                    {
                        PPV->Settings.BloomIntensity = 0.12f;
                    }
                }
            }
            for (TActorIterator<ADirectionalLight> It(World); It; ++It)
            {
                if (ADirectionalLight* Dir = *It; Dir && IsValid(Dir))
                {
                    if (UDirectionalLightComponent* DLComp = Cast<UDirectionalLightComponent>(Dir->GetLightComponent()))
                    {
                        if (DLComp->Intensity > 3.3f)
                        {
                            DLComp->SetIntensity(3.3f);
                        }
                    }
                }
            }
        }
        if (KeyLight)        { KeyLight->SetVisibility(false); }
        if (FillLight)       { FillLight->SetVisibility(false); }
        if (BounceFillLight) { BounceFillLight->SetVisibility(false); }
        return;
    }

    const CityGames::FLightingPreset Lighting = CityGames::GetDefaultBoardLighting();
    if (KeyLight)
    {
        KeyLight->SetVisibility(true);
        KeyLight->SetRelativeRotation(FRotator(-50.0, -35.0, 0.0));
        KeyLight->SetLightColor(FLinearColor(1.0f, 0.95f, 0.86f));
        KeyLight->SetIntensity(2.6f);
        KeyLight->SetCastShadows(Lighting.bSoftShadows);
    }
    if (FillLight)
    {
        FillLight->SetVisibility(true);
        FillLight->SetLightColor(FLinearColor(0.72f, 0.84f, 1.0f));
        FillLight->SetIntensity(0.65f);
    }
    if (BounceFillLight)
    {
        BounceFillLight->SetVisibility(true);
        BounceFillLight->SetRelativeRotation(FRotator(-30.0, 145.0, 0.0));
        BounceFillLight->SetLightColor(FLinearColor(0.82f, 0.90f, 1.0f));
        BounceFillLight->SetIntensity(0.75f);
        BounceFillLight->SetCastShadows(false);
    }
}

int32 ABoardGenerator::GetVisiblePrebuiltLandmarkCount() const
{
    int32 Visible = 0;
    for (const auto& Pair : CityLandmarkComponents)
    {
        if (Pair.Value && IsValid(Pair.Value) && Pair.Value->IsVisible())
        {
            ++Visible;
        }
    }
    return Visible;
}

int32 ABoardGenerator::GetTileOwnerVisualPlayerId(int32 TileIndex) const
{
    if (const int32* Found = TileOwnerPlayerIds.Find(TileIndex))
    {
        return *Found;
    }
    return -1;
}

void ABoardGenerator::ClearSpecialTilePropsAndStrips()
{
    for (auto& Pair : TileColorStripComponents)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    TileColorStripComponents.Empty();
    TileColorStripMaterials.Empty();

    for (auto& Pair : SpecialTilePropComponents)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    SpecialTilePropComponents.Empty();

    for (auto& Pair : SpecialTileIconQuads)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    SpecialTileIconQuads.Empty();

    for (auto& Pair : SpecialTileAccentComponents)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    SpecialTileAccentComponents.Empty();
    SpecialTileAccentMaterials.Empty();

    for (auto& Pair : SpecialTileLabelComponents)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    SpecialTileLabelComponents.Empty();

    for (auto& Pair : SpecialLabelQuads)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    SpecialLabelQuads.Empty();

    for (auto& Pair : CornerLabelQuads)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    CornerLabelQuads.Empty();
}

void ABoardGenerator::RebuildBoardSurfaceDetails()
{
    if (!(TileSize > 0.0) || !std::isfinite(TileSize) || !(TileHeight > 0.0) || !std::isfinite(TileHeight))
    {
        ClearSpecialTilePropsAndStrips();
        return;
    }

    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseMat = ResolveOptionalBoardMaterial(MatBoardTileNormalPath);
    if (!CubeMesh)
    {
        return;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    Config.BaseThickness = BaseThickness;
    Config.AspectRatio = AspectRatio;

    const CityGames::EBoardTheme SharedTheme = IsUsingEuropeThemeLandmarks()
        ? CityGames::EBoardTheme::Europe
        : CityGames::EBoardTheme::WorldTour;
    const auto Specs = CityGames::BuildBoardSurfaceSpecs(SharedTheme);

    TSet<int32> ActiveStrips;
    TSet<int32> ActiveSpecials;
    TSet<int32> ActiveSpecialLabels;

    for (int32 TileIdx = 0; TileIdx < CityGames::TileCount; ++TileIdx)
    {
        const CityGames::FBoardTileSurfaceSpec& Spec = Specs[static_cast<std::size_t>(TileIdx)];
        const auto CenterOpt = CityGames::TileIndexToWorldCenter(TileIdx, Config);
        const auto GridOpt = CityGames::GetTilePosition(TileIdx);
        if (!CenterOpt.has_value() || !GridOpt.has_value())
        {
            continue;
        }

        double OutDirX = 0.0;
        double OutDirY = 0.0;
        bool bHorizontalEdge = false;
        float PropYawDeg = 0.0f;
        if (GridOpt->X == 0 && GridOpt->Y == 0) { OutDirX = -1.0; OutDirY = -1.0; PropYawDeg = 45.0f; }
        else if (GridOpt->X == 10 && GridOpt->Y == 0) { OutDirX = 1.0; OutDirY = -1.0; PropYawDeg = 135.0f; }
        else if (GridOpt->X == 10 && GridOpt->Y == 10) { OutDirX = 1.0; OutDirY = 1.0; PropYawDeg = -135.0f; }
        else if (GridOpt->X == 0 && GridOpt->Y == 10) { OutDirX = -1.0; OutDirY = 1.0; PropYawDeg = -45.0f; }
        else if (GridOpt->Y == 0) { OutDirY = -1.0; bHorizontalEdge = true; PropYawDeg = 90.0f; }
        else if (GridOpt->X == 10) { OutDirX = 1.0; PropYawDeg = 180.0f; }
        else if (GridOpt->Y == 10) { OutDirY = 1.0; bHorizontalEdge = true; PropYawDeg = -90.0f; }
        else { OutDirX = -1.0; PropYawDeg = 0.0f; }

        const FLinearColor RawAccent = HexToLinear(Spec.GroupColorHex);
        const FLinearColor AccentColor(
            FMath::Pow(FMath::Clamp(RawAccent.R, 0.0f, 1.0f), 1.25f),
            FMath::Pow(FMath::Clamp(RawAccent.G, 0.0f, 1.0f), 1.25f),
            FMath::Pow(FMath::Clamp(RawAccent.B, 0.0f, 1.0f), 1.25f));

        if (Spec.bHasColorBand)
        {
            ActiveStrips.Add(TileIdx);
            UStaticMeshComponent* Strip = TileColorStripComponents.FindRef(TileIdx).Get();
            if (!Strip || !IsValid(Strip))
            {
                const FName BaseName(*FString::Printf(TEXT("TileColorStrip_%d"), TileIdx));
                Strip = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                if (Strip)
                {
                    Strip->SetupAttachment(SceneRoot);
                    Strip->SetMobility(EComponentMobility::Movable);
                    Strip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Strip->SetCastShadow(false);
                    Strip->RegisterComponent();
                    TileColorStripComponents.Add(TileIdx, Strip);
                }
            }
            if (Strip)
            {
                Strip->SetStaticMesh(CubeMesh);
                TObjectPtr<UMaterialInstanceDynamic>& StripMat = TileColorStripMaterials.FindOrAdd(TileIdx);
                if (!StripMat && BaseMat)
                {
                    StripMat = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
                if (StripMat)
                {
                    StripMat->SetVectorParameterValue(TEXT("Color"), AccentColor);
                    Strip->SetMaterial(0, StripMat);
                }
                const double StripLen = 0.96 * TileSize;
                const double StripThick = 0.22 * TileSize;
                const double StripOff = 0.37 * TileSize;
                Strip->SetRelativeLocation(FVector(
                    CenterOpt->X - OutDirX * StripOff,
                    CenterOpt->Y - OutDirY * StripOff,
                    TileHeight + 1.2));
                Strip->SetRelativeRotation(FRotator::ZeroRotator);
                Strip->SetRelativeScale3D(bHorizontalEdge
                    ? FVector(StripLen / BasicCubeSizeCm, StripThick / BasicCubeSizeCm, 0.025)
                    : FVector(StripThick / BasicCubeSizeCm, StripLen / BasicCubeSizeCm, 0.025));
            }
        }
        else
        {
            ActiveSpecials.Add(TileIdx);
            const bool bCorner = CityGames::IsCornerTileIndex(TileIdx);

            // Subtle tinted surface accent plaque
            UStaticMeshComponent* Accent = SpecialTileAccentComponents.FindRef(TileIdx).Get();
            if (!Accent || !IsValid(Accent))
            {
                const FName BaseName(*FString::Printf(TEXT("SpecialAccent_%d"), TileIdx));
                Accent = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                if (Accent)
                {
                    Accent->SetupAttachment(SceneRoot);
                    Accent->SetMobility(EComponentMobility::Movable);
                    Accent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Accent->SetCastShadow(false);
                    Accent->RegisterComponent();
                    SpecialTileAccentComponents.Add(TileIdx, Accent);
                }
            }
            if (Accent)
            {
                Accent->SetStaticMesh(CubeMesh);
                TObjectPtr<UMaterialInstanceDynamic>& AccMat = SpecialTileAccentMaterials.FindOrAdd(TileIdx);
                if (!AccMat && BaseMat)
                {
                    AccMat = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
                if (AccMat)
                {
                    const FLinearColor Cream(0.88f, 0.86f, 0.80f);
                    AccMat->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Cream, AccentColor, bCorner ? 0.34f : 0.24f));
                    Accent->SetMaterial(0, AccMat);
                }
                Accent->SetRelativeLocation(FVector(CenterOpt->X, CenterOpt->Y, TileHeight + 0.8));
                Accent->SetRelativeRotation(FRotator::ZeroRotator);
                Accent->SetRelativeScale3D(FVector((0.88 * TileSize) / BasicCubeSizeCm, (0.88 * TileSize) / BasicCubeSizeCm, 0.015));
            }

            // 3D Blender mini prop on outer edge (center pawn radius 22 cm remains clear!)
            UStaticMeshComponent* Prop = SpecialTilePropComponents.FindRef(TileIdx).Get();
            if (!Prop || !IsValid(Prop))
            {
                const FName BaseName(*FString::Printf(TEXT("SpecialProp_%d"), TileIdx));
                Prop = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                if (Prop)
                {
                    Prop->SetupAttachment(SceneRoot);
                    Prop->SetMobility(EComponentMobility::Movable);
                    Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Prop->RegisterComponent();
                    SpecialTilePropComponents.Add(TileIdx, Prop);
                }
            }
            if (Prop)
            {
                UStaticMesh* PropMesh = CachedBoardPropMeshes.FindRef(static_cast<int32>(Spec.IconKind)).Get();
                const double PropOffset = bCorner ? (0.24 * TileSize) : (0.26 * TileSize);
                Prop->SetRelativeLocation(FVector(
                    CenterOpt->X + OutDirX * PropOffset,
                    CenterOpt->Y + OutDirY * PropOffset,
                    TileHeight));
                Prop->SetRelativeRotation(FRotator(0.0f, PropYawDeg, 0.0f));
                if (PropMesh)
                {
                    Prop->SetStaticMesh(PropMesh);
                    const double PropScale = (bCorner ? 1.38 : 1.32) * (TileSize / 200.0);
                    Prop->SetRelativeScale3D(FVector(PropScale));
                    // Issue #108: Preserve each Blender prop's rich multi-color materials instead of overriding with a flat color.
                    Prop->EmptyOverrideMaterials();
                }
                else
                {
                    Prop->SetStaticMesh(CubeMesh);
                    Prop->SetRelativeScale3D(FVector(0.32 * (TileSize / 200.0)));
                }
            }

            // Issue #108: Map real #84 transparent PNG icon material onto a crisp 3D quad on every corner/special tile.
            if (UStaticMesh* PlaneMesh = CachedPlaneMesh ? CachedPlaneMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
            {
                if (UMaterialInterface* IconMat = CachedTileIconMaterials.FindRef(static_cast<int32>(Spec.IconKind)).Get())
                {
                    UStaticMeshComponent* IconQuad = SpecialTileIconQuads.FindRef(TileIdx).Get();
                    if (!IconQuad || !IsValid(IconQuad))
                    {
                        const FName BaseName(*FString::Printf(TEXT("SpecialIconQuad_%d"), TileIdx));
                        IconQuad = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                        if (IconQuad)
                        {
                            IconQuad->SetupAttachment(SceneRoot);
                            IconQuad->SetMobility(EComponentMobility::Movable);
                            IconQuad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                            IconQuad->SetCastShadow(false);
                            IconQuad->RegisterComponent();
                            SpecialTileIconQuads.Add(TileIdx, IconQuad);
                        }
                    }
                    if (IconQuad)
                    {
                        IconQuad->SetStaticMesh(PlaneMesh);
                        IconQuad->SetMaterial(0, IconMat);
                        const double IconSizeFrac = bCorner ? 0.52 : 0.36;
                        const double IconScale = (IconSizeFrac * TileSize) / BasicCubeSizeCm;
                        const double InwardOff = bCorner ? 0.08 * TileSize : 0.01 * TileSize;
                        IconQuad->SetRelativeLocation(FVector(
                            CenterOpt->X - OutDirX * InwardOff,
                            CenterOpt->Y - OutDirY * InwardOff,
                            TileHeight + 2.1));
                        IconQuad->SetRelativeRotation(FRotator(0.0f, 135.0f, 0.0f));
                        IconQuad->SetRelativeScale3D(FVector(IconScale, IconScale, 1.0));
                        IconQuad->SetVisibility(true);
                    }
                }
            }

            // Concise on-tile label for the 14 non-corner special tiles
            if (!bCorner)
            {
                ActiveSpecialLabels.Add(TileIdx);
                UTextRenderComponent* SLabel = SpecialTileLabelComponents.FindRef(TileIdx).Get();
                if (!SLabel || !IsValid(SLabel))
                {
                    const FName BaseName(*FString::Printf(TEXT("SpecialLabel_%d"), TileIdx));
                    SLabel = NewObject<UTextRenderComponent>(this, MakeUniqueObjectName(this, UTextRenderComponent::StaticClass(), BaseName));
                    if (SLabel)
                    {
                        SLabel->SetupAttachment(SceneRoot);
                        SLabel->SetMobility(EComponentMobility::Movable);
                        SLabel->SetHorizontalAlignment(EHTA_Center);
                        SLabel->SetVerticalAlignment(EVRTA_TextCenter);
                        SLabel->SetTextRenderColor(FColor(18, 24, 34));
                        SLabel->RegisterComponent();
                        SpecialTileLabelComponents.Add(TileIdx, SLabel);
                    }
                }
                if (SLabel)
                {
                    SLabel->SetTextRenderColor(FColor(4, 6, 12));
                    SLabel->SetWorldSize(static_cast<float>(15.5 * (TileSize / 200.0)));
                    SLabel->SetText(FText::FromString(FormatSpecialTileLabel(Spec)));
                    const double LabelOff = 0.36 * TileSize;
                    SLabel->SetRelativeLocation(FVector(
                        CenterOpt->X - OutDirX * LabelOff,
                        CenterOpt->Y - OutDirY * LabelOff,
                        TileHeight + 2.6));
                    SLabel->SetRelativeRotation(FRotator(90.0f, 90.0f, 0.0f));
                }

                // Issue #114: Crisp masked PNG label plate for non-corner special tile
                UMaterialInterface* SpLabelMat = CachedSpecialLabelMats.FindRef(TileIdx).Get();
                UStaticMesh* PlaneMesh = CachedPlaneMesh ? CachedPlaneMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
                if (SpLabelMat && PlaneMesh)
                {
                    UStaticMeshComponent* SpQuad = SpecialLabelQuads.FindRef(TileIdx).Get();
                    if (!SpQuad || !IsValid(SpQuad))
                    {
                        const FName BaseName(*FString::Printf(TEXT("SpecialLabelQuad_%d"), TileIdx));
                        SpQuad = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                        if (SpQuad)
                        {
                            SpQuad->SetupAttachment(SceneRoot);
                            SpQuad->SetMobility(EComponentMobility::Movable);
                            SpQuad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                            SpQuad->SetCastShadow(false);
                            SpQuad->RegisterComponent();
                            SpecialLabelQuads.Add(TileIdx, SpQuad);
                        }
                    }
                    if (SpQuad)
                    {
                        SpQuad->SetStaticMesh(PlaneMesh);
                        SpQuad->SetMaterial(0, SpLabelMat);
                        const float SpYawDeg = bHorizontalEdge ? 180.0f : 90.0f;
                        const double PlateW = 0.88 * TileSize;
                        const double PlateH = 0.31 * TileSize;
                        SpQuad->SetRelativeLocation(FVector(
                            CenterOpt->X - OutDirX * (0.34 * TileSize),
                            CenterOpt->Y - OutDirY * (0.34 * TileSize),
                            TileHeight + 2.55));
                        SpQuad->SetRelativeRotation(FRotator(0.0f, SpYawDeg, 0.0f));
                        SpQuad->SetRelativeScale3D(FVector(PlateW / BasicCubeSizeCm, PlateH / BasicCubeSizeCm, 1.0));
                        SpQuad->SetVisibility(true);
                    }
                    if (SLabel)
                    {
                        SLabel->SetVisibility(false);
                    }
                }
            }
            else
            {
                // Issue #114: Crisp masked PNG label plate for corner tiles (0, 10, 20, 30)
                UMaterialInterface* CrLabelMat = CachedCornerLabelMats.FindRef(TileIdx).Get();
                UStaticMesh* PlaneMesh = CachedPlaneMesh ? CachedPlaneMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
                if (CrLabelMat && PlaneMesh)
                {
                    UStaticMeshComponent* CrQuad = CornerLabelQuads.FindRef(TileIdx).Get();
                    if (!CrQuad || !IsValid(CrQuad))
                    {
                        const FName BaseName(*FString::Printf(TEXT("CornerLabelQuad_%d"), TileIdx));
                        CrQuad = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
                        if (CrQuad)
                        {
                            CrQuad->SetupAttachment(SceneRoot);
                            CrQuad->SetMobility(EComponentMobility::Movable);
                            CrQuad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                            CrQuad->SetCastShadow(false);
                            CrQuad->RegisterComponent();
                            CornerLabelQuads.Add(TileIdx, CrQuad);
                        }
                    }
                    if (CrQuad)
                    {
                        CrQuad->SetStaticMesh(PlaneMesh);
                        CrQuad->SetMaterial(0, CrLabelMat);
                        const double PlateW = 0.86 * TileSize;
                        const double PlateH = 0.30 * TileSize;
                        CrQuad->SetRelativeLocation(FVector(
                            CenterOpt->X - OutDirX * (0.28 * TileSize),
                            CenterOpt->Y - OutDirY * (0.28 * TileSize),
                            TileHeight + 2.65));
                        CrQuad->SetRelativeRotation(FRotator(0.0f, 135.0f, 0.0f));
                        CrQuad->SetRelativeScale3D(FVector(PlateW / BasicCubeSizeCm, PlateH / BasicCubeSizeCm, 1.0));
                        CrQuad->SetVisibility(true);
                    }
                    UTextRenderComponent* LegacyCorner = (TileIdx == 0) ? CornerLabel0.Get()
                        : ((TileIdx == 10) ? CornerLabel10.Get()
                        : ((TileIdx == 20) ? CornerLabel20.Get()
                        : ((TileIdx == 30) ? CornerLabel30.Get() : nullptr)));
                    if (LegacyCorner)
                    {
                        LegacyCorner->SetVisibility(false);
                    }
                }
            }
        }
    }

    auto PruneMap = [](auto& Map, const TSet<int32>& ActiveSet)
    {
        TArray<int32> Stale;
        for (const auto& Pair : Map)
        {
            if (!ActiveSet.Contains(Pair.Key) || !Pair.Value || !IsValid(Pair.Value))
            {
                if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
                Stale.Add(Pair.Key);
            }
        }
        for (const int32 K : Stale) { Map.Remove(K); }
    };
    PruneMap(TileColorStripComponents, ActiveStrips);
    PruneMap(SpecialTilePropComponents, ActiveSpecials);
    PruneMap(SpecialTileIconQuads, ActiveSpecials);
    PruneMap(SpecialTileAccentComponents, ActiveSpecials);
    PruneMap(SpecialTileLabelComponents, ActiveSpecialLabels);
    PruneMap(SpecialLabelQuads, ActiveSpecialLabels);
    TSet<int32> ActiveCorners = { 0, 10, 20, 30 };
    PruneMap(CornerLabelQuads, ActiveCorners);
}

void ABoardGenerator::SetupCenterAreaDecor()
{
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UMaterialInterface* BaseMat = ResolveOptionalBoardMaterial(MatBoardTileNormalPath);
    if (!CubeMesh)
    {
        return;
    }

    if (CenterTrimMesh)
    {
        CenterTrimMesh->SetStaticMesh(CubeMesh);
        if (UMaterialInstanceDynamic* TrimMat = EnsureDynamicMaterial(
            this, CenterTrimMaterial, ResolveOptionalBoardMaterial(MatBoardRimPath), CityGames::FColorRgb{ 0.78f, 0.62f, 0.24f }))
        {
            CenterTrimMesh->SetMaterial(0, TrimMat);
        }
        const double TrimSpan = 8.78 * TileSize;
        CenterTrimMesh->SetRelativeLocation(FVector(0.0, 0.0, TileHeight - 3.5));
        CenterTrimMesh->SetRelativeRotation(FRotator::ZeroRotator);
        CenterTrimMesh->SetRelativeScale3D(FVector(TrimSpan / BasicCubeSizeCm, TrimSpan / BasicCubeSizeCm, 0.08));
    }

    if (CenterInlayMesh)
    {
        CenterInlayMesh->SetStaticMesh(CubeMesh);
        if (UMaterialInstanceDynamic* InlayMat = EnsureDynamicMaterial(
            this, CenterInlayMaterial, BaseMat, CityGames::FColorRgb{ 0.032f, 0.115f, 0.082f }))
        {
            CenterInlayMesh->SetMaterial(0, InlayMat);
        }
        const double InlaySpan = 8.55 * TileSize;
        CenterInlayMesh->SetRelativeLocation(FVector(0.0, 0.0, TileHeight - 2.0));
        CenterInlayMesh->SetRelativeRotation(FRotator::ZeroRotator);
        CenterInlayMesh->SetRelativeScale3D(FVector(InlaySpan / BasicCubeSizeCm, InlaySpan / BasicCubeSizeCm, 0.08));
    }

    UStaticMesh* DeckMesh = CachedCardDeckMesh ? CachedCardDeckMesh.Get() : CubeMesh;
    const double DeckScale = CachedCardDeckMesh ? (1.12 * (TileSize / 200.0)) : (1.8 * (TileSize / 200.0));
    const double DeckOff = 2.30 * TileSize;
    const double DeckLabelZ = TileHeight + (CachedCardDeckMesh ? 32.0 * (TileSize / 200.0) : 18.0);

    if (CenterChanceDeckMesh)
    {
        CenterChanceDeckMesh->SetStaticMesh(DeckMesh);
        if (UMaterialInstanceDynamic* CMat = EnsureDynamicMaterial(
            this, CenterChanceDeckMaterial, BaseMat, CityGames::FColorRgb{ 0.96f, 0.50f, 0.12f }))
        {
            CenterChanceDeckMesh->SetMaterial(0, CMat);
        }
        CenterChanceDeckMesh->SetRelativeLocation(FVector(-DeckOff, DeckOff, TileHeight));
        CenterChanceDeckMesh->SetRelativeRotation(FRotator(0.0f, -45.0f, 0.0f));
        CenterChanceDeckMesh->SetRelativeScale3D(CachedCardDeckMesh ? FVector(DeckScale) : FVector(2.1 * (TileSize / 200.0), 1.35 * (TileSize / 200.0), 0.24));
    }
    if (CenterCommunityDeckMesh)
    {
        CenterCommunityDeckMesh->SetStaticMesh(DeckMesh);
        if (UMaterialInstanceDynamic* ComMat = EnsureDynamicMaterial(
            this, CenterCommunityDeckMaterial, BaseMat, CityGames::FColorRgb{ 0.14f, 0.36f, 0.78f }))
        {
            CenterCommunityDeckMesh->SetMaterial(0, ComMat);
        }
        CenterCommunityDeckMesh->SetRelativeLocation(FVector(DeckOff, -DeckOff, TileHeight));
        CenterCommunityDeckMesh->SetRelativeRotation(FRotator(0.0f, -45.0f, 0.0f));
        CenterCommunityDeckMesh->SetRelativeScale3D(CachedCardDeckMesh ? FVector(DeckScale) : FVector(2.1 * (TileSize / 200.0), 1.35 * (TileSize / 200.0), 0.24));
    }

    if (CenterChanceLabel)
    {
        CenterChanceLabel->SetWorldSize(static_cast<float>(38.0 * (TileSize / 200.0)));
        CenterChanceLabel->SetText(FText::FromString(TEXT("SANS ?")));
        CenterChanceLabel->SetRelativeLocation(FVector(-DeckOff, DeckOff, DeckLabelZ));
    }
    if (CenterCommunityLabel)
    {
        CenterCommunityLabel->SetWorldSize(static_cast<float>(30.0 * (TileSize / 200.0)));
        CenterCommunityLabel->SetText(FText::FromString(TEXT("TOPLULUK")));
        CenterCommunityLabel->SetRelativeLocation(FVector(DeckOff, -DeckOff, DeckLabelZ));
    }
    if (CenterLogoLabel)
    {
        CenterLogoLabel->SetWorldSize(static_cast<float>(112.0 * (TileSize / 200.0)));
        CenterLogoLabel->SetText(FText::FromString(TEXT("CITY GAMES")));
        CenterLogoLabel->SetRelativeLocation(FVector(0.0, -0.35 * TileSize, TileHeight + 4.0));
    }
    if (CenterSubtitleLabel)
    {
        CenterSubtitleLabel->SetWorldSize(static_cast<float>(52.0 * (TileSize / 200.0)));
        CenterSubtitleLabel->SetTextRenderColor(FColor(246, 240, 218));
        CenterSubtitleLabel->SetText(FText::FromString(IsUsingEuropeThemeLandmarks() ? TEXT("AVRUPA TURU") : TEXT("DUNYA TURU")));
        CenterSubtitleLabel->SetRelativeLocation(CachedCenterEmblemMat
            ? FVector(-1.15 * TileSize, -1.15 * TileSize, TileHeight + 4.0)
            : FVector(0.0, 0.35 * TileSize, TileHeight + 4.0));
    }

    // Issue #97: Bind real #84 PNG emblem & card-back artwork onto 3D center planes (yaw 135 deg = upright in FixedIsometric).
    UStaticMesh* PlaneMesh = CachedPlaneMesh ? CachedPlaneMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (PlaneMesh && CenterEmblemQuad && CachedCenterEmblemMat)
    {
        CenterEmblemQuad->SetStaticMesh(PlaneMesh);
        CenterEmblemQuad->SetMaterial(0, CachedCenterEmblemMat);
        const double EmblemScale = (3.4 * TileSize) / BasicCubeSizeCm;
        CenterEmblemQuad->SetRelativeLocation(FVector(0.0, -0.15 * TileSize, TileHeight + 3.2));
        CenterEmblemQuad->SetRelativeRotation(FRotator(0.0f, 135.0f, 0.0f));
        CenterEmblemQuad->SetRelativeScale3D(FVector(EmblemScale, EmblemScale, 1.0));
        CenterEmblemQuad->SetVisibility(true);
        if (CenterLogoLabel) { CenterLogoLabel->SetVisibility(false); }
    }
    if (PlaneMesh && CenterChanceTopQuad && CachedChanceCardTopMat)
    {
        CenterChanceTopQuad->SetStaticMesh(PlaneMesh);
        CenterChanceTopQuad->SetMaterial(0, CachedChanceCardTopMat);
        const double CardTopScale = (2.15 * TileSize) / BasicCubeSizeCm;
        CenterChanceTopQuad->SetRelativeLocation(FVector(-DeckOff, DeckOff, DeckLabelZ + 0.8));
        CenterChanceTopQuad->SetRelativeRotation(FRotator(0.0f, 135.0f, 0.0f));
        CenterChanceTopQuad->SetRelativeScale3D(FVector(CardTopScale, CardTopScale, 1.0));
        CenterChanceTopQuad->SetVisibility(true);
        if (CenterChanceLabel) { CenterChanceLabel->SetVisibility(false); }
    }
    if (PlaneMesh && CenterCommunityTopQuad && CachedCommunityCardTopMat)
    {
        CenterCommunityTopQuad->SetStaticMesh(PlaneMesh);
        CenterCommunityTopQuad->SetMaterial(0, CachedCommunityCardTopMat);
        const double CardTopScale = (2.15 * TileSize) / BasicCubeSizeCm;
        CenterCommunityTopQuad->SetRelativeLocation(FVector(DeckOff, -DeckOff, DeckLabelZ + 0.8));
        CenterCommunityTopQuad->SetRelativeRotation(FRotator(0.0f, 135.0f, 0.0f));
        CenterCommunityTopQuad->SetRelativeScale3D(FVector(CardTopScale, CardTopScale, 1.0));
        CenterCommunityTopQuad->SetVisibility(true);
        if (CenterCommunityLabel) { CenterCommunityLabel->SetVisibility(false); }
    }
}

void ABoardGenerator::ClearTileOwnershipMarkers()
{
    FlagAnims.Empty();
    for (auto& Pair : TileOwnershipFlags)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    TileOwnershipFlags.Empty();
    for (auto& Pair : TileOwnershipBorders)
    {
        if (Pair.Value && IsValid(Pair.Value)) { Pair.Value->DestroyComponent(); }
    }
    TileOwnershipBorders.Empty();
    TileOwnershipMaterials.Empty();
    TileOwnerPlayerIds.Empty();
}

void ABoardGenerator::UpdateTileOwnershipVisual(int32 TileIndex, int32 OwnerPlayerId, int32 OwnerProfileIndex, bool bAnimate)
{
    if (OwnerPlayerId < 0)
    {
        FlagAnims.Remove(TileIndex);
        TileOwnerPlayerIds.Remove(TileIndex);
        TileOwnershipMaterials.Remove(TileIndex);
        if (TObjectPtr<UStaticMeshComponent>* F = TileOwnershipFlags.Find(TileIndex))
        {
            if (*F && IsValid(*F)) { (*F)->DestroyComponent(); }
            TileOwnershipFlags.Remove(TileIndex);
        }
        if (TObjectPtr<UStaticMeshComponent>* B = TileOwnershipBorders.Find(TileIndex))
        {
            if (*B && IsValid(*B)) { (*B)->DestroyComponent(); }
            TileOwnershipBorders.Remove(TileIndex);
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

    const int32 SafeProfile = (OwnerProfileIndex >= 0 && OwnerProfileIndex < CityGames::MaxPawnPlayers)
        ? OwnerProfileIndex
        : (OwnerPlayerId % CityGames::MaxPawnPlayers);
    FLinearColor OwnerColor(0.20f, 0.62f, 0.94f);
    if (const auto Profile = CityGames::GetPawnVisualProfile(SafeProfile); Profile.has_value())
    {
        OwnerColor = FLinearColor(Profile->Color.R, Profile->Color.G, Profile->Color.B);
    }

    TObjectPtr<UMaterialInstanceDynamic>& OwnerMat = TileOwnershipMaterials.FindOrAdd(TileIndex);
    if (!OwnerMat)
    {
        if (UMaterialInterface* BasePawnMat = ResolveOptionalBoardMaterial(MatBoardPawnPath))
        {
            OwnerMat = UMaterialInstanceDynamic::Create(BasePawnMat, this);
        }
    }
    if (OwnerMat)
    {
        OwnerMat->SetVectorParameterValue(TEXT("Color"), OwnerColor);
    }
    TileOwnerPlayerIds.Add(TileIndex, OwnerPlayerId);

    double OutDirX = 0.0, OutDirY = 0.0;
    double TanDirX = 0.0, TanDirY = 0.0;
    bool bHorizontalEdge = false;
    float FlagYaw = 0.0f;
    if (GridOpt->Y == 0) { OutDirY = -1.0; TanDirX = 1.0; bHorizontalEdge = true; FlagYaw = 0.0f; }
    else if (GridOpt->X == 10) { OutDirX = 1.0; TanDirY = 1.0; FlagYaw = 90.0f; }
    else if (GridOpt->Y == 10) { OutDirY = 1.0; TanDirX = -1.0; bHorizontalEdge = true; FlagYaw = 180.0f; }
    else { OutDirX = -1.0; TanDirY = -1.0; FlagYaw = -90.0f; }

    UStaticMesh* FlagMesh = CachedOwnerFlagMesh ? CachedOwnerFlagMesh.Get() : (CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath));
    UStaticMeshComponent* FlagComp = TileOwnershipFlags.FindRef(TileIndex).Get();
    if (!FlagComp || !IsValid(FlagComp))
    {
        const FName BaseName(*FString::Printf(TEXT("OwnerFlag_%d"), TileIndex));
        FlagComp = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
        if (FlagComp)
        {
            FlagComp->SetupAttachment(SceneRoot);
            FlagComp->SetMobility(EComponentMobility::Movable);
            FlagComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            FlagComp->RegisterComponent();
            TileOwnershipFlags.Add(TileIndex, FlagComp);
        }
    }
    FVector DesiredFlagScale = FVector::OneVector;
    if (FlagComp && FlagMesh)
    {
        FlagComp->SetStaticMesh(FlagMesh);
        if (OwnerMat) { FlagComp->SetMaterial(0, OwnerMat); }
        const double OutOff = 0.30 * TileSize;
        const double TanOff = 0.34 * TileSize;
        if (CachedOwnerFlagMesh)
        {
            DesiredFlagScale = FVector(0.92 * (TileSize / 200.0));
            FlagComp->SetRelativeLocation(FVector(CenterOpt->X + OutDirX * OutOff + TanDirX * TanOff, CenterOpt->Y + OutDirY * OutOff + TanDirY * TanOff, TileHeight));
        }
        else
        {
            DesiredFlagScale = FVector(0.14 * (TileSize / 200.0), 0.14 * (TileSize / 200.0), 0.55 * (TileSize / 200.0));
            FlagComp->SetRelativeLocation(FVector(CenterOpt->X + OutDirX * OutOff + TanDirX * TanOff, CenterOpt->Y + OutDirY * OutOff + TanDirY * TanOff, TileHeight + 27.5 * (TileSize / 200.0)));
        }
        FlagComp->SetRelativeRotation(FRotator(0.0f, FlagYaw, 0.0f));
        FlagComp->SetRelativeScale3D(DesiredFlagScale);
    }

    // Outer rim colored ownership border bar
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    UStaticMeshComponent* BorderComp = TileOwnershipBorders.FindRef(TileIndex).Get();
    if (!BorderComp || !IsValid(BorderComp))
    {
        const FName BaseName(*FString::Printf(TEXT("OwnerBorder_%d"), TileIndex));
        BorderComp = NewObject<UStaticMeshComponent>(this, MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), BaseName));
        if (BorderComp)
        {
            BorderComp->SetupAttachment(SceneRoot);
            BorderComp->SetMobility(EComponentMobility::Movable);
            BorderComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            BorderComp->SetCastShadow(false);
            BorderComp->RegisterComponent();
            TileOwnershipBorders.Add(TileIndex, BorderComp);
        }
    }
    if (BorderComp && CubeMesh)
    {
        BorderComp->SetStaticMesh(CubeMesh);
        if (OwnerMat) { BorderComp->SetMaterial(0, OwnerMat); }
        const double RimOff = 0.455 * TileSize;
        BorderComp->SetRelativeLocation(FVector(CenterOpt->X + OutDirX * RimOff, CenterOpt->Y + OutDirY * RimOff, TileHeight + 1.4));
        BorderComp->SetRelativeRotation(FRotator::ZeroRotator);
        BorderComp->SetRelativeScale3D(bHorizontalEdge
            ? FVector((0.94 * TileSize) / BasicCubeSizeCm, (0.065 * TileSize) / BasicCubeSizeCm, 0.03)
            : FVector((0.065 * TileSize) / BasicCubeSizeCm, (0.94 * TileSize) / BasicCubeSizeCm, 0.03));
    }

    if (bAnimate && FlagComp)
    {
        FCityBuildingAnimState Pop;
        Pop.Component = FlagComp;
        Pop.TargetScale = DesiredFlagScale;
        Pop.ElapsedSec = 0.0;
        Pop.DurationSec = 0.36;
        FlagComp->SetRelativeScale3D(DesiredFlagScale * 0.2);
        FlagAnims.Add(TileIndex, Pop);
    }
}

void ABoardGenerator::SyncMonopolyTilesFromSnapshot(const TArray<FCityMonopolyTileState>& Tiles)
{
    for (const FCityMonopolyTileState& T : Tiles)
    {
        const int32 ExistingOwner = GetTileOwnerVisualPlayerId(T.TileIndex);
        if (ExistingOwner != T.OwnerPlayerId)
        {
            UpdateTileOwnershipVisual(T.TileIndex, T.OwnerPlayerId, T.OwnerProfileIndex, T.OwnerPlayerId >= 0);
        }
        if (GetTileBuildingTier(T.TileIndex) != T.Tier)
        {
            UpdateTileBuildingVisual(T.TileIndex, T.Tier, /*bAnimate=*/false);
        }
        if (IsTileMortgaged(T.TileIndex) != T.bMortgaged)
        {
            UpdateTileMortgageVisual(T.TileIndex, T.bMortgaged);
        }
    }
}

bool ABoardGenerator::PlayBoardSfx(int32 SfxKindId)
{
    if (SfxKindId <= 0 || SfxKindId >= static_cast<int32>(CityGames::ECitySfxKind::Count))
    {
        return false;
    }
    const CityGames::ECitySfxKind Kind = static_cast<CityGames::ECitySfxKind>(static_cast<uint8>(SfxKindId));
    float Gain = 0.0f;
    const double NowSec = (GetWorld() && GetWorld()->IsGameWorld()) ? GetWorld()->GetTimeSeconds() : AudioClockSec;
    AudioClockSec = FMath::Max(AudioClockSec, NowSec);
    if (!AudioScheduler.TryAcceptCue(Kind, AudioClockSec, AudioMixConfig, Gain))
    {
        return false;
    }
    ++PlayedSfxCount;
    LastPlayedSfxKind = SfxKindId;
    if (!IsRunningCommandlet())
    {
        if (UWorld* World = GetWorld(); World && World->IsGameWorld())
        {
            if (USoundWave* Sound = CachedSfxSounds.FindRef(SfxKindId).Get())
            {
                const float Pitch = (Kind == CityGames::ECitySfxKind::BuildDowngrade) ? 0.78f :
                                    (Kind == CityGames::ECitySfxKind::StartPass) ? 1.15f : 1.0f;
                UGameplayStatics::PlaySound2D(World, Sound, Gain, Pitch);
            }
        }
    }
    return true;
}

void ABoardGenerator::SetAudioMuted(bool bMute)
{
    AudioMixConfig.bMuted = bMute;
}

bool ABoardGenerator::ToggleAudioMute()
{
    return CityGames::ToggleAudioMute(AudioMixConfig);
}

bool ABoardGenerator::IsAudioMuted() const
{
    return AudioMixConfig.bMuted;
}

void ABoardGenerator::SetMasterVolume(float NewVolume)
{
    AudioMixConfig.MasterVolume = CityGames::ClampAudioUnit(NewVolume);
}

float ABoardGenerator::GetMasterVolume() const
{
    return AudioMixConfig.MasterVolume;
}

void ABoardGenerator::SetSfxVolume(float NewVolume)
{
    AudioMixConfig.SfxVolume = CityGames::ClampAudioUnit(NewVolume);
}

float ABoardGenerator::GetSfxVolume() const
{
    return AudioMixConfig.SfxVolume;
}

int32 ABoardGenerator::WorldPointToTileIndex(const FVector& WorldPoint) const
{
    const double SafeTileSize = (TileSize > 0.0 && FMath::IsFinite(TileSize)) ? TileSize : 200.0;
    const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
    const double OuterHalf = 5.5 * SafeTileSize;
    const double InnerHalf = 4.5 * SafeTileSize;
    if (FMath::Abs(Local.X) > OuterHalf || FMath::Abs(Local.Y) > OuterHalf)
    {
        return -1;
    }
    if (FMath::Abs(Local.X) < InnerHalf && FMath::Abs(Local.Y) < InnerHalf)
    {
        return -1;
    }
    const int32 GX = FMath::Clamp(FMath::FloorToInt((Local.X + OuterHalf) / SafeTileSize), 0, 10);
    const int32 GY = FMath::Clamp(FMath::FloorToInt((Local.Y + OuterHalf) / SafeTileSize), 0, 10);
    for (int32 Idx = 0; Idx < CityGames::TileCount; ++Idx)
    {
        if (const auto Pos = CityGames::GetTilePosition(Idx); Pos.has_value() && Pos->X == GX && Pos->Y == GY)
        {
            return Idx;
        }
    }
    return -1;
}

void ABoardGenerator::UpdateTileHighlightRing(
    UStaticMeshComponent* RingMesh,
    TObjectPtr<UMaterialInstanceDynamic>& RingMat,
    int32 TileIndex,
    const FLinearColor& Color,
    double ZOffset,
    double ScaleFrac)
{
    if (!RingMesh)
    {
        return;
    }
    if (TileIndex < 0 || TileIndex >= CityGames::TileCount)
    {
        RingMesh->SetVisibility(false);
        return;
    }
    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = TileSize;
    Config.TileHeight = TileHeight;
    const auto CenterOpt = CityGames::TileIndexToWorldCenter(TileIndex, Config);
    UStaticMesh* CubeMesh = CachedCubeMesh ? CachedCubeMesh.Get() : LoadObject<UStaticMesh>(nullptr, CubeMeshPath);
    if (!CenterOpt.has_value() || !CubeMesh)
    {
        RingMesh->SetVisibility(false);
        return;
    }
    RingMesh->SetStaticMesh(CubeMesh);
    if (!RingMat)
    {
        if (UMaterialInterface* BaseMat = ResolveOptionalBoardMaterial(MatBoardTileNormalPath))
        {
            RingMat = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
    }
    if (RingMat)
    {
        RingMat->SetVectorParameterValue(TEXT("Color"), Color);
        RingMesh->SetMaterial(0, RingMat);
    }
    RingMesh->SetRelativeLocation(FVector(CenterOpt->X, CenterOpt->Y, TileHeight + ZOffset));
    RingMesh->SetRelativeRotation(FRotator::ZeroRotator);
    RingMesh->SetRelativeScale3D(FVector((ScaleFrac * TileSize) / BasicCubeSizeCm, (ScaleFrac * TileSize) / BasicCubeSizeCm, 0.018));
    RingMesh->SetVisibility(true);
}

void ABoardGenerator::SetHoveredTileIndex(int32 TileIndex)
{
    const int32 Valid = (TileIndex >= 0 && TileIndex < CityGames::TileCount) ? TileIndex : -1;
    if (HoveredTileIndex == Valid)
    {
        return;
    }
    HoveredTileIndex = Valid;
    UpdateTileHighlightRing(TileHoverRingMesh, TileHoverRingMaterial, HoveredTileIndex, FLinearColor(0.36f, 0.80f, 1.0f), 1.6, 0.99);
}

void ABoardGenerator::SetSelectedTileIndex(int32 TileIndex)
{
    const int32 Valid = (TileIndex >= 0 && TileIndex < CityGames::TileCount) ? TileIndex : -1;
    if (SelectedTileIndex == Valid)
    {
        return;
    }
    SelectedTileIndex = Valid;
    UpdateTileHighlightRing(TileSelectedRingMesh, TileSelectedRingMaterial, SelectedTileIndex, FLinearColor(0.98f, 0.82f, 0.22f), 2.1, 1.01);
}

void ABoardGenerator::SetAnimationSpeedMultiplier(float NewMultiplier)
{
    AnimationSpeedMultiplier = FMath::IsFinite(NewMultiplier) ? FMath::Clamp(NewMultiplier, 0.5f, 3.0f) : 1.0f;
    for (auto& Pair : VisualPawns)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->SetAnimationSpeedMultiplier(AnimationSpeedMultiplier);
        }
    }
}

float ABoardGenerator::ToggleAnimationSpeed()
{
    SetAnimationSpeedMultiplier((AnimationSpeedMultiplier >= 1.5f) ? 1.0f : 2.0f);
    return AnimationSpeedMultiplier;
}
