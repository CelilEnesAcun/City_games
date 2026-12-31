#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityGamesTypes.h"
#include "BoardGenerator.generated.h"

class ACityPawn;
class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS()
class CITYGAMES_API ABoardGenerator : public AActor
{
    GENERATED_BODY()

public:
    ABoardGenerator();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Destroyed() override;

    UFUNCTION(BlueprintCallable, Category = "Board")
    void RebuildBoard();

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
    void SyncVisualPawnsFromSummaries(const TArray<FCityPlayerSummary>& Summaries);

    UFUNCTION(BlueprintCallable, Category = "Board")
    void SpawnShowcasePawns(bool bFiveOnSameTile);

    UFUNCTION(BlueprintCallable, Category = "Board")
    void ClearVisualPawns();

    UFUNCTION(BlueprintCallable, Category = "Board")
    void RebuildCityLandmarks();

    UFUNCTION(BlueprintCallable, Category = "Board")
    void ClearCityLandmarks();

    UFUNCTION(BlueprintCallable, Category = "Board")
    void SetUseEuropeThemeLandmarks(bool bInUseEuropeTheme);

    UFUNCTION(BlueprintPure, Category = "Board")
    bool IsUsingEuropeThemeLandmarks() const { return bUseEuropeThemeLandmarks; }

    UFUNCTION(BlueprintPure, Category = "Board")
    int32 GetCityLandmarkCount() const { return CityLandmarkComponents.Num(); }

    double GetTileSize() const { return TileSize; }
    double GetTileHeight() const { return TileHeight; }

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
    TObjectPtr<UStaticMeshComponent> BaseMeshComponent;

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
    double VerticalFovDeg = 50.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double SafeMarginRatio = 0.14;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double AspectRatio = 16.0 / 9.0;

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> CachedCubeMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> CachedBaseShapeMaterial;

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
    bool bUseEuropeThemeLandmarks = false;
    bool bCityMeshFallbackAttempted[3] = { false, false, false };
    TSet<int32> AttemptedCityMeshFallbacks;
    TSet<int32> AttemptedEuropeCityFallbacks;
    int32 LastCameraViewportWidth = 0;
    int32 LastCameraViewportHeight = 0;
};
