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
	if (Mods.bFlame)
	{
		// The boat draws the flame; this only deals one tick of damage and disappears
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetVisibility(false);
		FlameBurst();
		SetLifeSpan(0.05f);
		return;
	}
	if (Mods.bCannon)
	{
		Mesh->SetRelativeScale3D(FVector(0.75f));
		BR::Tint(Mesh, FLinearColor(0.05f, 0.05f, 0.06f));
	}
	else if (Mods.bTornado)
	{
		Collision->SetSphereRadius(110.f); // placeholder tornado: an upside-down cone
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
		Mesh->SetRelativeScale3D(FVector(1.8f, 1.8f, 2.2f));
		Mesh->SetRelativeRotation(FRotator(0.f, 0.f, 180.f));
		BR::Tint(Mesh, FLinearColor(0.65f, 0.75f, 0.8f));
	}
	else if (Mods.bBoomerang)
	{
		Mesh->SetRelativeScale3D(FVector(0.9f, 0.25f, 0.1f)); // flat bar placeholder
		BR::Tint(Mesh, FLinearColor(0.9f, 0.55f, 0.15f));
	}
	else
	{
		BR::Tint(Mesh, FLinearColor(1.f, 0.95f, 0.4f));
	}
}

void ABRProjectile::InitAllyShot(float InDamage, float InSpeed, float InRange, const FVector& InDir)
{
	InitEnemyShot(InDamage, InSpeed, InRange, InDir);
	bFromAlly = true;
	BR::Tint(Mesh, FLinearColor(0.1f, 1.f, 0.3f));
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

	if (Mods.bFlame) return;

	if (bReturning)
	{
		AActor* Boat = GetOwner();
		if (!Boat) { Destroy(); return; }
		FVector To = Boat->GetActorLocation() - GetActorLocation();
		To.Z = 0.f;
		if (To.Size() < 130.f) // caught by the boat
		{
			if (Mods.bCannon) CannonBlast();
			Finish();
			return;
		}
		Dir = To.GetSafeNormal();
	}

	if (!bStuck)
	{
		float Speed = Mods.Speed;
		if (bReturning && Mods.bTornado)
		{
			// A returning tornado has to be able to catch the boat
			const ABRBoat* Home = Cast<ABRBoat>(GetOwner());
			if (Home) Speed = FMath::Max(Speed * 2.5f, Home->Stats.MoveSpeed * 1.6f);
		}
		const FVector Delta = Dir * Speed * DeltaSeconds;
		AddActorWorldOffset(Delta);
		Travelled += Delta.Size();
	}

	if (Mods.bBoomerang || Mods.bTornado) Mesh->AddWorldRotation(FRotator(0.f, 900.f * DeltaSeconds, 0.f));
	if (Mods.bTornado) TornadoHits();

	if (bFromPlayer && Mods.bCannon)
	{
		if (!bReturning && Travelled >= Mods.Range) bStuck = true;
		Fuse -= DeltaSeconds;
		if (Fuse <= 0.f)
		{
			CannonBlast();
			if (Mods.bBoomerang && !bReturning)
			{
				// Boomerang + Cannon: flies home and explodes a second time
				bStuck = false;
				Fuse = 1.f;
				StartReturn();
			}
			else Destroy();
		}
		return;
	}

	if (!bReturning && Travelled >= Mods.Range)
	{
		if (Mods.bBoomerang && bFromPlayer) StartReturn();
		else Finish();
	}
}

void ABRProjectile::StartReturn()
{
	bReturning = true;
	HitActors.Empty(); // enemies can be hit again on the way back
	NextTornadoHit.Empty();
	if (Mods.bTornado || Mods.bCannon) return; // they handle their own hits

	// Anything we're touching right now won't send a new overlap event, so hit it here
	TArray<AActor*> Touching;
	Collision->GetOverlappingActors(Touching);
	for (AActor* A : Touching)
	{
		if (!IsValid(A) || HitActors.Contains(A)) continue;
		const ABRObstacle* O = Cast<ABRObstacle>(A);
		const ABREnemy* E = Cast<ABREnemy>(A);
		if ((E && !E->IsAlly()) || (O && !O->IsSolid())) HitTarget(A);
	}
}

void ABRProjectile::OnOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	if (!Other || Other == this || Other == GetOwner() || Other->IsA<ABRProjectile>()) return;
	if (!Mods.bTornado && HitActors.Contains(Other)) return;

	ABRObstacle* Obstacle = Cast<ABRObstacle>(Other);
	const ABREnemy* Enemy = Cast<ABREnemy>(Other);

	if (bFromPlayer)
	{
		if (Enemy && Enemy->IsAlly()) return; // your own charmed enemy

		if (Mods.bCannon)
		{
			// A cannon ball explodes on whatever it hits (the next Tick does it).
			// If it hits nothing, the fuse sets it off.
			if (Enemy || (Obstacle && !Obstacle->IsDone()))
			{
				bStuck = true;
				Fuse = 0.f;
			}
			return;
		}

		if (Enemy)
		{
			if (!Mods.bTornado) HitTarget(Other); // tornadoes hit from Tick
		}
		else if (Obstacle)
		{
			if (Obstacle->IsSolid())
			{
				// Islands / wreckage stop shots (boomerangs bounce back).
				if (Mods.bBoomerang && !bReturning) StartReturn();
				else if (!Mods.bBoomerang)
				{
					// An exploding tornado finishes on the next Tick instead of inside this overlap
					if (Mods.bEndBlast) Travelled = Mods.Range;
					else Destroy();
				}
			}
			else
			{
				if (!Mods.bTornado) HitTarget(Other); // trash and mines
			}
		}
	}
	else
	{
		if (!bFromAlly && Other->IsA<ABRBoat>())
		{
			DealDamage(Other, Mods.Out.Damage, false);
			Destroy();
		}
		else if (Enemy && Enemy->IsAlly() != bFromAlly)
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
	const bool bFirst = Mods.bCannon ? bBlastFirst : !HitActors.Contains(Target);
	HitActors.Add(Target);
	const FBRPhaseEffects P = bEndBlasting ? Mods.EndBlast : bReturning ? (bFirst ? Mods.Back : Mods.BackRepeat) : (bFirst ? Mods.Out : Mods.OutRepeat);

	const bool bCrit = FMath::FRand() < P.CritChance;
	const float Crit = bCrit ? P.CritMultiplier : 1.f;
	const float ArcDmg = P.BaseDamage * Crit * 0.5f * P.ChainMult;
	const float BlastDmg = P.BaseDamage * Crit * 0.6f * P.ExplodeMult;
	const bool bBoth = P.ChainJumps > 0 && P.ExplodeRadius > 0.f;
	const FVector Loc = Target->GetActorLocation();

	DealDamage(Target, P.Damage * Crit, bCrit);
	// Explosive + Lightning set each other off once: arcs explode, and the blast zaps again
	if (P.ChainJumps > 0) Chain(Loc, Target, ArcDmg, P.ChainJumps, FColor::Cyan, bBoth ? P.ExplodeRadius : 0.f, BlastDmg);
	if (P.ExplodeRadius > 0.f)
	{
		FVector BlastAt = Loc;
		AActor* Caught = Explode(Loc, BlastDmg, P.ExplodeRadius, Target, BlastAt);
		if (bBoth) Chain(BlastAt, Caught, ArcDmg, P.ChainJumps, FColor::Magenta);
	}

	// boomerangs and tornadoes pierce
	if (!Mods.bBoomerang && !Mods.bTornado && !Mods.bFlame && !Mods.bCannon) Destroy();
}

TArray<AActor*> ABRProjectile::FindHittable(const FVector& At, float Radius) const
{
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams(FCollisionObjectQueryParams::AllObjects);
	GetWorld()->OverlapMultiByObjectType(Overlaps, At, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius));

	TArray<AActor*> Targets;
	for (const FOverlapResult& R : Overlaps)
	{
		AActor* A = R.GetActor();
		const ABREnemy* E = Cast<ABREnemy>(A);
		const ABRObstacle* O = Cast<ABRObstacle>(A);
		if ((E && !E->IsAlly()) || (O && !O->IsSolid() && !O->IsDone())) Targets.AddUnique(A);
	}
	return Targets;
}

void ABRProjectile::Finish()
{
	if (bFromPlayer && Mods.bEndBlast)
	{
		bEndBlasting = true;
		CannonBlast();
	}
	Destroy();
}

void ABRProjectile::CannonBlast()
{
	const FVector At = GetActorLocation();
	const float Radius = 240.f;
#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), At, Radius, 16, FColor::White, false, 0.35f, 0, 6.f); // placeholder VFX
#endif
	TArray<AActor*> Targets = FindHittable(At, Radius);
	Targets.Sort([&At](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared2D(At, A.GetActorLocation()) < FVector::DistSquared2D(At, B.GetActorLocation());
	});
	bBlastFirst = true;
	for (AActor* A : Targets)
	{
		if (!IsValid(A)) continue;
		HitTarget(A);
		bBlastFirst = false;
	}
}

void ABRProjectile::TornadoHits()
{
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<AActor*> Touching;
	Collision->GetOverlappingActors(Touching);
	for (AActor* A : Touching)
	{
		if (!IsValid(A)) continue;
		const ABRObstacle* O = Cast<ABRObstacle>(A);
		const ABREnemy* E = Cast<ABREnemy>(A);
		if (!(E && !E->IsAlly()) && !(O && !O->IsSolid() && !O->IsDone())) continue;
		float& Next = NextTornadoHit.FindOrAdd(A);
		if (Now < Next) continue;
		Next = Now + 0.25f;
		HitTarget(A);
	}
}

void ABRProjectile::FlameBurst()
{
	const AActor* Boat = GetOwner();
	if (!Boat) return;
	const FVector From = Boat->GetActorLocation();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(Mods.FlameHalfAngle)); // how wide the flame is

	TArray<AActor*> Targets;
	auto Consider = [&](AActor* A, float Radius)
	{
		FVector To = A->GetActorLocation() - From;
		To.Z = 0.f;
		const float Dist = To.Size();
		if (Dist - Radius > Mods.Range + 150.f) return; // 150 = length of the barrel
		if (Dist > Radius && FVector::DotProduct(To / Dist, Dir) < MinDot) return;
		Targets.Add(A);
	};
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlly()) Consider(*It, 95.f);
	}
	for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It)
	{
		if (!It->IsSolid() && !It->IsDone()) Consider(*It, It->GetSize());
	}
	for (AActor* A : Targets)
	{
		if (IsValid(A)) HitTarget(A); // an earlier explosion may already have destroyed it
	}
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
	TArray<AActor*> Targets = FindHittable(At, Radius);
	Targets.Remove(Direct);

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

void ABRProjectile::Chain(const FVector& From, AActor* First, float Dmg, int32 Jumps, const FColor& Color,
                          float ArcBlastRadius, float ArcBlastDamage)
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
		for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
		{
			if (!It->IsAlly()) Consider(*It);
		}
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
			Explode(Next, ArcBlastDamage, ArcBlastRadius, Best, Unused); // these blasts don't arc again, so it can't loop forever
		}
		Cur = Next;
	}
}
