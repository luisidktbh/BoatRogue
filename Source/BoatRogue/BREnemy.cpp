// BREnemy.cpp
#include "BREnemy.h"
#include "BRBoat.h"
#include "BRGameMode.h"
#include "BRProjectile.h"
#include "BRWaves.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

ABREnemy::ABREnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	// FloatingPawnMovement only moves pawns that have a controller, so let the engine give us a basic AI one.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(95.f);
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	RootComponent = Collision;

	ShapeSphere = BR::Shape(TEXT("Sphere"));
	ShapeCube = BR::Shape(TEXT("Cube"));
	ShapeCone = BR::Shape(TEXT("Cone"));
	ShapeCylinder = BR::Shape(TEXT("Cylinder"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(RootComponent);
	BodyMesh->SetupAttachment(Visual);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	DetailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DetailMesh"));
	DetailMesh->SetupAttachment(Visual);
	DetailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->Acceleration = 2500.f;
	Movement->Deceleration = 1500.f;
	Movement->bConstrainToPlane = true;
	Movement->SetPlaneConstraintNormal(FVector::UpVector);
}

void ABREnemy::Init(EBREnemyType InType, int32 Round)
{
	Type = InType;
	RoundNum = FMath::Max(1, Round);
	const float R = float(RoundNum - 1);
	StrafeSign = FMath::RandBool() ? 1.f : -1.f;
	FireTimer = FMath::FRandRange(1.0f, 2.5f);
	LastCheckPos = GetActorLocation();

	if (Type == EBREnemyType::Shark)
	{
		Health = 30.f * (1.f + 0.25f * R);
		MaxHealth = Health;
		Damage = 12.f + 2.f * R;
		Movement->MaxSpeed = FMath::Min(380.f + 25.f * R, 640.f);
		Collision->SetSphereRadius(95.f);

		if (SharkModel)
		{
			BodyMesh->SetStaticMesh(SharkModel);
			BodyMesh->SetRelativeScale3D(FVector(CustomModelScale));
			DetailMesh->SetVisibility(false);
		}
		else
		{
			BodyMesh->SetStaticMesh(ShapeSphere);
			BodyMesh->SetRelativeScale3D(FVector(2.6f, 0.8f, 0.5f));
			BodyMesh->SetRelativeLocation(FVector::ZeroVector);
			BR::Tint(BodyMesh, FLinearColor(0.35f, 0.45f, 0.55f));
			DetailMesh->SetStaticMesh(ShapeCone); // dorsal fin
			DetailMesh->SetRelativeScale3D(FVector(0.35f, 0.12f, 0.55f));
			DetailMesh->SetRelativeLocation(FVector(0, 0, 45));
			BR::Tint(DetailMesh, FLinearColor(0.20f, 0.28f, 0.35f));
		}
	}
	else
	{
		Health = 50.f * (1.f + 0.25f * R);
		MaxHealth = Health;
		Damage = 10.f + 2.f * R;
		Movement->MaxSpeed = FMath::Min(300.f + 12.f * R, 450.f);
		Collision->SetSphereRadius(115.f);

		if (GunboatModel)
		{
			BodyMesh->SetStaticMesh(GunboatModel);
			BodyMesh->SetRelativeScale3D(FVector(CustomModelScale));
			DetailMesh->SetVisibility(false);
		}
		else
		{
			BodyMesh->SetStaticMesh(ShapeCube);
			BodyMesh->SetRelativeScale3D(FVector(2.4f, 1.0f, 0.4f));
			BodyMesh->SetRelativeLocation(FVector::ZeroVector);
			BR::Tint(BodyMesh, FLinearColor(0.70f, 0.12f, 0.10f));
			DetailMesh->SetStaticMesh(ShapeCylinder);
			DetailMesh->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.3f));
			DetailMesh->SetRelativeLocation(FVector(0, 0, 40));
			BR::Tint(DetailMesh, FLinearColor(0.15f, 0.15f, 0.15f));
		}
	}
}

void ABREnemy::BecomeAlly()
{
	bAlly = true;
	MaxHealth *= 2.f;
	Health = MaxHealth;
	BR::Tint(BodyMesh, FLinearColor(0.10f, 0.85f, 0.35f));

	UPointLightComponent* Glow = NewObject<UPointLightComponent>(this); // so custom models are marked too
	Glow->SetupAttachment(Visual);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	Glow->bUseInverseSquaredFalloff = false;
	Glow->Intensity = 6.f;
	Glow->AttenuationRadius = 300.f;
	Glow->LightColor = FColor(40, 255, 90);
	Glow->CastShadows = false;
	Glow->RegisterComponent();
}

void ABREnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Time = GetWorld()->GetTimeSeconds();
	const FVector Here = GetActorLocation();
	Visual->SetRelativeLocation(FVector(0.f, 0.f, BR::WaveHeight(Here.X, Here.Y, Time)));
	Visual->SetWorldRotation(BR::WaveTilt(Here.X, Here.Y, Time) * GetActorQuat());

	ABRBoat* Boat = Cast<ABRBoat>(UGameplayStatics::GetPlayerPawn(this, 0));
	ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>();
	if (!Boat || Boat->Health <= 0.f || !GM || GM->Phase != EBRPhase::Playing) return;

	ContactTimer -= DeltaSeconds;
	FireTimer -= DeltaSeconds;

	// Who are we after? Normally the boat. A charmed ally hunts other enemies,
	// and other enemies turn on an ally that gets closer to them than the boat.
	const float BoatDist = float(FVector::Dist2D(GetActorLocation(), Boat->GetActorLocation()));
	AActor* Prey = bAlly ? nullptr : static_cast<AActor*>(Boat);
	float Nearest = bAlly ? TNumericLimits<float>::Max() : FMath::Min(BoatDist, 700.f);
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsAlly() == bAlly) continue;
		const float D = float(FVector::Dist2D(GetActorLocation(), It->GetActorLocation()));
		if (D < Nearest) { Nearest = D; Prey = *It; }
	}
	const bool bHasPrey = (Prey != nullptr);

	FVector To = (bHasPrey ? Prey->GetActorLocation() : Boat->GetActorLocation()) - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	const FVector Dir = To.GetSafeNormal();
	FVector Move = Dir;

	if (Type == EBREnemyType::Shark)
	{
		if (bHasPrey && Dist < 210.f && ContactTimer <= 0.f)
		{
			Prey->TakeDamage(bAlly ? Damage * 2.f : Damage, FDamageEvent(), nullptr, this);
			ContactTimer = 0.9f;
		}
	}
	else
	{
		if (Dist > 1400.f)      Move = Dir;                                                        // close in
		else if (Dist < 800.f)  Move = -Dir;                                                       // back off
		else                    Move = FVector::CrossProduct(FVector::UpVector, Dir) * StrafeSign; // circle

		if (bHasPrey && FireTimer <= 0.f && Dist < 1900.f)
		{
			Shoot(Dir);
			FireTimer = FMath::Max(0.9f, 2.6f - 0.12f * float(RoundNum - 1));
		}
	}

	if (!bHasPrey) Move = Dist > 500.f ? Dir : FVector::ZeroVector; // nothing to hunt: stay by the boat

	AddMovementInput(Move, 1.f);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Dir.Rotation(), DeltaSeconds, 4.f));

	// The ocean is endless: if the player outruns us, catch up just outside their view
	if (BoatDist > 4500.f)
	{
		SetActorLocation(GM->FindOpenWater(2000.f, 2400.f), false, nullptr, ETeleportType::TeleportPhysics);
		LastCheckPos = GetActorLocation();
		StuckCheckTimer = 0.f;
		return;
	}

	// Anti-stuck: if wedged behind an island for 2+ seconds, hop to open water near the player.
	StuckCheckTimer += DeltaSeconds;
	if (StuckCheckTimer >= 2.f)
	{
		if (FVector::Dist2D(GetActorLocation(), LastCheckPos) < 80.f && Dist > 400.f)
		{
			SetActorLocation(GM->FindOpenWater(1700.f, 2000.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		LastCheckPos = GetActorLocation();
		StuckCheckTimer = 0.f;
	}
}

void ABREnemy::Shoot(const FVector& Dir)
{
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Origin = GetActorLocation() + Dir * 150.f + FVector(0, 0, 60);
	if (ABRProjectile* P = GetWorld()->SpawnActor<ABRProjectile>(ABRProjectile::StaticClass(), Origin, Dir.Rotation(), Params))
	{
		if (bAlly) P->InitAllyShot(Damage * 2.f, 1100.f, 2000.f, Dir);
		else       P->InitEnemyShot(Damage, 1100.f, 2000.f, Dir);
	}
}

float ABREnemy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (Health <= 0.f) return 0.f;
	Health -= DamageAmount;
	if (Health <= 0.f)
	{
		if (!bAlly)
		{
			if (ABRBoat* Boat = Cast<ABRBoat>(UGameplayStatics::GetPlayerPawn(this, 0))) Boat->OnEnemyKilled();
		}
#if ENABLE_DRAW_DEBUG
		DrawDebugSphere(GetWorld(), GetActorLocation(), 160.f, 12, FColor::White, false, 0.3f, 0, 4.f); // placeholder death puff
#endif
		Destroy();
	}
	return DamageAmount;
}
