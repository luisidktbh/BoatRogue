// BRCardLibrary.h
// All card definitions + the rules for how card ORDER changes the shot.
#pragma once

#include "CoreMinimal.h"
#include "BRTypes.h"

class FBRCardLibrary
{
public:
	static const TArray<FBRCardDef>& All();
	static const FBRCardDef& Get(EBRCardType Type);
	static FBRCardDef UpgradeDef(EBRStatUpgrade Upgrade, int32 TimesBought);
	static FBRCardDef ChakraDef(EBRChakra Chakra);

	// Reads the hand left-to-right and produces the final projectile behaviour.
	static FBRShotMods BuildShot(const TArray<EBRCardType>& Hand, const FBRBoatStats& Stats);
	// Multishot's two extra shots: only the cards to the RIGHT of Multishot apply to them
	static FBRShotMods BuildSideShot(const TArray<EBRCardType>& Hand, const FBRBoatStats& Stats);
};
