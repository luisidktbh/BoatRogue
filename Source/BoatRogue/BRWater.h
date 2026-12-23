// BRWater.h
// A low-poly, faceted ocean that moves with BRWaves.h and follows the player.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BRWaves.h"
#include "BRWater.generated.h"

class UProceduralMeshComponent;

UCLASS()
class ABRWater : public AActor
{
	GENERATED_BODY()

public:
	ABRWater();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Water") TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY(EditAnywhere, Category = "Water") FLinearColor Color = FLinearColor(0.02f, 0.22f, 0.45f);

private:
	void Fill(const FVector2D& Center, float Time);

	static constexpr int32 Cells = 60;        // squares per side
	static constexpr float CellSize = BR::WaveCell; // set in BRWaves.h
	static constexpr float WaterZ = -5.f;

	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Tris;
};
