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

		D = FBRCardDef(); D.Type = EBRCardType::Explosive; D.Name = TEXT("Explosive"); D.Cost = 15;
		D.Color = FLinearColor(0.95f, 0.35f, 0.10f);
		D.Lines = { TEXT("Shots explode on hit."), TEXT("Radius +25% per card LEFT."), TEXT("Lightning to my RIGHT"), TEXT("arcs again from the blast.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::ChainLightning; D.Name = TEXT("Chain Lightning"); D.Cost = 16;
		D.Color = FLinearColor(0.25f, 0.80f, 0.95f);
		D.Lines = { TEXT("Hits arc to foes and trash."), TEXT("2 jumps, +1 per card RIGHT."), TEXT("Explosive to my RIGHT:"), TEXT("arcs explode too.") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Rock; D.Name = TEXT("Rock"); D.Cost = 10;
		D.Color = FLinearColor(0.55f, 0.55f, 0.55f);
		D.Lines = { TEXT("Heavy rocks: x2 damage,"), TEXT("but only 45% range."), TEXT("In the LEFTMOST slot:"), TEXT("x3 damage instead!") };
		Cards.Add(D);

		D = FBRCardDef(); D.Type = EBRCardType::Banana; D.Name = TEXT("Banana"); D.Cost = 12;
		D.Color = FLinearColor(0.95f, 0.85f, 0.15f);
		D.Lines = { TEXT("20% chance to crit (x2)."), TEXT("+0.5x crit damage for each"), TEXT("card to my LEFT.") };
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
	}
	D.Cost += 4 * TimesBought;   // each upgrade gets pricier every time you buy it
	return D;
}

FBRShotMods FBRCardLibrary::BuildShot(const TArray<EBRCardType>& Hand, const FBRBoatStats& Stats)
{
	FBRShotMods Mods;
	Mods.Speed = Stats.ProjectileSpeed;
	Mods.Out.Damage = Stats.BaseDamage;
	Mods.Back.Damage = Stats.BaseDamage;
	float RangeMult = 1.f;

	const int32 N = Hand.Num();
	const int32 BoomerangIndex = Hand.IndexOfByKey(EBRCardType::Boomerang);
	Mods.bBoomerang = (BoomerangIndex != INDEX_NONE);

	// Walk the hand from left to right. A card's POSITION changes how strong it is.
	for (int32 i = 0; i < N; ++i)
	{
		const int32 Left = i;          // how many cards are to my left
		const int32 Right = N - 1 - i; // how many cards are to my right

		auto Apply = [&](FBRPhaseEffects& P)
		{
			switch (Hand[i])
			{
			case EBRCardType::Explosive:
				P.ExplodeRadius += 200.f * (1.f + 0.25f * Left);
				if (P.ChainJumps > 0) P.bChainExplodes = true; // lightning to my left: its arcs explode
				break;
			case EBRCardType::ChainLightning:
				P.ChainJumps += 2 + Right;
				if (P.ExplodeRadius > 0.f) P.ExplosionChainJumps += 2 + Right; // an Explosive to my left re-triggers me
				break;
			case EBRCardType::Rock:
				P.Damage *= (Left == 0) ? 3.f : 2.f;
				break;
			case EBRCardType::Banana:
				P.CritChance += 0.20f;
				P.CritMultiplier += 0.5f * Left;
				break;
			default:
				break;
			}
		};

		if (!Mods.bBoomerang)        Apply(Mods.Out);
		else if (i < BoomerangIndex) Apply(Mods.Out);   // left of boomerang: triggers once, on the way out
		else if (i > BoomerangIndex)                    // right of boomerang: triggers on BOTH trips
		{
			Apply(Mods.Out);
			Apply(Mods.Back);
		}

		if (Hand[i] == EBRCardType::Rock) RangeMult *= 0.45f; // once per card, even when re-triggered
	}

	Mods.Range = Stats.BaseRange * RangeMult;
	return Mods;
}
