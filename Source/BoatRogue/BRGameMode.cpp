// BRGameMode.cpp
//
// Difficulty knobs live in StartRound(), Tick() and SpawnEnemy(). World contents are in GenerateWorld().

#include "BRGameMode.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRObstacle.h"
#include "BRProjectile.h"
#include "BRPlayerController.h"
#include "BRHUD.h"
#include "BRCardLibrary.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

ABRGameMode::ABRGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = ABRPlayerController::StaticClass();
	HUDClass = ABRHUD::StaticClass();
	DefaultPawnClass = nullptr; // we spawn the boat ourselves (no Player Start needed)

	BoatClass = ABRBoat::StaticClass();
	EnemyClass = ABREnemy::StaticClass();
	ObstacleClass = ABRObstacle::StaticClass();
}

void ABRGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (bRemoveLevelStaticMeshes)
	{
		TArray<AActor*> ToRemove;
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) ToRemove.Add(*It);
		for (AActor* A : ToRemove) A->Destroy();
	}
	// An empty level has no light, so add a sun if the level doesn't have one.
	bool bHasSun = false;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { bHasSun = true; break; }
	if (!bHasSun)
	{
		if (ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0, 0, 1000), FRotator(-50.f, 30.f, 0.f)))
		{
			Sun->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Sun->GetLightComponent()->SetIntensity(4.f);
		}
	}
	SpawnOcean();
	bBeginPlayDone = true;
	TryStartRun();
}

void ABRGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (NewPlayer && !NewPlayer->GetPawn())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* Class = BoatClass ? BoatClass.Get() : ABRBoat::StaticClass();
		if (ABRBoat* Boat = GetWorld()->SpawnActor<ABRBoat>(Class, FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			Boat->ArenaRadius = ArenaRadius;
			NewPlayer->Possess(Boat);
		}
	}
	TryStartRun();
}

void ABRGameMode::TryStartRun()
{
	if (bRunStarted || !bBeginPlayDone || !GetBoat()) return;
	bRunStarted = true;
	RunSeed = FMath::Rand();
	StartRound(1);
}

ABRBoat* ABRGameMode::GetBoat() const
{
	return Cast<ABRBoat>(UGameplayStatics::GetPlayerPawn(this, 0));
}

int32 ABRGameMode::CountAliveEnemies() const
{
	int32 Count = 0;
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It) ++Count;
	return Count;
}

void ABRGameMode::SpawnOcean()
{
	AStaticMeshActor* Ocean = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0, 0, -5), FRotator::ZeroRotator);
	if (!Ocean) return;
	UStaticMeshComponent* C = Ocean->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	C->SetWorldScale3D(FVector(400.f, 400.f, 1.f)); // 40,000 x 40,000 units of water
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BR::Tint(C, FLinearColor(0.02f, 0.25f, 0.50f));
}

// ---------------------------------------------------------------- Rounds

void ABRGameMode::ClearActors()
{
	for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<ABRProjectile> It(GetWorld()); It; ++It) It->Destroy();
}

void ABRGameMode::StartRound(int32 N)
{
	Round = N;
	Phase = EBRPhase::Playing;
	ShopMessage.Empty();
	SelectedHandIndex = -1;

	ClearActors();
	if (ABRBoat* Boat = GetBoat()) Boat->ResetForRound();
	GenerateWorld();

	// DIFFICULTY: more enemies every round (enemy health/speed/damage also scale in ABREnemy::Init)
	EnemiesToSpawn = 5 + 3 * N;
	SpawnTimer = 1.5f;
}

void ABRGameMode::EndRound()
{
	Phase = EBRPhase::Shop;
	for (TActorIterator<ABRProjectile> It(GetWorld()); It; ++It) It->Destroy();
	RerollCost = 3;
	SelectedHandIndex = -1;
	ShopMessage = TEXT("Round cleared! Spend your coins.");
	BuildOffers();
}

void ABRGameMode::StartNextRound()
{
	if (Phase == EBRPhase::Shop) StartRound(Round + 1);
}

void ABRGameMode::OnPlayerDied()
{
	Phase = EBRPhase::GameOver;
}

void ABRGameMode::RestartRun()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void ABRGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	// Placeholder arena border
	DrawDebugCircle(GetWorld(), FVector(0, 0, 0), ArenaRadius, 128, FColor::White, false, -1.f, 0, 25.f,
	                FVector(1, 0, 0), FVector(0, 1, 0), false);
#endif

	if (Phase != EBRPhase::Playing || Round <= 0) return;

	const int32 Alive = CountAliveEnemies();
	const int32 MaxAlive = FMath::Min(25, 4 + FMath::RoundToInt(Round * 1.5f));

	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer <= 0.f && EnemiesToSpawn > 0 && Alive < MaxAlive)
	{
		SpawnEnemy();
		SpawnTimer = FMath::Max(0.4f, 2.0f - 0.12f * Round); // spawns get faster
	}

	if (EnemiesToSpawn <= 0 && Alive == 0) EndRound();
}

void ABRGameMode::SpawnEnemy()
{
	ABRBoat* Boat = GetBoat();
	if (!Boat) return;

	const float Ang = FMath::FRandRange(0.f, 2.f * PI);
	const float Dist = FMath::FRandRange(1700.f, 2300.f);
	FVector Loc = Boat->GetActorLocation() + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * Dist;
	Loc = Loc.GetClampedToMaxSize2D(ArenaRadius * 0.97f);
	Loc.Z = 0.f;

	// More gunboats the further you get (0% in round 1, up to 60%)
	const float GunboatChance = FMath::Clamp(0.12f * float(Round - 1), 0.f, 0.6f);
	const EBREnemyType Type = (FMath::FRand() < GunboatChance) ? EBREnemyType::Gunboat : EBREnemyType::Shark;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	UClass* Class = EnemyClass ? EnemyClass.Get() : ABREnemy::StaticClass();
	if (ABREnemy* E = GetWorld()->SpawnActor<ABREnemy>(Class, Loc, FRotator::ZeroRotator, Params))
	{
		E->Init(Type, Round);
		--EnemiesToSpawn;
	}
}

// ---------------------------------------------------------------- Procedural generation

void ABRGameMode::SpawnObstacle(EBRObstacleType Type, const FVector2D& Pos, float Size, float YawDeg)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = ObstacleClass ? ObstacleClass.Get() : ABRObstacle::StaticClass();
	if (ABRObstacle* O = GetWorld()->SpawnActor<ABRObstacle>(Class, FVector(Pos.X, Pos.Y, 0.f),
	                                                         FRotator(0.f, YawDeg >= 0.f ? YawDeg : FMath::FRandRange(0.f, 360.f), 0.f), Params))
	{
		O->Setup(Type, Size);
	}
}

void ABRGameMode::GenerateWorld()
{
	FRandomStream Stream(RunSeed + Round * 7919); // same seed + round = same ocean

	struct FPlaced { FVector2D Pos; float Radius; };
	TArray<FPlaced> Placed;

	auto TryPlace = [&](EBRObstacleType Type, float MinSize, float MaxSize, float Margin)
	{
		for (int32 Try = 0; Try < 40; ++Try)
		{
			const float R = Stream.FRandRange(MinSize, MaxSize);
			const float Ang = Stream.FRandRange(0.f, 2.f * PI);
			const float D = FMath::Sqrt(Stream.FRand()) * (ArenaRadius - R - 100.f);
			const FVector2D P(FMath::Cos(Ang) * D, FMath::Sin(Ang) * D);

			if (P.Size() < R + 450.f) continue; // keep the spawn point clear

			bool bOk = true;
			for (const FPlaced& O : Placed)
			{
				if (FVector2D::Distance(P, O.Pos) < R + O.Radius + Margin) { bOk = false; break; }
			}
			if (!bOk) continue;

			SpawnObstacle(Type, P, R);
			Placed.Add({ P, R });
			return;
		}
	};

	// ------------------------------------------------------------------------------------------
	// TRASH STRUCTURES (like Minecraft structures: a few templates, randomized every time)
	//   0 = Debris field : dense core that thins out toward the edges
	//   1 = Drift line   : a streak of junk carried by the ocean current (all lines in a round point the same way)
	//   2 = Eddy         : junk swirling in a spiral
	// Trash never spawns inside islands/wrecks/mines: it flows around them.
	// ------------------------------------------------------------------------------------------
	const float CurrentAngle = Stream.FRandRange(0.f, 2.f * PI);

	auto Gauss = [&]() -> float // bell-curve random number: most values near 0, a few far out
	{
		const float U = FMath::Max(Stream.FRand(), 0.0001f);
		return FMath::Sqrt(-2.f * FMath::Loge(U)) * FMath::Cos(2.f * PI * Stream.FRand());
	};

	struct FPiece { FVector2D Pos; float Radius; float Yaw; };

	auto TryStructure = [&](int32 Kind) -> bool
	{
		for (int32 Try = 0; Try < 30; ++Try)
		{
			const float CAng = Stream.FRandRange(0.f, 2.f * PI);
			const float CD = FMath::Sqrt(Stream.FRand()) * (ArenaRadius - 300.f);
			const FVector2D C(FMath::Cos(CAng) * CD, FMath::Sin(CAng) * CD);

			// 1) Lay out where the pieces WOULD go
			TArray<FPiece> Candidates;
			int32 Want = FMath::Min(14, Stream.RandRange(6, 9) + Round / 3);

			if (Kind == 0) // debris field
			{
				const float Sigma = Stream.FRandRange(150.f, 240.f);
				for (int32 i = 0; i < Want; ++i)
				{
					Candidates.Add({ C + FVector2D(Gauss() * Sigma, Gauss() * Sigma), 0.f, float(Stream.FRandRange(0.f, 360.f)) });
				}
			}
			else if (Kind == 1) // drift line
			{
				const float LA = CurrentAngle + Stream.FRandRange(-0.4f, 0.4f);
				const FVector2D Dir(FMath::Cos(LA), FMath::Sin(LA));
				const FVector2D Across(-Dir.Y, Dir.X);
				const float Len = Stream.FRandRange(900.f, 1500.f);
				const float Bow = Stream.FRandRange(-140.f, 140.f); // the streak curves a little
				for (int32 i = 0; i < Want; ++i)
				{
					const float t = Stream.FRandRange(-0.5f, 0.5f);
					const float Side = Gauss() * 80.f + Bow * (1.f - 4.f * t * t);
					const float Yaw = float(FMath::RadiansToDegrees(LA) + Stream.FRandRange(-35.f, 35.f)); // pieces line up with the current
					Candidates.Add({ C + Dir * (t * Len) + Across * Side, 0.f, Yaw });
				}
			}
			else // eddy
			{
				Want = FMath::Min(14, Stream.RandRange(7, 10) + Round / 3);
				const float Rad = Stream.FRandRange(300.f, 480.f);
				const float Turn = (Stream.FRand() < 0.5f) ? 1.f : -1.f;
				for (int32 i = 0; i < Want; ++i)
				{
					const float f = (float(i) + 0.5f) / float(Want);
					const float A = Turn * f * 2.f * PI * 1.4f + Stream.FRandRange(-0.2f, 0.2f);
					const float RR = Rad * (0.25f + 0.75f * f) + Gauss() * 25.f;
					Candidates.Add({ C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * RR, 0.f,
					                 float(FMath::RadiansToDegrees(A) + 90.f + Stream.FRandRange(-25.f, 25.f)) });
				}
			}

			// 2) Keep only the pieces that fit in open water
			TArray<FPiece> Accepted;
			for (FPiece& Cand : Candidates)
			{
				Cand.Radius = Stream.FRandRange(55.f, 80.f);
				const float Dist = Cand.Pos.Size();
				if (Dist < Cand.Radius + 450.f || Dist > ArenaRadius - Cand.Radius - 60.f) continue;

				bool bFree = true;
				for (const FPlaced& O : Placed)
				{
					if (FVector2D::Distance(Cand.Pos, O.Pos) < Cand.Radius + O.Radius + 25.f) { bFree = false; break; }
				}
				if (bFree)
				{
					for (const FPiece& A : Accepted)
					{
						if (FVector2D::Distance(Cand.Pos, A.Pos) < Cand.Radius + A.Radius + 12.f) { bFree = false; break; }
					}
				}
				if (bFree) Accepted.Add(Cand);
			}

			// 3) Only build it if enough of it survived, otherwise try another spot
			if (Accepted.Num() < FMath::Max(4, Want / 2)) continue;

			for (const FPiece& A : Accepted)
			{
				SpawnObstacle(EBRObstacleType::Trash, A.Pos, A.Radius, FRotator::ClampAxis(A.Yaw));
				Placed.Add({ A.Pos, A.Radius });
			}
			return true;
		}
		return false;
	};

	// What fills the ocean. Change the numbers to change the level feel.
	const int32 Islands    = Stream.RandRange(5, 8);
	const int32 Wrecks     = Stream.RandRange(6, 10);
	const int32 Structures = FMath::Min(8, 3 + Round / 2); // more trash in later rounds
	const int32 Mines      = FMath::Min(20, 4 + Round);

	for (int32 i = 0; i < Islands; ++i) TryPlace(EBRObstacleType::Island,   350.f, 800.f, 350.f);
	for (int32 i = 0; i < Wrecks;  ++i) TryPlace(EBRObstacleType::Wreckage, 110.f, 190.f, 250.f);
	for (int32 i = 0; i < Structures; ++i)
	{
		const float Roll = Stream.FRand();
		TryStructure(Roll < 0.45f ? 0 : (Roll < 0.80f ? 1 : 2));
	}
	for (int32 i = 0; i < Mines;   ++i) TryPlace(EBRObstacleType::Mine,      70.f,  90.f, 300.f);
}

// ---------------------------------------------------------------- Coins & shop

int32 ABRGameMode::AwardCoins(int32 Base)
{
	const ABRBoat* Boat = GetBoat();
	const float Mult = Boat ? Boat->Stats.CoinMultiplier : 1.f;
	const int32 Amount = FMath::Max(1, FMath::RoundToInt(Base * Mult));
	Coins += Amount;
	return Amount;
}

void ABRGameMode::BuildOffers()
{
	Offers.Reset();

	// 3 random cards
	const TArray<FBRCardDef>& Cards = FBRCardLibrary::All();
	TArray<int32> Pool;
	for (int32 i = 0; i < Cards.Num(); ++i) Pool.Add(i);
	for (int32 k = 0; k < 3 && Pool.Num() > 0; ++k)
	{
		const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
		FBRShopOffer O;
		O.bIsCard = true;
		O.Def = Cards[Pool[Pick]];
		O.Card = O.Def.Type;
		O.Cost = O.Def.Cost;
		Offers.Add(O);
		Pool.RemoveAtSwap(Pick);
	}

	// 2 random stat upgrades
	TArray<int32> UPool = { 0, 1, 2, 3 };
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 Pick = FMath::RandRange(0, UPool.Num() - 1);
		const int32 U = UPool[Pick];
		FBRShopOffer O;
		O.bIsCard = false;
		O.Upgrade = static_cast<EBRStatUpgrade>(U);
		O.Def = FBRCardLibrary::UpgradeDef(O.Upgrade, UpgradeBuys[U]);
		O.Cost = O.Def.Cost;
		Offers.Add(O);
		UPool.RemoveAtSwap(Pick);
	}
}

void ABRGameMode::BuyOffer(int32 Index)
{
	if (Phase != EBRPhase::Shop || !Offers.IsValidIndex(Index)) return;
	FBRShopOffer& O = Offers[Index];
	ABRBoat* Boat = GetBoat();
	if (O.bSold || !Boat) return;

	if (Coins < O.Cost) { ShopMessage = TEXT("Not enough coins!"); return; }

	if (O.bIsCard)
	{
		if (!Boat->AddCard(O.Card)) { ShopMessage = TEXT("Hand is full! Sell a card first."); return; }
	}
	else
	{
		Boat->ApplyUpgrade(O.Upgrade);
		++UpgradeBuys[static_cast<int32>(O.Upgrade)];
	}

	Coins -= O.Cost;
	O.bSold = true;
	ShopMessage = FString::Printf(TEXT("Bought %s!"), *O.Def.Name);
}

void ABRGameMode::RerollShop()
{
	if (Phase != EBRPhase::Shop) return;
	if (Coins < RerollCost) { ShopMessage = TEXT("Not enough coins to reroll!"); return; }
	Coins -= RerollCost;
	++RerollCost;
	BuildOffers();
	ShopMessage = TEXT("Shop rerolled.");
}

void ABRGameMode::ClickHandCard(int32 Index)
{
	ABRBoat* Boat = GetBoat();
	if (Phase != EBRPhase::Shop || !Boat || !Boat->Hand.IsValidIndex(Index)) return;

	if (SelectedHandIndex < 0)               SelectedHandIndex = Index;
	else if (SelectedHandIndex == Index)     SelectedHandIndex = -1;
	else { Boat->SwapCards(SelectedHandIndex, Index); SelectedHandIndex = -1; ShopMessage = TEXT("Cards swapped - check the firing preview!"); }
}

void ABRGameMode::SellSelectedCard()
{
	ABRBoat* Boat = GetBoat();
	if (Phase != EBRPhase::Shop || !Boat) return;
	EBRCardType Card;
	if (Boat->RemoveCard(SelectedHandIndex, Card))
	{
		const int32 Refund = FMath::Max(1, FBRCardLibrary::Get(Card).Cost / 2);
		Coins += Refund;
		ShopMessage = FString::Printf(TEXT("Sold for %d coins."), Refund);
	}
	SelectedHandIndex = -1;
}
