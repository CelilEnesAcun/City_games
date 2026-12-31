#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CityPawn.generated.h"

class ABoardGenerator;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class CITYGAMES_API ACityPawn : public APawn
{
    GENERATED_BODY()

private:
    int32 VisualProfileId = 0;

public:
    ACityPawn();

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool ConfigureForPlayer(int32 InPlayerId);

    bool ConfigureForRosterPlayer(int32 NetworkId, int32 ProfileId);
    int32 GetVisualProfileId() const { return VisualProfileId; }

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool PlaceOnBoardTile(const ABoardGenerator* Board, int32 TileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    TArray<int32> StartClockwiseMoveToTile(const ABoardGenerator* Board, int32 TargetTileIndex);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool SnapToTargetTile(const ABoardGenerator* Board, int32 TileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1);

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<UStaticMeshComponent> PawnMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<UTextRenderComponent> LabelComponent;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PawnMaterial;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    int32 PlayerId = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    int32 CurrentTileIndex = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    FString ShortTag;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    double PawnHeight = 80.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    double PawnRadius = 25.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    TArray<int32> ActiveMovePath;

    UPROPERTY(BlueprintReadOnly, Category = "Pawn")
    double MoveStepDurationSec = 0.18;

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ConeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedBaseShapeMaterial;
};
