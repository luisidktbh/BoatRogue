// BRHUD.cpp
#include "BRHUD.h"
#include "BRGameMode.h"
#include "BRBoat.h"
#include "BRCardLibrary.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

// ---------------------------------------------------------------- helpers

void ABRHUD::Txt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
	DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), Scale);
}

void ABRHUD::TxtCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale)
{
	float TW = 0.f, TH = 0.f;
	GetTextSize(Text, TW, TH, GEngine->GetMediumFont(), Scale);
	Txt(Text, CenterX - TW * 0.5f, Y, Color, Scale);
}

void ABRHUD::Panel(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border, float Thickness)
{
	DrawRect(Border, X - Thickness, Y - Thickness, W + 2.f * Thickness, H + 2.f * Thickness);
	DrawRect(Fill, X, Y, W, H);
}

bool ABRHUD::Hover(float X, float Y, float W, float H) const
{
	return MouseX >= X && MouseX <= X + W && MouseY >= Y && MouseY <= Y + H;
}

void ABRHUD::AddButton(float X, float Y, float W, float H, EBRHudAction Action, int32 Index)
{
	FBRHudButton B;
	B.X = X; B.Y = Y; B.W = W; B.H = H; B.Action = Action; B.Index = Index;
	Buttons.Add(B);
}

void ABRHUD::DrawCardFace(float X, float Y, float W, float H, const FBRCardDef& Def, float S,
                          bool bSelected, bool bHover, const FString& Footer, const FLinearColor& FooterColor, bool bSold)
{
	const FLinearColor Border = bSelected ? FLinearColor(1.f, 0.9f, 0.2f) : (bHover ? FLinearColor::White : FLinearColor::Black);
	Panel(X, Y, W, H, FLinearColor(0.10f, 0.10f, 0.16f), Border, (bSelected ? 6.f : 3.f) * S);
	DrawRect(Def.Color, X, Y, W, 46.f * S);
	Txt(Def.Name, X + 10.f * S, Y + 10.f * S, FLinearColor::White, 1.3f * S);

	float LineY = Y + 60.f * S;
	for (const FString& Line : Def.Lines)
	{
		Txt(Line, X + 10.f * S, LineY, FLinearColor(0.9f, 0.9f, 0.9f), 0.95f * S);
		LineY += 22.f * S;
	}
	if (!Footer.IsEmpty()) Txt(Footer, X + 10.f * S, Y + H - 34.f * S, FooterColor, 1.2f * S);

	if (bSold)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X, Y, W, H);
		TxtCentered(TEXT("SOLD"), X + W * 0.5f, Y + H * 0.4f, FLinearColor(1.f, 0.3f, 0.3f), 2.f * S);
	}
}

// ---------------------------------------------------------------- main draw

void ABRHUD::DrawHUD()
{
	Super::DrawHUD();
	Buttons.Reset();

	ABRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABRGameMode>() : nullptr;
	ABRBoat* Boat = Cast<ABRBoat>(GetOwningPawn());
	if (!GM || !Boat || !Canvas) return;

	MouseX = MouseY = -1.f;
	if (PlayerOwner) PlayerOwner->GetMousePosition(MouseX, MouseY);

	const float W = Canvas->SizeX;
	const float H = Canvas->SizeY;
	const float S = FMath::Max(0.5f, H / 1080.f); // everything scales with screen height

	DrawPlayingHud(GM, Boat, S, W, H);
	if (GM->Phase != EBRPhase::Shop) { DragIndex = -1; CardPos.Reset(); }
	if (GM->Phase == EBRPhase::Shop) DrawShop(GM, Boat, S, W, H);
	else if (GM->Phase == EBRPhase::GameOver) DrawGameOver(GM, S, W, H);
}

void ABRHUD::DrawPlayingHud(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	// Health bar
	const float BX = 20.f * S, BY = 20.f * S, BW = 340.f * S, BH = 28.f * S;
	const float Frac = FMath::Clamp(Boat->Health / FMath::Max(1.f, Boat->Stats.MaxHealth), 0.f, 1.f);
	Panel(BX, BY, BW, BH, FLinearColor(0.15f, 0.02f, 0.02f), FLinearColor::Black, 3.f * S);
	DrawRect(FLinearColor(0.85f, 0.15f, 0.15f), BX, BY, BW * Frac, BH);
	Txt(FString::Printf(TEXT("HP %d / %d"), FMath::RoundToInt(Boat->Health), FMath::RoundToInt(Boat->Stats.MaxHealth)),
	    BX + 10.f * S, BY + 4.f * S, FLinearColor::White, 1.1f * S);

	Txt(FString::Printf(TEXT("ROUND %d"), GM->Round), BX, BY + 44.f * S, FLinearColor(1.f, 0.9f, 0.3f), 1.7f * S);
	Txt(FString::Printf(TEXT("COINS  %d"), GM->Coins), BX, BY + 84.f * S, FLinearColor(1.f, 0.8f, 0.1f), 1.5f * S);
	Txt(FString::Printf(TEXT("Enemies left: %d"), GM->EnemiesToSpawn + GM->CountAliveEnemies()), BX, BY + 120.f * S, FLinearColor::White, 1.1f * S);
	Txt(FString::Printf(TEXT("Seed %d"), GM->RunSeed), BX, BY + 148.f * S, FLinearColor(0.6f, 0.6f, 0.6f), 0.9f * S);

	if (GM->Phase == EBRPhase::Playing)
	{
		Txt(TEXT("WASD sail   |   Mouse aim   |   Hold LEFT CLICK to shoot   |   Shoot the trash for coins!"),
		    20.f * S, H - 40.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.0f * S);
	}

	// Card hand (read left -> right: that is the order your shot is built in)
	const float CW = 150.f * S, CH = 84.f * S, Gap = 12.f * S;
	const float Total = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * Gap;
	const float X0 = (W - Total) * 0.5f;
	const float Y0 = H - CH - 70.f * S;
	TxtCentered(TEXT("YOUR CARDS (order matters)"), W * 0.5f, Y0 - 26.f * S, FLinearColor(1.f, 1.f, 1.f, 0.8f), 1.0f * S);
	for (int32 i = 0; i < ABRBoat::MaxCards; ++i)
	{
		const float X = X0 + i * (CW + Gap);
		if (Boat->Hand.IsValidIndex(i))
		{
			const FBRCardDef& D = FBRCardLibrary::Get(Boat->Hand[i]);
			Panel(X, Y0, CW, CH, D.Color * 0.6f, FLinearColor::Black, 3.f * S);
			Txt(D.Name, X + 8.f * S, Y0 + 10.f * S, FLinearColor::White, 1.1f * S);
			Txt(FString::Printf(TEXT("Slot %d"), i + 1), X + 8.f * S, Y0 + CH - 28.f * S, FLinearColor(1.f, 1.f, 1.f, 0.7f), 0.9f * S);
		}
		else
		{
			Panel(X, Y0, CW, CH, FLinearColor(0.f, 0.f, 0.f, 0.35f), FLinearColor(1.f, 1.f, 1.f, 0.15f), 2.f * S);
		}
	}
}

void ABRHUD::DrawShop(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.80f), 0.f, 0.f, W, H);
	TxtCentered(TEXT("ITEM SHOP"), W * 0.5f, 24.f * S, FLinearColor(1.f, 0.85f, 0.2f), 2.4f * S);
	TxtCentered(FString::Printf(TEXT("Coins: %d"), GM->Coins), W * 0.5f, 72.f * S, FLinearColor(1.f, 0.8f, 0.1f), 1.5f * S);

	// ---- Offers ----
	const float OW = 250.f * S, OH = 290.f * S, OGap = 20.f * S;
	const float OTotal = GM->Offers.Num() * OW + FMath::Max(0, GM->Offers.Num() - 1) * OGap;
	const float OX0 = (W - OTotal) * 0.5f;
	const float OY = 110.f * S;
	for (int32 i = 0; i < GM->Offers.Num(); ++i)
	{
		const FBRShopOffer& O = GM->Offers[i];
		const float X = OX0 + i * (OW + OGap);
		const bool bHover = Hover(X, OY, OW, OH) && !O.bSold;
		const bool bAfford = GM->Coins >= O.Cost;
		DrawCardFace(X, OY, OW, OH, O.Def, S, false, bHover,
		             FString::Printf(TEXT("Cost: %d"), O.Cost),
		             bAfford ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(0.9f, 0.3f, 0.3f), O.bSold);
		AddButton(X, OY, OW, OH, EBRHudAction::Buy, i);
	}

	// ---- Reroll / Next round ----
	const float BY = OY + OH + 18.f * S, BW = 300.f * S, BH = 54.f * S;
	{
		const float X = W * 0.5f - BW - 20.f * S;
		Panel(X, BY, BW, BH, Hover(X, BY, BW, BH) ? FLinearColor(0.3f, 0.3f, 0.5f) : FLinearColor(0.2f, 0.2f, 0.35f), FLinearColor::White, 2.f * S);
		TxtCentered(FString::Printf(TEXT("REROLL  (%d coins)"), GM->RerollCost), X + BW * 0.5f, BY + 14.f * S, FLinearColor::White, 1.3f * S);
		AddButton(X, BY, BW, BH, EBRHudAction::Reroll, 0);
	}
	{
		const float X = W * 0.5f + 20.f * S;
		Panel(X, BY, BW, BH, Hover(X, BY, BW, BH) ? FLinearColor(0.2f, 0.65f, 0.25f) : FLinearColor(0.12f, 0.5f, 0.18f), FLinearColor::White, 2.f * S);
		TxtCentered(TEXT("NEXT ROUND  (Space)"), X + BW * 0.5f, BY + 14.f * S, FLinearColor::White, 1.3f * S);
		AddButton(X, BY, BW, BH, EBRHudAction::NextRound, 0);
	}

	// ---- Hand (drag to reorder, drag onto the bar to sell) ----
	const float HY = BY + BH + 50.f * S;
	TxtCentered(TEXT("YOUR HAND - order matters! Hold a card to drag it."),
	            W * 0.5f, HY - 30.f * S, FLinearColor(0.9f, 0.9f, 0.9f), 1.1f * S);
	const float CW = 230.f * S, CH = 170.f * S, CGap = 16.f * S;
	const float CTotal = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * CGap;
	const float CX0 = (W - CTotal) * 0.5f;
	const float SY = HY + CH + 12.f * S, SH = 52.f * S;
	HandX = CX0; HandY = HY; CardW = CW; CardH = CH; CardGap = CGap; SellY = SY; SellH = SH;

	const int32 N = Boat->Hand.Num();
	if (DragIndex >= N) DragIndex = -1;
	auto SlotPos = [&](int32 SlotIdx) { return FVector2D(CX0 + SlotIdx * (CW + CGap), HY); };
	while (CardPos.Num() < N) CardPos.Add(SlotPos(CardPos.Num()));
	if (CardPos.Num() > N) CardPos.SetNum(N);

	// Empty slots
	for (int32 i = N; i < ABRBoat::MaxCards; ++i)
	{
		const float X = CX0 + i * (CW + CGap);
		Panel(X, HY, CW, CH, FLinearColor(0.f, 0.f, 0.f, 0.4f), FLinearColor(1.f, 1.f, 1.f, 0.2f), 2.f * S);
		TxtCentered(TEXT("empty"), X + CW * 0.5f, HY + CH * 0.4f, FLinearColor(1.f, 1.f, 1.f, 0.4f), 1.1f * S);
	}

	// The order the hand WOULD have if you let go right now
	const bool bSelling = DragIndex >= 0 && OverSellBar();
	TArray<int32> Order;
	for (int32 i = 0; i < N; ++i) { if (i != DragIndex) Order.Add(i); }
	if (DragIndex >= 0 && !bSelling) Order.Insert(DragIndex, DropSlot(N));

	// Cards at rest glide toward their slot
	const float Dt = GetWorld()->GetDeltaSeconds();
	for (int32 Place = 0; Place < Order.Num(); ++Place)
	{
		const int32 i = Order[Place];
		if (i == DragIndex) continue;
		CardPos[i] = FMath::Vector2DInterpTo(CardPos[i], SlotPos(Place), Dt, 18.f);
		const FBRCardDef& D = FBRCardLibrary::Get(Boat->Hand[i]);
		const bool bOver = DragIndex < 0 && Hover(CardPos[i].X, CardPos[i].Y, CW, CH);
		DrawCardFace(CardPos[i].X, CardPos[i].Y - (bOver ? 8.f * S : 0.f), CW, CH, D, S, false, bOver,
		             FString::Printf(TEXT("Slot %d"), Place + 1), FLinearColor(0.6f, 0.9f, 1.f), false);
	}

	// ---- Sell bar ----
	const FLinearColor SellFill = bSelling ? FLinearColor(0.8f, 0.2f, 0.2f)
	                            : (DragIndex >= 0 ? FLinearColor(0.45f, 0.1f, 0.1f) : FLinearColor(0.2f, 0.06f, 0.06f));
	Panel(CX0, SY, CTotal, SH, SellFill, bSelling ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.35f), 2.f * S);
	const FString SellText = DragIndex >= 0
		? FString::Printf(TEXT("DROP HERE TO SELL  (+%d coins)"), GM->GetSellValue(Boat->Hand[DragIndex]))
		: FString(TEXT("Drag a card here to sell it for half price"));
	TxtCentered(SellText, W * 0.5f, SY + 14.f * S, FLinearColor::White, 1.2f * S);

	// ---- Firing preview: updates live while you drag ----
	TArray<EBRCardType> PreviewHand;
	for (int32 i : Order) PreviewHand.Add(Boat->Hand[i]);
	const FBRShotMods M = FBRCardLibrary::BuildShot(PreviewHand, Boat->Stats);
	auto Describe = [](const FBRPhaseEffects& P) -> FString
	{
		FString Out = FString::Printf(TEXT("Damage %.0f"), P.Damage);
		if (P.CritChance > 0.f)    Out += FString::Printf(TEXT("  |  Crit %.0f%% (x%.1f)"), P.CritChance * 100.f, P.CritMultiplier);
		if (P.ExplodeRadius > 0.f) Out += FString::Printf(TEXT("  |  Explosion radius %.0f"), P.ExplodeRadius);
		if (P.ChainJumps > 0)      Out += FString::Printf(TEXT("  |  Chain lightning x%d"), P.ChainJumps);
		return Out;
	};
	float PY = SY + SH + 18.f * S;
	const FLinearColor PCol(0.7f, 1.f, 0.8f);
	Txt(FString::Printf(TEXT("FIRING PREVIEW   Range %.0f  |  Fire rate %.1f/s"), M.Range, Boat->Stats.FireRate), CX0, PY, FLinearColor(1.f, 0.9f, 0.4f), 1.1f * S);
	PY += 28.f * S;
	if (M.bBoomerang)
	{
		Txt(TEXT("Way OUT:  ") + Describe(M.Out), CX0, PY, PCol, 1.0f * S);
		Txt(TEXT("Way BACK: ") + Describe(M.Back), CX0, PY + 26.f * S, PCol, 1.0f * S);
	}
	else
	{
		Txt(TEXT("Shot:  ") + Describe(M.Out), CX0, PY, PCol, 1.0f * S);
	}

	// ---- The held card follows the mouse, drawn last so it is on top ----
	if (DragIndex >= 0)
	{
		CardPos[DragIndex] = FVector2D(MouseX, MouseY) - DragOffset;
		const float Lift = 1.08f;
		const FVector2D P = CardPos[DragIndex] - FVector2D(CW, CH) * ((Lift - 1.f) * 0.5f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), P.X + 14.f * S, P.Y + 18.f * S, CW * Lift, CH * Lift); // shadow
		DrawCardFace(P.X, P.Y, CW * Lift, CH * Lift, FBRCardLibrary::Get(Boat->Hand[DragIndex]), S * Lift, true, false,
		             FString(), FLinearColor::White, false);
	}

	if (!GM->ShopMessage.IsEmpty())
	{
		TxtCentered(GM->ShopMessage, W * 0.5f, H - 50.f * S, FLinearColor(1.f, 1.f, 0.6f), 1.3f * S);
	}
}

void ABRHUD::DrawGameOver(ABRGameMode* GM, float S, float W, float H)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), 0.f, 0.f, W, H);
	TxtCentered(TEXT("YOU SANK!"), W * 0.5f, H * 0.28f, FLinearColor(1.f, 0.3f, 0.3f), 3.5f * S);
	TxtCentered(FString::Printf(TEXT("You reached round %d with %d coins"), GM->Round, GM->Coins), W * 0.5f, H * 0.42f, FLinearColor::White, 1.6f * S);

	const float BW = 360.f * S, BH = 60.f * S, BX = (W - BW) * 0.5f, BY = H * 0.55f;
	Panel(BX, BY, BW, BH, Hover(BX, BY, BW, BH) ? FLinearColor(0.2f, 0.65f, 0.25f) : FLinearColor(0.12f, 0.5f, 0.18f), FLinearColor::White, 2.f * S);
	TxtCentered(TEXT("TRY AGAIN  (R)"), BX + BW * 0.5f, BY + 16.f * S, FLinearColor::White, 1.4f * S);
	AddButton(BX, BY, BW, BH, EBRHudAction::Restart, 0);
}

// ---------------------------------------------------------------- clicks and dragging

bool ABRHUD::OverSellBar() const
{
	const float Total = ABRBoat::MaxCards * CardW + (ABRBoat::MaxCards - 1) * CardGap;
	return Hover(HandX, SellY, Total, SellH);
}

int32 ABRHUD::DropSlot(int32 NumCards) const
{
	if (MouseY < HandY - CardH * 0.5f || MouseY > SellY + SellH) return DragIndex; // dragged far away: snap back
	const float CardLeft = MouseX - DragOffset.X;
	return FMath::Clamp(FMath::RoundToInt((CardLeft - HandX) / (CardW + CardGap)), 0, NumCards - 1);
}

void ABRHUD::HandleClick(float X, float Y)
{
	ABRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABRGameMode>() : nullptr;
	if (!GM) return;

	// Picking up a card?
	if (GM->Phase == EBRPhase::Shop)
	{
		for (int32 i = 0; i < CardPos.Num(); ++i)
		{
			if (X >= CardPos[i].X && X <= CardPos[i].X + CardW && Y >= CardPos[i].Y - 8.f && Y <= CardPos[i].Y + CardH)
			{
				DragIndex = i;
				DragOffset = FVector2D(X, Y) - CardPos[i];
				return;
			}
		}
	}

	for (const FBRHudButton& B : Buttons)
	{
		if (X < B.X || X > B.X + B.W || Y < B.Y || Y > B.Y + B.H) continue;
		switch (B.Action)
		{
		case EBRHudAction::Buy:       GM->BuyOffer(B.Index); break;
		case EBRHudAction::Reroll:    GM->RerollShop(); break;
		case EBRHudAction::NextRound: GM->StartNextRound(); break;
		case EBRHudAction::Restart:   GM->RestartRun(); break;
		}
		return;
	}
}

void ABRHUD::HandleRelease(float X, float Y)
{
	if (DragIndex < 0) return;
	const int32 From = DragIndex;
	ABRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABRGameMode>() : nullptr;
	if (GM && CardPos.IsValidIndex(From))
	{
		MouseX = X; MouseY = Y;
		if (OverSellBar())
		{
			GM->SellCard(From);
			CardPos.RemoveAt(From);
		}
		else
		{
			const int32 To = DropSlot(CardPos.Num());
			GM->MoveHandCard(From, To);
			const FVector2D Held = CardPos[From]; // keep it where you let go, so it glides into the slot
			CardPos.RemoveAt(From);
			CardPos.Insert(Held, To);
		}
	}
	DragIndex = -1;
}
