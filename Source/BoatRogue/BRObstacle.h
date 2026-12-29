// BRObstacle.h
// One class for everything floating in the ocean: Island, Wreckage, Trash, Mine.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BRTypes.h"
#include "BRObstacle.generated.h"

class USphereComponent;
class UPointLightComponent;

UCLASS()
class ABRObstacle : public AActor
{
	GENERATED_BODY()

public:
	ABRObstacle();

	void Setup(EBRObstacleType InType, float InSize, int32 InSeed = 0);

	bool IsSolid() const { return Type == EBRObstacleType::Island || Type == EBRObstacleType::Wreckage; }
	EBRObstacleType GetObstacleType() const { return Type; }
	float GetSize() const { return Size; }
	bool IsDone() const { return bDone; } // already destroyed

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obstacle") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obstacle") TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obstacle") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obstacle") TObjectPtr<UStaticMeshComponent> DetailMesh;

	// ---- Put your own 3D models here (in a Blueprint child, BP_Obstacle) ----
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> IslandModel;
	// Scattered on top of the island model, a few per island
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> PalmModel;
	UPROPERTY(EditAnywhere, Category = "Custom Models") float PalmHeight = 320.f; // in game units
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> WreckageModel;
	// Floats next to the wrecked boat
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> PaddleModel;
	// Add every trash model here; each piece of trash picks one at random.
	UPROPERTY(EditAnywhere, Category = "Custom Models") TArray<TObjectPtr<UStaticMesh>> TrashModels;
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> MineModel;
	UPROPERTY(EditAnywhere, Category = "Custom Models") float CustomModelScale = 1.f;

	// Height of the middle of your mine model above the water. Lower number = sits deeper.
	UPROPERTY(EditAnywhere, Category = "Custom Models") float MineHeight = -5.f;

	// ---- The mine's pulsing red light ----
	UPROPERTY(EditAnywhere, Category = "Mine Light") FLinearColor MineLightColor = FLinearColor(1.f, 0.03f, 0.02f);
	UPROPERTY(EditAnywhere, Category = "Mine Light") float MineLightBrightness = 12.f; // at the peak of a pulse
	UPROPERTY(EditAnywhere, Category = "Mine Light") float MineLightRadius = 350.f;    // how far it reaches
	UPROPERTY(EditAnywhere, Category = "Mine Light") float MinePulsesPerSecond = 1.f;

	// Trash is built as a PILE: one object made of several pieces that settles into a natural heap.
	// Radius (in game units) of the biggest trash piece. Everything else is sized relative to it.
	UPROPERTY(EditAnywhere, Category = "Custom Models") float TrashLargestRadius = 90.f;
	// 1 = pieces keep the exact proportions of your models. 0 = every piece is the same size.
	// Around 0.6 keeps small things (cans) readable from the game camera.
	UPROPERTY(EditAnywhere, Category = "Custom Models") float TrashSizeCurve = 0.6f;

private:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	               int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void Explode();
	void BuildPile(int32 InSeed);
	void BuildIsland(int32 InSeed);
	void BuildWreck();
	void AddMineLight(float TopZ);
	void PulseMineLight(float Time);

	UPROPERTY() TObjectPtr<UPointLightComponent> MineLight;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> MineMaterials; // glow along with the light

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PileMeshes;
	// Pieces that touch each other are grouped, and each group rides the waves as one
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Clusters;
	TArray<FVector> ClusterCenters; // relative to this actor

	UPROPERTY() TObjectPtr<UStaticMesh> ShapeSphere;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCube;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCone;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCylinder;

	EBRObstacleType Type = EBRObstacleType::Trash;
	float Size = 100.f;
	int32 CoinValue = 1;
	float BobPhase = 0.f;
	bool bDone = false;
};
