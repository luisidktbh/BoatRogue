// BRObstacle.cpp
#include "BRObstacle.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRGameMode.h"
#include "BRWaves.h"
#include "BRPileSolver.h"
#include "StaticMeshResources.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"

ABRObstacle::ABRObstacle()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(100.f);
	Collision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ABRObstacle::OnOverlap);
	RootComponent = Collision;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual")); // bobs / spins
	Visual->SetupAttachment(RootComponent);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Visual);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	DetailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DetailMesh"));
	DetailMesh->SetupAttachment(Visual);
	DetailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ShapeSphere = BR::Shape(TEXT("Sphere"));
	ShapeCube = BR::Shape(TEXT("Cube"));
	ShapeCone = BR::Shape(TEXT("Cone"));
	ShapeCylinder = BR::Shape(TEXT("Cylinder"));

	// Use the island models in Content/Islands automatically if they exist (BP_Obstacle can override them)
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DefaultIsland(TEXT("/Game/Islands/SM_Island.SM_Island"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DefaultPalm(TEXT("/Game/Islands/SM_Palm.SM_Palm"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DefaultMine(TEXT("/Game/Mines/SB_SeaMine.SB_SeaMine"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DefaultWreck(TEXT("/Game/Wrecks/BoatWreck.BoatWreck"));
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> DefaultPaddle(TEXT("/Game/Wrecks/Paddle.Paddle"));
	WreckageModel = DefaultWreck.Get();
	PaddleModel = DefaultPaddle.Get();
	MineModel = DefaultMine.Get();
	IslandModel = DefaultIsland.Get();
	PalmModel = DefaultPalm.Get();
}

void ABRObstacle::Setup(EBRObstacleType InType, float InSize, int32 InSeed)
{
	Type = InType;
	Size = InSize;
	// Phase depends on position, so neighbouring pieces rise and fall together like a wave rolling through
	BobPhase = GetActorLocation().X * 0.0035f + GetActorLocation().Y * 0.002f + FMath::FRandRange(-0.3f, 0.3f);

	Collision->SetSphereRadius(Type == EBRObstacleType::Island ? Size * 0.95f : Size);
	Collision->SetCollisionProfileName(IsSolid() ? TEXT("BlockAll") : TEXT("OverlapAllDynamic"));
	if (Type == EBRObstacleType::Island) SetActorTickEnabled(false);

	if (Type == EBRObstacleType::Trash)
	{
		BuildPile(InSeed);
		return;
	}

	if (Type == EBRObstacleType::Island && IslandModel)
	{
		BuildIsland(InSeed);
		return;
	}

	if (Type == EBRObstacleType::Wreckage && WreckageModel)
	{
		BuildWreck();
		return;
	}

	if (Type == EBRObstacleType::Mine && MineModel)
	{
		// Sized to the mine's hit area and centred, so its random heading turns it on the spot
		const FBoxSphereBounds B = MineModel->GetBounds();
		const float Fit = Size / FMath::Max(1.f, float(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y))) * CustomModelScale;
		const float Lift = MineHeight; // where the middle of the mine sits (change it in BP_Obstacle)
		BodyMesh->SetStaticMesh(MineModel);
		BodyMesh->SetRelativeScale3D(FVector(Fit));
		BodyMesh->SetRelativeLocation(FVector(-B.Origin.X * Fit, -B.Origin.Y * Fit, Lift - B.Origin.Z * Fit));
		DetailMesh->SetVisibility(false);

		for (int32 i = 0; i < BodyMesh->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* M = BodyMesh->CreateAndSetMaterialInstanceDynamic(i)) MineMaterials.Add(M);
		}
		AddMineLight(Lift + float(B.BoxExtent.Z) * Fit);
		return;
	}

	UStaticMesh* Custom = nullptr;
	switch (Type)
	{
	case EBRObstacleType::Island:   Custom = IslandModel;   break;
	case EBRObstacleType::Wreckage: Custom = WreckageModel; break;
	case EBRObstacleType::Trash:    Custom = TrashModels.Num() > 0 ? TrashModels[FMath::RandRange(0, TrashModels.Num() - 1)].Get() : nullptr; break;
	case EBRObstacleType::Mine:     Custom = MineModel;     break;
	}

	if (Type == EBRObstacleType::Trash) CoinValue = FMath::RandRange(1, 3);

	if (Custom)
	{
		BodyMesh->SetStaticMesh(Custom);
		float Fit = 1.f;
		if (Type == EBRObstacleType::Trash)
		{
			// Auto-resize: every trash piece is scaled so it matches its hit area, whatever size or units it was exported in.
			const float MeshRadius = Custom->GetBounds().SphereRadius;
			if (MeshRadius > KINDA_SMALL_NUMBER) Fit = Size / MeshRadius;
		}
		BodyMesh->SetRelativeScale3D(FVector(CustomModelScale * Fit));
		DetailMesh->SetVisibility(false);
		return;
	}

	// ---- Placeholder looks ----
	switch (Type)
	{
	case EBRObstacleType::Island:
		BodyMesh->SetStaticMesh(ShapeCylinder);
		BodyMesh->SetRelativeScale3D(FVector(Size / 50.f, Size / 50.f, 0.4f));
		BodyMesh->SetRelativeLocation(FVector(0, 0, -5));
		BR::Tint(BodyMesh, FLinearColor(0.85f, 0.75f, 0.45f));
		DetailMesh->SetStaticMesh(ShapeCone); // grassy hill
		DetailMesh->SetRelativeScale3D(FVector(Size / 150.f, Size / 150.f, Size * 0.5f / 100.f));
		DetailMesh->SetRelativeLocation(FVector(0, 0, 15.f + Size * 0.25f));
		BR::Tint(DetailMesh, FLinearColor(0.10f, 0.45f, 0.15f));
		break;

	case EBRObstacleType::Wreckage:
		BodyMesh->SetStaticMesh(ShapeCube); // broken hull
		BodyMesh->SetRelativeScale3D(FVector(Size * 2.2f / 100.f, Size * 0.7f / 100.f, 0.5f));
		BodyMesh->SetRelativeRotation(FRotator(0, 0, 12));
		BR::Tint(BodyMesh, FLinearColor(0.25f, 0.15f, 0.08f));
		DetailMesh->SetStaticMesh(ShapeCylinder); // snapped mast
		DetailMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, Size * 1.4f / 100.f));
		DetailMesh->SetRelativeLocation(FVector(Size * 0.3f, 0, Size * 0.5f));
		DetailMesh->SetRelativeRotation(FRotator(0, 0, 65));
		BR::Tint(DetailMesh, FLinearColor(0.40f, 0.28f, 0.15f));
		break;

	case EBRObstacleType::Trash:
	{
		const bool bBarrel = FMath::RandBool();
		BodyMesh->SetStaticMesh(bBarrel ? ShapeCylinder : ShapeCube);
		BodyMesh->SetRelativeScale3D(FVector(Size * 1.1f / 100.f));
		const FLinearColor Palette[3] = { FLinearColor(0.2f, 0.4f, 0.8f), FLinearColor(0.3f, 0.7f, 0.3f), FLinearColor(0.75f, 0.75f, 0.75f) };
		BR::Tint(BodyMesh, Palette[FMath::RandRange(0, 2)]);
		DetailMesh->SetVisibility(false);
		break;
	}

	case EBRObstacleType::Mine:
		BodyMesh->SetStaticMesh(ShapeSphere);
		BodyMesh->SetRelativeScale3D(FVector(Size * 1.2f / 100.f));
		BR::Tint(BodyMesh, FLinearColor(0.06f, 0.06f, 0.07f));
		DetailMesh->SetStaticMesh(ShapeSphere); // red blinker
		DetailMesh->SetRelativeScale3D(FVector(Size * 0.35f / 100.f));
		DetailMesh->SetRelativeLocation(FVector(0, 0, Size * 0.65f));
		BR::Tint(DetailMesh, FLinearColor(0.95f, 0.10f, 0.10f));
		AddMineLight(Size * 0.82f);
		break;
	}
}

void ABRObstacle::AddMineLight(float TopZ)
{
	MineLight = NewObject<UPointLightComponent>(this);
	MineLight->SetupAttachment(Visual); // rides the waves with the mine
	MineLight->SetRelativeLocation(FVector(0.f, 0.f, TopZ + 15.f));
	MineLight->bUseInverseSquaredFalloff = false; // keeps the brightness numbers small and predictable
	MineLight->LightFalloffExponent = 3.f;
	MineLight->AttenuationRadius = MineLightRadius;
	MineLight->LightColor = MineLightColor.ToFColor(true);
	MineLight->CastShadows = false; // cheap, for mobile later
	MineLight->Intensity = 0.f;
	MineLight->RegisterComponent();
}

void ABRObstacle::PulseMineLight(float Time)
{
	if (!MineLight) return;
	// BobPhase differs per mine, so they don't all blink together
	const float Wave = 0.5f + 0.5f * FMath::Sin(Time * MinePulsesPerSecond * 2.f * PI + BobPhase);
	const float Pulse = Wave * Wave * Wave; // short bright flash, longer dim pause
	MineLight->SetIntensity(MineLightBrightness * Pulse);
	for (UMaterialInstanceDynamic* M : MineMaterials) M->SetScalarParameterValue(TEXT("Glow"), Pulse);
}

namespace
{
	// The real triangles of a mesh. Falls back to its bounding box if the data isn't readable.
	// (For packaged/mobile builds tick "Allow CPU Access" on the trash meshes.)
	void GetTriangles(UStaticMesh* Mesh, TArray<FVector>& Verts, TArray<int32>& Indices)
	{
		const FStaticMeshRenderData* Data = Mesh->GetRenderData();
		if ((GIsEditor || Mesh->bAllowCPUAccess) && Data && Data->LODResources.Num() > 0)
		{
			const FStaticMeshLODResources& Lod = Data->LODResources[0];
			const FPositionVertexBuffer& Positions = Lod.VertexBuffers.PositionVertexBuffer;
			for (uint32 i = 0; i < Positions.GetNumVertices(); ++i) Verts.Add(FVector(Positions.VertexPosition(i)));
			const FIndexArrayView View = Lod.IndexBuffer.GetArrayView();
			for (int32 i = 0; i < View.Num(); ++i) Indices.Add(int32(View[i]));
			if (Verts.Num() > 0 && Indices.Num() >= 3) return;
			Verts.Reset();
			Indices.Reset();
		}
		const FBoxSphereBounds B = Mesh->GetBounds();
		for (int32 i = 0; i < 8; ++i)
		{
			Verts.Add(B.Origin + FVector((i & 1) ? B.BoxExtent.X : -B.BoxExtent.X,
			                             (i & 2) ? B.BoxExtent.Y : -B.BoxExtent.Y,
			                             (i & 4) ? B.BoxExtent.Z : -B.BoxExtent.Z));
		}
		const int32 Faces[36] = { 0,1,3, 0,3,2,  4,6,7, 4,7,5,  0,4,5, 0,5,1,  2,3,7, 2,7,6,  0,2,6, 0,6,4,  1,5,7, 1,7,3 };
		Indices.Append(Faces, 36);
	}
}

// Stretches your island model to match this island's size, then scatters palms on it
void ABRObstacle::BuildIsland(int32 InSeed)
{
	FRandomStream S(InSeed);
	DetailMesh->SetVisibility(false);

	const FBoxSphereBounds B = IslandModel->GetBounds();
	const float HalfWidth = FMath::Max(1.f, float(FMath::Max(B.BoxExtent.X, B.BoxExtent.Y)));
	const float Wide = Size / HalfWidth * CustomModelScale;                  // fits the area the boat bumps into
	const float Height = 70.f + Size * 0.1f;                                 // kept fairly flat so palms stand out
	const float Tall = Height / FMath::Max(1.f, float(B.BoxExtent.Z) * 2.f);
	const float Bottom = -20.f;                                              // a little under water

	BodyMesh->SetStaticMesh(IslandModel);
	BodyMesh->SetRelativeScale3D(FVector(Wide, Wide, Tall));
	BodyMesh->SetRelativeLocation(FVector(-B.Origin.X * Wide, -B.Origin.Y * Wide,
	                                      Bottom - (B.Origin.Z - B.BoxExtent.Z) * Tall));

	if (!PalmModel) return;
	const FBoxSphereBounds PB = PalmModel->GetBounds();
	const float PalmTall = FMath::Max(1.f, float(PB.BoxExtent.Z) * 2.f);

	const int32 Wanted = FMath::Clamp(FMath::RoundToInt(Size / 220.f) + S.RandRange(-1, 1), 1, 4);
	TArray<FVector2D> Spots;
	for (int32 Try = 0; Try < 40 && Spots.Num() < Wanted; ++Try)
	{
		const float Ang = S.FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::Sqrt(S.FRand()) * Size * 0.6f;
		const FVector2D Spot(FMath::Cos(Ang) * Dist, FMath::Sin(Ang) * Dist);

		bool bTooClose = false;
		for (const FVector2D& Other : Spots) bTooClose |= FVector2D::Distance(Spot, Other) < 180.0;
		if (bTooClose) continue;
		Spots.Add(Spot);

		const float Scale = PalmHeight * S.FRandRange(0.75f, 1.2f) / PalmTall;
		const FRotator Rot(S.FRandRange(-6.f, 6.f), S.FRandRange(0.f, 360.f), S.FRandRange(-6.f, 6.f));
		const float Edge = Dist / Size;
		const float Ground = Bottom + Height * (1.f - 0.5f * Edge * Edge); // the island gets lower toward the edge

		// Line up the bottom-middle of the model with the spot, wherever its pivot happens to be
		const FVector Foot(PB.Origin.X * Scale, PB.Origin.Y * Scale, (PB.Origin.Z - PB.BoxExtent.Z) * Scale);

		UStaticMeshComponent* Palm = NewObject<UStaticMeshComponent>(this);
		Palm->SetupAttachment(Visual);
		Palm->SetStaticMesh(PalmModel);
		Palm->SetRelativeScale3D(FVector(Scale));
		Palm->SetRelativeRotation(Rot);
		Palm->SetRelativeLocation(FVector(Spot.X, Spot.Y, Ground - 10.f) - Rot.RotateVector(Foot));
		Palm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Palm->RegisterComponent();
		PileMeshes.Add(Palm);
	}
}

// Your wrecked boat, sitting low and tipped to one side, with the paddle floating next to it
void ABRObstacle::BuildWreck()
{
	UStaticMesh* Hull = WreckageModel;
	UStaticMesh* Paddle = PaddleModel;
	// If the two assets have each other's names: the paddle is the one that stands taller than it is wide
	if (Hull && Paddle)
	{
		const FVector H = Hull->GetBounds().BoxExtent;
		const FVector P = Paddle->GetBounds().BoxExtent;
		if (H.Z > FMath::Max(H.X, H.Y) && P.Z < FMath::Max(P.X, P.Y)) Swap(Hull, Paddle);
	}

	const FBoxSphereBounds B = Hull->GetBounds();
	const bool bLongOnY = B.BoxExtent.Y > B.BoxExtent.X;
	const float HalfLength = FMath::Max(1.f, float(bLongOnY ? B.BoxExtent.Y : B.BoxExtent.X));
	const float HalfWidth = float(bLongOnY ? B.BoxExtent.X : B.BoxExtent.Y);
	const float Fit = Size * 1.1f / HalfLength * CustomModelScale;

	// Turn it to lie along X, roll it a bit, and keep its middle over the middle of the wreck
	const FQuat HullRot = FRotator(0.f, 0.f, 12.f).Quaternion() * FRotator(0.f, bLongOnY ? 90.f : 0.f, 0.f).Quaternion();
	const float Draft = float(B.BoxExtent.Z) * Fit * 0.6f; // middle of the hull, a little above the water
	BodyMesh->SetStaticMesh(Hull);
	BodyMesh->SetRelativeScale3D(FVector(Fit));
	BodyMesh->SetRelativeRotation(HullRot);
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, Draft) - HullRot.RotateVector(B.Origin * Fit));

	if (!Paddle)
	{
		DetailMesh->SetVisibility(false);
		return;
	}

	// Lay the paddle flat on the water, whichever way it was standing when exported
	const FBoxSphereBounds PB = Paddle->GetBounds();
	FQuat Flat = FQuat::Identity;
	if (PB.BoxExtent.Z > FMath::Max(PB.BoxExtent.X, PB.BoxExtent.Y)) Flat = FRotator(90.f, 0.f, 0.f).Quaternion();
	const FQuat PaddleRot = FRotator(0.f, 25.f, 0.f).Quaternion() * Flat;
	const FVector Spot(0.f, HalfWidth * Fit + 35.f, 4.f);
	DetailMesh->SetStaticMesh(Paddle);
	DetailMesh->SetRelativeScale3D(FVector(Fit));
	DetailMesh->SetRelativeRotation(PaddleRot);
	DetailMesh->SetRelativeLocation(Spot - PaddleRot.RotateVector(PB.Origin * Fit));
}

// Builds one pile of trash out of several pieces. Pieces settle in a natural heap: some float
// alone, some rest on top of others. A single hit on any piece pops the whole pile.
void ABRObstacle::BuildPile(int32 InSeed)
{
	FRandomStream S(InSeed);
	const ABRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABRGameMode>() : nullptr;
	const int32 Round = GM ? FMath::Max(1, GM->Round) : 1;

	BodyMesh->SetVisibility(false);
	DetailMesh->SetVisibility(false);

	struct FItem
	{
		UStaticMesh* Mesh = nullptr;
		FVector Scale = FVector::OneVector;
		float Radius = 50.f;   // overall size, used for sorting
		FVector2D Half = FVector2D(25.0, 25.0); // half width/length of the box seen from above
		float HalfH = 25.f;    // half height
		FVector Center = FVector::ZeroVector;   // middle of the mesh relative to its pivot (already scaled)
		bool bTint = false;
	};

	// ---- 1. What pieces can this pile be made of? ----
	TArray<FItem> Palette;
	TArray<UStaticMesh*> Models;
	for (const TObjectPtr<UStaticMesh>& M : TrashModels) { if (M) Models.Add(M.Get()); }

	if (Models.Num() > 0)
	{
		float MaxR = 0.f;
		for (UStaticMesh* M : Models) MaxR = FMath::Max<float>(MaxR, M->GetBounds().SphereRadius);
		MaxR = FMath::Max(MaxR, 0.0001f);

		for (UStaticMesh* M : Models)
		{
			const FBoxSphereBounds B = M->GetBounds();
			const float R = FMath::Max<float>(B.SphereRadius, 0.0001f);
			const float Rel = R / MaxR; // 1 for the biggest model, smaller for smaller ones
			const float VisR = TrashLargestRadius * FMath::Pow(Rel, TrashSizeCurve) * CustomModelScale;
			const float Sc = VisR / R;

			FItem It;
			It.Mesh = M;
			It.Scale = FVector(Sc);
			It.Radius = VisR;
			It.Half = FVector2D(B.BoxExtent.X * Sc, B.BoxExtent.Y * Sc);
			It.HalfH = float(B.BoxExtent.Z) * Sc;
			It.Center = B.Origin * Sc;
			Palette.Add(It);
		}
	}
	else
	{
		// No models assigned yet: use placeholder shapes (barrel, crate, plank, bag)
		auto AddShape = [&](UStaticMesh* Mesh, FVector Scale, float Radius, float HalfH)
		{
			FItem It;
			It.Mesh = Mesh; It.Scale = Scale; It.Radius = Radius; It.HalfH = HalfH; It.bTint = true;
			It.Half = FVector2D(Scale.X * 50.0, Scale.Y * 50.0); // basic shapes are 100 units wide
			Palette.Add(It);
		};
		AddShape(ShapeCylinder, FVector(0.65f, 0.65f, 0.85f), 38.f, 42.f);
		AddShape(ShapeCube,     FVector(0.70f, 0.70f, 0.50f), 40.f, 25.f);
		AddShape(ShapeCube,     FVector(2.60f, 0.28f, 0.08f), 130.f, 4.f);
		AddShape(ShapeSphere,   FVector(0.60f, 0.60f, 0.40f), 30.f, 20.f);
	}

	// ---- 2. Pick the pieces: biggest first, so small things end up on top ----
	const int32 Count = FMath::Min(9, S.RandRange(4, 7) + Round / 4);
	TArray<FItem> Chosen;
	for (int32 i = 0; i < Count; ++i) Chosen.Add(Palette[S.RandRange(0, Palette.Num() - 1)]);
	Chosen.Sort([](const FItem& A, const FItem& B) { return A.Radius > B.Radius; });

	// ---- 3. Drop them into the sea, one after another ----
	// BRPileSolver.h lets each piece tip, roll and slide until it truly rests on the others or the water.
	struct FPlacedPiece
	{
		UStaticMesh* Mesh = nullptr;
		FVector Location = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
		FVector Scale = FVector::OneVector;
		FVector2D Spot = FVector2D::ZeroVector;
		bool bTint = false;
		int32 Group = 0;
	};
	TArray<FPlacedPiece> Pieces;

	const float WaterZ = -5.f; // flat sea level
	CoinValue = 0;

	FBRPileSolver Solver;

	for (const FItem& It : Chosen)
	{
		TArray<FVector> Verts;
		TArray<int32> Indices;
		GetTriangles(It.Mesh, Verts, Indices);
		for (FVector& V : Verts) V = V * It.Scale - It.Center;

		const float FloatZ = WaterZ + FMath::Max(1.5f, It.HalfH * 0.15f); // a bit less than half under water
		const int32 Index = Pieces.Num();
		FVector Pos = FVector::ZeroVector;
		FQuat Rot = FQuat::Identity;
		TArray<int32> Touching;
		if (!Solver.Place(Verts, Indices, Index, FloatZ, Size, S, Pos, Rot, Touching)) continue;

		FPlacedPiece Done;
		Done.Mesh = It.Mesh;
		Done.Rotation = Rot;
		Done.Scale = It.Scale;
		Done.Spot = FVector2D(Pos.X, Pos.Y);
		Done.Location = Pos - Rot.RotateVector(It.Center); // handles off-center pivots
		Done.bTint = It.bTint;
		Done.Group = Index;
		Pieces.Add(Done);

		// Pieces that touch move together: merge their groups
		for (int32 Other : Touching)
		{
			const int32 OldGroup = Pieces[Other].Group;
			const int32 NewGroup = Pieces[Index].Group;
			if (OldGroup == NewGroup) continue;
			for (FPlacedPiece& P : Pieces) { if (P.Group == OldGroup) P.Group = NewGroup; }
		}

		CoinValue += S.RandRange(1, 2); // the whole pile pays out once, based on how many pieces it holds
	}

	// ---- 4. Create the visible pieces ----
	Clusters.Reset();
	ClusterCenters.Reset();
	TMap<int32, int32> GroupToCluster;
	const FLinearColor Colors[4] = { FLinearColor(0.2f, 0.4f, 0.8f), FLinearColor(0.3f, 0.7f, 0.3f),
	                                 FLinearColor(0.75f, 0.75f, 0.75f), FLinearColor(0.45f, 0.30f, 0.15f) };

	for (const FPlacedPiece& P : Pieces)
	{
		if (!GroupToCluster.Contains(P.Group))
		{
			FVector Center = FVector::ZeroVector;
			int32 N = 0;
			for (const FPlacedPiece& Q : Pieces)
			{
				if (Q.Group == P.Group) { Center += FVector(Q.Spot.X, Q.Spot.Y, 0.f); ++N; }
			}
			Center /= float(N);

			USceneComponent* Cluster = NewObject<USceneComponent>(this);
			Cluster->SetupAttachment(Visual);
			Cluster->SetRelativeLocation(Center);
			Cluster->RegisterComponent();
			GroupToCluster.Add(P.Group, Clusters.Add(Cluster));
			ClusterCenters.Add(Center);
		}
		const int32 C = GroupToCluster[P.Group];

		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(Clusters[C]);
		Piece->SetStaticMesh(P.Mesh);
		Piece->SetRelativeLocation(P.Location - ClusterCenters[C]);
		Piece->SetRelativeRotation(P.Rotation);
		Piece->SetRelativeScale3D(P.Scale);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->RegisterComponent();
		if (P.bTint) BR::Tint(Piece, Colors[S.RandRange(0, 3)]);
		PileMeshes.Add(Piece);
	}
}

void ABRObstacle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds();

	if (Type == EBRObstacleType::Trash)
	{
		// Each group of touching pieces rides the wave as one, so stacks never come apart
		for (int32 i = 0; i < Clusters.Num() && i < ClusterCenters.Num(); ++i)
		{
			const FVector World = GetActorTransform().TransformPosition(ClusterCenters[i]);
			Clusters[i]->SetWorldLocationAndRotation(
				FVector(World.X, World.Y, BR::WaveHeight(World.X, World.Y, Time)),
				BR::WaveTilt(World.X, World.Y, Time) * GetActorQuat());
		}
		return;
	}

	PulseMineLight(Time);

	const FVector Here = GetActorLocation();
	Visual->SetRelativeLocation(FVector(0.f, 0.f, BR::WaveHeight(Here.X, Here.Y, Time)));
	Visual->SetWorldRotation(BR::WaveTilt(Here.X, Here.Y, Time) * GetActorQuat());
}

void ABRObstacle::OnOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (Type != EBRObstacleType::Mine || bDone || !Other) return;
	if (Other->IsA<ABRBoat>() || Other->IsA<ABREnemy>()) Explode(); // anything that sails into a mine sets it off
}

void ABRObstacle::Explode()
{
	if (bDone) return;
	bDone = true;
	const FVector At = GetActorLocation();
	const float Radius = 380.f;
#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), At, Radius, 20, FColor::Red, false, 0.4f, 0, 6.f);
#endif
	TArray<ABRBoat*> Boats;
	TArray<ABREnemy*> Enemies;
	for (TActorIterator<ABRBoat> It(GetWorld()); It; ++It)
		if (FVector::Dist2D(It->GetActorLocation(), At) < Radius) Boats.Add(*It);
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
		if (FVector::Dist2D(It->GetActorLocation(), At) < Radius) Enemies.Add(*It);

	for (ABRBoat* B : Boats) B->TakeDamage(25.f, FDamageEvent(), nullptr, this);
	for (ABREnemy* E : Enemies) E->TakeDamage(60.f, FDamageEvent(), nullptr, this);
	Destroy();
}

float ABRObstacle::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (IsSolid() || bDone) return 0.f;

	if (Type == EBRObstacleType::Trash)
	{
		bDone = true;
		ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>();
		const int32 Got = GM ? GM->AwardCoins(CoinValue) : CoinValue;
		if (GM) GM->OnTrashDestroyed();
#if ENABLE_DRAW_DEBUG
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0, 0, 120), FString::Printf(TEXT("+%d"), Got),
		                nullptr, FColor::Yellow, 1.2f, false, 1.6f);
#endif
		Destroy();
	}
	else if (Type == EBRObstacleType::Mine)
	{
		Explode();
	}
	return DamageAmount;
}
