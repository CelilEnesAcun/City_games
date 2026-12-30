#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BoardGenerator.generated.h"

class UCameraComponent;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class USkyLightComponent;
class UStaticMeshComponent;

UCLASS()
class CITYGAMES_API ABoardGenerator : public AActor
{
    GENERATED_BODY()

public:
    ABoardGenerator();

    virtual void OnConstruction(const FTransform& Transform) override;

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
    double CameraPitchDeg = 70.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double VerticalFovDeg = 50.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double SafeMarginRatio = 0.05;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Layout")
    double AspectRatio = 16.0 / 9.0;
};
