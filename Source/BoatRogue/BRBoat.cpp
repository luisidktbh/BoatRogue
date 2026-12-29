// BRBoat.cpp
#include "BRBoat.h"
#include "BRGameMode.h"
#include "BRProjectile.h"
#include "BRCardLibrary.h"
#include "BRHUD.h"
#include "BRWaves.h"
#include "BREnemy.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "InputCoreTypes.h"
#include "DrawDebugHelpers.h"

ABRBoat::ABRBoat()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false; // we rotate the hull ourselves
	ProjectileClass = ABRProjectile::StaticClass();

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(110.f);
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // boats don't bump each other
	RootComponent = Collision;

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot")); // this part bobs on the waves
	BodyRoot->SetupAttachment(RootComponent);

	auto MakeMesh = [this](const TCHAR* Name, UStaticMesh* Shape, USceneComponent* Parent,
	                       FVector Loc, FRotator Rot, FVector Scale) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Parent);
		M->SetStaticMesh(Shape);
		M->SetRelativeLocation(Loc);
		M->SetRelativeRotation(Rot);
		M->SetRelativeScale3D(Scale);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return M;
	};

	HullMesh  = MakeMesh(TEXT("HullMesh"),  BR::Shape(TEXT("Cube")),     BodyRoot, FVector(0, 0, 10),   FRotator::ZeroRotator,    FVector(3.0f, 1.2f, 0.5f));
	BowMesh   = MakeMesh(TEXT("BowMesh"),   BR::Shape(TEXT("Cube")),     BodyRoot, FVector(150, 0, 10), FRotator(0, 45, 0),       FVector(0.85f, 0.85f, 0.5f));
	CabinMesh = MakeMesh(TEXT("CabinMesh"), BR::Shape(TEXT("Cube")),     BodyRoot, FVector(-60, 0, 60), FRotator::ZeroRotator,    FVector(0.9f, 0.8f, 0.5f));

	TurretPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretPivot"));
	TurretPivot->SetupAttachment(BodyRoot);
	TurretPivot->SetRelativeLocation(FVector(70, 0, 65));
	TurretPivot->SetUsingAbsoluteRotation(true); // always points where the mouse is, regardless of hull

	TurretMesh = MakeMesh(TEXT("TurretMesh"), BR::Shape(TEXT("Cylinder")), TurretPivot, FVector::ZeroVector,    FRotator::ZeroRotator, FVector(0.5f, 0.5f, 0.25f));
	BarrelMesh = MakeMesh(TEXT("BarrelMesh"), BR::Shape(TEXT("Cube")),     TurretPivot, FVector(70, 0, 0),      FRotator::ZeroRotator, FVector(1.0f, 0.15f, 0.15f));

	FlameMesh = MakeMesh(TEXT("FlameMesh"), BR::Shape(TEXT("Cone")), TurretPivot, FVector::ZeroVector, FRotator(90, 0, 0), FVector::OneVector);
	FlameMesh->SetCastShadow(false);
	FlameMesh->SetVisibility(false);

	NightLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("NightLight"));
	NightLight->SetupAttachment(BodyRoot);
	NightLight->SetRelativeLocation(FVector(0.f, 0.f, 260.f));
	NightLight->bUseInverseSquaredFalloff = false;
	NightLight->LightColor = FColor(255, 190, 110);
	NightLight->AttenuationRadius = 1000.f;
	NightLight->CastShadows = false;
	NightLight->Intensity = 0.f;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(RootComponent);
	CameraArm->SetUsingAbsoluteRotation(true); // camera never spins with the boat
	CameraArm->SetRelativeRotation(FRotator(CameraPitch, 0.f, 0.f));
	CameraArm->TargetArmLength = CameraDistance;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 6.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->FieldOfView = 50.f;

	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->Acceleration = 3500.f;
	Movement->Deceleration = 1200.f; // boats drift a bit
	Movement->bConstrainToPlane = true;
	Movement->SetPlaneConstraintNormal(FVector::UpVector);
}

void ABRBoat::BeginPlay()
{
	Super::BeginPlay();
	LastMaxHealth = GetMaxHealth();
	Health = LastMaxHealth;
	BodyScale = BodyRoot->GetRelativeScale3D();
	CameraArm->SetRelativeRotation(FRotator(CameraPitch, 0.f, 0.f));
	CameraArm->TargetArmLength = CameraDistance;

	BR::Tint(HullMesh,   FLinearColor(0.35f, 0.20f, 0.10f));
	BR::Tint(BowMesh,    FLinearColor(0.35f, 0.20f, 0.10f));
	BR::Tint(CabinMesh,  FLinearColor(0.90f, 0.90f, 0.85f));
	BR::Tint(TurretMesh, FLinearColor(0.40f, 0.40f, 0.45f));
	BR::Tint(BarrelMesh, FLinearColor(0.12f, 0.12f, 0.12f));
	BR::Tint(FlameMesh,  FLinearColor(1.f, 0.35f, 0.02f));
}

void ABRBoat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SyncMaxHealth();

	// Ride the waves
	const float Time = GetWorld()->GetTimeSeconds();
	const FVector Here = GetActorLocation();
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, BR::WaveHeight(Here.X, Here.Y, Time)));
	BodyRoot->SetWorldRotation(BR::WaveTilt(Here.X, Here.Y, Time) * GetActorQuat());

	InvulnTimer = FMath::Max(0.f, InvulnTimer - DeltaSeconds);
	ShieldTimer = FMath::Max(0.f, ShieldTimer - DeltaSeconds);
	FireCooldown -= DeltaSeconds;

	APlayerController* PC = Cast<APlayerController>(GetController());
	ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>();
	if (!PC || !GM) return;
	const bool bPlaying = (GM->Phase == EBRPhase::Playing);
	if (bPlaying) LampTimer = FMath::Max(0.f, LampTimer - DeltaSeconds);
	NightLight->SetIntensity(NightLightBrightness * GM->GetNight());
	NightLight->SetLightFalloffExponent(1.5f); // stays bright further out than the default
	NightLight->SetAttenuationRadius(GetNightLightReach());

	// ---- Upgrade wobble: stretch up, squash, settle ----
	float Stretch = 0.f;
	if (bPlaying && UpgradeQueue.Num() > 0)
	{
		UpgradeClock += DeltaSeconds;
		if (UpgradeClock >= UpgradeEffectTime())
		{
			UpgradeQueue.RemoveAt(0);
			UpgradeClock = 0.f;
		}
		else if (UpgradeClock > 0.f)
		{
			Stretch = WobbleAmount * FMath::Sin(UpgradeClock * WobbleSpeed * 2.f * PI) * FMath::Exp(-UpgradeClock * 3.5f);
		}
	}
	const float Thin = FMath::Max(0.2f, 1.f - Stretch * 0.5f); // gets thinner as it gets taller
	BodyRoot->SetRelativeScale3D(BodyScale * FVector(Thin, Thin, FMath::Max(0.2f, 1.f + Stretch)));

	// ---- Aim: where does the mouse ray hit the water plane? ----
	FVector RayOrigin, RayDir;
	if (PC->DeprojectMousePositionToWorld(RayOrigin, RayDir) && RayDir.Z < -0.01f)
	{
		const FVector Hit = FMath::LinePlaneIntersection(RayOrigin, RayOrigin + RayDir * 200000.f, FVector::ZeroVector, FVector::UpVector);
		FVector ToMouse = Hit - GetActorLocation();
		ToMouse.Z = 0.f;
		if (!ToMouse.IsNearlyZero()) AimDir = ToMouse.GetSafeNormal();
	}
	TurretPivot->SetWorldRotation(AimDir.Rotation());

	// ---- Move: WASD / arrow keys, camera is fixed so W = up the screen ----
	FVector In = FVector::ZeroVector;
	if (bPlaying)
	{
		if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))    In.X += 1.f;
		if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))  In.X -= 1.f;
		if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) In.Y += 1.f;
		if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))  In.Y -= 1.f;
	}
	const FVector Wish = In.IsNearlyZero() ? FVector::ZeroVector : In.GetSafeNormal() * GetMoveSpeed();
	const float Accel = Wish.IsNearlyZero() ? 1200.f : 3500.f; // boats drift a bit when you let go
	SailVelocity = FMath::VInterpConstantTo(SailVelocity, Wish, DeltaSeconds, Accel);

	if (!SailVelocity.IsNearlyZero())
	{
		const FVector Delta = SailVelocity * DeltaSeconds;
		FHitResult Hit;
		AddActorWorldOffset(Delta, true, &Hit);
		if (Hit.IsValidBlockingHit()) // bumped an island: slide along it
		{
			const FVector Slide = (Delta - FVector::DotProduct(Delta, Hit.Normal) * Hit.Normal) * (1.f - Hit.Time);
			AddActorWorldOffset(Slide, true);
			SailVelocity = FVector::VectorPlaneProject(SailVelocity, Hit.Normal);
		}
	}

	// Hull turns toward where we're sailing
	if (SailVelocity.SizeSquared() > 100.f * 100.f)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), SailVelocity.Rotation(), DeltaSeconds, 5.f));
	}

	// ---- Shoot ----
	// Don't shoot while the mouse is busy with the cards
	const ABRHUD* Hud = Cast<ABRHUD>(PC->GetHUD());
	const bool bOnCards = Hud && Hud->IsUsingCards();
	const bool bShooting = bPlaying && !bOnCards && Health > 0.f && PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const FBRShotMods Mods = FBRCardLibrary::BuildShot(Hand, Stats);

	FlameMesh->SetVisibility(bShooting && Mods.bFlame);
	if (bShooting && Mods.bFlame)
	{
		// A flat, flickering fan from the barrel out to the flame's reach
		const float Length = Mods.Range * FMath::FRandRange(0.92f, 1.05f);
		FlameMesh->SetRelativeLocation(FVector(120.f + Length * 0.5f, 0.f, 0.f));
		const float Widen = FMath::Tan(FMath::DegreesToRadians(Mods.FlameHalfAngle)) / FMath::Tan(FMath::DegreesToRadians(28.f));
		FlameMesh->SetRelativeScale3D(FVector(0.2f, Length * 0.95f * Widen / 100.f, Length / 100.f));
	}

	if (bShooting && FireCooldown <= 0.f)
	{
		Fire(Mods);
		// The flame ticks every 0.7s; fire rate upgrades speed up both kinds
		FireCooldown = Mods.bFlame ? 0.7f * 2.5f / FMath::Max(0.1f, Stats.FireRate)
		                           : 1.f / FMath::Max(0.1f, Stats.FireRate * Mods.FireRateMult);
	}
}

void ABRBoat::Fire(const FBRShotMods& Mods)
{
	SpawnShot(Mods, 0.f);
	if (Mods.bMultishot)
	{
		const FBRShotMods Side = FBRCardLibrary::BuildSideShot(Hand, Stats);
		SpawnShot(Side, -14.f);
		SpawnShot(Side, 14.f);
	}
}

void ABRBoat::SpawnShot(const FBRShotMods& Mods, float AngleDegrees)
{
	const float Angle = AngleDegrees + FMath::FRandRange(-Mods.SpreadDegrees, Mods.SpreadDegrees);
	const FVector Dir = AimDir.RotateAngleAxis(Angle, FVector::UpVector);
	const FVector Origin = TurretPivot->GetComponentLocation() + Dir * 150.f;

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	UClass* Class = ProjectileClass ? ProjectileClass.Get() : ABRProjectile::StaticClass();
	if (ABRProjectile* P = GetWorld()->SpawnActor<ABRProjectile>(Class, Origin, Dir.Rotation(), Params))
	{
		P->InitPlayerShot(Mods, this, Dir);
	}
}

float ABRBoat::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (Health <= 0.f) return 0.f;

	// Sacral Chakra: whoever attacks next joins you instead
	if (bCharmArmed)
	{
		ABREnemy* Attacker = Cast<ABREnemy>(DamageCauser);
		if (!Attacker && DamageCauser) Attacker = Cast<ABREnemy>(DamageCauser->GetOwner()); // a gunboat's bullet
		if (IsValid(Attacker) && !Attacker->IsAlly())
		{
			Attacker->BecomeAlly();
			bCharmArmed = false;
			return 0.f;
		}
	}
	const ABRGameMode* Rules = GetWorld()->GetAuthGameMode<ABRGameMode>();

	// Spiky Wood: whoever hits you gets pricked (before the invincible cheat so it can be tested)
	if (InvulnTimer <= 0.f && Hand.Contains(EBRCardType::SpikyWood))
	{
		ABREnemy* Attacker = Cast<ABREnemy>(DamageCauser);
		if (!Attacker && DamageCauser) Attacker = Cast<ABREnemy>(DamageCauser->GetOwner()); // a gunboat's bullet
		if (IsValid(Attacker) && !Attacker->IsAlly())
		{
			Attacker->TakeDamage(FBRCardLibrary::BuildShot(Hand, Stats).ThornsDamage, FDamageEvent(), nullptr, this);
		}
	}

	// Oil Lamp: a hit at night lights it (checked before the invincible cheat so it can be tested)
	if (Rules && InvulnTimer <= 0.f && Hand.Contains(EBRCardType::OilLamp) && Rules->GetNight() > 0.f && Rules->Round >= LampReadyRound)
	{
		LampTimer = 60.f;
		LampReadyRound = Rules->Round + 3; // skips the next 2 rounds
	}
	if (Rules && Rules->bCheatInvincible) return 0.f;
	if (InvulnTimer > 0.f || ShieldTimer > 0.f) return 0.f;

	DamageAmount *= Stats.DamageTaken;
	Health -= DamageAmount;
	InvulnTimer = 0.35f;
#if ENABLE_DRAW_DEBUG
	DrawDebugString(GetWorld(), GetActorLocation() + FVector(0, 0, 200), FString::Printf(TEXT("-%d"), FMath::RoundToInt(DamageAmount)),
	                nullptr, FColor::Red, 0.8f, false, 1.6f);
#endif
	if (Health <= 0.f && Hand.Contains(EBRCardType::Lifeboat))
	{
		Hand.RemoveSingle(EBRCardType::Lifeboat); // used up
		Health = GetMaxHealth() * 0.2f;
		InvulnTimer = 2.f;
#if ENABLE_DRAW_DEBUG
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0, 0, 320), TEXT("LIFEBOAT!"), nullptr, FColor::Orange, 2.f, false, 2.f);
#endif
	}
	if (Health <= 0.f)
	{
		Health = 0.f;
		if (ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>()) GM->OnPlayerDied();
	}
	return DamageAmount;
}

bool ABRBoat::AddCard(EBRCardType Card)
{
	if (Hand.Num() >= MaxCards) return false;
	Hand.Add(Card);
	SyncMaxHealth();
	return true;
}

bool ABRBoat::MoveCard(int32 From, int32 To)
{
	if (!Hand.IsValidIndex(From) || !Hand.IsValidIndex(To)) return false;
	const EBRCardType Card = Hand[From];
	Hand.RemoveAt(From);
	Hand.Insert(Card, To); // the cards in between shift over, like Balatro
	return true;
}

bool ABRBoat::RemoveCard(int32 Index, EBRCardType& OutCard)
{
	if (!Hand.IsValidIndex(Index)) return false;
	OutCard = Hand[Index];
	Hand.RemoveAt(Index);
	SyncMaxHealth();
	return true;
}

bool ABRBoat::GetUpgradeEffect(EBRStatUpgrade& OutUpgrade, float& OutSeconds) const
{
	if (UpgradeQueue.Num() == 0 || UpgradeClock <= 0.f) return false;
	OutUpgrade = UpgradeQueue[0];
	OutSeconds = UpgradeClock;
	return true;
}

void ABRBoat::ApplyUpgrade(EBRStatUpgrade Upgrade)
{
	if (UpgradeQueue.Num() == 0) UpgradeClock = -0.4f;
	UpgradeQueue.Add(Upgrade);

	switch (Upgrade)
	{
	case EBRStatUpgrade::MaxHealth:
	{
		const float Before = GetMaxHealth();
		Stats.MaxHealth += 25.f;
		LastMaxHealth = GetMaxHealth();
		Health = FMath::Min(LastMaxHealth, Health + LastMaxHealth - Before);
		break;
	}
	case EBRStatUpgrade::MoveSpeed: Stats.MoveSpeed *= 1.10f; break;
	case EBRStatUpgrade::CoinBonus: Stats.CoinMultiplier += 0.25f; break;
	case EBRStatUpgrade::FireRate:  Stats.FireRate *= 1.12f; break;
	case EBRStatUpgrade::Armor:     Stats.DamageTaken *= 0.95f; break;
	case EBRStatUpgrade::Range:     Stats.BaseRange *= 1.15f; break;
	case EBRStatUpgrade::BulletSpeed: Stats.ProjectileSpeed *= 1.10f; break;
	}
}

bool ABRBoat::AddChakra(EBRChakra Chakra)
{
	if (Chakras.Num() >= MaxChakras) return false;
	Chakras.Add(Chakra);
	return true;
}

float ABRBoat::GetMaxHealth() const
{
	float Max = Stats.MaxHealth;
	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::YingYang)   Max *= 0.5f;
		if (Card == EBRCardType::DivingSuit) Max *= 2.f;
	}
	return Max;
}

float ABRBoat::GetMoveSpeed() const
{
	float Speed = Stats.MoveSpeed;
	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::SpeedBoat)  Speed *= 1.25f;
		if (Card == EBRCardType::DivingSuit) Speed *= 0.5f;
	}
	return Speed;
}

// Scaling health with the bar means buying and selling a card can't be used to heal
void ABRBoat::SyncMaxHealth()
{
	const float Max = GetMaxHealth();
	if (FMath::IsNearlyEqual(Max, LastMaxHealth)) return;
	Health *= Max / FMath::Max(1.f, LastMaxHealth);
	LastMaxHealth = Max;
}

void ABRBoat::OnEnemyKilled()
{
	if (Health <= 0.f) return;
	float Heal = 0.f;
	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::Leech) Heal += GetMaxHealth() * 0.08f;
	}
	if (Heal <= 0.f) return;
	Health = FMath::Min(GetMaxHealth(), Health + Heal);
#if ENABLE_DRAW_DEBUG
	DrawDebugString(GetWorld(), GetActorLocation() + FVector(0, 0, 260), FString::Printf(TEXT("+%d"), FMath::RoundToInt(Heal)),
	                nullptr, FColor::Green, 0.8f, false, 1.6f);
#endif
}

float ABRBoat::GetSightScale() const
{
	return (LampTimer > 0.f && Hand.Contains(EBRCardType::OilLamp)) ? 1.25f : 1.f;
}

// The night circle is measured on the screen and the light in the world, so turn the
// circle's edge into a distance on the water. The light goes a bit past it.
float ABRBoat::GetNightLightReach() const
{
	float Reach = 1000.f * GetSightScale(); // used if the screen can't be measured yet

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return Reach;
	int32 ViewW = 0, ViewH = 0;
	PC->GetViewportSize(ViewW, ViewH);
	FVector2D Me;
	if (ViewH <= 0 || !PC->ProjectWorldLocationToScreen(GetActorLocation(), Me)) return Reach;

	const float Radius = NightCircleSize * GetSightScale() * ViewH;
	const FVector2D Edges[4] = { FVector2D(Radius, 0.f), FVector2D(-Radius, 0.f), FVector2D(0.f, Radius), FVector2D(0.f, -Radius) };
	double Furthest = 0.0;
	for (const FVector2D& Edge : Edges)
	{
		FVector From, Dir;
		if (!PC->DeprojectScreenPositionToWorld(Me.X + Edge.X, Me.Y + Edge.Y, From, Dir) || Dir.Z >= -0.01) continue;
		const FVector OnWater = From + Dir * ((GetActorLocation().Z - From.Z) / Dir.Z);
		Furthest = FMath::Max(Furthest, FVector::Dist2D(OnWater, GetActorLocation()));
	}
	if (Furthest > 0.0) Reach = static_cast<float>(Furthest) * 1.25f;
	return Reach;
}

void ABRBoat::UseChakra(int32 Index)
{
	ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>();
	if (!GM || GM->Phase != EBRPhase::Playing || !Chakras.IsValidIndex(Index)) return;
	switch (Chakras[Index])
	{
	case EBRChakra::Sacral:
		if (bCharmArmed) return; // already waiting for an attacker: don't waste it
		bCharmArmed = true;
		break;
	case EBRChakra::Base:     ShieldTimer = 8.f; break;
	case EBRChakra::ThirdEye: GM->bNightSight = true; break;
	}
	Chakras.RemoveAt(Index);
}

void ABRBoat::ResetForRound()
{
	ShieldTimer = 0.f;
	Health = FMath::Min(GetMaxHealth(), Health + GetMaxHealth() * 0.25f); // small heal between rounds
	SailVelocity = FVector::ZeroVector; // position is kept: the voyage continues where it left off
	FireCooldown = 0.2f;
}
