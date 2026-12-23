// BRGameMode.h
// The "director": runs rounds, generates the ocean, scales difficulty, runs the shop.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BRTypes.h"
#include "BRGameMode.generated.h"

class ABRBoat;
class ABREnemy;
class ABRObstacle;

UCLASS()
class ABRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABRGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	// ---- Swap in Blueprint children of the actors here once you have your own models ----
	UPROPERTY(EditAnywhere, Category = "Classes") TSubclassOf<ABRBoat> BoatClass;
	UPROPERTY(EditAnywhere, Category = "Classes") TSubclassOf<ABREnemy> EnemyClass;
	UPROPERTY(EditAnywhere, Category = "Classes") TSubclassOf<ABRObstacle> ObstacleClass;

	UPROPERTY(EditAnywhere, Category = "Tuning") float ArenaRadius = 4000.f;

	// The default UE level comes with a solid checkered floor that blocks the boat and hides the ocean.
	// When true, all Static Mesh actors placed in the level are removed when the game starts.
	// Untick this once you build your own level.
	UPROPERTY(EditAnywhere, Category = "Tuning") bool bRemoveLevelStaticMeshes = true;

	// ---- Run state (read by the HUD) ----
	EBRPhase Phase = EBRPhase::Playing;
	int32 Round = 0;
	int32 Coins = 0;
	int32 RunSeed = 0;
	int32 EnemiesToSpawn = 0;
	TArray<FBRShopOffer> Offers;
	int32 RerollCost = 3;
	FString ShopMessage;

	int32 CountAliveEnemies() const;
	ABRBoat* GetBoat() const;

	// ---- Actions (called by actors / HUD) ----
	int32 AwardCoins(int32 Base);
	void OnPlayerDied();
	void StartNextRound();
	void RestartRun();
	void BuyOffer(int32 Index);
	void RerollShop();
	void MoveHandCard(int32 From, int32 To);
	void SellCard(int32 Index);
	int32 GetSellValue(EBRCardType Card) const; // cards sell for less than they cost

private:
	void TryStartRun();
	void StartRound(int32 N);
	void EndRound();
	void GenerateWorld();
	void SpawnObstacle(EBRObstacleType Type, const FVector2D& Pos, float Size, float YawDeg = -1.f, int32 Seed = 0);
	void SpawnEnemy();
	void SpawnOcean();
	void BuildOffers();
	void ClearActors();

	bool bBeginPlayDone = false;
	bool bRunStarted = false;
	float SpawnTimer = 0.f;
	int32 UpgradeBuys[4] = { 0, 0, 0, 0 };
};
