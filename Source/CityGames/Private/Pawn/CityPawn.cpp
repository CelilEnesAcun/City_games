#include "Pawn/CityPawn.h"

#include "Board/BoardGenerator.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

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

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    PawnMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PawnMesh"));
    PawnMesh->SetupAttachment(SceneRoot);
    PawnMesh->SetMobility(EComponentMobility::Movable);
}

bool ACityPawn::ConfigureForPlayer(int32 InPlayerId)
{
    const auto Profile = CityGames::GetPawnVisualProfile(InPlayerId);
    if (!Profile.has_value())
    {
        return false;
    }

    PlayerId = Profile->PlayerId;
    const std::string TagUtf8(Profile->ShortTag);
    ShortTag = FString(UTF8_TO_TCHAR(TagUtf8.c_str()));

    if (PawnMesh)
    {
        if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, GetMeshPathForShape(Profile->Shape)))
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

        if (!PawnMaterial)
        {
            if (UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, BasicMaterialPath))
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
        PlayerId,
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
