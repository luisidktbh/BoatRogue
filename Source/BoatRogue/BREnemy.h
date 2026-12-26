// BREnemy.h
// Two enemy types in one class: Shark (rams you) and Gunboat (keeps distance and shoots).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BRTypes.h"
#include "BREnemy.generated.h"

class USphereComponent;
class UFloatingPawnMovement;

UCLASS()
class ABREnemy : public APawn
{
	GENERATED_BODY()

public:
	ABREnemy();

	// Called by the game mode right after spawning. Higher rounds = tougher enemies.
	void Init(EBREnemyType InType, int32 Round);

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         AController* EventInstigator, AActor* DamageCauser) override;

	// Sacral Chakra: this enemy switches sides and fights for you until it dies
	void BecomeAlly();
	bool IsAlly() const { return bAlly; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy") TObjectPtr<USceneComponent> Visual; // rides the waves
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy") TObjectPtr<UStaticMeshComponent> DetailMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy") TObjectPtr<UFloatingPawnMovement> Movement;

	// ---- Put your own 3D models here (in a Blueprint child, BP_Enemy) ----
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> SharkModel;
	UPROPERTY(EditAnywhere, Category = "Custom Models") TObjectPtr<UStaticMesh> GunboatModel;
	UPROPERTY(EditAnywhere, Category = "Custom Models") float CustomModelScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Enemy") EBREnemyType Type = EBREnemyType::Shark;
	UPROPERTY(BlueprintReadOnly, Category = "Enemy") float Health = 30.f;

private:
	void Shoot(const FVector& Dir);

	UPROPERTY() TObjectPtr<UStaticMesh> ShapeSphere;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCube;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCone;
	UPROPERTY() TObjectPtr<UStaticMesh> ShapeCylinder;

	float Damage = 12.f;
	float MaxHealth = 30.f;
	bool bAlly = false;
	int32 RoundNum = 1;
	float ContactTimer = 0.f;
	float FireTimer = 1.5f;
	float StrafeSign = 1.f;
	float StuckCheckTimer = 0.f;
	FVector LastCheckPos = FVector::ZeroVector;
};
