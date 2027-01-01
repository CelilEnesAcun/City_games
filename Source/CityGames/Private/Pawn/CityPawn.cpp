#include "Pawn/CityPawn.h"

#include "Board/BoardGenerator.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

#include "CityAnimationEffects.h"
#include "CityPawnVisual.h"
#include "CityUiLayoutAnim.h"

#include <string>

namespace
{
    constexpr double BasicShapeSizeCm = 100.0;
    const TCHAR* BasicMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

    const TCHAR* GetMeshPathForShape(CityGames::EPawnShape Shape)
    {
        switch (Shape)
        {
        case CityGames::EPawnShape::Cylinder:
            return TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
        case CityGames::EPawnShape::Cube:
            return TEXT("/Engine/BasicShapes/Cube.Cube");
        case CityGames::EPawnShape::Cone:
            return TEXT("/Engine/BasicShapes/Cone.Cone");
        case CityGames::EPawnShape::Diamond:
            return TEXT("/Engine/BasicShapes/Sphere.Sphere");
        case CityGames::EPawnShape::Star:
            return TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
        default:
            return TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
        }
    }
}

ACityPawn::ACityPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    SetActorEnableCollision(false);

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    PawnMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PawnMesh"));
    PawnMesh->SetupAttachment(SceneRoot);
    PawnMesh->SetMobility(EComponentMobility::Movable);
    PawnMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    ShadowDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowDisc"));
    ShadowDisc->SetupAttachment(SceneRoot);
    ShadowDisc->SetMobility(EComponentMobility::Movable);
    ShadowDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShadowDisc->SetCastShadow(false);
    ShadowDisc->SetVisibility(false);

    ActiveTurnHalo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ActiveTurnHalo"));
    ActiveTurnHalo->SetupAttachment(SceneRoot);
    ActiveTurnHalo->SetMobility(EComponentMobility::Movable);
    ActiveTurnHalo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ActiveTurnHalo->SetCastShadow(false);
    ActiveTurnHalo->SetVisibility(false);

    StepRingDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StepRingDisc"));
    StepRingDisc->SetupAttachment(SceneRoot);
    StepRingDisc->SetMobility(EComponentMobility::Movable);
    StepRingDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    StepRingDisc->SetCastShadow(false);
    StepRingDisc->SetVisibility(false);

    LabelComponent = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LabelComponent"));
    LabelComponent->SetupAttachment(SceneRoot);
    LabelComponent->SetMobility(EComponentMobility::Movable);
    LabelComponent->SetHorizontalAlignment(EHTA_Center);
    LabelComponent->SetVerticalAlignment(EVRTA_TextCenter);
    LabelComponent->SetWorldSize(42.0f);
    LabelComponent->SetTextRenderColor(FColor::White);
    LabelComponent->SetRelativeRotation(FRotator(52.0, -45.0, 0.0));
    LabelComponent->SetRelativeLocation(FVector(0.0, 0.0, PawnHeight * 0.65 + 24.0));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMesh = CylinderFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMesh = CubeFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (ConeFinder.Succeeded())
    {
        ConeMesh = ConeFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereFinder.Succeeded())
    {
        SphereMesh = SphereFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(BasicMaterialPath);
    if (BaseMatFinder.Succeeded())
    {
        CachedBaseShapeMaterial = BaseMatFinder.Object;
    }

    const TCHAR* CustomPawnPaths[5] = {
        TEXT("/Game/Art/BoardProps/SM_Pawn_Crown.SM_Pawn_Crown"),
        TEXT("/Game/Art/BoardProps/SM_Pawn_Car.SM_Pawn_Car"),
        TEXT("/Game/Art/BoardProps/SM_Pawn_Rocket.SM_Pawn_Rocket"),
        TEXT("/Game/Art/BoardProps/SM_Pawn_Diamond.SM_Pawn_Diamond"),
        TEXT("/Game/Art/BoardProps/SM_Pawn_Knight.SM_Pawn_Knight"),
    };
    CustomPawnMeshes.SetNum(5);
    for (int32 Idx = 0; Idx < 5; ++Idx)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> PFinder(CustomPawnPaths[Idx]);
        if (PFinder.Succeeded())
        {
            CustomPawnMeshes[Idx] = PFinder.Object;
        }
    }
}

bool ACityPawn::ConfigureForPlayer(int32 InPlayerId)
{
    return ConfigureForRosterPlayer(InPlayerId, InPlayerId);
}

bool ACityPawn::ConfigureForRosterPlayer(int32 NetworkId, int32 ProfileId)
{
    if (NetworkId < 0)
    {
        return false;
    }
    const auto Profile = CityGames::GetPawnVisualProfile(ProfileId);
    if (!Profile.has_value())
    {
        return false;
    }

    PlayerId = NetworkId;
    VisualProfileId = ProfileId;
    const std::string TagUtf8(Profile->ShortTag);
    ShortTag = FString(UTF8_TO_TCHAR(TagUtf8.c_str()));

    if (PawnMesh)
    {
        UStaticMesh* Mesh = (CustomPawnMeshes.IsValidIndex(ProfileId) && CustomPawnMeshes[ProfileId])
            ? CustomPawnMeshes[ProfileId].Get()
            : nullptr;
        if (!Mesh)
        {
            switch (Profile->Shape)
            {
            case CityGames::EPawnShape::Cylinder:
            case CityGames::EPawnShape::Star:
                Mesh = CylinderMesh.Get();
                break;
            case CityGames::EPawnShape::Cube:
                Mesh = CubeMesh.Get();
                break;
            case CityGames::EPawnShape::Cone:
                Mesh = ConeMesh.Get();
                break;
            case CityGames::EPawnShape::Diamond:
                Mesh = SphereMesh.Get();
                break;
            default:
                Mesh = CylinderMesh.Get();
                break;
            }
        }
        if (!Mesh)
        {
            Mesh = LoadObject<UStaticMesh>(nullptr, GetMeshPathForShape(Profile->Shape));
        }
        if (Mesh)
        {
            PawnMesh->SetStaticMesh(Mesh);
        }

        double RadiusScale = (PawnRadius * 2.0) / BasicShapeSizeCm;
        double HeightScale = PawnHeight / BasicShapeSizeCm;
        if (Profile->Shape == CityGames::EPawnShape::Star)
        {
            RadiusScale *= 0.85;
            HeightScale *= 1.15;
        }
        PawnMesh->SetRelativeScale3D(FVector(RadiusScale, RadiusScale, HeightScale));
        const double MeshRelativeZ = (HeightScale * BasicShapeSizeCm - PawnHeight) * 0.5;
        PawnMesh->SetRelativeLocation(FVector(0.0, 0.0, MeshRelativeZ));
        BasePawnScale = FVector(RadiusScale, RadiusScale, HeightScale);
        BaseMeshRelZ = MeshRelativeZ;

        if (ShadowDisc)
        {
            UStaticMesh* DiscMesh = CylinderMesh.Get() ? CylinderMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
            if (DiscMesh)
            {
                ShadowDisc->SetStaticMesh(DiscMesh);
            }
            const double ShadowScale = (PawnRadius * 2.15) / BasicShapeSizeCm;
            ShadowDisc->SetRelativeScale3D(FVector(ShadowScale, ShadowScale, 0.015));
            ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 + 1.5));
            if (!ShadowMaterial)
            {
                UMaterialInterface* BaseMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
                if (BaseMat)
                {
                    ShadowMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
                }
            }
            if (ShadowMaterial)
            {
                ShadowMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.08f, 0.14f));
                ShadowDisc->SetMaterial(0, ShadowMaterial);
            }
        }

        if (LabelComponent)
        {
            LabelComponent->SetText(FText::FromString(ShortTag));
            LabelComponent->SetRelativeLocation(FVector(0.0, 0.0, MeshRelativeZ + HeightScale * BasicShapeSizeCm * 0.5 + 24.0));
            LabelComponent->SetRelativeRotation(FRotator(52.0, -45.0, 0.0));
        }

        if (!PawnMaterial)
        {
            // Temporarily use BasicShapeMaterial until M_Board_Pawn MP_BASE_COLOR pin ("") is fixed in #100.
            UMaterialInterface* BaseMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
            if (BaseMat)
            {
                PawnMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
            }
        }

        if (PawnMaterial)
        {
            PawnMaterial->SetVectorParameterValue(
                TEXT("Color"),
                FLinearColor(Profile->Color.R, Profile->Color.G, Profile->Color.B));
            PawnMesh->SetMaterial(0, PawnMaterial);
        }
    }

    return true;
}

bool ACityPawn::PlaceOnBoardTile(
    const ABoardGenerator* Board,
    int32 TileIndex,
    int32 SlotInTile,
    int32 TotalOnTile)
{
    if (!Board)
    {
        return false;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = Board->GetTileSize();
    Config.TileHeight = Board->GetTileHeight();

    const auto Placement = CityGames::ComputePawnPlacement(
        VisualProfileId,
        TileIndex,
        SlotInTile,
        TotalOnTile,
        PawnHeight,
        PawnRadius,
        Config);

    if (!Placement.has_value())
    {
        return false;
    }

    const FVector LocalPos(
        Placement->WorldPosition.X,
        Placement->WorldPosition.Y,
        Placement->WorldPosition.Z);
    bHopping = false;
    bArcFlying = false;
    LastHopStepSoundIndex = -1;
    StepRingTimerSec = 0.0;
    SharedHopState.bPlaying = false;
    SharedHopState.TotalSteps = 0;
    HopTargets.Empty();
    HopStepIndex = 0;
    HopElapsedSec = 0.0;
    CurrentHopZOffset = 0.0;
    GroundTileHeight = Board->GetTileHeight();
    CurrentHeadingYawDeg = CityGames::ComputePawnEdgeFacingYawDeg(TileIndex, (TileIndex + 1) % CityGames::TileCount);
    if (PawnMesh)
    {
        PawnMesh->SetRelativeScale3D(BasePawnScale);
        PawnMesh->SetRelativeLocation(FVector(0.0, 0.0, BaseMeshRelZ));
        PawnMesh->SetRelativeRotation(FRotator(0.0, CurrentHeadingYawDeg, 0.0));
    }
    if (ShadowDisc)
    {
        const double RestShadowScale = (PawnRadius * 2.15) / BasicShapeSizeCm;
        ShadowDisc->SetRelativeScale3D(FVector(RestShadowScale, RestShadowScale, 0.015));
        ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 + 1.5));
        ShadowDisc->SetVisibility(false);
    }
    if (StepRingDisc)
    {
        StepRingDisc->SetVisibility(false);
    }
    SetActorLocation(Board->GetActorTransform().TransformPosition(LocalPos));
    CurrentTileIndex = TileIndex;
    return true;
}

void ACityPawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const double ScaledDt = static_cast<double>(DeltaTime) * static_cast<double>(AnimationSpeedMultiplier);
    if (bHopping)
    {
        AdvanceHopAnimation(ScaledDt);
    }
    else if (bArcFlying)
    {
        AdvanceArcFlightAnimation(ScaledDt);
    }
    if (StepRingTimerSec > 0.0 && StepRingDisc)
    {
        StepRingTimerSec = FMath::Max(0.0, StepRingTimerSec - ScaledDt);
        if (StepRingTimerSec <= 0.0)
        {
            StepRingDisc->SetVisibility(false);
        }
        else
        {
            const double Alpha = 1.0 - (StepRingTimerSec / FMath::Max(0.01, StepRingDurationSec));
            const double RingScale = ((PawnRadius * 2.0) / BasicShapeSizeCm) * (0.85 + 1.25 * Alpha);
            StepRingDisc->SetRelativeScale3D(FVector(RingScale, RingScale, 0.018));
            StepRingDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 - CurrentHopZOffset + 1.8));
            StepRingDisc->SetVisibility(true);
        }
    }
    if (bActiveTurnHighlighted && ActiveTurnHalo && ActiveTurnHalo->IsVisible())
    {
        ActiveHaloPulseSec += DeltaTime;
        const double Pulse = 1.0 + 0.14 * FMath::Sin(ActiveHaloPulseSec * 4.2f);
        const double BaseScale = (PawnRadius * 2.85) / BasicShapeSizeCm;
        ActiveTurnHalo->SetRelativeScale3D(FVector(BaseScale * Pulse, BaseScale * Pulse, 0.02));
    }
}

void ACityPawn::SetActiveTurnHighlight(bool bActive)
{
    bActiveTurnHighlighted = bActive;
    if (!ActiveTurnHalo)
    {
        return;
    }
    if (!bActive)
    {
        ActiveTurnHalo->SetVisibility(false);
        return;
    }
    if (UStaticMesh* DiscMesh = CylinderMesh.Get() ? CylinderMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
    {
        ActiveTurnHalo->SetStaticMesh(DiscMesh);
    }
    if (!ActiveTurnHaloMaterial)
    {
        UMaterialInterface* BaseMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
        if (BaseMat)
        {
            ActiveTurnHaloMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
    }
    if (ActiveTurnHaloMaterial)
    {
        ActiveTurnHaloMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.98f, 0.84f, 0.24f));
        ActiveTurnHalo->SetMaterial(0, ActiveTurnHaloMaterial);
    }
    const double BaseScale = (PawnRadius * 2.85) / BasicShapeSizeCm;
    ActiveTurnHalo->SetRelativeScale3D(FVector(BaseScale, BaseScale, 0.02));
    ActiveTurnHalo->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 + 1.2));
    ActiveTurnHalo->SetVisibility(true);
}

void ACityPawn::SetAnimationSpeedMultiplier(float NewMultiplier)
{
    AnimationSpeedMultiplier = FMath::IsFinite(NewMultiplier) ? FMath::Clamp(NewMultiplier, 0.5f, 3.0f) : 1.0f;
}

void ACityPawn::OrientLabelTowardYaw(double CameraYawDeg)
{
    if (LabelComponent)
    {
        LabelComponent->SetRelativeRotation(FRotator(52.0, CameraYawDeg, 0.0));
    }
}

bool ACityPawn::StartHopMoveToTile(
    ABoardGenerator* Board,
    int32 TargetTileIndex,
    int32 SlotInTile,
    int32 TotalOnTile)
{
    if (!Board || TargetTileIndex < 0 || TargetTileIndex >= CityGames::TileCount)
    {
        return false;
    }

    if (CurrentTileIndex == TargetTileIndex)
    {
        bLastMovePassedStart = false;
        return PlaceOnBoardTile(Board, TargetTileIndex, SlotInTile, TotalOnTile);
    }

    const TArray<int32> Path = StartClockwiseMoveToTile(Board, TargetTileIndex);
    if (Path.Num() == 0)
    {
        bLastMovePassedStart = false;
        return PlaceOnBoardTile(Board, TargetTileIndex, SlotInTile, TotalOnTile);
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = Board->GetTileSize();
    Config.TileHeight = Board->GetTileHeight();
    GroundTileHeight = Board->GetTileHeight();

    HopTargets.Reset(Path.Num());
    bLastMovePassedStart = false;
    for (int32 i = 0; i < Path.Num(); ++i)
    {
        const int32 StepTile = Path[i];
        if (StepTile == 0 && CurrentTileIndex != 0)
        {
            bLastMovePassedStart = true;
        }
        const int32 StepSlot = (i == Path.Num() - 1) ? SlotInTile : 0;
        const int32 StepTotal = (i == Path.Num() - 1) ? TotalOnTile : 1;
        const auto Placement = CityGames::ComputePawnPlacement(
            VisualProfileId, StepTile, StepSlot, StepTotal, PawnHeight, PawnRadius, Config);
        if (!Placement.has_value())
        {
            continue;
        }
        const FVector LocalPos(Placement->WorldPosition.X, Placement->WorldPosition.Y, Placement->WorldPosition.Z);
        HopTargets.Add(Board->GetActorTransform().TransformPosition(LocalPos));
    }

    if (HopTargets.Num() == 0)
    {
        return PlaceOnBoardTile(Board, TargetTileIndex, SlotInTile, TotalOnTile);
    }

    HopStartPos = GetActorLocation();
    HopStartPos.Z = Board->GetActorTransform().TransformPosition(FVector(0.0, 0.0, GroundTileHeight + PawnHeight * 0.5)).Z;
    HopStepIndex = 0;
    LastHopStepSoundIndex = -1;
    HopElapsedSec = 0.0;
    CurrentHopZOffset = 0.0;
    bArcFlying = false;
    HopTargetSlot = SlotInTile;
    HopTargetTotal = TotalOnTile;
    HopFinalTileIndex = TargetTileIndex;
    HopHeightCm = FMath::Clamp(Board->GetTileSize() * 0.48, 65.0, 140.0);
    const int32 StepCount = Path.Num();
    const double SafeStepDur = FMath::IsFinite(MoveStepDurationSec) ? FMath::Max(0.08, MoveStepDurationSec) : 0.18;
    SharedHopState.StartHop(CurrentTileIndex, StepCount, CityGames::TileCount, static_cast<float>(SafeStepDur), static_cast<float>(HopHeightCm));
    bHopping = SharedHopState.bPlaying;
    HopOwnerBoard = Board;
    CurrentTileIndex = TargetTileIndex;

    if (StepRingDisc)
    {
        if (UStaticMesh* DiscMesh = CylinderMesh.Get() ? CylinderMesh.Get() : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
        {
            StepRingDisc->SetStaticMesh(DiscMesh);
        }
        if (!StepRingMaterial)
        {
            UMaterialInterface* BaseMat = CachedBaseShapeMaterial ? CachedBaseShapeMaterial.Get() : LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath);
            if (BaseMat)
            {
                StepRingMaterial = UMaterialInstanceDynamic::Create(BaseMat, this);
            }
        }
        if (StepRingMaterial)
        {
            StepRingMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.94f, 0.62f));
            StepRingDisc->SetMaterial(0, StepRingMaterial);
        }
    }

    if (ShadowDisc)
    {
        ShadowDisc->SetVisibility(true);
    }

    return true;
}

bool ACityPawn::StartArcFlightToTile(
    ABoardGenerator* Board,
    int32 TargetTileIndex,
    int32 SlotInTile,
    int32 TotalOnTile,
    double DurationSec)
{
    if (!Board || TargetTileIndex < 0 || TargetTileIndex >= CityGames::TileCount)
    {
        return false;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = Board->GetTileSize();
    Config.TileHeight = Board->GetTileHeight();
    const auto Placement = CityGames::ComputePawnPlacement(
        VisualProfileId, TargetTileIndex, SlotInTile, TotalOnTile, PawnHeight, PawnRadius, Config);
    if (!Placement.has_value())
    {
        return false;
    }

    bHopping = false;
    bLastMovePassedStart = false;
    HopTargets.Empty();
    ArcStartPos = GetActorLocation();
    ArcEndPos = Board->GetActorTransform().TransformPosition(
        FVector(Placement->WorldPosition.X, Placement->WorldPosition.Y, Placement->WorldPosition.Z));
    ArcElapsedSec = 0.0;
    ArcDurationSec = FMath::IsFinite(DurationSec) ? FMath::Clamp(DurationSec, 0.25, 1.5) : 0.55;
    ArcPeakHeightCm = FMath::Clamp(Board->GetTileSize() * 2.1, 240.0, 460.0);
    CurrentHopZOffset = 0.0;
    bArcFlying = true;
    ArcOwnerBoard = Board;
    CurrentTileIndex = TargetTileIndex;

    const FVector Delta = ArcEndPos - ArcStartPos;
    if (Delta.Size2D() > 1.0)
    {
        CurrentHeadingYawDeg = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
        if (PawnMesh)
        {
            PawnMesh->SetRelativeRotation(FRotator(-12.0, CurrentHeadingYawDeg, 0.0));
        }
    }
    if (ShadowDisc)
    {
        ShadowDisc->SetVisibility(true);
    }
    return true;
}

bool ACityPawn::AdvanceArcFlightAnimation(double DeltaTime)
{
    if (!bArcFlying || !FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return false;
    }

    ArcElapsedSec += FMath::Max(0.0, DeltaTime);
    const double T = FMath::Clamp(ArcElapsedSec / FMath::Max(0.05, ArcDurationSec), 0.0, 1.0);
    const double SmoothT = T * T * (3.0 - 2.0 * T);
    const double Arc = 4.0 * T * (1.0 - T);

    if (T >= 1.0)
    {
        SetActorLocation(ArcEndPos);
        bArcFlying = false;
        CurrentHopZOffset = 0.0;
        if (PawnMesh)
        {
            PawnMesh->SetRelativeScale3D(BasePawnScale);
            PawnMesh->SetRelativeRotation(FRotator(0.0, CurrentHeadingYawDeg, 0.0));
        }
        if (ShadowDisc)
        {
            const double RestShadowScale = (PawnRadius * 2.15) / BasicShapeSizeCm;
            ShadowDisc->SetRelativeScale3D(FVector(RestShadowScale, RestShadowScale, 0.015));
            ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 + 1.5));
            ShadowDisc->SetVisibility(false);
        }
        if (ABoardGenerator* Board = ArcOwnerBoard.Get())
        {
            Board->PlayBoardSfx(static_cast<int32>(CityGames::ECitySfxKind::PawnHop));
        }
        StepRingTimerSec = StepRingDurationSec;
        return true;
    }

    CurrentHopZOffset = ArcPeakHeightCm * Arc;
    FVector NewLoc = FMath::Lerp(ArcStartPos, ArcEndPos, SmoothT);
    NewLoc.Z += CurrentHopZOffset;
    SetActorLocation(NewLoc);

    if (PawnMesh)
    {
        const double Pitch = FMath::Lerp(-18.0, 14.0, T);
        PawnMesh->SetRelativeRotation(FRotator(Pitch, CurrentHeadingYawDeg, 0.0));
    }
    if (ShadowDisc)
    {
        const double ShadowScale = (PawnRadius * 2.15 * (1.0 - 0.40 * Arc)) / BasicShapeSizeCm;
        ShadowDisc->SetRelativeScale3D(FVector(ShadowScale, ShadowScale, 0.015));
        ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 - CurrentHopZOffset + 2.0));
        ShadowDisc->SetVisibility(true);
    }
    return false;
}

bool ACityPawn::UpdateActiveHopFinalSlot(
    const ABoardGenerator* Board,
    int32 TileIndex,
    int32 SlotInTile,
    int32 TotalOnTile)
{
    if (!Board || !bHopping || HopTargets.Num() == 0)
    {
        return false;
    }

    CityGames::FBoardLayoutConfig Config;
    Config.TileSize = Board->GetTileSize();
    Config.TileHeight = Board->GetTileHeight();
    const auto Placement = CityGames::ComputePawnPlacement(
        VisualProfileId, TileIndex, SlotInTile, TotalOnTile, PawnHeight, PawnRadius, Config);
    if (!Placement.has_value())
    {
        return false;
    }
    const FVector LocalPos(Placement->WorldPosition.X, Placement->WorldPosition.Y, Placement->WorldPosition.Z);
    HopTargets.Last() = Board->GetActorTransform().TransformPosition(LocalPos);
    HopTargetSlot = SlotInTile;
    HopTargetTotal = TotalOnTile;
    return true;
}

bool ACityPawn::AdvanceHopAnimation(double DeltaTime)
{
    if (!bHopping || HopTargets.Num() == 0 || !FMath::IsFinite(DeltaTime) || DeltaTime < 0.0)
    {
        return false;
    }

    const CityGames::FPawnHopSample Sample = SharedHopState.Tick(static_cast<float>(DeltaTime));
    const bool bPassedStartNow = Sample.bPassedStart || bLastMovePassedStart;
    if (Sample.bPassedStart)
    {
        bLastMovePassedStart = true;
        if (ABoardGenerator* Board = HopOwnerBoard.Get())
        {
            if (!Board->IsStartPassFlashing())
            {
                Board->TriggerStartPassFlash();
            }
        }
    }
    if (Sample.bFinished)
    {
        if (ABoardGenerator* Board = HopOwnerBoard.Get())
        {
            Board->PlayBoardSfx(static_cast<int32>(CityGames::ECitySfxKind::PawnHop));
        }
        SetActorLocation(HopTargets.Last());
        bHopping = false;
        HopTargets.Empty();
        HopStepIndex = 0;
        HopElapsedSec = 0.0;
        CurrentHopZOffset = 0.0;
        if (PawnMesh)
        {
            PawnMesh->SetRelativeScale3D(BasePawnScale);
            PawnMesh->SetRelativeLocation(FVector(0.0, 0.0, BaseMeshRelZ));
            PawnMesh->SetRelativeRotation(FRotator(0.0, CurrentHeadingYawDeg, 0.0));
        }
        if (ShadowDisc)
        {
            const double RestShadowScale = (PawnRadius * 2.15) / BasicShapeSizeCm;
            ShadowDisc->SetRelativeScale3D(FVector(RestShadowScale, RestShadowScale, 0.015));
            ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 + 1.5));
            ShadowDisc->SetVisibility(false);
        }
        LastHopStepSoundIndex = -1;
        StepRingTimerSec = StepRingDurationSec;
        return bPassedStartNow;
    }

    const int32 StepIdx = FMath::Clamp(
        (Sample.FromTile - SharedHopState.StartTile + SharedHopState.BoardTileCount) % SharedHopState.BoardTileCount,
        0,
        HopTargets.Num() - 1);
    if (StepIdx > LastHopStepSoundIndex)
    {
        if (LastHopStepSoundIndex >= 0)
        {
            if (ABoardGenerator* Board = HopOwnerBoard.Get())
            {
                Board->PlayBoardSfx(static_cast<int32>(CityGames::ECitySfxKind::PawnHop));
            }
            StepRingTimerSec = StepRingDurationSec;
        }
        LastHopStepSoundIndex = StepIdx;
    }
    const FVector SegStart = (StepIdx == 0) ? HopStartPos : HopTargets[StepIdx - 1];
    const FVector& SegEnd = HopTargets[StepIdx];
    const FVector SegDelta = SegEnd - SegStart;
    if (SegDelta.Size2D() > 1.0)
    {
        const double TargetYaw = FMath::RadiansToDegrees(FMath::Atan2(SegDelta.Y, SegDelta.X));
        CurrentHeadingYawDeg = TargetYaw;
    }
    const double RawAlpha = FMath::Clamp(static_cast<double>(Sample.SegmentProgress), 0.0, 1.0);
    const double SmoothAlpha = RawAlpha * RawAlpha * (3.0 - 2.0 * RawAlpha);
    const double Arc = (HopHeightCm > 0.0) ? static_cast<double>(Sample.ArcHeight) / HopHeightCm : 0.0;

    CurrentHopZOffset = static_cast<double>(Sample.ArcHeight);
    FVector NewLoc = FMath::Lerp(SegStart, SegEnd, SmoothAlpha);
    NewLoc.Z += CurrentHopZOffset;
    SetActorLocation(NewLoc);

    if (PawnMesh)
    {
        double StretchZ = 1.0 + 0.16 * Arc;
        if (RawAlpha > 0.85)
        {
            const double LandT = (RawAlpha - 0.85) / 0.15;
            StretchZ = 1.0 - 0.12 * FMath::Sin(LandT * PI);
        }
        const double SquashXY = 1.0 / FMath::Sqrt(FMath::Max(0.5, StretchZ));
        const double LeanPitch = 9.0 * FMath::Sin(RawAlpha * PI);
        PawnMesh->SetRelativeScale3D(FVector(BasePawnScale.X * SquashXY, BasePawnScale.Y * SquashXY, BasePawnScale.Z * StretchZ));
        PawnMesh->SetRelativeRotation(FRotator(LeanPitch, CurrentHeadingYawDeg, 0.0));
    }

    if (ShadowDisc)
    {
        const double ShadowScale = (PawnRadius * 2.15 * (1.0 - 0.25 * Arc)) / BasicShapeSizeCm;
        ShadowDisc->SetRelativeScale3D(FVector(ShadowScale, ShadowScale, 0.015));
        ShadowDisc->SetRelativeLocation(FVector(0.0, 0.0, -PawnHeight * 0.5 - CurrentHopZOffset + 2.0));
        ShadowDisc->SetVisibility(true);
    }

    return bPassedStartNow;
}

TArray<int32> ACityPawn::StartClockwiseMoveToTile(const ABoardGenerator* Board, int32 TargetTileIndex)
{
    ActiveMovePath.Reset();

    if (!Board)
    {
        return ActiveMovePath;
    }

    const CityGames::FMoveAnimationTrack Track =
        CityGames::BuildPawnMoveAnimation(CurrentTileIndex, TargetTileIndex, MoveStepDurationSec);

    ActiveMovePath.Reserve(static_cast<int32>(Track.StepTiles.size()));
    for (const int32 StepTile : Track.StepTiles)
    {
        ActiveMovePath.Add(StepTile);
    }

    return ActiveMovePath;
}

bool ACityPawn::SnapToTargetTile(
    const ABoardGenerator* Board,
    int32 TileIndex,
    int32 SlotInTile,
    int32 TotalOnTile)
{
    ActiveMovePath.Empty();
    return PlaceOnBoardTile(Board, TileIndex, SlotInTile, TotalOnTile);
}
