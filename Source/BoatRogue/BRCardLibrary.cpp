// BRCardLibrary.cpp
//
// *** THIS IS THE FILE TO EDIT TO TUNE OR ADD CARDS ***
//  - All(): names, costs, colors, description text
//  - BuildShot(): the actual effect numbers and the position rules

#include "BRCardLibrary.h"

const TArray<FBRCardDef>& FBRCardLibrary::All()
{
	static TArray<FBRCardDef> Cards;
	if (Cards.Num() == 0)
	{
		FBRCardDef D;

		D = FBRCardDef(); D.Type = EBRCardType::Boomerang; D.Name = TEXT("Boomerang"); D.Cost = 14;
		D.Color = FLinearColor(0.80f, 0.55f, 0.20f);
		D.Lines = { TEXT("Shots fly out, then return."), TEXT("Cards RIGHT of me trigger"), TEXT("TWICE: out AND back."),
		            TEXT("Cards LEFT of me only"), TEXT("trigger on the way out.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Explosive; D.Name = TEXT("Explosive"); D.Cost = 16;
		D.Color = FLinearColor(0.95f, 0.35f, 0.10f);
		D.Lines = { TEXT("Shots explode on hit."), TEXT("Other extra hits (like"), TEXT("lightning) explode too,"), TEXT("once.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::ChainLightning; D.Name = TEXT("Chain Lightning"); D.Cost = 16;
		D.Color = FLinearColor(0.25f, 0.80f, 0.95f);
		D.Lines = { TEXT("Hits arc to foes and trash,"), TEXT("2 jumps. Explosions zap"), TEXT("again too, once.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Rock; D.Name = TEXT("Rock"); D.Cost = 10;
		D.Color = FLinearColor(0.55f, 0.55f, 0.55f);
		D.Lines = { TEXT("Heavy rocks: x2 damage,"), TEXT("but only 45% range."), TEXT("Cards RIGHT of me deal"), TEXT("x2 damage.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Banana; D.Name = TEXT("Banana"); D.Cost = 12;
		D.Color = FLinearColor(0.95f, 0.85f, 0.15f);
		D.Lines = { TEXT("20% chance to crit (x2)."), TEXT("Cards RIGHT of me deal"), TEXT("x2 damage.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Tornado; D.Name = TEXT("Tornado"); D.Cost = 16;
		D.Color = FLinearColor(0.55f, 0.70f, 0.75f);
		D.Lines = { TEXT("Tornadoes pass through"), TEXT("foes. Fire much slower."), TEXT("Cards RIGHT of me trigger"), TEXT("on EVERY tornado hit.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Cocktail; D.Name = TEXT("Cocktail"); D.Cost = 12;
		D.Color = FLinearColor(0.85f, 0.25f, 0.55f);
		D.Lines = { TEXT("x1.5 damage, but shots"), TEXT("wobble off aim."), TEXT("Cards RIGHT of me deal"), TEXT("x1.5 damage.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::DragonBreath; D.Name = TEXT("Dragon's Breath"); D.Cost = 14;
		D.Color = FLinearColor(0.75f, 0.15f, 0.10f);
		D.Lines = { TEXT("A short flame instead of"), TEXT("shots. Every tick sets off"), TEXT("your other cards."), TEXT("No Boomerang/Tornado.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Cannon; D.Name = TEXT("Cannon"); D.Cost = 15;
		D.Color = FLinearColor(0.30f, 0.30f, 0.36f);
		D.Lines = { TEXT("Slow cannon balls that"), TEXT("explode on hit or in 1s."), TEXT("Cards RIGHT of me trigger"), TEXT("on everything it blasts.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Lifeboat; D.Name = TEXT("Lifeboat"); D.Cost = 12;
		D.Color = FLinearColor(0.90f, 0.50f, 0.10f);
		D.Lines = { TEXT("If you sink, come back"), TEXT("with 20% health."), TEXT("Used up when it saves you.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Multishot; D.Name = TEXT("Multishot"); D.Cost = 18;
		D.Color = FLinearColor(0.35f, 0.40f, 0.85f);
		D.Lines = { TEXT("Fire 3 projectiles"), TEXT("(each does 60% damage"), TEXT("on the two sides). Only"), TEXT("cards RIGHT of me affect"), TEXT("the side shots.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::OilLamp; D.Name = TEXT("Oil Lamp"); D.Cost = 12;
		D.Color = FLinearColor(0.85f, 0.65f, 0.15f);
		D.Lines = { TEXT("Hit at night: see 25%"), TEXT("further for 60 seconds."), TEXT("Then rests for 2 rounds.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::SpikyWood; D.Name = TEXT("Spiky Wood"); D.Cost = 12;
		D.Color = FLinearColor(0.45f, 0.30f, 0.15f);
		D.Lines = { TEXT("Thorns: whoever hits you"), TEXT("gets hurt. Damage cards"), TEXT("LEFT of me make the"), TEXT("thorns hit harder.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::YingYang; D.Name = TEXT("Ying-Yang"); D.Cost = 16;
		D.Color = FLinearColor(0.20f, 0.20f, 0.22f);
		D.Lines = { TEXT("x2 damage (thorns too),"), TEXT("but only half your"), TEXT("max health.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Leech; D.Name = TEXT("Leech"); D.Cost = 14;
		D.Color = FLinearColor(0.55f, 0.05f, 0.15f);
		D.Lines = { TEXT("Sinking an enemy heals"), TEXT("8% of your max health.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::SpeedBoat; D.Name = TEXT("SpeedBoat"); D.Cost = 10;
		D.Color = FLinearColor(0.10f, 0.60f, 0.55f);
		D.Lines = { TEXT("+25% boat speed.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::DivingSuit; D.Name = TEXT("Diving Suit"); D.Cost = 14;
		D.Color = FLinearColor(0.60f, 0.45f, 0.20f);
		D.Lines = { TEXT("Double max health,"), TEXT("but 50% slower.") };
		Cards.Add(D);
	}
	return Cards;
}

const FBRCardDef& FBRCardLibrary::Get(EBRCardType Type)
{
	for (const FBRCardDef& D : All())
	{
		if (D.Type == Type) return D;
	}
	static FBRCardDef Dummy;
	return Dummy;
}

FBRCardDef FBRCardLibrary::UpgradeDef(EBRStatUpgrade Upgrade, int32 TimesBought)
{
	FBRCardDef D;
	D.Color = FLinearColor(0.20f, 0.60f, 0.30f);
	switch (Upgrade)
	{
	case EBRStatUpgrade::MaxHealth:
		D.Name = TEXT("Hull Plating"); D.Cost = 8;
		D.Lines = { TEXT("UPGRADE"), TEXT("+25 max health"), TEXT("(and heals 25)") };
		break;
	case EBRStatUpgrade::MoveSpeed:
		D.Name = TEXT("Bigger Engine"); D.Cost = 8;
		D.Lines = { TEXT("UPGRADE"), TEXT("+10% move speed") };
		break;
	case EBRStatUpgrade::CoinBonus:
		D.Name = TEXT("Lucky Net"); D.Cost = 10;
		D.Lines = { TEXT("UPGRADE"), TEXT("+25% coins from trash") };
		break;
	case EBRStatUpgrade::FireRate:
		D.Name = TEXT("Quick Loader"); D.Cost = 10;
		D.Lines = { TEXT("UPGRADE"), TEXT("+12% fire rate") };
		break;
	case EBRStatUpgrade::Armor:
		D.Name = TEXT("Armor Plating"); D.Cost = 10;
		D.Lines = { TEXT("UPGRADE"), TEXT("-5% damage taken") };
		break;
	case EBRStatUpgrade::Range:
		D.Name = TEXT("Gunpowder Surplus"); D.Cost = 8;
		D.Lines = { TEXT("UPGRADE"), TEXT("+15% range") };
		break;
	case EBRStatUpgrade::BulletSpeed:
		D.Name = TEXT("Rifled Barrel"); D.Cost = 8;
		D.Lines = { TEXT("UPGRADE"), TEXT("+10% bullet speed") };
		break;
	}
	D.Cost += 4 * TimesBought;   // each upgrade gets pricier every time you buy it
	return D;
}

FBRCardDef FBRCardLibrary::ChakraDef(EBRChakra Chakra)
{
	FBRCardDef D;
	D.Color = FLinearColor(0.50f, 0.20f, 0.70f);
	switch (Chakra)
	{
	case EBRChakra::Sacral:
		D.Name = TEXT("Sacral Chakra"); D.Cost = 8;
		D.Lines = { TEXT("SINGLE USE (key 1 or 2)"), TEXT("The next enemy to attack"), TEXT("you fights for you"), TEXT("until it dies.") };
		break;
	case EBRChakra::Base:
		D.Name = TEXT("Base Chakra"); D.Cost = 8;
		D.Lines = { TEXT("SINGLE USE (key 1 or 2)"), TEXT("Immune to damage"), TEXT("for 8 seconds.") };
		break;
	case EBRChakra::ThirdEye:
		D.Name = TEXT("Third Eye Chakra"); D.Cost = 6;
		D.Lines = { TEXT("SINGLE USE (key 1 or 2)"), TEXT("See through the night"), TEXT("until the round ends.") };
		break;
	}
	return D;
}

FBRShotMods FBRCardLibrary::BuildSideShot(const TArray<EBRCardType>& Hand, const FBRBoatStats& Stats)
{
	TArray<EBRCardType> Right;
	const int32 Multi = Hand.IndexOfByKey(EBRCardType::Multishot);
	for (int32 i = Multi + 1; Multi != INDEX_NONE && i < Hand.Num(); ++i)
	{
		if (Hand[i] != EBRCardType::Multishot) Right.Add(Hand[i]);
	}
	FBRShotMods Side = BuildShot(Right, Stats);
	for (FBRPhaseEffects* P : { &Side.Out, &Side.Back, &Side.OutRepeat, &Side.BackRepeat, &Side.EndBlast })
	{
		P->Damage *= 0.6f;
		P->BaseDamage *= 0.6f;
	}
	return Side;
}

FBRShotMods FBRCardLibrary::BuildShot(const TArray<EBRCardType>& Hand, const FBRBoatStats& Stats)
{
	FBRShotMods Mods;
	Mods.Speed = Stats.ProjectileSpeed;
	float RangeMult = 1.f;

	// Dragon's Breath replaces the shot, so there is nothing for Boomerang, Tornado, Cannon or Multishot to change
	Mods.bFlame = Hand.Contains(EBRCardType::DragonBreath);
	const int32 BoomerangIndex = Mods.bFlame ? INDEX_NONE : Hand.IndexOfByKey(EBRCardType::Boomerang);
	int32 TornadoIndex = Mods.bFlame ? INDEX_NONE : Hand.IndexOfByKey(EBRCardType::Tornado);
	int32 CannonIndex = Mods.bFlame ? INDEX_NONE : Hand.IndexOfByKey(EBRCardType::Cannon);
	// Tornado and Cannon are different kinds of shot: the one further LEFT sets the shot.
	// A Cannon to the RIGHT of a Tornado makes the tornado explode when it disappears.
	int32 EndBlastIndex = INDEX_NONE;
	if (TornadoIndex != INDEX_NONE && CannonIndex != INDEX_NONE)
	{
		if (TornadoIndex < CannonIndex) { EndBlastIndex = CannonIndex; CannonIndex = INDEX_NONE; }
		else TornadoIndex = INDEX_NONE;
	}
	const int32 GateIndex = TornadoIndex != INDEX_NONE ? TornadoIndex : CannonIndex;
	Mods.bBoomerang = (BoomerangIndex != INDEX_NONE);
	Mods.bTornado = (TornadoIndex != INDEX_NONE);
	Mods.bCannon = (CannonIndex != INDEX_NONE);
	Mods.bMultishot = !Mods.bFlame && Hand.Contains(EBRCardType::Multishot);

	// Ying-Yang doubles all your damage. Spiky Wood's thorns grow with the damage cards to its left.
	float YingDamage = 1.f;
	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::YingYang) YingDamage *= 2.f;
	}
	float LeftBoost = 1.f;
	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::SpikyWood) Mods.ThornsDamage += Stats.BaseDamage * 2.f * LeftBoost * YingDamage;
		else if (Card == EBRCardType::Rock || Card == EBRCardType::Banana) LeftBoost *= 2.f;
		else if (Card == EBRCardType::Cocktail) LeftBoost *= 1.5f;
	}

	// Walk the hand from left to right. A card's POSITION matters.
	auto Build = [&](bool bBack, bool bRepeat, bool bBlast)
	{
		FBRPhaseEffects P;
		P.Damage = Stats.BaseDamage;
		P.BaseDamage = Stats.BaseDamage * YingDamage;
		P.Damage *= YingDamage;
		if (Mods.bTornado && !bBlast) P.Damage *= 0.8f; // per hit, and it hits many times
		if (Mods.bFlame) P.Damage *= 1.4f;   // per tick
		if (Mods.bCannon || bBlast) P.Damage *= 1.5f;  // the blast

		float Boost = 1.f; // damage multiplier from the cards already passed (to the left)
		for (int32 i = 0; i < Hand.Num(); ++i)
		{
			// On the way back only the cards RIGHT of the Boomerang trigger
			if (bBack && i < BoomerangIndex) continue;
			// "Repeat" = extra tornado hits, or everything after the first thing a cannon ball blasts.
			// Explosions and lightning only trigger on those if they are RIGHT of the Tornado / Cannon.
			const bool bTriggers = bBlast ? i > EndBlastIndex : (!bRepeat || i > GateIndex);

			switch (Hand[i])
			{
			case EBRCardType::Explosive:
				if (bTriggers) { P.ExplodeRadius = 200.f; P.ExplodeMult = Boost; }
				break;
			case EBRCardType::ChainLightning:
				if (bTriggers) { P.ChainJumps = 2; P.ChainMult = Boost; }
				break;
			case EBRCardType::Rock:
				P.Damage *= 2.f;
				Boost *= 2.f;
				break;
			case EBRCardType::Banana:
				P.CritChance += 0.20f;
				Boost *= 2.f;
				break;
			case EBRCardType::Cocktail:
				P.Damage *= 1.5f;
				Boost *= 1.5f;
				break;
			default:
				break;
			}
		}
		return P;
	};

	Mods.Out = Build(false, false, false);
	Mods.Back = Build(true, false, false);
	Mods.OutRepeat = Build(false, true, false);
	Mods.BackRepeat = Build(true, true, false);
	Mods.bEndBlast = (EndBlastIndex != INDEX_NONE);
	if (Mods.bEndBlast) Mods.EndBlast = Build(Mods.bBoomerang, false, true);
	if (Mods.bFlame && Hand.Contains(EBRCardType::Multishot)) Mods.FlameHalfAngle = 50.f;

	for (const EBRCardType Card : Hand)
	{
		if (Card == EBRCardType::Rock) RangeMult *= 0.45f;
		if (Card == EBRCardType::Cocktail && !Mods.bFlame) Mods.SpreadDegrees = 12.f;
	}
	if (Mods.bTornado)
	{
		Mods.FireRateMult = 0.4f;
		Mods.Speed *= 0.3f;
	}
	if (Mods.bCannon)
	{
		Mods.FireRateMult = 0.5f;
		Mods.Speed *= 0.45f;
	}

	Mods.Range = Stats.BaseRange * RangeMult;
	if (Mods.bFlame) Mods.Range *= 0.37f; // a flame is much shorter than a cannon shot
	return Mods;
}
