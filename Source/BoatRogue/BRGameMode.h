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
class UTexture2D;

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

	// 2D image of the arrow that points at the closest off-screen enemy. Must point RIGHT.
	// Leave empty to use the built-in red arrow.
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UTexture2D> EnemyArrowImage;

	// The default UE level comes with a solid checkered floor that blocks the boat and hides the ocean.
	// When true, all Static Mesh actors placed in the level are removed when the game starts.
	// Untick this once you build your own level.
	UPROPERTY(EditAnywhere, Category = "Tuning") bool bRemoveLevelStaticMeshes = true;

	// How many trash piles can be destroyed per round. After that, trash outside
	// the screen disappears until the next round.
	UPROPERTY(EditAnywhere, Category = "Tuning", meta = (ClampMin = "0")) int32 TrashPerRound = 6;
	// One extra pile is allowed every this many rounds (0 = never).
	UPROPERTY(EditAnywhere, Category = "Tuning", meta = (ClampMin = "0")) int32 RoundsPerExtraTrash = 2;

	// ---- Day and night (the clock only runs while a round is being played) ----
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "1")) float DaySeconds = 40.f;
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "0.1")) float TwilightSeconds = 6.f; // fading in or out
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "1")) float NightSeconds = 30.f;
	// Crisp shadow edges from the sun. Untick to use the level's own shadow settings.
	UPROPERTY(EditAnywhere, Category = "Look") bool bSharpShadows = true;

	// The lighting fades from day to night. A second Sky Light tagged "NightSky" sets the night
	// sky (its color and intensity). Without one, the two Night Sky values below are used.
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "0")) float NightSunAmount = 0.15f; // sun brightness at night, 1 = same as day
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "0")) float NightSkyAmount = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Night") FLinearColor NightSkyTint = FLinearColor(0.35f, 0.45f, 1.f);
	float CycleTime = 0.f;
	bool bNightSight = false; // Third Eye Chakra
	float GetNight() const;   // 0 = day, 1 = full night

private:
	void FindLights();
	void ApplyNightLighting(float Night);
	UPROPERTY(Transient) TObjectPtr<class ULightComponent> SunLight;
	UPROPERTY(Transient) TObjectPtr<class USkyLightComponent> SkyLight;
	float DaySunIntensity = 0.f, DaySkyIntensity = 0.f, NightSkyIntensity = 0.f;
	FLinearColor DaySkyColor = FLinearColor::White, NightSkyColor = FLinearColor::White;

public:

	// ---- Run state (read by the HUD) ----
	int32 TrashLeft = 0;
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
	FVector FindOpenWater(float MinDist, float MaxDist) const; // random spot around the player that is not inside an island

	// ---- Cheats (the P menu) ----
	bool bCheatInvincible = false;
	bool bCheatMoney = false;
	void CheatSkipToShop();

	// ---- Actions (called by actors / HUD) ----
	int32 AwardCoins(int32 Base);
	void OnTrashDestroyed();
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
	// ---- Endless ocean: the sea is made of square chunks, generated around the player as they sail ----
	struct FSpot // one thing placed in a chunk
	{
		EBRObstacleType Type = EBRObstacleType::Trash;
		FVector2D Pos = FVector2D::ZeroVector;
		float Radius = 100.f;
		float Yaw = 0.f;
		int32 Seed = 0;
		TWeakObjectPtr<ABRObstacle> Obstacle; // empty once destroyed
	};
	struct FChunk { TArray<FSpot> Items; };
	TMap<FIntPoint, FChunk> Chunks;             // chunks that exist right now
	TMap<FIntPoint, TSet<int32>> UsedUp;        // mines already destroyed: gone for the whole run
	TMap<FIntPoint, TSet<int32>> UsedTrash;     // trash already destroyed: comes back next round
	TMap<FIntPoint, int32> ChunkRound;          // round in which a chunk was first seen (keeps its contents the same later)
	void RefreshTrash();
	bool IsOnScreen(const FVector& P, double Radius) const;
	void StreamWorld(bool bLoadAll);
	void RemoveUnseenTrash();
	void LoadChunk(const FIntPoint& Coord);
	ABRObstacle* SpawnObstacle(EBRObstacleType Type, const FVector2D& Pos, float Size, float YawDeg, int32 Seed);
	void SpawnEnemy();
	void SpawnOcean();
	void BuildOffers();
	void ClearActors();

	bool bBeginPlayDone = false;
	bool bRunStarted = false;
	float SpawnTimer = 0.f;
	int32 UpgradeBuys[7] = { 0, 0, 0, 0, 0, 0, 0 };
};
