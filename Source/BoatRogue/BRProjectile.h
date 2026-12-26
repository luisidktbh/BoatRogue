// BRProjectile.h
// Used for BOTH player shots and enemy shots.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BRTypes.h"
#include "BRProjectile.generated.h"

class USphereComponent;

UCLASS()
class ABRProjectile : public AActor
{
	GENERATED_BODY()

public:
	ABRProjectile();

	void InitPlayerShot(const FBRShotMods& InMods, AActor* InOwner, const FVector& InDir);
	void InitEnemyShot(float InDamage, float InSpeed, float InRange, const FVector& InDir);
	void InitAllyShot(float InDamage, float InSpeed, float InRange, const FVector& InDir); // charmed gunboat

	virtual void Tick(float DeltaSeconds) override;

	// Swap the static mesh on this component in a Blueprint child to use your own bullet model.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile") TObjectPtr<UStaticMeshComponent> Mesh;

private:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	               int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void HitTarget(AActor* Target);
	void TornadoHits();  // hits whatever is inside the tornado, again and again
	void FlameBurst();   // Dragon's Breath: one tick of flame
	void Finish();       // the shot disappears (a tornado may explode first)
	bool bEndBlasting = false;
	void CannonBlast();  // the cannon ball's fuse ran out
	TArray<AActor*> FindHittable(const FVector& At, float Radius) const;
	void StartReturn();
	void DealDamage(AActor* Target, float Amount, bool bCrit);
	// Returns the closest thing the blast caught (or Direct if it caught nothing else), and where it was
	AActor* Explode(const FVector& At, float Dmg, float Radius, AActor* Direct, FVector& OutAt);
	// ArcBlastRadius > 0 makes every arc target explode
	void Chain(const FVector& From, AActor* First, float Dmg, int32 Jumps, const FColor& Color,
	           float ArcBlastRadius = 0.f, float ArcBlastDamage = 0.f);

	FBRShotMods Mods;
	bool bFromPlayer = false;
	bool bReturning = false;
	bool bFromAlly = false;
	bool bStuck = false;       // cannon ball waiting for its fuse
	bool bBlastFirst = true;
	float Fuse = 1.f;
	float Travelled = 0.f;
	FVector Dir = FVector::ForwardVector;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	TMap<TWeakObjectPtr<AActor>, float> NextTornadoHit; // world time when each thing can be hit again
};
