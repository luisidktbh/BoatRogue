// BRHUD.cpp
#include "BRHUD.h"
#include "BRGameMode.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "EngineUtils.h"
#include "BRCardLibrary.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "Engine/Engine.h"
#include "CanvasTypes.h"
#include "Math/TranslationMatrix.h"
#include "Math/RotationMatrix.h"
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

	if (GM->Phase != LastPhase)
	{
		DragIndex = -1;
		CardPos.Reset();
		bHandUp = false;
		HandRaise = 0.f;
		LastPhase = GM->Phase;
	}

	const float Night = (GM->Phase == EBRPhase::Playing && !GM->bNightSight) ? GM->GetNight() : 0.f;
	if (Night > 0.f) DrawNight(Boat, Night, W, H); // first, so the HUD stays readable on top

	DrawPlayingHud(GM, Boat, S, W, H);
	if (GM->Phase == EBRPhase::Shop) DrawShop(GM, Boat, S, W, H);
	else if (GM->Phase == EBRPhase::GameOver) DrawGameOver(GM, S, W, H);

	if (GM->Phase == EBRPhase::Playing && Night < 0.5f) DrawEnemyArrow(GM, Boat, S, W, H);
	if (GM->Phase != EBRPhase::GameOver) DrawHeldCard(Boat, S);
}

// ---------------------------------------------------------------- night

// Paints black over the screen except a soft-edged circle around the boat.
// It is a screen effect only: nothing in the world changes.
void ABRHUD::DrawNight(ABRBoat* Boat, float Night, float W, float H)
{
	const int32 Segments = 72;
	const int32 Rings = 5;
	const float Size[Rings]  = { 0.00f, 0.60f, 0.82f, 1.00f, 1.00f };  // part of the circle radius
	const float Alpha[Rings] = { 0.00f, 0.05f, 0.65f, 1.00f, 1.00f };  // how dark

	const FVector ScreenMe = Canvas->Project(Boat->GetActorLocation());
	const FVector2D Middle(ScreenMe.X, ScreenMe.Y);

	auto Point = [&](int32 Ring, int32 Seg)
	{
		const float Angle = 2.f * PI * float(Seg) / float(Segments);
		float Radius = Boat->NightCircleSize * H * Size[Ring];
		if (Ring == Rings - 1) Radius = 2.f * (W + H); // out past the screen edge
		return Middle + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
	};

	TArray<FCanvasUVTri> Triangles;
	auto Add = [&](const FVector2D& A, float AlphaA, const FVector2D& B, float AlphaB, const FVector2D& C, float AlphaC)
	{
		FCanvasUVTri Tri;
		Tri.V0_Pos = A; Tri.V1_Pos = B; Tri.V2_Pos = C;
		Tri.V0_UV = Tri.V1_UV = Tri.V2_UV = FVector2D::ZeroVector;
		Tri.V0_Color = FLinearColor(0.f, 0.f, 0.02f, AlphaA * Night);
		Tri.V1_Color = FLinearColor(0.f, 0.f, 0.02f, AlphaB * Night);
		Tri.V2_Color = FLinearColor(0.f, 0.f, 0.02f, AlphaC * Night);
		Triangles.Add(Tri);
	};

	for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
	{
		for (int32 Seg = 0; Seg < Segments; ++Seg)
		{
			const FVector2D A = Point(Ring, Seg), B = Point(Ring, Seg + 1);
			const FVector2D C = Point(Ring + 1, Seg), D = Point(Ring + 1, Seg + 1);
			Add(A, Alpha[Ring], C, Alpha[Ring + 1], D, Alpha[Ring + 1]);
			Add(A, Alpha[Ring], D, Alpha[Ring + 1], B, Alpha[Ring]);
		}
	}

	FCanvasTriangleItem Item(Triangles, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

// ---------------------------------------------------------------- off-screen enemy arrow

namespace
{
	// Makes a 64x64 picture of a red arrow pointing right, with a dark outline
	UTexture2D* MakeArrowImage()
	{
		const int32 N = 64;
		UTexture2D* Image = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		if (!Image || !Image->GetPlatformData() || Image->GetPlatformData()->Mips.Num() == 0) return nullptr;

		TArray<FColor> Pixels;
		Pixels.Init(FColor(200, 20, 20, 0), N * N);
		auto InArrow = [](float X, float Y, float Grow)
		{
			const float V = FMath::Abs(Y - 32.f);
			const bool bShaft = X > 6.f - Grow && X < 34.f && V < 9.f + Grow;
			const bool bHead = X > 30.f - Grow && V < (58.f - X) * 0.85f + Grow * 1.3f;
			return bShaft || bHead;
		};
		for (int32 Y = 0; Y < N; ++Y)
		{
			for (int32 X = 0; X < N; ++X)
			{
				if (InArrow(X + 0.5f, Y + 0.5f, 0.f))      Pixels[Y * N + X] = FColor(235, 30, 30, 255);
				else if (InArrow(X + 0.5f, Y + 0.5f, 3.f)) Pixels[Y * N + X] = FColor(50, 0, 0, 255);
			}
		}

		FTexture2DMipMap& Mip = Image->GetPlatformData()->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Image->UpdateResource();
		return Image;
	}
}

void ABRHUD::DrawEnemyArrow(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	// Closest enemy
	const FVector Me = Boat->GetActorLocation();
	const ABREnemy* Closest = nullptr;
	double Best = TNumericLimits<double>::Max();
	for (TActorIterator<ABREnemy> It(GetWorld()); It; ++It)
	{
		if (It->IsAlly()) continue;
		const double D = FVector::DistSquared2D(Me, It->GetActorLocation());
		if (D < Best) { Best = D; Closest = *It; }
	}
	if (!Closest) return;

	// Already visible? Then no arrow. (Z <= 0 means it is behind the camera.)
	const FVector Target = Closest->GetActorLocation();
	const FVector OnScreen = Canvas->Project(Target);
	if (OnScreen.Z > 0.0 && OnScreen.X >= 0.0 && OnScreen.X <= W && OnScreen.Y >= 0.0 && OnScreen.Y <= H) return;

	// Direction on screen, measured with a point just beside the boat so it also works behind the camera
	const FVector A = Canvas->Project(Me);
	const FVector B = Canvas->Project(Me + (Target - Me).GetSafeNormal2D() * 150.0);
	const FVector2D Dir = FVector2D(B.X - A.X, B.Y - A.Y).GetSafeNormal();
	if (Dir.IsNearlyZero()) return;

	// Walk from the boat in that direction until we reach the edge of the screen
	const float Margin = 48.f * S;
	const double StartX = FMath::Clamp<double>(A.X, Margin, W - Margin);
	const double StartY = FMath::Clamp<double>(A.Y, Margin, H - Margin);
	double T = 1000000.0;
	if (Dir.X > 0.0001)  T = FMath::Min(T, (W - Margin - StartX) / Dir.X);
	if (Dir.X < -0.0001) T = FMath::Min(T, (Margin - StartX) / Dir.X);
	if (Dir.Y > 0.0001)  T = FMath::Min(T, (H - Margin - StartY) / Dir.Y);
	if (Dir.Y < -0.0001) T = FMath::Min(T, (Margin - StartY) / Dir.Y);

	UTexture2D* Image = GM->EnemyArrowImage.Get();
	if (!Image)
	{
		if (!DefaultArrow) DefaultArrow = MakeArrowImage();
		Image = DefaultArrow.Get();
	}
	if (!Image) return;

	const float Size = 64.f * S;
	const float Angle = float(FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)));
	DrawTexture(Image, float(StartX + Dir.X * T) - Size * 0.5f, float(StartY + Dir.Y * T) - Size * 0.5f, Size, Size,
	            0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent, 1.f, false, Angle, FVector2D(0.5, 0.5));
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
	Txt(GM->TrashLeft > 0 ? FString::Printf(TEXT("Trash left: %d"), GM->TrashLeft) : FString(TEXT("Trash left: 0 (back next round)")),
	    BX, BY + 148.f * S, GM->TrashLeft > 0 ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f), 1.1f * S);
	Txt(FString::Printf(TEXT("Seed %d"), GM->RunSeed), BX, BY + 176.f * S, FLinearColor(0.6f, 0.6f, 0.6f), 0.9f * S);

	// Time of day, chakras and what's active
	float LineY = BY + 204.f * S;
	auto Status = [&](const FString& Text, const FLinearColor& Color) { Txt(Text, BX, LineY, Color, 1.1f * S); LineY += 28.f * S; };
	Status(GM->GetNight() > 0.5f ? TEXT("NIGHT") : TEXT("DAY"), FLinearColor(0.6f, 0.8f, 1.f));
	for (int32 i = 0; i < Boat->Chakras.Num(); ++i)
	{
		Status(FString::Printf(TEXT("[%d] %s"), i + 1, *FBRCardLibrary::ChakraDef(Boat->Chakras[i]).Name), FLinearColor(0.85f, 0.6f, 1.f));
	}
	if (Boat->ShieldTimer > 0.f) Status(FString::Printf(TEXT("IMMUNE %.0fs"), Boat->ShieldTimer), FLinearColor(1.f, 0.9f, 0.3f));
	if (Boat->bCharmArmed)       Status(TEXT("Next attacker joins you"), FLinearColor(0.4f, 1.f, 0.5f));
	if (GM->bNightSight)         Status(TEXT("Third Eye open"), FLinearColor(0.85f, 0.6f, 1.f));

	if (GM->Phase == EBRPhase::Playing)
	{
		TxtCentered(TEXT("WASD sail   |   Mouse aim   |   Hold LEFT CLICK to shoot   |   1 / 2 use chakras   |   Shoot the trash for coins!"),
		            W * 0.5f, 14.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.0f * S);
	}

	// Card hand (read left -> right: that is the order your shot is built in). Drag to reorder.
	if (GM->Phase == EBRPhase::Playing)
	{
		const float CW = 150.f * S, CH = 84.f * S, Gap = 12.f * S;
		const float Total = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * Gap;
		HandX = (W - Total) * 0.5f;
		CardW = CW; CardH = CH; CardGap = Gap;
		UpdateHandRaise(H - CH - 16.f * S, H - 34.f * S, Total, S); // tucked away until you hover it
		SellY = HandY + CH; SellH = 60.f * S; // no selling mid-round; this is just the drop margin
		TxtCentered(TEXT("YOUR CARDS (drag to reorder)"), W * 0.5f, HandY - 26.f * S, FLinearColor(1.f, 1.f, 1.f, 0.8f), 1.0f * S);
		DrawHand(GM, Boat, S);
	}
}

void ABRHUD::DrawShop(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.80f), 0.f, 0.f, W, H);
	S = FMath::Min(S, W / 1720.f); // shrink on narrow screens so everything still fits
	const float Mid = H * 0.5f - 323.f * S; // puts the whole shop setup in the middle of the screen
	TxtCentered(TEXT("ITEM SHOP"), W * 0.5f, Mid + 16.f * S, FLinearColor(1.f, 0.85f, 0.2f), 2.2f * S);
	TxtCentered(FString::Printf(TEXT("Coins: %d"), GM->Coins), W * 0.5f, Mid + 64.f * S, FLinearColor(1.f, 0.8f, 0.1f), 1.5f * S);

	//  [ NEXT ROUND ] [        CARDS        ]   [ firing ]
	//  [   REROLL   ] [                     ]   [ preview]
	//  [  CHAKRAS  ] [       UPGRADES       ]   [        ]
	const float X0 = (W - 1690.f * S) * 0.5f;
	const float TopY = Mid + 105.f * S, TopH = 250.f * S;
	const float BotY = Mid + 365.f * S, BotH = 265.f * S;
	const float OW = 230.f * S, OH = 230.f * S, OGap = 16.f * S;
	const FLinearColor Box(0.08f, 0.09f, 0.12f, 0.95f), Edge(1.f, 1.f, 1.f, 0.25f);

	// ---- Buttons (top left) ----
	auto Button = [&](float Y, const FString& Text, const FLinearColor& Idle, const FLinearColor& Over, EBRHudAction Action)
	{
		const float BW = 220.f * S, BH = 120.f * S;
		Panel(X0, Y, BW, BH, Hover(X0, Y, BW, BH) ? Over : Idle, FLinearColor::White, 2.f * S);
		TxtCentered(Text, X0 + BW * 0.5f, Y + BH * 0.5f - 12.f * S, FLinearColor::White, 1.3f * S);
		AddButton(X0, Y, BW, BH, Action, 0);
	};
	Button(TopY, TEXT("NEXT ROUND"), FLinearColor(0.12f, 0.5f, 0.18f), FLinearColor(0.2f, 0.65f, 0.25f), EBRHudAction::NextRound);
	Button(TopY + 130.f * S, FString::Printf(TEXT("REROLL  (%d)"), GM->RerollCost),
	       FLinearColor(0.2f, 0.2f, 0.35f), FLinearColor(0.3f, 0.3f, 0.5f), EBRHudAction::Reroll);

	// ---- Boxes ----
	const float CardsX = X0 + 230.f * S, ChakraW = 400.f * S, UpX = X0 + 410.f * S;
	Panel(CardsX, TopY, 760.f * S, TopH, Box, Edge, 2.f * S);
	Panel(X0, BotY, ChakraW, BotH, Box, Edge, 2.f * S);
	Panel(UpX, BotY, 580.f * S, BotH, Box, Edge, 2.f * S);
	Txt(FString::Printf(TEXT("CHAKRAS   (holding %d / %d)"), Boat->Chakras.Num(), ABRBoat::MaxChakras),
	    X0 + 10.f * S, BotY + 6.f * S, FLinearColor(0.85f, 0.6f, 1.f), 1.0f * S);
	Txt(TEXT("UPGRADES"), UpX + 10.f * S, BotY + 6.f * S, FLinearColor(0.5f, 0.9f, 0.6f), 1.0f * S);

	// ---- Offers: cards on top, chakra bottom left, upgrades bottom right ----
	int32 NumCards = 0, NumChakras = 0, NumUpgrades = 0;
	for (int32 i = 0; i < GM->Offers.Num(); ++i)
	{
		const FBRShopOffer& O = GM->Offers[i];
		float X, Y;
		if (O.bIsCard)        { X = CardsX + 19.f * S + NumCards++ * (OW + OGap); Y = TopY + 10.f * S; }
		else if (O.bIsChakra) { X = X0 + 85.f * S + NumChakras++ * (OW + OGap);   Y = BotY + 28.f * S; }
		else                  { X = UpX + 52.f * S + NumUpgrades++ * (OW + OGap); Y = BotY + 28.f * S; }

		const bool bHover = Hover(X, Y, OW, OH) && !O.bSold;
		const bool bAfford = GM->Coins >= O.Cost;
		DrawCardFace(X, Y, OW, OH, O.Def, S, false, bHover,
		             FString::Printf(TEXT("Cost: %d"), O.Cost),
		             bAfford ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(0.9f, 0.3f, 0.3f), O.bSold);
		AddButton(X, Y, OW, OH, EBRHudAction::Buy, i);
	}

	// ---- Firing preview (right side): updates live while you drag ----
	TArray<EBRCardType> PreviewHand;
	for (int32 i : HandOrder(Boat, true)) PreviewHand.Add(Boat->Hand[i]);
	const FBRShotMods M = FBRCardLibrary::BuildShot(PreviewHand, Boat->Stats);

	const float PX = X0 + 1000.f * S;
	float PY = TopY + 10.f * S;
	Panel(PX, TopY, 690.f * S, BotY + BotH - TopY, Box, Edge, 2.f * S);
	auto Line = [&](const FString& Text, const FLinearColor& Color) { Txt(Text, PX + 14.f * S, PY, Color, 1.0f * S); PY += 25.f * S; };

	auto Section = [&](const TCHAR* Title, const FBRPhaseEffects& P)
	{
		TArray<FString> Parts;
		Parts.Add(FString::Printf(TEXT("Damage %.0f"), P.Damage));
		if (P.CritChance > 0.f)    Parts.Add(FString::Printf(TEXT("Crit %.0f%% (x%.1f)"), P.CritChance * 100.f, P.CritMultiplier));
		if (P.ExplodeRadius > 0.f) Parts.Add(FString::Printf(TEXT("Explosion %.0f"), P.BaseDamage * 0.6f * P.ExplodeMult));
		if (P.ChainJumps > 0)      Parts.Add(FString::Printf(TEXT("Lightning %.0f x%d"), P.BaseDamage * 0.5f * P.ChainMult, P.ChainJumps));
		if (P.ExplodeRadius > 0.f && P.ChainJumps > 0) Parts.Add(TEXT("Both chain"));

		Line(Title, FLinearColor::White);
		FString Row;
		for (const FString& Part : Parts)
		{
			if (!Row.IsEmpty() && Row.Len() + Part.Len() > 50) { Line(TEXT("   ") + Row, FLinearColor(0.7f, 1.f, 0.8f)); Row.Reset(); }
			Row += (Row.IsEmpty() ? TEXT("") : TEXT("  |  ")) + Part;
		}
		Line(TEXT("   ") + Row, FLinearColor(0.7f, 1.f, 0.8f));
	};

	const float Rate = M.bFlame ? Boat->Stats.FireRate / (0.7f * 2.5f) : Boat->Stats.FireRate * M.FireRateMult;
	Line(TEXT("FIRING PREVIEW"), FLinearColor(1.f, 0.9f, 0.4f));
	Line(FString::Printf(TEXT("Range %.0f  |  %s %.1f/s"), M.Range, M.bFlame ? TEXT("Flame ticks") : TEXT("Fire rate"), Rate), FLinearColor(1.f, 0.9f, 0.4f));
	PY += 8.f * S;

	Section(M.bBoomerang ? TEXT("Way OUT") : (M.bFlame ? TEXT("Flame") : TEXT("Shot")), M.Out);
	if (M.bTornado || M.bCannon) Section(TEXT("Extra hits"), M.OutRepeat);
	if (M.bBoomerang)
	{
		Section(TEXT("Way BACK"), M.Back);
		if (M.bTornado || M.bCannon) Section(TEXT("Extra hits on the way back"), M.BackRepeat);
	}
	if (M.bMultishot) Section(TEXT("Each side shot"), FBRCardLibrary::BuildSideShot(PreviewHand, Boat->Stats).Out);

	if (!GM->ShopMessage.IsEmpty())
	{
		TxtCentered(GM->ShopMessage, W * 0.5f, Mid + 645.f * S, FLinearColor(1.f, 1.f, 0.6f), 1.3f * S);
	}

	// ---- Hand (drag to reorder, drag onto the bar to sell) ----
	const float CW = 230.f * S, CH = 210.f * S, CGap = 16.f * S;
	const float CTotal = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * CGap;
	const float CX0 = (W - CTotal) * 0.5f;
	const float SH = 52.f * S;
	HandX = CX0; CardW = CW; CardH = CH; CardGap = CGap; SellH = SH;
	UpdateHandRaise(H - CH - SH - 24.f * S, H - 46.f * S, CTotal, S);
	const float SY = HandY + CH + 12.f * S;
	SellY = SY;
	if (HandRaise > 0.01f) // backing panel so the shop underneath doesn't show through
	{
		Panel(CX0 - 16.f * S, HandY - 40.f * S, CTotal + 32.f * S, H - HandY + 40.f * S,
		      FLinearColor(0.03f, 0.04f, 0.07f, 0.97f), FLinearColor(1.f, 1.f, 1.f, 0.25f), 2.f * S);
	}
	TxtCentered(TEXT("YOUR HAND - order matters! Hold a card to drag it."),
	            W * 0.5f, HandY - 30.f * S, FLinearColor(0.9f, 0.9f, 0.9f), 1.1f * S);
	DrawHand(GM, Boat, S);
	const bool bSelling = DragIndex >= 0 && OverSellBar();

	// ---- Sell bar ----
	const FLinearColor SellFill = bSelling ? FLinearColor(0.8f, 0.2f, 0.2f)
	                            : (DragIndex >= 0 ? FLinearColor(0.45f, 0.1f, 0.1f) : FLinearColor(0.2f, 0.06f, 0.06f));
	Panel(CX0, SY, CTotal, SH, SellFill, bSelling ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.35f), 2.f * S);
	const FString SellText = DragIndex >= 0
		? FString::Printf(TEXT("DROP HERE TO SELL  (+%d coins)"), GM->GetSellValue(Boat->Hand[DragIndex]))
		: FString(TEXT("Drag a card here to sell it for half price"));
	TxtCentered(SellText, W * 0.5f, SY + 14.f * S, FLinearColor::White, 1.2f * S);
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

// ---------------------------------------------------------------- the hand

void ABRHUD::DrawHandCard(float X, float Y, EBRCardType Card, int32 Slot, float S, bool bShop, bool bHover, bool bHeld)
{
	const FBRCardDef& D = FBRCardLibrary::Get(Card);
	const float Lift = bHeld ? 1.08f : 1.f;
	const float W = CardW * Lift, H = CardH * Lift;
	const FString Footer = Slot >= 0 ? FString::Printf(TEXT("Slot %d"), Slot + 1) : FString();

	if (bShop)
	{
		DrawCardFace(X, Y, W, H, D, S * Lift, bHeld, bHover, Footer, FLinearColor(0.6f, 0.9f, 1.f), false);
	}
	else // small card used during a round
	{
		const FLinearColor Border = bHeld ? FLinearColor(1.f, 0.9f, 0.2f) : (bHover ? FLinearColor::White : FLinearColor::Black);
		Panel(X, Y, W, H, D.Color * 0.6f, Border, 3.f * S);
		Txt(D.Name, X + 8.f * S, Y + 10.f * S, FLinearColor::White, 1.1f * S * Lift);
		if (!Footer.IsEmpty()) Txt(Footer, X + 8.f * S, Y + H - 28.f * S, FLinearColor(1.f, 1.f, 1.f, 0.7f), 0.9f * S);
	}
}

// The order the hand WOULD have if you let go right now
TArray<int32> ABRHUD::HandOrder(ABRBoat* Boat, bool bShop) const
{
	const int32 N = Boat->Hand.Num();
	const bool bDragging = DragIndex >= 0 && DragIndex < N;
	TArray<int32> Order;
	for (int32 i = 0; i < N; ++i) { if (i != DragIndex) Order.Add(i); }
	if (bDragging && !(bShop && OverSellBar())) Order.Insert(DragIndex, DropSlot(N));
	return Order;
}

// Slides the hand up when the mouse is over it (and not already holding the left button), down otherwise
void ABRHUD::UpdateHandRaise(float RaisedY, float PeekY, float Total, float S)
{
	const float Top = bHandUp ? RaisedY - 40.f * S : PeekY;
	const bool bOver = MouseX >= HandX - 20.f * S && MouseX <= HandX + Total + 20.f * S && MouseY >= Top;
	const bool bHolding = PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton);

	if (DragIndex >= 0)  bHandUp = true;
	else if (!bHolding)  bHandUp = bOver;
	else                 bHandUp = bHandUp && bOver; // shooting over it doesn't pull it up

	HandRaise = FMath::FInterpTo(HandRaise, bHandUp ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 14.f);
	HandY = FMath::Lerp(PeekY, RaisedY, HandRaise);
}

TArray<int32> ABRHUD::DrawHand(ABRGameMode* GM, ABRBoat* Boat, float S)
{
	const bool bShop = GM->Phase == EBRPhase::Shop;
	const int32 N = Boat->Hand.Num();
	if (DragIndex >= N) DragIndex = -1;

	auto SlotPos = [this](int32 SlotIdx) { return FVector2D(HandX + SlotIdx * (CardW + CardGap), HandY); };
	while (CardPos.Num() < N) CardPos.Add(SlotPos(CardPos.Num()));
	if (CardPos.Num() > N) CardPos.SetNum(N);

	// Empty slots
	for (int32 i = N; i < ABRBoat::MaxCards; ++i)
	{
		const FVector2D P = SlotPos(i);
		Panel(P.X, P.Y, CardW, CardH, FLinearColor(0.f, 0.f, 0.f, 0.35f), FLinearColor(1.f, 1.f, 1.f, 0.15f), 2.f * S);
	}

	const TArray<int32> Order = HandOrder(Boat, bShop);

	// Cards at rest glide toward their slot
	const float Dt = GetWorld()->GetDeltaSeconds();
	for (int32 Place = 0; Place < Order.Num(); ++Place)
	{
		const int32 i = Order[Place];
		if (i == DragIndex) continue;
		CardPos[i] = FMath::Vector2DInterpTo(CardPos[i], SlotPos(Place), Dt, 18.f);
		const bool bOver = DragIndex < 0 && Hover(CardPos[i].X, CardPos[i].Y, CardW, CardH);
		DrawHandCard(CardPos[i].X, CardPos[i].Y - (bOver ? 8.f * S : 0.f), Boat->Hand[i], Place, S, bShop, bOver, false);
	}
	return Order;
}

void ABRHUD::DrawHeldCard(ABRBoat* Boat, float S)
{
	if (DragIndex < 0 || !Boat->Hand.IsValidIndex(DragIndex) || !CardPos.IsValidIndex(DragIndex) || !Canvas || !Canvas->Canvas) return;

	const float Dt = FMath::Max(GetWorld()->GetDeltaSeconds(), 0.001f);

	// Trail slightly behind the mouse, and lean into the direction of movement
	HeldPos = FMath::Vector2DInterpTo(HeldPos, FVector2D(MouseX, MouseY) - DragOffset, Dt, 28.f);
	const float Speed = (MouseX - LastMouseX) / Dt; // pixels per second, sideways
	LastMouseX = MouseX;
	HeldTilt = FMath::FInterpTo(HeldTilt, FMath::Clamp(Speed * 0.012f, -25.f, 25.f), Dt, 10.f);
	CardPos[DragIndex] = HeldPos;

	// Rotate the whole card (art and text) around its middle
	const FVector Middle(HeldPos.X + CardW * 0.5f, HeldPos.Y + CardH * 0.5f, 0.0);
	Canvas->Canvas->PushRelativeTransform(FTranslationMatrix(-Middle) * FRotationMatrix(FRotator(0.f, HeldTilt, 0.f)) * FTranslationMatrix(Middle));

	const FVector2D P = HeldPos - FVector2D(CardW, CardH) * 0.04f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), P.X + 14.f * S, P.Y + 18.f * S, CardW * 1.08f, CardH * 1.08f); // shadow
	const bool bShop = CardH > 120.f * S;
	DrawHandCard(P.X, P.Y, Boat->Hand[DragIndex], -1, S, bShop, false, true);

	Canvas->Canvas->PopTransform();
}

bool ABRHUD::IsUsingCards() const
{
	if (DragIndex >= 0) return true;
	float X = 0.f, Y = 0.f;
	if (!bHandUp || !PlayerOwner || !PlayerOwner->GetMousePosition(X, Y)) return false;
	for (const FVector2D& P : CardPos)
	{
		if (X >= P.X && X <= P.X + CardW && Y >= P.Y - 8.f && Y <= P.Y + CardH) return true;
	}
	return false;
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
	if (GM->Phase != EBRPhase::GameOver)
	{
		for (int32 i = 0; i < CardPos.Num(); ++i)
		{
			if (X >= CardPos[i].X && X <= CardPos[i].X + CardW && Y >= CardPos[i].Y - 8.f && Y <= CardPos[i].Y + CardH)
			{
				DragIndex = i;
				DragOffset = FVector2D(X, Y) - CardPos[i];
				HeldPos = CardPos[i];
				HeldTilt = 0.f;
				LastMouseX = X;
				return;
			}
		}
	}

	const float HandTotal = ABRBoat::MaxCards * CardW + (ABRBoat::MaxCards - 1) * CardGap;
	if (GM->Phase == EBRPhase::Shop && bHandUp && X >= HandX - 16.f && X <= HandX + HandTotal + 16.f && Y >= HandY - 40.f) return;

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
		if (GM->Phase == EBRPhase::Shop && OverSellBar())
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
