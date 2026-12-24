// BRProjectile.cpp
#include "BRProjectile.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRObstacle.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"

ABRProjectile::ABRProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 12.f; // safety net

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(40.f);
	Collision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ABRProjectile::OnOverlap);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(BR::Shape(TEXT("Sphere")));
	Mesh->SetRelativeScale3D(FVector(0.35f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ABRProjectile::InitPlayerShot(const FBRShotMods& InMods, AActor* InOwner, const FVector& InDir)
{
	Mods = InMods;
	bFromPlayer = true;
	Dir = InDir.GetSafeNormal();
	SetOwner(InOwner);
	SetActorRotation(Dir.Rotation());
	if (Mods.bBoomerang)
	{
		Mesh->SetRelativeScale3D(FVector(0.9f, 0.25f, 0.1f)); // flat bar placeholder
		BR::Tint(Mesh, FLinearColor(0.9f, 0.55f, 0.15f));
	}
	else
	{
		BR::Tint(Mesh, FLinearColor(1.f, 0.95f, 0.4f));
	}
}

void ABRProjectile::InitEnemyShot(float InDamage, float InSpeed, float InRange, const FVector& InDir)
{
	bFromPlayer = false;
	Mods.Out.Damage = InDamage;
	Mods.Speed = InSpeed;
	Mods.Range = InRange;
	Dir = InDir.GetSafeNormal();
	SetActorRotation(Dir.Rotation());
	BR::Tint(Mesh, FLinearColor(1.f, 0.1f, 0.1f));
}

void ABRProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bReturning)
	{
		AActor* Boat = GetOwner();
		if (!Boat) { Destroy(); return; }
		FVector To = Boat->GetActorLocation() - GetActorLocation();
		To.Z = 0.f;
		if (To.Size() < 130.f) { Destroy(); return; } // caught by the boat
		Dir = To.GetSafeNormal();
	}

	const FVector Delta = Dir * Mods.Speed * DeltaSeconds;
	AddActorWorldOffset(Delta);
	Travelled += Delta.Size();

	if (Mods.bBoomerang) Mesh->AddLocalRotation(FRotator(0.f, 900.f * DeltaSeconds, 0.f));

	if (!bReturning && Travelled >= Mods.Range)
	{
		if (Mods.bBoomerang && bFromPlayer) StartReturn();
		else Destroy();
	}
}

void ABRProjectile::StartReturn()
{
	bReturning = true;
	HitActors.Empty(); // enemies can be hit again on the way back

	// Anything we're touching right now won't send a new overlap event, so hit it here
	TArray<AActor*> Touching;
	Collision->GetOverlappingActors(Touching);
	for (AActor* A : Touching)
	{
		if (!IsValid(A) || HitActors.Contains(A)) continue;
		const ABRObstacle* O = Cast<ABRObstacle>(A);
		if (A->IsA<ABREnemy>() || (O && !O->IsSolid())) HitTarget(A);
	}
}

void ABRProjectile::OnOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (!Other || Other == this || Other == GetOwner() || Other->IsA<ABRProjectile>()) return;
	if (HitActors.Contains(Other)) return;

	ABRObstacle* Obstacle = Cast<ABRObstacle>(Other);

	if (bFromPlayer)
	{
		if (Other->IsA<ABREnemy>())
		{
			HitTarget(Other);
		}
		else if (Obstacle)
		{
			if (Obstacle->IsSolid())
			{
				// Islands / wreckage stop shots (boomerangs bounce back).
				if (Mods.bBoomerang && !bReturning) StartReturn();
				else if (!Mods.bBoomerang) Destroy();
			}
			else
			{
				HitTarget(Other); // trash and mines
			}
		}
	}
	else
	{
		if (Other->IsA<ABRBoat>())
		{
			DealDamage(Other, Mods.Out.Damage, false);
			Destroy();
		}
		else if (Obstacle && Obstacle->IsSolid())
		{
			Destroy();
		}
	}
}

void ABRProjectile::HitTarget(AActor* Target)
{
	HitActors.Add(Target);
	const FBRPhaseEffects P = bReturning ? Mods.Back : Mods.Out;

	const bool bCrit = FMath::FRand() < P.CritChance;
	const float Dmg = P.Damage * (bCrit ? P.CritMultiplier : 1.f);
	const FVector Loc = Target->GetActorLocation();

	DealDamage(Target, Dmg, bCrit);
	if (P.ChainJumps > 0) Chain(Loc, Target, Dmg * 0.5f, P.ChainJumps, FColor::Cyan, P.bChainExplodes ? P.ExplodeRadius : 0.f); // 1st arc: the hit
	if (P.ExplodeRadius > 0.f)
	{
		FVector BlastAt = Loc;
		AActor* Caught = Explode(Loc, Dmg * 0.6f, P.ExplodeRadius, Target, BlastAt);
		if (P.ExplosionChainJumps > 0) Chain(BlastAt, Caught, Dmg * 0.5f, P.ExplosionChainJumps, FColor::Magenta); // 2nd arc: the blast
	}

	if (!Mods.bBoomerang) Destroy(); // boomerangs pierce
}

void ABRProjectile::DealDamage(AActor* Target, float Amount, bool bCrit)
{
	if (!Target) return;
	const FVector Loc = Target->GetActorLocation();
	Target->TakeDamage(Amount, FDamageEvent(), nullptr, this);
#if ENABLE_DRAW_DEBUG
	// Placeholder floating damage numbers (yellow + "!" = crit). Replace with a real widget later.
	DrawDebugString(GetWorld(), Loc + FVector(0, 0, 160), FString::FromInt(FMath::RoundToInt(Amount)) + (bCrit ? TEXT("!") : TEXT("")),
	                nullptr, bCrit ? FColor::Yellow : FColor::White, 0.7f, false, bCrit ? 2.f : 1.2f);
#endif
}

AActor* ABRProjectile::Explode(const FVector& At, float Dmg, float Radius, AActor* Direct, FVector& OutAt)
{
#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), At, Radius, 16, FColor::Orange, false, 0.35f, 0, 5.f); // placeholder VFX
#endif
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams(FCollisionObjectQueryParams::AllObjects);
	GetWorld()->OverlapMultiByObjectType(Overlaps, At, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius));

	TSet<AActor*> Targets;
	for (const FOverlapResult& R : Overlaps)
	{
		AActor* A = R.GetActor();
		if (!A || A == Direct || Targets.Contains(A)) continue;
		if (A->IsA<ABREnemy>()) { Targets.Add(A); continue; }
		if (const ABRObstacle* O = Cast<ABRObstacle>(A))
		{
			if (!O->IsSolid()) Targets.Add(A);
		}
	}

	AActor* Closest = Direct;
	OutAt = At;
	float ClosestDist = TNumericLimits<float>::Max();
	for (AActor* A : Targets) // measured before the damage, because the damage may destroy them
	{
		const float D = float(FVector::Dist2D(At, A->GetActorLocation()));
		if (D < ClosestDist) { ClosestDist = D; Closest = A; OutAt = A->GetActorLocation(); }
	}
	for (AActor* A : Targets)
	{
		if (IsValid(A)) DealDamage(A, Dmg, false); // a mine going off may already have destroyed it
	}
	return Closest;
}

void ABRProjectile::Chain(const FVector& From, AActor* First, float Dmg, int32 Jumps, const FColor& Color, float ArcBlastRadius)
{
	TSet<AActor*> Visited;
	Visited.Add(First);
	FVector Cur = From;
	const float JumpRange = 750.f;

	for (int32 J = 0; J < Jumps; ++J)
	{
		AActor* Best = nullptr;
		float BestDist = JumpRange;

		auto Consider = [&](AActor* A)
		{
			if (Visited.Contains(A)) return;
			const float D = FVector::Dist2D(Cur, A->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = A; }
		};
		for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It) Consider(*It);
		for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It)
		{
			if (It->GetObstacleType() == EBRObstacleType::Trash && !It->IsDone()) Consider(*It); // lightning farms trash for coins
		}
		if (!Best) break;

		Visited.Add(Best);
		const FVector Next = Best->GetActorLocation();
#if ENABLE_DRAW_DEBUG
		DrawDebugLine(GetWorld(), Cur + FVector(0, 0, 60), Next + FVector(0, 0, 60), Color, false, 0.25f, 0, 6.f);
#endif
		DealDamage(Best, Dmg, false);
		if (ArcBlastRadius > 0.f)
		{
			FVector Unused;
			Explode(Next, Dmg * 0.6f, ArcBlastRadius, Best, Unused); // these blasts don't arc again, so it can't loop forever
		}
		Cur = Next;
	}
}
