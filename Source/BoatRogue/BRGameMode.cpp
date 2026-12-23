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

void ABRGameMode::SpawnObstacle(EBRObstacleType Type, const FVector2D& Pos, float Size)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = ObstacleClass ? ObstacleClass.Get() : ABRObstacle::StaticClass();
	if (ABRObstacle* O = GetWorld()->SpawnActor<ABRObstacle>(Class, FVector(Pos.X, Pos.Y, 0.f),
	                                                         FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params))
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

	// Trash comes in CLUMPS: a patch of floating junk with several pieces packed close together.
	auto PlaceClump = [&]()
	{
		const float ClumpR = Stream.FRandRange(320.f, 520.f); // size of the patch
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const float Ang = Stream.FRandRange(0.f, 2.f * PI);
			const float D = FMath::Sqrt(Stream.FRand()) * (ArenaRadius - ClumpR - 100.f);
			const FVector2D C(FMath::Cos(Ang) * D, FMath::Sin(Ang) * D);

			if (C.Size() < ClumpR + 450.f) continue; // keep the spawn point clear

			bool bOk = true;
			for (const FPlaced& O : Placed)
			{
				if (FVector2D::Distance(C, O.Pos) < ClumpR + O.Radius + 120.f) { bOk = false; break; }
			}
			if (!bOk) continue;

			Placed.Add({ C, ClumpR });

			// Pieces per clump: 4-7, plus one more every 4 rounds (max 10)
			const int32 Pieces = FMath::Min(10, Stream.RandRange(4, 7) + Round / 4);
			TArray<FPlaced> Local;
			for (int32 i = 0; i < Pieces; ++i)
			{
				for (int32 T = 0; T < 20; ++T)
				{
					const float R = Stream.FRandRange(55.f, 80.f);
					const float A = Stream.FRandRange(0.f, 2.f * PI);
					const float Dist = FMath::Sqrt(Stream.FRand()) * FMath::Max(0.f, ClumpR - R);
					const FVector2D P(C.X + FMath::Cos(A) * Dist, C.Y + FMath::Sin(A) * Dist);

					bool bFree = true;
					for (const FPlaced& L : Local)
					{
						if (FVector2D::Distance(P, L.Pos) < R + L.Radius + 15.f) { bFree = false; break; }
					}
					if (!bFree) continue;

					SpawnObstacle(EBRObstacleType::Trash, P, R);
					Local.Add({ P, R });
					break;
				}
			}
			return;
		}
	};

	// What fills the ocean. Change the numbers to change the level feel.
	const int32 Islands = Stream.RandRange(5, 8);
	const int32 Wrecks  = Stream.RandRange(6, 10);
	const int32 Clumps  = FMath::Min(9, 3 + (Round + 1) / 2); // more trash patches in later rounds
	const int32 Mines   = FMath::Min(20, 4 + Round);

	for (int32 i = 0; i < Islands; ++i) TryPlace(EBRObstacleType::Island,   350.f, 800.f, 350.f);
	for (int32 i = 0; i < Wrecks;  ++i) TryPlace(EBRObstacleType::Wreckage, 110.f, 190.f, 250.f);
	for (int32 i = 0; i < Clumps;  ++i) PlaceClump();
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
