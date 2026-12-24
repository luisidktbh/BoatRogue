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
	UPROPERTY(EditAnywhere, Category = "Camera") float CameraPitch = -55.f;  // -90 = straight down, -45 = more sideways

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

private:
	void Fire(const FBRShotMods& Mods);

	FVector AimDir = FVector::ForwardVector;
	FVector SailVelocity = FVector::ZeroVector;
	float FireCooldown = 0.f;
	float InvulnTimer = 0.f;
};
