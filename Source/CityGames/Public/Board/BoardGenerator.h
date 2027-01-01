#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityCardUiModel.h"
#include "CityGamesTypes.h"
#include "CityAudioModel.h"
#include "BoardGenerator.generated.h"

class ACityPawn;
class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USoundWave;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class ECityCameraMode : uint8
{
    FixedIsometric,
    FreeOrbit
};

UENUM(BlueprintType)
enum class ECityBuildingAnimKind : uint8
{
    Construct,
    Upgrade,
    Demolish
};

USTRUCT()
struct FCityBuildingAnimState
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Component = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Material = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> EffectRingComponent = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> EffectRingMaterial = nullptr;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> DebrisCubes;

    TArray<FVector> DebrisVelocities;

    ECityBuildingAnimKind AnimKind = ECityBuildingAnimKind::Construct;
    FVector BaseLocation = FVector::ZeroVector;
    FRotator BaseRotation = FRotator::ZeroRotator;
    FVector TargetScale = FVector::OneVector;
    FLinearColor BaseColor = FLinearColor::White;
    double ElapsedSec = 0.0;
    double DurationSec = 0.44;
    bool bShrinkingToDestroy = false;
    bool bDestroyComponentOnFinish = false;
    bool bHasBaseColor = false;
};

UCLASS()
class CITYGAMES_API ABoardGenerator : public AActor
{
    GENERATED_BODY()

public:
    ABoardGenerator();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Destroyed() override;

    UFUNCTION(BlueprintCallable, Category = "Board")
    void RebuildBoard();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Camera")
    void SetCameraMode(ECityCameraMode NewMode);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Camera")
    ECityCameraMode ToggleCameraMode();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Camera")
    void AdjustOrbitCamera(double DeltaYawDeg, double DeltaPitchDeg, double DeltaZoom);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Camera")
    void ResetCameraToIsometric();

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    ECityCameraMode GetCameraMode() const { return CameraMode; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    double GetOrbitYawDeg() const { return OrbitYawDeg; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    double GetOrbitPitchDeg() const { return OrbitPitchDeg; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    double GetOrbitZoomScale() const { return OrbitZoomScale; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Camera")
    bool HasStudioBackdrop() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void TriggerDiceRollAnimation(int32 FinalDie1, int32 FinalDie2, double DurationSec = 0.65);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void TriggerStartPassFlash(double DurationSec = 0.75);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void AdvanceVisualAnimationsForTest(double DeltaTime);

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    bool IsDiceAnimating() const { return bDiceAnimating; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    int32 GetSettledDie1() const { return TargetDie1; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    int32 GetSettledDie2() const { return TargetDie2; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    double GetDiceAnimProgress() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    bool IsStartPassFlashing() const { return StartFlashRemainingSec > 0.0; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    int32 GetActiveBuildingAnimCount() const { return BuildingAnims.Num() + AuxiliaryDemolishAnims.Num(); }

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    int32 GetActiveDebrisCubeCount() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    bool HasDiceShadowsVisible() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void NotifyBuildingVisualAction(int32 TileIndex, ECityBuildingTier NewTier, bool bAnimate = true);

    static FRotator GetDieFaceUpRotation(int32 FaceValue);

    UFUNCTION(BlueprintPure, Category = "Board")
    int32 GetNormalTileInstanceCount() const;

    UFUNCTION(BlueprintPure, Category = "Board")
    int32 GetCornerTileInstanceCount() const;

    UFUNCTION(BlueprintPure, Category = "Board")
    bool GetTileWorldCenter(int32 TileIndex, FVector& OutWorldLocation) const;

    UFUNCTION(BlueprintPure, Category = "Board")
    bool AreAllFortyTilesAndFourCornersFramed(double InAspectRatio = -1.0) const;

    UFUNCTION(BlueprintPure, Category = "Board")
    FVector GetRecommendedCameraWorldLocation() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Board")
    void UpdateCameraForViewport(int32 ViewportWidth, int32 ViewportHeight);

    UFUNCTION(BlueprintCallable, Category = "Board")
    void SyncVisualPawnsFromSummaries(const TArray<FCityPlayerSummary>& Summaries, bool bSnapImmediate = false);

    UFUNCTION(BlueprintCallable, Category = "Board")
    void SpawnShowcasePawns(bool bFiveOnSameTile);

    UFUNCTION(BlueprintCallable, Category = "Board")
    void ClearVisualPawns();

    UFUNCTION(BlueprintCallable, Category = "Board")
    void RebuildCityLandmarks();

    UFUNCTION(BlueprintCallable, Category = "Board")
    void ClearCityLandmarks();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void SetBoardTheme(ECityBoardTheme NewTheme);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void ApplyMonopolyVisualEvents(const TArray<FCityMonopolyVisualEvent>& Events);

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    ECityBuildingTier GetTileBuildingTier(int32 TileIndex) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    bool IsTileMortgaged(int32 TileIndex) const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    int32 GetLastDrawnCardId() const { return LastDrawnCardId; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Monopoly")
    ECityBoardTheme GetBoardTheme() const { return CurrentTheme; }

    UFUNCTION(BlueprintCallable, Category = "Board")
    void SetUseEuropeThemeLandmarks(bool bInUseEuropeTheme);

    UFUNCTION(BlueprintPure, Category = "Board")
    bool IsUsingEuropeThemeLandmarks() const { return CurrentTheme == ECityBoardTheme::Europe; }

    UFUNCTION(BlueprintPure, Category = "Board")
    int32 GetCityLandmarkCount() const { return CityLandmarkComponents.Num(); }

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetVisiblePrebuiltLandmarkCount() const;

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetOwnedTileMarkerCount() const { return TileOwnershipFlags.Num(); }

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetTileOwnerVisualPlayerId(int32 TileIndex) const;

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetSpecialTilePropCount() const { return SpecialTilePropComponents.Num(); }

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetSpecialTileIconQuadCount() const { return SpecialTileIconQuads.Num(); }

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetCrispTileLabelQuadCount() const { return CityLabelQuads.Num() + SpecialLabelQuads.Num() + CornerLabelQuads.Num(); }

    UFUNCTION(BlueprintPure, Category = "Board|Dice")
    bool IsUsingRoundedDieMesh() const;

    UFUNCTION(BlueprintPure, Category = "Board|Monopoly")
    int32 GetCityColorStripCount() const { return TileColorStripComponents.Num(); }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    bool PlayBoardSfx(int32 SfxKindId);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetAudioMuted(bool bMute);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    bool ToggleAudioMute();

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    bool IsAudioMuted() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetMasterVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    float GetMasterVolume() const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Audio")
    void SetSfxVolume(float NewVolume);

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    float GetSfxVolume() const;

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    int32 GetPlayedSfxCount() const { return PlayedSfxCount; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Audio")
    int32 GetLastPlayedSfxKind() const { return LastPlayedSfxKind; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Interaction")
    int32 WorldPointToTileIndex(const FVector& WorldPoint) const;

    UFUNCTION(BlueprintCallable, Category = "CityGames|Interaction")
    void SetHoveredTileIndex(int32 TileIndex);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Interaction")
    void SetSelectedTileIndex(int32 TileIndex);

    UFUNCTION(BlueprintPure, Category = "CityGames|Interaction")
    int32 GetHoveredTileIndex() const { return HoveredTileIndex; }

    UFUNCTION(BlueprintPure, Category = "CityGames|Interaction")
    int32 GetSelectedTileIndex() const { return SelectedTileIndex; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    void SetAnimationSpeedMultiplier(float NewMultiplier);

    UFUNCTION(BlueprintPure, Category = "CityGames|Animation")
    float GetAnimationSpeedMultiplier() const { return AnimationSpeedMultiplier; }

    UFUNCTION(BlueprintCallable, Category = "CityGames|Animation")
    float ToggleAnimationSpeed();

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void UpdateTileOwnershipVisual(int32 TileIndex, int32 OwnerPlayerId, int32 OwnerProfileIndex, bool bAnimate = true);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void SyncMonopolyTilesFromSnapshot(const TArray<FCityMonopolyTileState>& Tiles);

    UFUNCTION(BlueprintCallable, Category = "CityGames|Monopoly")
    void ClearTileOwnershipMarkers();

    double GetTileSize() const { return TileSize; }
    double GetTileHeight() const { return TileHeight; }

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UStaticMeshComponent> BaseMeshComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> BoardRimTrim;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> StudioFloorMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> StudioBackdropWallN;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> StudioBackdropWallS;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> StudioBackdropWallE;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Studio")
    TObjectPtr<UStaticMeshComponent> StudioBackdropWallW;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterInlayMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterTrimMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterChanceDeckMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterCommunityDeckMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UTextRenderComponent> CenterLogoLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UTextRenderComponent> CenterSubtitleLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UTextRenderComponent> CenterChanceLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UTextRenderComponent> CenterCommunityLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterEmblemQuad;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterChanceTopQuad;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Center")
    TObjectPtr<UStaticMeshComponent> CenterCommunityTopQuad;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Interaction")
    TObjectPtr<UStaticMeshComponent> TileHoverRingMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Interaction")
    TObjectPtr<UStaticMeshComponent> TileSelectedRingMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<USceneComponent> DiceRoot1;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DieMesh1;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<USceneComponent> DiceRoot2;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DieMesh2;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DieShadow1;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DieShadow2;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DiceImpactRing1;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board|Dice")
    TObjectPtr<UStaticMeshComponent> DiceImpactRing2;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UInstancedStaticMeshComponent> NormalTilesISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UInstancedStaticMeshComponent> CornerTilesISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UInstancedStaticMeshComponent> StartCornerISM;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UCameraComponent> TopDownCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UDirectionalLightComponent> KeyLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<USkyLightComponent> FillLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UDirectionalLightComponent> BounceFillLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UTextRenderComponent> CornerLabel0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UTextRenderComponent> CornerLabel10;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UTextRenderComponent> CornerLabel20;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UTextRenderComponent> CornerLabel30;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<ACityPawn>> VisualPawns;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> CityLandmarkComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UTextRenderComponent>> CityLabelComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> CityLabelQuads;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> SpecialLabelQuads;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> CornerLabelQuads;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> TileBuildingComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> TileBuildingMaterials;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> TileMortgageMarkers;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> TileColorStripComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> SpecialTilePropComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> SpecialTileIconQuads;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> SpecialTileAccentComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UTextRenderComponent>> SpecialTileLabelComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> TileOwnershipFlags;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UStaticMeshComponent>> TileOwnershipBorders;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> TileOwnershipMaterials;

    UPROPERTY(Transient)
    TMap<int32, int32> TileOwnerPlayerIds;

    UPROPERTY(Transient)
    TMap<int32, ECityBuildingTier> TileBuildingTiers;

    UPROPERTY(Transient)
    TSet<int32> MortgagedTiles;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> BaseMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> NormalTileMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CornerTileMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StartCornerMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double TileSize = 200.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double TileHeight = 20.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double BaseThickness = 10.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double CameraPitchDeg = 76.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double VerticalFovDeg = 28.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout", meta = (ClampMin = "0.0", ClampMax = "0.85"))
    double SafeMarginRatio = 0.04;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Monopoly")
    bool bShowPrebuiltLandmarks = false;

    // Set to true once /Game/Art/Materials/M_Board_* materials have MP_BASE_COLOR connected via "" pin (#100).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Material")
    bool bPreferExternalBoardMaterials = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double AspectRatio = 16.0 / 9.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera")
    ECityCameraMode CameraMode = ECityCameraMode::FixedIsometric;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera")
    double IsometricYawDeg = 45.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera", meta = (ClampMin = "20.0", ClampMax = "75.0"))
    double IsometricPitchDeg = 40.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera")
    double OrbitYawDeg = 45.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera", meta = (ClampMin = "20.0", ClampMax = "75.0"))
    double OrbitPitchDeg = 40.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Camera", meta = (ClampMin = "0.60", ClampMax = "1.80"))
    double OrbitZoomScale = 1.0;

private:
    CityGames::FCameraViewState SharedCameraState;
    CityGames::FDiceRollAnimState SharedDiceState;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedSphereMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedBaseShapeMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StudioFloorMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> StudioWallMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> RimTrimMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DieBodyMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DiePipMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DieShadowMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DiceRingMaterial1;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DiceRingMaterial2;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCityMeshIstanbul;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCityMeshParis;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCityMeshLondra;

    UPROPERTY()
    TMap<int32, TObjectPtr<UStaticMesh>> CachedWorldTourCityMeshes;

    UPROPERTY()
    TMap<int32, TObjectPtr<UStaticMesh>> CachedBuildingTierMeshes;

    UPROPERTY()
    TMap<int32, TObjectPtr<UStaticMesh>> CachedEuropeCityMeshes;

    UPROPERTY(Transient)
    TArray<FCityPlayerSummary> LastSyncedSummaries;

    bool bHasShowcasePawns = false;
    bool bShowcaseFiveOnSameTile = false;
    ECityBoardTheme CurrentTheme = ECityBoardTheme::WorldTour;
    int64 LastProcessedVisualEventSeq = 0;
    int32 LastDrawnCardId = -1;
    TSet<int32> AttemptedCityMeshFallbacks;
    TSet<int32> AttemptedEuropeCityFallbacks;
    int32 LastCameraViewportWidth = 0;
    int32 LastCameraViewportHeight = 0;
    bool bCameraDirty = true;

    bool bDiceAnimating = false;
    double DiceAnimElapsedSec = 0.0;
    double DiceAnimDurationSec = 0.65;
    int32 TargetDie1 = 0;
    int32 TargetDie2 = 0;
    bool bDiceVisible = false;
    int32 LastDie1BounceCount = 0;
    int32 LastDie2BounceCount = 0;
    bool bDiceDoublesGlow = false;
    double DiceImpactRingTimer1 = 0.0;
    double DiceImpactRingTimer2 = 0.0;
    FRotator DiceStartRot1 = FRotator::ZeroRotator;
    FRotator DiceStartRot2 = FRotator::ZeroRotator;
    FRotator DiceTargetRot1 = FRotator::ZeroRotator;
    FRotator DiceTargetRot2 = FRotator::ZeroRotator;

    double StartFlashRemainingSec = 0.0;
    double StartFlashDurationSec = 0.75;

    UPROPERTY(Transient)
    TMap<int32, FCityBuildingAnimState> BuildingAnims;

    UPROPERTY(Transient)
    TArray<FCityBuildingAnimState> AuxiliaryDemolishAnims;

    UPROPERTY(Transient)
    TMap<int32, FCityBuildingAnimState> FlagAnims;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> TileColorStripMaterials;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> SpecialTileAccentMaterials;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CenterInlayMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CenterTrimMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CenterChanceDeckMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> CenterCommunityDeckMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TileHoverRingMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> TileSelectedRingMaterial;

    int32 HoveredTileIndex = -1;
    int32 SelectedTileIndex = -1;
    float AnimationSpeedMultiplier = 1.0f;

    UPROPERTY()
    TMap<int32, TObjectPtr<UStaticMesh>> CachedBoardPropMeshes;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> CachedTileIconMaterials;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> CachedWorldTourLabelMats;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> CachedEuropeLabelMats;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> CachedSpecialLabelMats;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> CachedCornerLabelMats;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedRoundedDieMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedOwnerFlagMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCardDeckMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedPlaneMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedCenterEmblemMat;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedChanceCardTopMat;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedCommunityCardTopMat;

    UPROPERTY()
    TMap<int32, TObjectPtr<USoundWave>> CachedSfxSounds;

    CityGames::FAudioMixConfig AudioMixConfig;
    CityGames::FAudioCueScheduler AudioScheduler;
    double AudioClockSec = 0.0;
    int32 PlayedSfxCount = 0;
    int32 LastPlayedSfxKind = 0;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> DiePipComponents;

    void ClearTileBuildingsAndMarkers();
    void ClearSpecialTilePropsAndStrips();
    void RebuildBoardSurfaceDetails();
    void SetupCenterAreaDecor();
    void ApplyExternalLightingPolicy();
    void UpdateTileBuildingVisual(int32 TileIndex, ECityBuildingTier NewTier, bool bAnimate = true);
    void UpdateTileMortgageVisual(int32 TileIndex, bool bMortgaged);
    void UpdateTileHighlightRing(UStaticMeshComponent* RingMesh, TObjectPtr<UMaterialInstanceDynamic>& RingMat, int32 TileIndex, const FLinearColor& Color, double ZOffset, double ScaleFrac);
    UStaticMesh* ResolveCityLandmarkForThemeTile(int32 TileIndex) const;
    UMaterialInterface* ResolveOptionalBoardMaterial(const TCHAR* AssetPath) const;
    void SetupStudioEnvironment();
    void BuildDicePips(UStaticMeshComponent* DieMesh, const TCHAR* Prefix);
    void UpdateDiceRestingTransform();
    void TickDiceAnimation(double DeltaTime);
    void TickBuildingAnimations(double DeltaTime);
    void TickSingleBuildingAnim(FCityBuildingAnimState& Anim, double DeltaTime, bool& bOutFinished);
    void CleanupBuildingAnimVfx(FCityBuildingAnimState& Anim);
    void AttachEffectRingToAnim(FCityBuildingAnimState& Anim, const FLinearColor& RingColor);
    void AttachDebrisToAnim(FCityBuildingAnimState& Anim, const FLinearColor& DebrisColor);
    void TickStartPassFlash(double DeltaTime);
    void UpdateLabelsForCamera();
    void ApplyBoardCameraTransform(int32 ViewportWidth, int32 ViewportHeight);
};
