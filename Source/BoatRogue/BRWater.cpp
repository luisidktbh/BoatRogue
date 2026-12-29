// BRWater.cpp
#include "BRWater.h"
#include "BRWaves.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

ABRWater::ABRWater()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	RootComponent = Mesh;
}

void ABRWater::BeginPlay()
{
	Super::BeginPlay();

	// Every triangle gets its own 3 corners (shading is smoothed in Fill)
	const int32 NumVerts = Cells * Cells * 6;
	Verts.SetNum(NumVerts);
	Normals.SetNum(NumVerts);
	UVs.SetNumZeroed(NumVerts);
	Tris.SetNum(NumVerts);
	for (int32 i = 0; i < NumVerts; ++i) Tris[i] = i;

	Fill(FVector2D::ZeroVector, 0.f);
	Mesh->CreateMeshSection(0, Verts, Tris, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);

	// Your own water material, if you have made one. Otherwise the flat blue placeholder.
	if (UMaterialInterface* Own = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Water/M_Water.M_Water"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Mesh->SetMaterial(0, Own);
	}
	else if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, M);
	}
}

void ABRWater::Fill(const FVector2D& Center, float Time)
{
	const double Half = Cells * CellSize * 0.5;
	const int32 Corner[6][2] = { {0,0}, {0,1}, {1,1},   {0,0}, {1,1}, {1,0} };

	int32 V = 0;
	for (int32 X = 0; X < Cells; ++X)
	{
		for (int32 Y = 0; Y < Cells; ++Y)
		{
			for (int32 K = 0; K < 6; ++K)
			{
				const double WX = Center.X - Half + (X + Corner[K][0]) * CellSize;
				const double WY = Center.Y - Half + (Y + Corner[K][1]) * CellSize;
				Verts[V + K] = FVector(WX, WY, WaterZ + BR::SmoothWave(WX, WY, Time));
			}
			// Smooth shading: each corner takes the slope of the wave there, so neighbouring
			// triangles blend together instead of showing their edges
			for (int32 K = 0; K < 6; ++K)
			{
				const double WX = Verts[V + K].X;
				const double WY = Verts[V + K].Y;
				const float Dx = (BR::SmoothWave(WX + CellSize, WY, Time) - BR::SmoothWave(WX - CellSize, WY, Time)) / (2.f * CellSize);
				const float Dy = (BR::SmoothWave(WX, WY + CellSize, Time) - BR::SmoothWave(WX, WY - CellSize, Time)) / (2.f * CellSize);
				Normals[V + K] = FVector(-Dx, -Dy, 1.f).GetSafeNormal();
			}
			V += 6;
		}
	}
}

void ABRWater::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Follow the player, snapped to whole cells so the facets don't swim around
	FVector2D Center = FVector2D::ZeroVector;
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector P = Player->GetActorLocation();
		Center = FVector2D(FMath::GridSnap<double>(P.X, CellSize), FMath::GridSnap<double>(P.Y, CellSize));
	}
	Fill(Center, GetWorld()->GetTimeSeconds());
	Mesh->UpdateMeshSection(0, Verts, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>());
}
