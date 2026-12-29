// BRGameMode.cpp
//
// Difficulty knobs live in StartRound(), Tick() and SpawnEnemy(). World contents are in LoadChunk().

#include "BRGameMode.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "BRObstacle.h"
#include "BRProjectile.h"
#include "BRPlayerController.h"
#include "BRHUD.h"
#include "BRWater.h"
#include "BRCardLibrary.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/SkyLight.h"
#include "HAL/IConsoleManager.h"
#include "Components/SkyLightComponent.h"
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
	FindLights();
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

void ABRGameMode::FindLights()
{
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		SunLight = It->GetLightComponent();
		break;
	}

	USkyLightComponent* NightOne = nullptr;
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("NightSky"))) NightOne = It->GetLightComponent();
		else SkyLight = It->GetLightComponent();
	}

	if (SunLight)
	{
		if (SunLight->Mobility == EComponentMobility::Static) SunLight->SetMobility(EComponentMobility::Movable);
		DaySunIntensity = SunLight->Intensity;
	}

	if (bSharpShadows)
	{
		if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(SunLight))
		{
			Sun->SetMobility(EComponentMobility::Movable);
			Sun->SetLightSourceAngle(0.f);                     // a tiny sun casts hard edges
			Sun->SetDynamicShadowDistanceMovableLight(8000.f); // shorter distance = more detail
		}
		auto Set = [](const TCHAR* Name, float Value)
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name)) Var->Set(Value, ECVF_SetByCode);
		};
		Set(TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"), 0.f);   // no soft edge (virtual shadow maps)
		Set(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), -1.f); // twice the detail
		Set(TEXT("r.Shadow.MaxCSMResolution"), 4096.f);                // detail for the older shadow method
	}
	if (SkyLight)
	{
		if (SkyLight->Mobility == EComponentMobility::Static) SkyLight->SetMobility(EComponentMobility::Movable);
		DaySkyIntensity = SkyLight->Intensity;
		DaySkyColor = FLinearColor(SkyLight->LightColor);
		NightSkyIntensity = NightOne ? NightOne->Intensity : DaySkyIntensity * NightSkyAmount;
		NightSkyColor = NightOne ? FLinearColor(NightOne->LightColor) : DaySkyColor * NightSkyTint;
	}
	// Unreal only uses one sky light at a time, so the night one just holds the settings
	if (NightOne) NightOne->SetVisibility(false);
}

void ABRGameMode::ApplyNightLighting(float Night)
{
	if (SunLight) SunLight->SetIntensity(DaySunIntensity * FMath::Lerp(1.f, NightSunAmount, Night));
	if (SkyLight)
	{
		SkyLight->SetIntensity(FMath::Lerp(DaySkyIntensity, NightSkyIntensity, Night));
		SkyLight->SetLightColor(FMath::Lerp(DaySkyColor, NightSkyColor, Night));
	}
}

float ABRGameMode::GetNight() const
{
	const float Fade = FMath::Max(0.1f, TwilightSeconds);
	const float T = FMath::Fmod(CycleTime, DaySeconds + NightSeconds + 2.f * Fade);
	if (T < DaySeconds) return 0.f;
	if (T < DaySeconds + Fade) return (T - DaySeconds) / Fade;                 // dusk
	if (T < DaySeconds + Fade + NightSeconds) return 1.f;
	return 1.f - (T - DaySeconds - Fade - NightSeconds) / Fade;               // dawn
}

int32 ABRGameMode::CountAliveEnemies() const
{
	int32 Count = 0;
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlly()) ++Count; // charmed allies don't keep the round going
	}
	return Count;
}

void ABRGameMode::SpawnOcean()
{
	GetWorld()->SpawnActor<ABRWater>(ABRWater::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
}

// ---------------------------------------------------------------- Rounds

void ABRGameMode::ClearActors()
{
	for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<ABRProjectile> It(GetWorld()); It; ++It) It->Destroy();
	Chunks.Reset();
	UsedUp.Reset();
	UsedTrash.Reset();
	ChunkRound.Reset();
}

void ABRGameMode::StartRound(int32 N)
{
	Round = N;
	Phase = EBRPhase::Playing;
	bNightSight = false;
	ShopMessage.Empty();

	if (N <= 1) ClearActors(); // later rounds continue in the same ocean
	if (ABRBoat* Boat = GetBoat()) Boat->ResetForRound();
	TrashLeft = TrashPerRound + (RoundsPerExtraTrash > 0 ? Round / RoundsPerExtraTrash : 0);
	if (N > 1) RefreshTrash();
	StreamWorld(true);

	// DIFFICULTY: more enemies every round (enemy health/speed/damage also scale in ABREnemy::Init)
	EnemiesToSpawn = 5 + 3 * N;
	SpawnTimer = 1.5f;
}

void ABRGameMode::EndRound()
{
	Phase = EBRPhase::Shop;
	for (TActorIterator<ABRProjectile> It(GetWorld()); It; ++It) It->Destroy();
	RerollCost = 3;
	ShopMessage = TEXT("Round cleared! Spend your coins.");
	BuildOffers();
}

void ABRGameMode::CheatSkipToShop()
{
	if (Phase != EBRPhase::Playing) return;
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
	{
		if (!It->IsAlly()) It->Destroy();
	}
	EnemiesToSpawn = 0;
	EndRound();
}

void ABRGameMode::StartNextRound()
{
	if (Phase == EBRPhase::Shop) StartRound(Round + 1);
}

void ABRGameMode::OnTrashDestroyed()
{
	TrashLeft = FMath::Max(0, TrashLeft - 1);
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

	// Daylight in the shop and with Third Eye, the same as the screen darkness
	ApplyNightLighting((Phase == EBRPhase::Playing && !bNightSight) ? GetNight() : 0.f);

	if (Phase != EBRPhase::Playing || Round <= 0) return;

	CycleTime += DeltaSeconds;
	StreamWorld(false); // keep building ocean ahead of the player
	if (TrashLeft <= 0) RemoveUnseenTrash();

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

	const FVector Loc = FindOpenWater(1700.f, 2300.f);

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

namespace
{
	const float ChunkSize = 3000.f; // size of one square of ocean
	const int32 LoadRing = 2;       // how many chunks to keep around the player in each direction
}

FVector ABRGameMode::FindOpenWater(float MinDist, float MaxDist) const
{
	const ABRBoat* Boat = GetBoat();
	const FVector Center = Boat ? Boat->GetActorLocation() : FVector::ZeroVector;
	FVector P = Center;
	for (int32 Try = 0; Try < 20; ++Try)
	{
		const float Ang = FMath::FRandRange(0.f, 2.f * PI);
		P = Center + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * FMath::FRandRange(MinDist, MaxDist);
		P.Z = 0.f;

		bool bClear = true;
		for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It)
		{
			const EBRObstacleType T = It->GetObstacleType();
			if (T == EBRObstacleType::Trash) continue;
			if (FVector::Dist2D(P, It->GetActorLocation()) < It->GetSize() + 160.f) { bClear = false; break; }
		}
		if (bClear) break;
	}
	return P;
}

ABRObstacle* ABRGameMode::SpawnObstacle(EBRObstacleType Type, const FVector2D& Pos, float Size, float YawDeg, int32 Seed)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = ObstacleClass ? ObstacleClass.Get() : ABRObstacle::StaticClass();
	ABRObstacle* O = GetWorld()->SpawnActor<ABRObstacle>(Class, FVector(Pos.X, Pos.Y, 0.f), FRotator(0.f, YawDeg, 0.f), Params);
	if (O) O->Setup(Type, Size, Seed);
	return O;
}

// Creates the ocean around the player and removes what is far behind.
void ABRGameMode::StreamWorld(bool bLoadAll)
{
	const ABRBoat* Boat = GetBoat();
	if (!Boat) return;
	const FVector Here = Boat->GetActorLocation();
	const FIntPoint Mid(FMath::FloorToInt(float(Here.X / ChunkSize)), FMath::FloorToInt(float(Here.Y / ChunkSize)));

	// Remove far chunks, remembering what the player already destroyed there
	TArray<FIntPoint> Far;
	for (const TPair<FIntPoint, FChunk>& C : Chunks)
	{
		if (FMath::Abs(C.Key.X - Mid.X) > LoadRing + 1 || FMath::Abs(C.Key.Y - Mid.Y) > LoadRing + 1) Far.Add(C.Key);
	}
	for (const FIntPoint& Coord : Far)
	{
		const FChunk Old = Chunks[Coord];
		for (int32 i = 0; i < Old.Items.Num(); ++i)
		{
			if (ABRObstacle* O = Old.Items[i].Obstacle.Get()) O->Destroy();
			else if (Old.Items[i].Type == EBRObstacleType::Trash) UsedTrash.FindOrAdd(Coord).Add(i);
			else UsedUp.FindOrAdd(Coord).Add(i);
		}
		Chunks.Remove(Coord);
	}

	// Add missing chunks, nearest first. Only one per frame while sailing, to avoid stutter.
	for (int32 Ring = 0; Ring <= LoadRing; ++Ring)
	{
		for (int32 X = -Ring; X <= Ring; ++X)
		{
			for (int32 Y = -Ring; Y <= Ring; ++Y)
			{
				const FIntPoint Coord(Mid.X + X, Mid.Y + Y);
				if (Chunks.Contains(Coord)) continue;
				LoadChunk(Coord);
				if (!bLoadAll) return;
			}
		}
	}
}

bool ABRGameMode::IsOnScreen(const FVector& P, double Radius) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	int32 ViewW = 0, ViewH = 0;
	if (PC) PC->GetViewportSize(ViewW, ViewH);
	if (ViewW <= 0 || ViewH <= 0) return true; // can't tell, so change nothing

	// Check the middle and the four sides, so something peeking in at the edge still counts as seen
	const double R = Radius + 60.0;
	const FVector Points[5] = { P, P + FVector(R, 0, 0), P - FVector(R, 0, 0), P + FVector(0, R, 0), P - FVector(0, R, 0) };
	for (const FVector& Point : Points)
	{
		FVector2D Screen;
		if (PC->ProjectWorldLocationToScreen(Point, Screen) &&
		    Screen.X >= 0.0 && Screen.X <= ViewW && Screen.Y >= 0.0 && Screen.Y <= ViewH) return true;
	}
	return false;
}

// The round's trash limit is reached: remove every pile the player can't see.
// Piles still on screen stay (and can still be hit) until they leave the screen.
void ABRGameMode::RemoveUnseenTrash()
{
	TArray<ABRObstacle*> Unseen;
	for (TActorIterator<ABRObstacle> It(GetWorld()); It; ++It)
	{
		if (It->GetObstacleType() == EBRObstacleType::Trash && !IsOnScreen(It->GetActorLocation(), It->GetSize())) Unseen.Add(*It);
	}
	for (ABRObstacle* O : Unseen) O->Destroy();
}

// A new round begins: missing trash comes back, but only where the player can't see it appear.
// Everything else in the ocean is left exactly as it was.
void ABRGameMode::RefreshTrash()
{
	UsedTrash.Reset(); // chunks that are far away right now get their trash back when they load again
	for (TPair<FIntPoint, FChunk>& C : Chunks)
	{
		for (FSpot& Spot : C.Value.Items)
		{
			if (Spot.Type != EBRObstacleType::Trash || Spot.Obstacle.IsValid()) continue;
			if (IsOnScreen(FVector(Spot.Pos.X, Spot.Pos.Y, 0.0), Spot.Radius)) continue;
			Spot.Obstacle = SpawnObstacle(Spot.Type, Spot.Pos, Spot.Radius, Spot.Yaw, Spot.Seed + Round * 7919); // a different-looking pile
		}
	}
}

void ABRGameMode::LoadChunk(const FIntPoint& Coord)
{
	// Same run + place = same contents, so sailing back shows the same islands, even rounds later
	const int32 FirstRound = ChunkRound.FindOrAdd(Coord, Round);
	const uint32 Hash = HashCombine(GetTypeHash(RunSeed), GetTypeHash(Coord));
	FRandomStream Stream(static_cast<int32>(Hash & 0x7fffffff));

	struct FPlaced { FVector2D Pos; float Radius; };
	TArray<FPlaced> Placed;
	FChunk NewChunk;
	const TSet<int32>* Gone = UsedUp.Find(Coord);
	const TSet<int32>* GoneTrash = UsedTrash.Find(Coord);

	auto TryPlace = [&](EBRObstacleType Type, float MinSize, float MaxSize, float Margin)
	{
		for (int32 Try = 0; Try < 30; ++Try)
		{
			// Everything stays fully inside its own chunk, so neighbours can never overlap
			const float R = Stream.FRandRange(MinSize, MaxSize);
			const float Edge = R + 60.f;
			const FVector2D P(Coord.X * ChunkSize + Stream.FRandRange(Edge, ChunkSize - Edge),
			                  Coord.Y * ChunkSize + Stream.FRandRange(Edge, ChunkSize - Edge));

			if (P.Size() < R + 450.f) continue; // keep the start point clear

			bool bOk = true;
			for (const FPlaced& O : Placed)
			{
				if (FVector2D::Distance(P, O.Pos) < R + O.Radius + Margin) { bOk = false; break; }
			}
			if (!bOk) continue;

			const float Yaw = Stream.FRandRange(0.f, 360.f);
			const int32 Seed = Stream.RandRange(0, 1000000);
			const int32 Index = NewChunk.Items.Num();
			const bool bTrash = (Type == EBRObstacleType::Trash);
			const bool bSkip = bTrash ? (TrashLeft <= 0 || (GoneTrash && GoneTrash->Contains(Index)))
			                          : (Gone && Gone->Contains(Index));
			FSpot Spot;
			Spot.Type = Type; Spot.Pos = P; Spot.Radius = R; Spot.Yaw = Yaw; Spot.Seed = Seed;
			if (!bSkip) Spot.Obstacle = SpawnObstacle(Type, P, R, Yaw, Seed);
			NewChunk.Items.Add(Spot);
			Placed.Add(FPlaced{ P, R });
			return;
		}
	};

	// What fills each chunk of ocean. Change the numbers to change the level feel.
	const int32 Islands = Stream.RandRange(0, 2);
	const int32 Wrecks  = Stream.RandRange(0, 3);
	const int32 Piles   = Stream.RandRange(1, 2);
	const int32 Mines   = Stream.RandRange(0, FMath::Min(4, 1 + FirstRound / 3)); // areas discovered in later rounds have more mines

	for (int32 i = 0; i < Islands; ++i) TryPlace(EBRObstacleType::Island,   350.f, 800.f, 350.f);
	for (int32 i = 0; i < Wrecks;  ++i) TryPlace(EBRObstacleType::Wreckage, 110.f, 190.f, 250.f);
	for (int32 i = 0; i < Piles;   ++i) TryPlace(EBRObstacleType::Trash,    230.f, 310.f, 100.f);
	for (int32 i = 0; i < Mines;   ++i) TryPlace(EBRObstacleType::Mine,      70.f,  90.f, 300.f);

	Chunks.Add(Coord, NewChunk);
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

	// 1 random chakra
	{
		FBRShopOffer O;
		O.bIsCard = false;
		O.bIsChakra = true;
		O.Chakra = static_cast<EBRChakra>(FMath::RandRange(0, 2));
		O.Def = FBRCardLibrary::ChakraDef(O.Chakra);
		O.Cost = O.Def.Cost;
		Offers.Add(O);
	}

	// 2 random stat upgrades
	TArray<int32> UPool = { 0, 1, 2, 3, 4, 5, 6 };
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

	if (!bCheatMoney && Coins < O.Cost) { ShopMessage = TEXT("Not enough coins!"); return; }

	if (O.bIsCard)
	{
		if (!Boat->AddCard(O.Card)) { ShopMessage = TEXT("Hand is full! Sell a card first."); return; }
	}
	else if (O.bIsChakra)
	{
		if (!Boat->AddChakra(O.Chakra)) { ShopMessage = TEXT("Chakra slots are full! Use one first."); return; }
	}
	else
	{
		Boat->ApplyUpgrade(O.Upgrade);
		++UpgradeBuys[static_cast<int32>(O.Upgrade)];
	}

	if (!bCheatMoney) Coins -= O.Cost;
	O.bSold = true;
	ShopMessage = FString::Printf(TEXT("Bought %s!"), *O.Def.Name);
}

void ABRGameMode::RerollShop()
{
	if (Phase != EBRPhase::Shop) return;
	if (!bCheatMoney && Coins < RerollCost) { ShopMessage = TEXT("Not enough coins to reroll!"); return; }
	if (!bCheatMoney) Coins -= RerollCost;
	++RerollCost;
	BuildOffers();
	ShopMessage = TEXT("Shop rerolled.");
}

void ABRGameMode::MoveHandCard(int32 From, int32 To)
{
	ABRBoat* Boat = GetBoat();
	if (Phase == EBRPhase::GameOver || !Boat || From == To) return; // allowed mid-round too
	if (Boat->MoveCard(From, To)) ShopMessage = TEXT("Cards reordered - check the firing preview!");
}

int32 ABRGameMode::GetSellValue(EBRCardType Card) const
{
	return FMath::Max(1, FBRCardLibrary::Get(Card).Cost / 2); // half price
}

void ABRGameMode::SellCard(int32 Index)
{
	ABRBoat* Boat = GetBoat();
	if (Phase != EBRPhase::Shop || !Boat) return;
	EBRCardType Card;
	if (Boat->RemoveCard(Index, Card))
	{
		const int32 Refund = GetSellValue(Card);
		Coins += Refund;
		ShopMessage = FString::Printf(TEXT("Sold for %d coins."), Refund);
	}
}
