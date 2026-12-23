// BRObstacle.cpp
#include "BRObstacle.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRGameMode.h"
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

	// ---- 3. Float them next to each other ----
	// Every piece sits in the water on its own (no stacking), never overlapping another one,
	// and stays inside the pile's circle so neighbouring piles can't run into each other.
	struct FFootprint { FVector2D C; float Radius; };
	TArray<FFootprint> Done;

	const float WaterZ = -5.f; // height of the ocean plane (see ABRGameMode::SpawnOcean)
	const FLinearColor Colors[4] = { FLinearColor(0.2f, 0.4f, 0.8f), FLinearColor(0.3f, 0.7f, 0.3f),
	                                 FLinearColor(0.75f, 0.75f, 0.75f), FLinearColor(0.45f, 0.30f, 0.15f) };

	CoinValue = 0;
	PieceBases.Reset();
	for (const FItem& It : Chosen)
	{
		// A circle that covers the whole piece seen from above, whichever way it is turned
		const float Reach = float(It.Half.Size());

		FVector2D Spot(0.0, 0.0);
		bool bPlaced = false;
		for (int32 Try = 0; Try < 60 && !bPlaced; ++Try)
		{
			const float A = S.FRandRange(0.f, 2.f * PI);
			const float D = FMath::Sqrt(S.FRand()) * FMath::Max(0.f, Size - Reach);
			Spot = FVector2D(FMath::Cos(A) * D, FMath::Sin(A) * D);

			bPlaced = true;
			for (const FFootprint& Other : Done)
			{
				if (FVector2D::Distance(Spot, Other.C) < Reach + Other.Radius + 8.f) { bPlaced = false; break; }
			}
		}
		if (!bPlaced) continue; // no room left in this pile

		const float Yaw = S.FRandRange(0.f, 360.f);
		const float Rad = FMath::DegreesToRadians(Yaw);
		const FVector2D AxisX(FMath::Cos(Rad), FMath::Sin(Rad));
		const FVector2D AxisY(-AxisX.Y, AxisX.X);

		// Meshes exported from Blender often have off-center pivots, so correct for that
		const FVector2D Off = AxisX * It.Center.X + AxisY * It.Center.Y;
		// About a third of each piece is under water
		const float PivotZ = WaterZ + It.HalfH * 0.3f - float(It.Center.Z);

		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(Visual);
		Piece->SetStaticMesh(It.Mesh);
		Piece->SetRelativeLocation(FVector(Spot.X - Off.X, Spot.Y - Off.Y, PivotZ));
		Piece->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		Piece->SetRelativeScale3D(It.Scale);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->RegisterComponent();
		if (It.bTint) BR::Tint(Piece, Colors[S.RandRange(0, 3)]);
		PileMeshes.Add(Piece);

		FPieceBase Base;
		Base.Location = Piece->GetRelativeLocation();
		Base.Yaw = Yaw;
		Base.Bob = FMath::Min(6.f, It.HalfH * 0.3f); // thin things move less so they never leave the water
		PieceBases.Add(Base);

		Done.Add({ Spot, Reach });
		CoinValue += S.RandRange(1, 2); // the whole pile pays out once, based on how many pieces it holds
	}
}

void ABRObstacle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Ocean waves: trash rises and falls and rocks a little. No spinning.
	const float Phase = GetWorld()->GetTimeSeconds() * 1.6f + BobPhase;
	const bool bTrash = (Type == EBRObstacleType::Trash);

	if (bTrash)
	{
		// Each piece rides the wave on its own, around its own spot
		for (int32 i = 0; i < PileMeshes.Num() && i < PieceBases.Num(); ++i)
		{
			const FPieceBase& B = PieceBases[i];
			const float P = Phase + float(B.Location.X + B.Location.Y) * 0.01f;
			PileMeshes[i]->SetRelativeLocation(B.Location + FVector(0.f, 0.f, FMath::Sin(P) * B.Bob));
			PileMeshes[i]->SetRelativeRotation(FRotator(FMath::Sin(P + 0.8f) * 3.f, B.Yaw, FMath::Cos(P) * 3.f));
		}
		return;
	}
	const float Height = FMath::Sin(Phase) * 6.f;
	float Pitch = 0.f;
	if (Type == EBRObstacleType::Wreckage)
	{
		Pitch = FMath::Sin(Phase * 0.75f) * 2.f;
	}
	Visual->SetRelativeLocation(FVector(0.f, 0.f, Height));
	Visual->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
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
