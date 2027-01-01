#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CityCardUiModel.h"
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

    virtual void Tick(float DeltaTime) override;

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool ConfigureForPlayer(int32 InPlayerId);

    bool ConfigureForRosterPlayer(int32 NetworkId, int32 ProfileId);
    int32 GetVisualProfileId() const { return VisualProfileId; }

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool PlaceOnBoardTile(const ABoardGenerator* Board, int32 TileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    TArray<int32> StartClockwiseMoveToTile(const ABoardGenerator* Board, int32 TargetTileIndex);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool StartHopMoveToTile(ABoardGenerator* Board, int32 TargetTileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool UpdateActiveHopFinalSlot(const ABoardGenerator* Board, int32 TileIndex, int32 SlotInTile, int32 TotalOnTile);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool AdvanceHopAnimation(double DeltaTime);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool StartArcFlightToTile(ABoardGenerator* Board, int32 TargetTileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1, double DurationSec = 0.55);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool AdvanceArcFlightAnimation(double DeltaTime);

    UFUNCTION(BlueprintPure, Category = "Pawn")
    bool IsArcFlying() const { return bArcFlying; }

    UFUNCTION(BlueprintPure, Category = "Pawn")
    double GetPawnHeadingYawDeg() const { return CurrentHeadingYawDeg; }

    UFUNCTION(BlueprintPure, Category = "Pawn")
    bool IsHopping() const { return bHopping; }

    UFUNCTION(BlueprintPure, Category = "Pawn")
    bool DidLastMovePassStart() const { return bLastMovePassedStart; }

    UFUNCTION(BlueprintPure, Category = "Pawn")
    double GetHopCurrentZOffset() const { return CurrentHopZOffset; }

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    void OrientLabelTowardYaw(double CameraYawDeg);

    UFUNCTION(BlueprintCallable, Category = "Pawn")
    bool SnapToTargetTile(const ABoardGenerator* Board, int32 TileIndex, int32 SlotInTile = 0, int32 TotalOnTile = 1);

    UFUNCTION(BlueprintCallable, Category = "Pawn|Interaction")
    void SetActiveTurnHighlight(bool bActive);

    UFUNCTION(BlueprintPure, Category = "Pawn|Interaction")
    bool IsActiveTurnHighlighted() const { return bActiveTurnHighlighted; }

    UFUNCTION(BlueprintCallable, Category = "Pawn|Animation")
    void SetAnimationSpeedMultiplier(float NewMultiplier);

    UFUNCTION(BlueprintPure, Category = "Pawn|Animation")
    float GetAnimationSpeedMultiplier() const { return AnimationSpeedMultiplier; }

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<UStaticMeshComponent> PawnMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<UStaticMeshComponent> ShadowDisc;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn|Interaction")
    TObjectPtr<UStaticMeshComponent> ActiveTurnHalo;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ActiveTurnHaloMaterial;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn|Animation")
    TObjectPtr<UStaticMeshComponent> StepRingDisc;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StepRingMaterial;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pawn")
    TObjectPtr<UTextRenderComponent> LabelComponent;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PawnMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShadowMaterial;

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
    TArray<TObjectPtr<UStaticMesh>> CustomPawnMeshes;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedBaseShapeMaterial;

    bool bHopping = false;
    bool bArcFlying = false;
    bool bLastMovePassedStart = false;
    bool bActiveTurnHighlighted = false;
    float ActiveHaloPulseSec = 0.0f;
    float AnimationSpeedMultiplier = 1.0f;
    double CurrentHeadingYawDeg = 0.0;
    int32 LastHopStepSoundIndex = -1;
    double StepRingTimerSec = 0.0;
    double StepRingDurationSec = 0.22;
    FVector ArcStartPos = FVector::ZeroVector;
    FVector ArcEndPos = FVector::ZeroVector;
    double ArcElapsedSec = 0.0;
    double ArcDurationSec = 0.55;
    double ArcPeakHeightCm = 320.0;
    TWeakObjectPtr<ABoardGenerator> ArcOwnerBoard;
    CityGames::FPawnHopAnimState SharedHopState;
    TArray<FVector> HopTargets;
    FVector HopStartPos = FVector::ZeroVector;
    int32 HopTargetSlot = 0;
    int32 HopTargetTotal = 1;
    int32 HopFinalTileIndex = 0;
    int32 HopStepIndex = 0;
    double HopElapsedSec = 0.0;
    double HopHeightCm = 95.0;
    double CurrentHopZOffset = 0.0;
    double GroundTileHeight = 20.0;
    FVector BasePawnScale = FVector::OneVector;
    double BaseMeshRelZ = 0.0;
    TWeakObjectPtr<ABoardGenerator> HopOwnerBoard;
};
