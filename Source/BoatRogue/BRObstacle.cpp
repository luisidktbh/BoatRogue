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

void ABRObstacle::Setup(EBRObstacleType InType, float InSize)
{
	Type = InType;
	Size = InSize;
	// Phase depends on position, so neighbouring pieces rise and fall together like a wave rolling through
	BobPhase = GetActorLocation().X * 0.0035f + GetActorLocation().Y * 0.002f + FMath::FRandRange(-0.3f, 0.3f);

	Collision->SetSphereRadius(Type == EBRObstacleType::Island ? Size * 0.95f : Size);
	Collision->SetCollisionProfileName(IsSolid() ? TEXT("BlockAll") : TEXT("OverlapAllDynamic"));
	if (Type == EBRObstacleType::Island) SetActorTickEnabled(false);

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

void ABRObstacle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Ocean waves: trash rises and falls and rocks a little. No spinning.
	const float Phase = GetWorld()->GetTimeSeconds() * 1.6f + BobPhase;
	const bool bTrash = (Type == EBRObstacleType::Trash);
	const float Height = FMath::Sin(Phase) * (bTrash ? 16.f : 6.f);
	float Pitch = 0.f, Roll = 0.f;
	if (bTrash)
	{
		Pitch = FMath::Sin(Phase + 0.8f) * 5.f;
		Roll = FMath::Cos(Phase) * 6.f;
	}
	else if (Type == EBRObstacleType::Wreckage)
	{
		Pitch = FMath::Sin(Phase * 0.75f) * 2.f;
	}
	Visual->SetRelativeLocation(FVector(0.f, 0.f, Height));
	Visual->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));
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
