// BRObstacle.cpp
#include "BRObstacle.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRGameMode.h"
#include "BRWaves.h"
#include "StaticMeshResources.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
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
		break;
	}
}

namespace
{
	const float PileCell = 6.f; // resolution of the stacking check, in game units

	struct FCellSpan { float Lo = 0.f; float Hi = 0.f; }; // lowest and highest point of a piece above one grid cell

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

	void AddSample(TMap<FIntPoint, FCellSpan>& Cells, const FIntPoint& Key, float Z)
	{
		if (FCellSpan* Found = Cells.Find(Key))
		{
			Found->Lo = FMath::Min(Found->Lo, Z);
			Found->Hi = FMath::Max(Found->Hi, Z);
		}
		else
		{
			Cells.Add(Key, FCellSpan{ Z, Z });
		}
	}

	// Turns a posed mesh into a small height map: for each cell, its underside and its top
	void Rasterize(const TArray<FVector>& V, const TArray<int32>& I, TMap<FIntPoint, FCellSpan>& Cells)
	{
		auto CellOf = [](double X) { return FMath::FloorToInt(float(X) / PileCell); };

		for (int32 t = 0; t + 2 < I.Num(); t += 3)
		{
			const FVector P[3] = { V[I[t]], V[I[t + 1]], V[I[t + 2]] };

			// Edges (catches thin things like planks and bottle necks)
			for (int32 e = 0; e < 3; ++e)
			{
				const FVector A = P[e];
				const FVector B = P[(e + 1) % 3];
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(float(FVector::Dist2D(A, B)) / (PileCell * 0.5f)));
				for (int32 s = 0; s <= Steps; ++s)
				{
					const FVector Q = FMath::Lerp(A, B, double(s) / Steps);
					AddSample(Cells, FIntPoint(CellOf(Q.X), CellOf(Q.Y)), float(Q.Z));
				}
			}

			// Inside of the triangle
			const double Den = (P[1].Y - P[2].Y) * (P[0].X - P[2].X) + (P[2].X - P[1].X) * (P[0].Y - P[2].Y);
			if (FMath::Abs(Den) < 0.001) continue; // seen edge-on

			const int32 X0 = CellOf(FMath::Min3(P[0].X, P[1].X, P[2].X));
			const int32 X1 = CellOf(FMath::Max3(P[0].X, P[1].X, P[2].X));
			const int32 Y0 = CellOf(FMath::Min3(P[0].Y, P[1].Y, P[2].Y));
			const int32 Y1 = CellOf(FMath::Max3(P[0].Y, P[1].Y, P[2].Y));
			for (int32 x = X0; x <= X1; ++x)
			{
				for (int32 y = Y0; y <= Y1; ++y)
				{
					const double CX = (x + 0.5) * PileCell;
					const double CY = (y + 0.5) * PileCell;
					const double W0 = ((P[1].Y - P[2].Y) * (CX - P[2].X) + (P[2].X - P[1].X) * (CY - P[2].Y)) / Den;
					const double W1 = ((P[2].Y - P[0].Y) * (CX - P[2].X) + (P[0].X - P[2].X) * (CY - P[2].Y)) / Den;
					const double W2 = 1.0 - W0 - W1;
					if (W0 < -0.01 || W1 < -0.01 || W2 < -0.01) continue;
					AddSample(Cells, FIntPoint(x, y), float(W0 * P[0].Z + W1 * P[1].Z + W2 * P[2].Z));
				}
			}
		}
	}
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
	// Every piece is lowered until its real shape touches either the water or whatever is already
	// there. So pieces rest ON each other: no floating in mid-air and no sinking into each other.
	struct FTop { float Z = 0.f; int32 Owner = 0; };
	TMap<FIntPoint, FTop> PileTop;

	struct FPlacedPiece
	{
		UStaticMesh* Mesh = nullptr;
		FVector Location = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		FVector Scale = FVector::OneVector;
		FVector2D Spot = FVector2D::ZeroVector;
		bool bTint = false;
		int32 Group = 0;
	};
	TArray<FPlacedPiece> Pieces;

	const float WaterZ = -5.f; // flat sea level
	CoinValue = 0;

	for (const FItem& It : Chosen)
	{
		TArray<FVector> Raw;
		TArray<int32> Indices;
		GetTriangles(It.Mesh, Raw, Indices);

		const FRotator Rot(S.FRandRange(-4.f, 4.f), S.FRandRange(0.f, 360.f), S.FRandRange(-4.f, 4.f));
		TArray<FVector> Posed;
		float Reach = 0.f;
		for (const FVector& P : Raw)
		{
			const FVector Q = Rot.RotateVector(P * It.Scale - It.Center);
			Reach = FMath::Max(Reach, float(Q.Size2D()));
			Posed.Add(Q);
		}

		TMap<FIntPoint, FCellSpan> Shape;
		Rasterize(Posed, Indices, Shape);

		const float FloatZ = WaterZ + FMath::Max(3.f, It.HalfH * 0.3f); // about a third under water

		for (int32 Try = 0; Try < 30; ++Try)
		{
			FVector2D Spot(0.0, 0.0);
			if (Pieces.Num() > 0 && S.FRand() < 0.55f) // aim next to (or onto) a piece that's already there
			{
				const FVector2D Near = Pieces[S.RandRange(0, Pieces.Num() - 1)].Spot;
				Spot = Near + FVector2D(S.FRandRange(-Reach, Reach), S.FRandRange(-Reach, Reach));
			}
			else
			{
				const float A = S.FRandRange(0.f, 2.f * PI);
				const float D = FMath::Sqrt(S.FRand()) * FMath::Max(0.f, Size - Reach);
				Spot = FVector2D(FMath::Cos(A) * D, FMath::Sin(A) * D);
			}
			if (Spot.Size() + Reach * 0.6f > Size) continue; // stay inside this pile's circle

			// Snap to the grid so cells line up
			const FIntPoint Offset(FMath::RoundToInt(float(Spot.X) / PileCell), FMath::RoundToInt(float(Spot.Y) / PileCell));
			Spot = FVector2D(Offset.X * PileCell, Offset.Y * PileCell);

			// How high must this piece sit so it goes through nothing?
			float Z = FloatZ;
			for (const TPair<FIntPoint, FCellSpan>& Cell : Shape)
			{
				if (const FTop* Under = PileTop.Find(Cell.Key + Offset)) Z = FMath::Max(Z, Under->Z - Cell.Value.Lo);
			}
			const bool bStacked = Z > FloatZ + 1.f;
			if (Z - FloatZ > 130.f) continue; // no towers

			// Which pieces is it touching, and is its middle actually supported?
			TSet<int32> Touching;
			FBox2D Contact(ForceInit);
			for (const TPair<FIntPoint, FCellSpan>& Cell : Shape)
			{
				const FTop* Under = PileTop.Find(Cell.Key + Offset);
				if (Under && Under->Z - Cell.Value.Lo > Z - 4.f)
				{
					Touching.Add(Under->Owner);
					Contact += FVector2D((Cell.Key.X + 0.5f) * PileCell, (Cell.Key.Y + 0.5f) * PileCell);
				}
			}
			if (bStacked && (Contact.Min.X > 12.0 || Contact.Max.X < -12.0 || Contact.Min.Y > 12.0 || Contact.Max.Y < -12.0))
			{
				continue; // it would tip off the edge
			}

			// Accept it
			const int32 Index = Pieces.Num();
			FPlacedPiece Done;
			Done.Mesh = It.Mesh;
			Done.Rotation = Rot;
			Done.Scale = It.Scale;
			Done.Spot = Spot;
			Done.Location = FVector(Spot.X, Spot.Y, Z) - Rot.RotateVector(It.Center); // handles off-center pivots
			Done.bTint = It.bTint;
			Done.Group = Index;
			Pieces.Add(Done);

			// Merge the groups of everything it touches
			for (int32 Other : Touching)
			{
				const int32 OldGroup = Pieces[Other].Group;
				const int32 NewGroup = Pieces[Index].Group;
				if (OldGroup == NewGroup) continue;
				for (FPlacedPiece& P : Pieces) { if (P.Group == OldGroup) P.Group = NewGroup; }
			}

			for (const TPair<FIntPoint, FCellSpan>& Cell : Shape)
			{
				const FIntPoint Key = Cell.Key + Offset;
				const float Top = Z + Cell.Value.Hi;
				FTop* Existing = PileTop.Find(Key);
				if (!Existing) PileTop.Add(Key, FTop{ Top, Index });
				else if (Top > Existing->Z) *Existing = FTop{ Top, Index };
			}

			CoinValue += S.RandRange(1, 2); // the whole pile pays out once, based on how many pieces it holds
			break;
		}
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
