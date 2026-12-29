// BRTypes.h
// Shared enums, structs and small helpers used by every other file.
#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Engine/DamageEvents.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "BRTypes.generated.h"

UENUM(BlueprintType)
enum class EBRCardType : uint8 { Boomerang, Explosive, ChainLightning, Rock, Banana, Tornado, Cocktail, DragonBreath, Cannon, Lifeboat, Multishot, OilLamp, SpikyWood, YingYang, Leech, SpeedBoat, DivingSuit };

UENUM(BlueprintType)
enum class EBRStatUpgrade : uint8 { MaxHealth, MoveSpeed, CoinBonus, FireRate, Armor, Range, BulletSpeed };

// Single-use items (like Balatro's tarot cards). Held in two slots, used with keys 1 and 2.
UENUM(BlueprintType)
enum class EBRChakra : uint8 { Sacral, Base, ThirdEye };

UENUM(BlueprintType)
enum class EBREnemyType : uint8 { Shark, Gunboat };

UENUM(BlueprintType)
enum class EBRObstacleType : uint8 { Island, Wreckage, Trash, Mine };

UENUM(BlueprintType)
enum class EBRPhase : uint8 { Playing, Shop, GameOver };

// The boat's base stats. Editable on the boat Blueprint. Shop upgrades change these during a run.
USTRUCT(BlueprintType)
struct FBRBoatStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MoveSpeed = 650.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CoinMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float FireRate = 2.5f;        // shots per second
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseDamage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ProjectileSpeed = 2200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BaseRange = 1500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DamageTaken = 1.f;       // armor lowers this
};

// What a shot does when it hits something, during one trip (outbound or return).
struct FBRPhaseEffects
{
	float Damage = 10.f;           // the direct hit
	float BaseDamage = 10.f;       // what explosions and lightning are based on
	float CritChance = 0.f;        // 0..1
	float CritMultiplier = 2.f;
	float ExplodeRadius = 0.f;     // 0 = no explosion
	float ExplodeMult = 1.f;       // boosted by damage cards to the LEFT of Explosive
	int32 ChainJumps = 0;          // 0 = no chain lightning
	float ChainMult = 1.f;         // boosted by damage cards to the LEFT of Chain Lightning
};

// Everything a fired shot needs to know. Built from the card hand by FBRCardLibrary::BuildShot.
struct FBRShotMods
{
	FBRPhaseEffects Out;
	FBRPhaseEffects Back;
	FBRPhaseEffects OutRepeat;     // Tornado: hits on something it already hit
	FBRPhaseEffects BackRepeat;
	bool bBoomerang = false;
	bool bTornado = false;
	bool bFlame = false;           // Dragon's Breath: a flame instead of shots
	bool bCannon = false;          // Cannon: a ball that explodes after a second
	bool bEndBlast = false;        // Cannon right of Tornado: it explodes when it disappears
	FBRPhaseEffects EndBlast;      // what that explosion does
	float FlameHalfAngle = 28.f;   // degrees; Multishot widens the flame
	bool bMultishot = false;       // fires two extra shots (see BuildSideShot)
	float SpreadDegrees = 0.f;     // Cocktail: shots wobble
	float ThornsDamage = 0.f;      // Spiky Wood: what an attacker takes back
	float FireRateMult = 1.f;
	float Speed = 2200.f;
	float Range = 1500.f;
};

// Card (or upgrade) as shown in the shop / hand.
struct FBRCardDef
{
	EBRCardType Type = EBRCardType::Rock;
	FString Name;
	TArray<FString> Lines;     // description lines (kept short so they fit on a card)
	int32 Cost = 10;
	FLinearColor Color = FLinearColor::White;
};

struct FBRShopOffer
{
	bool bIsCard = true;
	bool bIsChakra = false;
	EBRChakra Chakra = EBRChakra::Base;
	EBRCardType Card = EBRCardType::Rock;
	EBRStatUpgrade Upgrade = EBRStatUpgrade::MaxHealth;
	FBRCardDef Def;
	int32 Cost = 10;
	bool bSold = false;
};

namespace BR
{
	// Loads one of Unreal's built-in placeholder shapes: Cube, Sphere, Cylinder, Cone, Plane.
	// Only call this from a constructor.
	inline UStaticMesh* Shape(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name);
		ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(*Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}

	// Colors a placeholder shape. Does nothing if you've swapped in your own model,
	// so your own materials are never overwritten.
	inline void Tint(UStaticMeshComponent* Comp, const FLinearColor& Color)
	{
		if (!Comp || !Comp->GetStaticMesh()) return;
		if (!Comp->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/BasicShapes"))) return;
		if (UMaterialInstanceDynamic* M = Comp->CreateAndSetMaterialInstanceDynamic(0))
		{
			M->SetVectorParameterValue(TEXT("Color"), Color);
			M->SetVectorParameterValue(TEXT("BaseColor"), Color);
		}
	}
}
