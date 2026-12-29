// BRBoat.h
// The player's boat: WASD to sail, mouse to aim, hold left mouse to shoot.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BRTypes.h"
#include "BRBoat.generated.h"

class USphereComponent;
class USpringArmComponent;
class UCameraComponent;
class UFloatingPawnMovement;
class ABRProjectile;

UCLASS()
class ABRBoat : public APawn
{
	GENERATED_BODY()

public:
	ABRBoat();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	// ---- Tunable in a Blueprint child (BP_Boat) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boat") FBRBoatStats Stats;
	UPROPERTY(EditAnywhere, Category = "Boat") TSubclassOf<ABRProjectile> ProjectileClass;
	UPROPERTY(EditAnywhere, Category = "Camera") float CameraDistance = 3200.f;
	UPROPERTY(EditAnywhere, Category = "Camera") float CameraPitch = -47.f;  // -90 = straight down, -45 = more sideways

	UPROPERTY(BlueprintReadOnly, Category = "Boat") float Health = 100.f;

	// ---- Placeholder pieces. In a Blueprint child, set the Static Mesh on HullMesh to your model
	// ---- and untick "Visible" on the other pieces you don't need.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> HullMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> BowMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> CabinMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<USceneComponent> TurretPivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> TurretMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> BarrelMesh;

	// Placeholder for the Dragon's Breath flame
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat Models") TObjectPtr<UStaticMeshComponent> FlameMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UFloatingPawnMovement> Movement;

	// ---- Card hand (ORDER MATTERS: index 0 is the leftmost card) ----
	TArray<EBRCardType> Hand;
	static constexpr int32 MaxCards = 5;

	bool AddCard(EBRCardType Card);
	bool MoveCard(int32 From, int32 To);
	bool RemoveCard(int32 Index, EBRCardType& OutCard);
	void ApplyUpgrade(EBRStatUpgrade Upgrade);
	void ResetForRound();

	// Stats with the cards in your hand applied
	float GetMaxHealth() const;
	float GetMoveSpeed() const;
	void SyncMaxHealth();   // call after the hand changes: health keeps the same fraction of the bar
	void OnEnemyKilled();   // Leech heals here

	// ---- Upgrade effect: the boat wobbles and an arrow pops up. Upgrades bought in the shop
	// ---- wait here and play one after another once the round starts.
	UPROPERTY(EditAnywhere, Category = "Upgrade Effect", meta = (ClampMin = "1", ClampMax = "10")) int32 ArrowCount = 1;
	UPROPERTY(EditAnywhere, Category = "Upgrade Effect", meta = (ClampMin = "0.1")) float ArrowSpeed = 1.f;      // 2 = twice as fast
	UPROPERTY(EditAnywhere, Category = "Upgrade Effect", meta = (ClampMin = "0", ClampMax = "1.5")) float WobbleAmount = 0.4f; // how far it stretches
	UPROPERTY(EditAnywhere, Category = "Upgrade Effect", meta = (ClampMin = "0.1")) float WobbleSpeed = 2.5f;    // wobbles per second

	float ArrowLife() const { return 1.4f / FMath::Max(0.1f, ArrowSpeed); }    // seconds one arrow is on screen
	float ArrowDelay() const { return 0.15f / FMath::Max(0.1f, ArrowSpeed); }  // gap between arrows
	float UpgradeEffectTime() const // long enough for every arrow and for the wobble to settle
	{
		return FMath::Max(1.4f, ArrowLife() + ArrowDelay() * (FMath::Max(1, ArrowCount) - 1));
	}
	bool GetUpgradeEffect(EBRStatUpgrade& OutUpgrade, float& OutSeconds) const;

	// ---- Chakras (single use) ----
	TArray<EBRChakra> Chakras;
	static constexpr int32 MaxChakras = 2;
	bool AddChakra(EBRChakra Chakra);
	void UseChakra(int32 Index);
	float ShieldTimer = 0.f;    // Base Chakra
	bool bCharmArmed = false;   // Sacral Chakra
	float LampTimer = 0.f;      // Oil Lamp: seconds of extra sight left
	int32 LampReadyRound = 0;   // Oil Lamp: first round it can light again
	float GetSightScale() const; // 1 = normal night visibility
	float GetNightLightReach() const; // how far the boat's light must go to fill the circle on screen

	// Experimental HUD pixelation: colors wash out above 1, so leave it at 1 (off).
	UPROPERTY(EditAnywhere, Category = "Pixel Look", meta = (ClampMin = "1", ClampMax = "8")) float UIPixelSize = 1.f;

	// Upgrade icons are turned into pixel art this many pixels tall. Lower = chunkier, 0 = leave them as they are.
	UPROPERTY(EditAnywhere, Category = "Pixel Look", meta = (ClampMin = "0", ClampMax = "256")) int32 IconPixels = 48;

	// Size of your aiming picture (Content/Icon/Reticle) on a 1080p screen
	UPROPERTY(EditAnywhere, Category = "Pixel Look", meta = (ClampMin = "8", ClampMax = "256")) float ReticleSize = 64.f;

	// How fast the reticle turns while you shoot, in degrees per second. 0 = no spin, negative = the other way
	UPROPERTY(EditAnywhere, Category = "Pixel Look") float ReticleSpinSpeed = 90.f;

	// How far you can see around the boat at night
	UPROPERTY(EditAnywhere, Category = "Night") float NightCircleSize = 0.36f; // circle radius, as a part of the screen height
	UPROPERTY(EditAnywhere, Category = "Night", meta = (ClampMin = "2")) float NightPixelSize = 6.f; // match PixelSize in M_PixeLate
	UPROPERTY(EditAnywhere, Category = "Night") float NightLightBrightness = 6.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Night") TObjectPtr<class UPointLightComponent> NightLight;

private:
	void Fire(const FBRShotMods& Mods);
	void SpawnShot(const FBRShotMods& Mods, float AngleDegrees);

	FVector AimDir = FVector::ForwardVector;
	FVector SailVelocity = FVector::ZeroVector;
	float FireCooldown = 0.f;
	float LastMaxHealth = 100.f;
	float InvulnTimer = 0.f;
	TArray<EBRStatUpgrade> UpgradeQueue;
	float UpgradeClock = 0.f;                   // below 0 = short pause before the effect
	FVector BodyScale = FVector::OneVector;     // BodyRoot's normal size
};
