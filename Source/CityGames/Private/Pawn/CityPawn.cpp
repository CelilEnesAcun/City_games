#include "Pawn/CityPawn.h"

#include "Board/BoardGenerator.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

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
    PrimaryActorTick.bCanEverTick = false;
    SetActorEnableCollision(false);

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    PawnMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PawnMesh"));
    PawnMesh->SetupAttachment(SceneRoot);
    PawnMesh->SetMobility(EComponentMobility::Movable);
    PawnMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    LabelComponent = CreateDefaultSubobject<UTextRenderComponent>(TEXT("LabelComponent"));
    LabelComponent->SetupAttachment(SceneRoot);
    LabelComponent->SetMobility(EComponentMobility::Movable);
    LabelComponent->SetHorizontalAlignment(EHTA_Center);
    LabelComponent->SetVerticalAlignment(EVRTA_TextCenter);
    LabelComponent->SetWorldSize(42.0f);
    LabelComponent->SetTextRenderColor(FColor::White);
    LabelComponent->SetRelativeRotation(FRotator(90.0, 90.0, 0.0));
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
        UStaticMesh* Mesh = nullptr;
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

        if (LabelComponent)
        {
            LabelComponent->SetText(FText::FromString(ShortTag));
            LabelComponent->SetRelativeLocation(FVector(0.0, 0.0, MeshRelativeZ + HeightScale * BasicShapeSizeCm * 0.5 + 24.0));
            LabelComponent->SetRelativeRotation(FRotator(90.0, 90.0, 0.0));
        }

        if (!PawnMaterial)
        {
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
    SetActorLocation(Board->GetActorTransform().TransformPosition(LocalPos));
    CurrentTileIndex = TileIndex;
    return true;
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
