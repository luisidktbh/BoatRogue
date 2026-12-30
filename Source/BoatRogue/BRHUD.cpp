// BRHUD.cpp
#include "BRHUD.h"
#include "BRGameMode.h"
#include "BRBoat.h"
#include "BREnemy.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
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
#include "Math/ScaleMatrix.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// ---------------------------------------------------------------- helpers

void ABRHUD::LoadPixelFont()
{
	if (bFontLoaded) return;
	bFontLoaded = true;

	for (const TCHAR* Name : { TEXT("m6x11_Font"), TEXT("m6x11"), TEXT("m6x11plus_Font"), TEXT("m6x11plus") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Fonts/%s.%s"), Name, Name);
		PixelFont = LoadObject<UFont>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (PixelFont) break;
	}
	if (!PixelFont) return;

	float TW = 0.f, Normal = 0.f, Mine = 0.f;
	GetTextSize(TEXT("Ag"), TW, Normal, GEngine->GetMediumFont(), 1.f);
	GetTextSize(TEXT("Ag"), TW, Mine, PixelFont, 1.f);
	if (Normal > 0.f && Mine > 0.f) PixelFontFix = Normal / Mine;
}

UFont* ABRHUD::TextFont(float& Scale) const
{
	if (!PixelFont) return GEngine->GetMediumFont();
	Scale *= PixelFontFix;
	return PixelFont;
}

void ABRHUD::Txt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
	UFont* Font = TextFont(Scale);
	DrawText(Text, Color, X, Y, Font, Scale);
}

void ABRHUD::TxtCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale)
{
	float TW = 0.f, TH = 0.f;
	float Sized = Scale;
	UFont* Font = TextFont(Sized);
	GetTextSize(Text, TW, TH, Font, Sized);
	Txt(Text, CenterX - TW * 0.5f, Y, Color, Scale);
}

TArray<FString> ABRHUD::WrapText(const FString& Text, float MaxWidth, float Scale)
{
	float Sized = Scale;
	UFont* Font = TextFont(Sized);
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	for (const FString& Word : Words)
	{
		if (Lines.Num() > 0)
		{
			const FString Longer = Lines.Last() + TEXT(" ") + Word;
			float TW = 0.f, TH = 0.f;
			GetTextSize(Longer, TW, TH, Font, Sized);
			if (TW <= MaxWidth) { Lines.Last() = Longer; continue; }
		}
		Lines.Add(Word);
	}
	return Lines;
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
	// Name on a coloured band (two lines if it is long)
	const TArray<FString> NameLines = WrapText(Def.Name, W - 16.f * S, 1.2f * S);
	const float Band = FMath::Max(46.f * S, (NameLines.Num() * 22.f + 16.f) * S);
	DrawRect(Def.Color, X, Y, W, Band);
	for (int32 i = 0; i < NameLines.Num(); ++i)
	{
		TxtCentered(NameLines[i], X + W * 0.5f, Y + (10.f + i * 22.f) * S, FLinearColor::White, 1.2f * S);
	}

	// Description: re-wrapped to the card's width, and made smaller until it fits
	TArray<FString> Parts;
	const bool bHeading = Def.Lines.Num() > 0 && (Def.Lines[0].StartsWith(TEXT("UPGRADE")) || Def.Lines[0].StartsWith(TEXT("SINGLE USE")));
	for (int32 i = 0; i < Def.Lines.Num(); ++i)
	{
		if (i == 0 || (i == 1 && bHeading)) Parts.Add(Def.Lines[i]); // "UPGRADE" / "SINGLE USE" keeps its own line
		else Parts.Last() += TEXT(" ") + Def.Lines[i];
	}
	const float Room = H - Band - 14.f * S - (Footer.IsEmpty() ? 8.f : 38.f) * S;
	TArray<FString> Body;
	float Size = 0.95f;
	for (;; Size -= 0.05f)
	{
		Body.Reset();
		for (const FString& Part : Parts) Body.Append(WrapText(Part, W - 16.f * S, Size * S));
		if (Body.Num() * Size * 23.f * S <= Room || Size <= 0.6f) break;
	}
	float LineY = Y + Band + 10.f * S;
	for (const FString& Line : Body)
	{
		Txt(Line, X + 8.f * S, LineY, FLinearColor(0.9f, 0.9f, 0.9f), Size * S);
		LineY += Size * 23.f * S;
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
	ScreenCanvas = Canvas;
	LoadPixelFont();

	const float Pixel = FMath::Clamp(Boat->UIPixelSize, 1.f, 8.f);
	if (Pixel < 1.01f)
	{
		DrawEverything(GM, Boat, W, H);
		return;
	}

	// 1. A small transparent image, Pixel times smaller than the screen
	const int32 SmallW = FMath::Max(1, FMath::CeilToInt(W / Pixel));
	const int32 SmallH = FMath::Max(1, FMath::CeilToInt(H / Pixel));
	if (!PixelImage || PixelImage->SizeX != SmallW || PixelImage->SizeY != SmallH)
	{
		PixelImage = NewObject<UTextureRenderTarget2D>(this);
		PixelImage->RenderTargetFormat = RTF_RGBA8;
		PixelImage->ClearColor = FLinearColor::Transparent;
		PixelImage->Filter = TF_Nearest; // hard pixel edges when scaled back up
		PixelImage->InitAutoFormat(SmallW, SmallH);
		PixelImage->UpdateResourceImmediate(true);
	}
	UKismetRenderingLibrary::ClearRenderTarget2D(this, PixelImage, FLinearColor::Transparent);

	// 2. Draw the HUD into it, shrunk
	UCanvas* Small = nullptr;
	FVector2D SmallSize;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, PixelImage, Small, SmallSize, Context);
	if (Small && Small->Canvas)
	{
		Canvas = Small; // DrawRect, DrawText and DrawTexture now go into the small image
		Small->Canvas->PushRelativeTransform(FScaleMatrix(1.f / Pixel));
		DrawEverything(GM, Boat, W, H);
		Small->Canvas->PopTransform();
		Canvas = ScreenCanvas;
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);

	// 3. Stretch it over the screen
	if (PixelImage->GetResource())
	{
		FCanvasTileItem Tile(FVector2D::ZeroVector, PixelImage->GetResource(), FVector2D(SmallW * Pixel, SmallH * Pixel), FLinearColor::White);
		Tile.BlendMode = SE_BLEND_AlphaComposite;
		Canvas->DrawItem(Tile);
	}
}

void ABRHUD::DrawEverything(ABRGameMode* GM, ABRBoat* Boat, float W, float H)
{
	const float S = FMath::Max(0.5f, H / 1080.f); // everything scales with screen height

	if (GM->Phase != LastPhase)
	{
		DragIndex = -1;
		CardPos.Reset();
		bHandUp = false;
		HandRaise = 0.f;
		bStatsOut = false;
		StatsSlide = 0.f;
		LastPhase = GM->Phase;
	}

	const float Night = (GM->Phase == EBRPhase::Playing && !GM->bNightSight) ? GM->GetNight() : 0.f;
	if (Night > 0.f) DrawNight(Boat, Night, W, H); // first, so the HUD stays readable on top

	DrawPlayingHud(GM, Boat, S, W, H);
	if (GM->Phase == EBRPhase::Shop) DrawShop(GM, Boat, S, W, H);
	else if (GM->Phase == EBRPhase::GameOver) DrawGameOver(GM, S, W, H);

	if (GM->Phase == EBRPhase::Playing && Night < 0.5f) DrawEnemyArrow(GM, Boat, S, W, H);
	if (GM->Phase == EBRPhase::Playing) DrawUpgradeEffect(Boat, S);
	if (GM->Phase != EBRPhase::GameOver)
	{
		DrawStatsPanel(GM, Boat, S, W, H);
		DrawHeldCard(Boat, S);
	}
	if (bCheatMenu) DrawCheatMenu(GM, Boat, S, W, H); // on top of everything
	DrawReticle(GM, Boat, S);
}

// ---------------------------------------------------------------- night

// Paints black over the screen except a soft-edged circle around the boat.
// It is a screen effect only. The HUD is drawn after post processing, so it is built out of
// square blocks on the same grid as the pixelate material to look pixelated like the world.
void ABRHUD::DrawNight(ABRBoat* Boat, float Night, float W, float H)
{
	const int32 Rings = 4;
	const float Size[Rings]  = { 0.00f, 0.70f, 0.85f, 1.00f };  // part of the circle radius
	const float Alpha[Rings] = { 0.00f, 0.00f, 0.60f, 1.00f };  // how dark (fully clear in the middle)
	const int32 Shades = 32; // steps between clear and black

	const FVector ScreenMe = ScreenCanvas->Project(Boat->GetActorLocation());
	const FVector2D Middle(ScreenMe.X, ScreenMe.Y);
	const float Radius = FMath::Max(1.f, Boat->NightCircleSize * Boat->GetSightScale() * H);
	const float Pixel = FMath::Max(2.f, Boat->NightPixelSize);

	auto ShadeAt = [&](float X, float Y)
	{
		const float D = FVector2D::Distance(FVector2D(X, Y), Middle) / Radius;
		float A = 1.f;
		for (int32 i = 1; i < Rings; ++i)
		{
			if (D <= Size[i]) { A = FMath::Lerp(Alpha[i - 1], Alpha[i], (D - Size[i - 1]) / (Size[i] - Size[i - 1])); break; }
		}
		return FMath::RoundToInt(A * Shades);
	};

	TArray<FCanvasUVTri> Triangles;
	auto Block = [&](float X0, float Y0, float X1, float Y1, int32 Shade)
	{
		if (Shade <= 0) return;
		FCanvasUVTri Tri;
		Tri.V0_UV = Tri.V1_UV = Tri.V2_UV = FVector2D::ZeroVector;
		Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = FLinearColor(0.f, 0.f, 0.02f, Night * Shade / Shades);
		Tri.V0_Pos = FVector2D(X0, Y0); Tri.V1_Pos = FVector2D(X1, Y0); Tri.V2_Pos = FVector2D(X1, Y1);
		Triangles.Add(Tri);
		Tri.V1_Pos = FVector2D(X1, Y1); Tri.V2_Pos = FVector2D(X0, Y1);
		Triangles.Add(Tri);
	};

	// Row by row, joining neighbouring blocks of the same shade into one strip
	for (float Y = 0.f; Y < H; Y += Pixel)
	{
		float Start = 0.f;
		int32 Current = ShadeAt(Pixel * 0.5f, Y + Pixel * 0.5f);
		for (float X = Pixel; X < W; X += Pixel)
		{
			const int32 Shade = ShadeAt(X + Pixel * 0.5f, Y + Pixel * 0.5f);
			if (Shade != Current)
			{
				Block(Start, Y, X, Y + Pixel, Current);
				Start = X;
				Current = Shade;
			}
		}
		Block(Start, Y, W, Y + Pixel, Current);
	}

	if (Triangles.Num() == 0) return;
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
	const FVector OnScreen = ScreenCanvas->Project(Target);
	if (OnScreen.Z > 0.0 && OnScreen.X >= 0.0 && OnScreen.X <= W && OnScreen.Y >= 0.0 && OnScreen.Y <= H) return;

	// Direction on screen, measured with a point just beside the boat so it also works behind the camera
	const FVector A = ScreenCanvas->Project(Me);
	const FVector B = ScreenCanvas->Project(Me + (Target - Me).GetSafeNormal2D() * 150.0);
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
	const float Frac = FMath::Clamp(Boat->Health / FMath::Max(1.f, Boat->GetMaxHealth()), 0.f, 1.f);
	Panel(BX, BY, BW, BH, FLinearColor(0.15f, 0.02f, 0.02f), FLinearColor::Black, 3.f * S);
	DrawRect(FLinearColor(0.85f, 0.15f, 0.15f), BX, BY, BW * Frac, BH);
	Txt(FString::Printf(TEXT("HP %d / %d"), FMath::RoundToInt(Boat->Health), FMath::RoundToInt(Boat->GetMaxHealth())),
	    BX + 10.f * S, BY + 4.f * S, FLinearColor::White, 1.1f * S);

	Txt(FString::Printf(TEXT("ROUND %d"), GM->Round), BX, BY + 44.f * S, FLinearColor(1.f, 0.9f, 0.3f), 1.7f * S);
	Txt(GM->bCheatMoney ? FString(TEXT("COINS  INF")) : FString::Printf(TEXT("COINS  %d"), GM->Coins), BX, BY + 84.f * S, FLinearColor(1.f, 0.8f, 0.1f), 1.5f * S);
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
	if (Boat->Hand.Contains(EBRCardType::OilLamp))
	{
		const FLinearColor Amber(1.f, 0.75f, 0.3f);
		if (Boat->LampTimer > 0.f)                 Status(FString::Printf(TEXT("Oil lamp lit %.0fs"), Boat->LampTimer), Amber);
		else if (GM->Round < Boat->LampReadyRound) Status(FString::Printf(TEXT("Oil lamp ready in round %d"), Boat->LampReadyRound), Amber);
	}
	if (GM->bNightSight)         Status(TEXT("Third Eye open"), FLinearColor(0.85f, 0.6f, 1.f));

	if (GM->Phase == EBRPhase::Playing)
	{
		TxtCentered(TEXT("WASD sail   |   Mouse aim   |   Hold LEFT CLICK to shoot   |   1 / 2 use chakras   |   Shoot the trash for coins!"),
		            W * 0.5f, 14.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.0f * S);
	}

	// Card hand (read left -> right: that is the order your shot is built in). Drag to reorder.
	if (GM->Phase == EBRPhase::Playing)
	{
		const float CW = 96.f * S, CH = 128.f * S, Gap = 12.f * S; // tall, like Balatro jokers
		const float Total = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * Gap;
		HandX = (W - Total) * 0.5f;
		CardW = CW; CardH = CH; CardGap = Gap;
		UpdateHandRaise(H - CH - 16.f * S, H - 46.f * S, Total, S); // tucked away until you hover it
		SellY = HandY + CH; SellH = 60.f * S; // no selling mid-round; this is just the drop margin
		DrawDrawer(Total, S);
		TxtCentered(TEXT("YOUR CARDS (drag to reorder)"), W * 0.5f, HandY - 26.f * S, FLinearColor(1.f, 1.f, 1.f, 0.8f), 1.0f * S);
		DrawHand(GM, Boat, S);
	}
}

void ABRHUD::DrawShop(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.80f), 0.f, 0.f, W, H);
	S = FMath::Min(S, W / 1300.f); // shrink on narrow screens so everything still fits
	const float Mid = H * 0.5f - 323.f * S; // puts the whole shop setup in the middle of the screen
	TxtCentered(TEXT("ITEM SHOP"), W * 0.5f, Mid + 16.f * S, FLinearColor(1.f, 0.85f, 0.2f), 2.2f * S);
	TxtCentered(GM->bCheatMoney ? FString(TEXT("Coins: INF")) : FString::Printf(TEXT("Coins: %d"), GM->Coins), W * 0.5f, Mid + 64.f * S, FLinearColor(1.f, 0.8f, 0.1f), 1.5f * S);

	//  [ NEXT ROUND ] [        CARDS        ]
	//  [   REROLL   ] [                     ]
	//  [  CHAKRAS  ] [       UPGRADES       ]
	const float X0 = (W - 990.f * S) * 0.5f;
	const float TopY = Mid + 105.f * S, TopH = 250.f * S;
	const float BotY = Mid + 365.f * S, BotH = 265.f * S;
	const float OW = 172.f * S, OH = 230.f * S, OGap = 16.f * S;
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
	int32 AllCards = 0, AllChakras = 0, AllUpgrades = 0;
	for (const FBRShopOffer& O : GM->Offers) ++(O.bIsCard ? AllCards : O.bIsChakra ? AllChakras : AllUpgrades);
	auto Start = [&](float BoxX, float BoxW, int32 Count) { return BoxX + (BoxW - Count * OW - (Count - 1) * OGap) * 0.5f; };
	for (int32 i = 0; i < GM->Offers.Num(); ++i)
	{
		const FBRShopOffer& O = GM->Offers[i];
		float X, Y;
		if (O.bIsCard)        { X = Start(CardsX, 760.f * S, AllCards) + NumCards++ * (OW + OGap); Y = TopY + 10.f * S; }
		else if (O.bIsChakra) { X = Start(X0, ChakraW, AllChakras) + NumChakras++ * (OW + OGap);   Y = BotY + 28.f * S; }
		else                  { X = Start(UpX, 580.f * S, AllUpgrades) + NumUpgrades++ * (OW + OGap); Y = BotY + 28.f * S; }

		const bool bHover = Hover(X, Y, OW, OH) && !O.bSold;
		const bool bAfford = GM->bCheatMoney || GM->Coins >= O.Cost;
		DrawCardFace(X, Y, OW, OH, O.Def, S, false, bHover,
		             FString::Printf(TEXT("Cost: %d"), O.Cost),
		             bAfford ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor(0.9f, 0.3f, 0.3f), O.bSold);
		AddButton(X, Y, OW, OH, EBRHudAction::Buy, i);
	}

	if (!GM->ShopMessage.IsEmpty())
	{
		TxtCentered(GM->ShopMessage, W * 0.5f, Mid + 645.f * S, FLinearColor(1.f, 1.f, 0.6f), 1.3f * S);
	}

	// ---- Hand (drag to reorder, drag onto the bar to sell) ----
	const float CW = 158.f * S, CH = 210.f * S, CGap = 16.f * S;
	const float CTotal = ABRBoat::MaxCards * CW + (ABRBoat::MaxCards - 1) * CGap;
	const float CX0 = (W - CTotal) * 0.5f;
	const float SH = 52.f * S;
	HandX = CX0; CardW = CW; CardH = CH; CardGap = CGap; SellH = SH;
	UpdateHandRaise(H - CH - SH - 24.f * S, H - 46.f * S, CTotal, S);
	const float SY = HandY + CH + 12.f * S;
	SellY = SY;
	DrawDrawer(CTotal, S);
	if (!Drawer && HandRaise > 0.01f) // backing panel so the shop underneath doesn't show through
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
		const TArray<FString> NameLines = WrapText(D.Name, W - 8.f * S, 1.f * S * Lift);
		for (int32 i = 0; i < NameLines.Num(); ++i)
		{
			TxtCentered(NameLines[i], X + W * 0.5f, Y + (8.f + i * 20.f) * S, FLinearColor::White, 1.f * S * Lift);
		}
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

// Where the drawer art goes: a bit wider than the hand, keeping its own shape (the extra height runs off the screen).
// The top 1/7 of the picture is the handle; the wooden body starts just above the title over the cards.
FBox2D ABRHUD::DrawerRect(float TopOfCards, float Total, float S) const
{
	const float W = Total + 60.f * S;
	const float H = W * Drawer->GetSizeY() / FMath::Max(1, Drawer->GetSizeX());
	const float X = HandX + Total * 0.5f - W * 0.5f;
	const float Y = TopOfCards - 40.f * S - H / 7.f;
	return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H));
}

void ABRHUD::DrawDrawer(float Total, float S)
{
	if (!bDrawerLoaded)
	{
		bDrawerLoaded = true;
		Drawer = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Icons/UI/CardDrawer.CardDrawer"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!Drawer) return;
	const FBox2D Box = DrawerRect(HandY, Total, S);
	DrawTexture(Drawer, Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y, 0.f, 0.f, 1.f, 1.f,
	            FLinearColor::White, BLEND_Translucent);
}

// Slides the hand up when the mouse is over it (and not already holding the left button), down otherwise
void ABRHUD::UpdateHandRaise(float RaisedY, float PeekY, float Total, float S)
{
	const float Top = bHandUp ? RaisedY - 40.f * S : PeekY;
	bool bOver = MouseX >= HandX - 20.f * S && MouseX <= HandX + Total + 20.f * S && MouseY >= Top;
	if (Drawer) // the handle sticking out of the top opens it too
	{
		const FBox2D Box = DrawerRect(HandY, Total, S);
		const float HandleHalf = Box.GetSize().X * 0.1f;
		bOver |= FMath::Abs(MouseX - Box.GetCenter().X) <= HandleHalf && MouseY >= Box.Min.Y
		         && MouseY <= Box.Min.Y + Box.GetSize().Y / 7.f;
	}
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
	// Cards ride up and down exactly with the drawer; only their own sliding around is eased
	for (FVector2D& Pos : CardPos) Pos.Y += HandY - LastHandY;
	LastHandY = HandY;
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
	const bool bShop = CardH > 150.f * S;
	DrawHandCard(P.X, P.Y, Boat->Hand[DragIndex], -1, S, bShop, false, true);

	Canvas->Canvas->PopTransform();
}

bool ABRHUD::IsUsingCards() const
{
	if (DragIndex >= 0) return true;
	float X = 0.f, Y = 0.f;
	if (bStatsOut) return true;
	if (!bHandUp || !PlayerOwner || !PlayerOwner->GetMousePosition(X, Y)) return false;
	for (const FVector2D& P : CardPos)
	{
		if (X >= P.X && X <= P.X + CardW && Y >= P.Y - 8.f && Y <= P.Y + CardH) return true;
	}
	return false;
}

// A drawer on the right edge: hover the sideways STATS tab to slide it out
void ABRHUD::DrawStatsPanel(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	const float PW = 580.f * S, PH = 700.f * S;
	const float TabW = 40.f * S, TabH = 150.f * S;
	const float Top = (H - PH) * 0.5f, TabY = (H - TabH) * 0.5f;

	// Same rule as the card hand: it won't pop out while you hold the left button
	const bool bOver = bStatsOut
		? MouseX >= W - PW - TabW - 30.f * S && MouseY >= Top && MouseY <= Top + PH
		: MouseX >= W - TabW && MouseY >= TabY && MouseY <= TabY + TabH;
	const bool bHolding = PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton);
	if (DragIndex >= 0)  bStatsOut = false; // closed while carrying a card
	else if (!bHolding)  bStatsOut = bOver;
	else                 bStatsOut = bStatsOut && bOver;
	StatsSlide = FMath::FInterpTo(StatsSlide, bStatsOut ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 14.f);

	const float TabX = W - TabW - PW * StatsSlide;
	const FLinearColor Fill(0.08f, 0.09f, 0.12f, 0.97f), Edge(1.f, 1.f, 1.f, 0.35f);
	Panel(TabX, TabY, TabW, TabH, Fill, Edge, 2.f * S);

	// "STATS" turned sideways
	if (Canvas && Canvas->Canvas)
	{
		const FVector Centre(TabX + TabW * 0.5f, TabY + TabH * 0.5f, 0.0);
		Canvas->Canvas->PushRelativeTransform(FTranslationMatrix(-Centre) * FRotationMatrix(FRotator(0.f, -90.f, 0.f)) * FTranslationMatrix(Centre));
		TxtCentered(TEXT("STATS"), Centre.X, Centre.Y - 11.f * S, FLinearColor(1.f, 0.9f, 0.4f), 1.3f * S);
		Canvas->Canvas->PopTransform();
	}
	if (StatsSlide < 0.01f) return;

	const float PX = TabX + TabW;
	float PY = Top + 14.f * S;
	Panel(PX, Top, PW, PH, Fill, Edge, 2.f * S);
	auto Line = [&](const FString& Text, const FLinearColor& Color) { Txt(Text, PX + 14.f * S, PY, Color, 1.0f * S); PY += 25.f * S; };

	const FBRBoatStats& B = Boat->Stats;
	const FLinearColor Gold(1.f, 0.9f, 0.4f), Value(0.7f, 1.f, 0.8f);
	Line(TEXT("BOAT"), Gold);
	Line(FString::Printf(TEXT("   Max health %.0f  |  Speed %.0f"), Boat->GetMaxHealth(), Boat->GetMoveSpeed()), Value);
	Line(FString::Printf(TEXT("   Damage taken %.0f%%  |  Coins x%.2f"), B.DamageTaken * 100.f, B.CoinMultiplier), Value);
	PY += 12.f * S;

	TArray<EBRCardType> PreviewHand;
	for (int32 i : HandOrder(Boat, GM->Phase == EBRPhase::Shop)) PreviewHand.Add(Boat->Hand[i]);
	const FBRShotMods M = FBRCardLibrary::BuildShot(PreviewHand, Boat->Stats);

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
			if (!Row.IsEmpty() && Row.Len() + Part.Len() > 44) { Line(TEXT("   ") + Row, FLinearColor(0.7f, 1.f, 0.8f)); Row.Reset(); }
			Row += (Row.IsEmpty() ? TEXT("") : TEXT("  |  ")) + Part;
		}
		Line(TEXT("   ") + Row, FLinearColor(0.7f, 1.f, 0.8f));
	};

	const float Rate = M.bFlame ? Boat->Stats.FireRate / (0.7f * 2.5f) : Boat->Stats.FireRate * M.FireRateMult;
	Line(TEXT("FIRING PREVIEW"), FLinearColor(1.f, 0.9f, 0.4f));
	Line(FString::Printf(TEXT("Range %.0f  |  %s %.1f/s"), M.Range, M.bFlame ? TEXT("Flame ticks") : TEXT("Fire rate"), Rate), FLinearColor(1.f, 0.9f, 0.4f));
	PY += 8.f * S;

	Section(M.bBoomerang ? TEXT("Way OUT") : (!M.bFlame ? TEXT("Shot") : (M.FlameHalfAngle > 28.f ? TEXT("Wide flame") : TEXT("Flame"))), M.Out);
	if (M.bTornado || M.bCannon) Section(TEXT("Extra hits"), M.OutRepeat);
	if (M.bBoomerang)
	{
		Section(TEXT("Way BACK"), M.Back);
		if (M.bTornado || M.bCannon) Section(TEXT("Extra hits on the way back"), M.BackRepeat);
	}
	if (M.bEndBlast) Section(TEXT("Explosion when it disappears"), M.EndBlast);
	if (M.bMultishot) Section(TEXT("Each side shot"), FBRCardLibrary::BuildSideShot(PreviewHand, Boat->Stats).Out);
	if (M.ThornsDamage > 0.f) Line(FString::Printf(TEXT("Thorns %.0f"), M.ThornsDamage), FLinearColor::White);
}

// ---------------------------------------------------------------- upgrade effect

namespace
{
	// Shrinks a picture to Rows pixels tall with hard edges, so it looks like pixel art.
	// Reads the imported source picture, which is there when playing from the editor.
	UTexture2D* Pixelate(UTexture2D* Image, int32 Rows)
	{
#if WITH_EDITORONLY_DATA
		if (!Image || Rows <= 0 || !Image->Source.IsValid() || Image->Source.GetFormat() != TSF_BGRA8) return Image;

		const int32 BigW = Image->Source.GetSizeX();
		const int32 BigH = Image->Source.GetSizeY();
		const int32 H = FMath::Min(Rows, BigH);
		const int32 W = FMath::Max(1, FMath::RoundToInt(float(BigW) * H / BigH));
		TArray64<uint8> Big;
		if (!Image->Source.GetMipData(Big, 0) || Big.Num() < int64(BigW) * BigH * 4) return Image;

		TArray<FColor> Small;
		Small.Init(FColor(0, 0, 0, 0), W * H);
		for (int32 Y = 0; Y < H; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const int32 X0 = X * BigW / W, X1 = FMath::Max(X0 + 1, (X + 1) * BigW / W);
				const int32 Y0 = Y * BigH / H, Y1 = FMath::Max(Y0 + 1, (Y + 1) * BigH / H);
				int64 B = 0, G = 0, R = 0, A = 0;
				for (int32 SY = Y0; SY < Y1; ++SY)
				{
					for (int32 SX = X0; SX < X1; ++SX)
					{
						const uint8* P = &Big[(int64(SY) * BigW + SX) * 4];
						B += P[0] * P[3]; G += P[1] * P[3]; R += P[2] * P[3]; A += P[3];
					}
				}
				// Each block is either solid or empty
				if (A >= int64(128) * (X1 - X0) * (Y1 - Y0))
				{
					Small[Y * W + X] = FColor(uint8(R / A), uint8(G / A), uint8(B / A), 255);
				}
			}
		}

		UTexture2D* Result = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Result || !Result->GetPlatformData() || Result->GetPlatformData()->Mips.Num() == 0) return Image;
		Result->Filter = TF_Nearest; // no smoothing when it is drawn bigger
		FTexture2DMipMap& Mip = Result->GetPlatformData()->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Small.GetData(), Small.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Result->UpdateResource();
		return Result;
#else
		return Image;
#endif
	}
}

// Icons come from the Content/Icon/Upgrades folder (or Icons/Upgrades), found by name
void ABRHUD::LoadUpgradeIcons()
{
	if (bIconsLoaded) return;
	bIconsLoaded = true;

	auto Load = [](const TCHAR* Name) -> UTexture2D*
	{
		for (const TCHAR* Folder : { TEXT("/Game/Icon/Upgrades"), TEXT("/Game/Icons/Upgrades") })
		{
			const FString Path = FString::Printf(TEXT("%s/%s.%s"), Folder, Name, Name);
			if (UTexture2D* Image = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Image;
		}
		return nullptr;
	};

	const ABRBoat* Me = Cast<ABRBoat>(GetOwningPawn());
	const int32 Rows = Me ? Me->IconPixels : 0;
	UpgradeArrow = Pixelate(Load(TEXT("MainUpgradeIconV1")), Rows);
	const TCHAR* Names[] = {
		TEXT("HealthUpgradeIconV1"),   TEXT("SpeedUpgradeIconV1"), TEXT("CoinUpgradeIconV1"),
		TEXT("FireRateUpgradeIconV1"), TEXT("ArmorUpgradeIconV1"), TEXT("RangeUpgradeIconV1"),
		TEXT("BulletSpeedUpgradeIconV1") };
	for (const TCHAR* Name : Names) UpgradeIcons.Add(Pixelate(Load(Name), Rows));
}

void ABRHUD::DrawUpgradeEffect(ABRBoat* Boat, float S)
{
	EBRStatUpgrade Upgrade;
	float T = 0.f;
	if (!Canvas || !Boat->GetUpgradeEffect(Upgrade, T)) return;
	LoadUpgradeIcons();

	const FVector Screen = ScreenCanvas->Project(Boat->GetActorLocation());
	const float Life = Boat->ArrowLife();
	const int32 Count = FMath::Max(1, Boat->ArrowCount);
	const int32 Index = static_cast<int32>(Upgrade);

	for (int32 i = 0; i < Count; ++i)
	{
		// Each arrow starts a moment after the one before. Age goes 0..1 over its life.
		const float Age = (T - i * Boat->ArrowDelay()) / Life;
		if (Age <= 0.f || Age >= 1.f) continue;

		// Pops in with a little overshoot, floats up, then fades
		const float Pop = FMath::Min(1.f, Age / 0.18f);
		const float Grow = Pop + 0.25f * FMath::Sin(Pop * PI);
		const float Fade = FMath::Clamp((1.f - Age) / 0.25f, 0.f, 1.f);
		const float CenterX = Screen.X + (i - (Count - 1) * 0.5f) * 100.f * S; // side by side
		const float Bottom = Screen.Y - 70.f * S - 50.f * S * Age;
		const float Height = 170.f * S * Grow;

		// Both pictures use the same box, so the icon sits where it was placed in Photoshop
		auto Picture = [&](UTexture2D* Image, float Alpha)
		{
			if (!Image || Image->GetSizeY() <= 0) return;
			const float Width = Height * Image->GetSizeX() / Image->GetSizeY();
			DrawTexture(Image, CenterX - Width * 0.5f, Bottom - Height, Width, Height, 0.f, 0.f, 1.f, 1.f,
			            FLinearColor(1.f, 1.f, 1.f, Alpha), BLEND_Translucent);
		};
		Picture(UpgradeArrow, Fade);
		if (UpgradeIcons.IsValidIndex(Index))
		{
			Picture(UpgradeIcons[Index], Fade * FMath::Clamp((Age - 0.14f) / 0.1f, 0.f, 1.f)); // icon appears after the arrow
		}
	}

	const float NameFade = FMath::Clamp((Boat->UpgradeEffectTime() - T) / 0.35f, 0.f, 1.f);
	TxtCentered(FBRCardLibrary::UpgradeDef(Upgrade, 0).Name, Screen.X, Screen.Y - 66.f * S,
	            FLinearColor(1.f, 0.95f, 0.5f, NameFade), 1.2f * S);
}

// ---------------------------------------------------------------- cheat menu (press P)

void ABRHUD::ToggleCheatMenu()
{
	bCheatMenu = !bCheatMenu;
	CheatMessage.Empty();
	DragIndex = -1;
	Buttons.Reset();
	UGameplayStatics::SetGamePaused(this, bCheatMenu);
}

void ABRHUD::DrawCheatMenu(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H)
{
	Buttons.Reset(); // nothing behind the window can be clicked
	S = FMath::Min(S, W / 960.f);
	const float PW = 900.f * S, PH = 780.f * S;
	const float PX = (W - PW) * 0.5f, PY = (H - PH) * 0.5f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, W, H);
	Panel(PX, PY, PW, PH, FLinearColor(0.06f, 0.07f, 0.10f, 0.98f), FLinearColor(1.f, 0.85f, 0.2f), 3.f * S);
	TxtCentered(TEXT("CHEATS  (P to close)"), W * 0.5f, PY + 14.f * S, FLinearColor(1.f, 0.85f, 0.2f), 1.8f * S);

	auto Button = [&](float X, float Y, float BW, const FString& Text, const FLinearColor& Fill, EBRHudAction Action, int32 Index)
	{
		const float BH = 50.f * S;
		Panel(X, Y, BW, BH, Hover(X, Y, BW, BH) ? Fill * 1.6f : Fill, FLinearColor(1.f, 1.f, 1.f, 0.6f), 2.f * S);
		TxtCentered(Text, X + BW * 0.5f, Y + 14.f * S, FLinearColor::White, 1.0f * S);
		AddButton(X, Y, BW, BH, Action, Index);
	};
	const FLinearColor On(0.10f, 0.45f, 0.15f, 1.f), Off(0.30f, 0.10f, 0.10f, 1.f), Plain(0.16f, 0.18f, 0.30f, 1.f);
	const float Left = PX + 24.f * S, Gap = 12.f * S;
	const float ThirdW = (PW - 48.f * S - 2.f * Gap) / 3.f;
	const float QuarterW = (PW - 48.f * S - 3.f * Gap) / 4.f;
	const float FifthW = (PW - 48.f * S - 4.f * Gap) / 5.f;
	float Y = PY + 70.f * S;

	Button(Left, Y, ThirdW, GM->bCheatInvincible ? TEXT("Invincible: ON") : TEXT("Invincible: OFF"),
	       GM->bCheatInvincible ? On : Off, EBRHudAction::CheatInvincible, 0);
	Button(Left + ThirdW + Gap, Y, ThirdW, GM->bCheatMoney ? TEXT("Infinite money: ON") : TEXT("Infinite money: OFF"),
	       GM->bCheatMoney ? On : Off, EBRHudAction::CheatMoney, 0);
	Button(Left + 2.f * (ThirdW + Gap), Y, ThirdW, TEXT("Skip round to shop"), Plain, EBRHudAction::CheatSkip, 0);
	Y += 68.f * S;

	auto Heading = [&](const FString& Text) { Txt(Text, Left, Y, FLinearColor(0.7f, 0.9f, 1.f), 1.1f * S); Y += 30.f * S; };

	Heading(FString::Printf(TEXT("CARDS  (click to add, %d / %d held)"), Boat->Hand.Num(), ABRBoat::MaxCards));
	const TArray<FBRCardDef>& Cards = FBRCardLibrary::All();
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		FLinearColor CardFill = Cards[i].Color * 0.45f;
		CardFill.A = 1.f;
		Button(Left + (i % 5) * (FifthW + Gap), Y + (i / 5) * 58.f * S, FifthW, Cards[i].Name,
		       CardFill, EBRHudAction::CheatCard, i);
	}
	Y += ((Cards.Num() + 4) / 5) * 58.f * S + 8.f * S;

	Heading(FString::Printf(TEXT("CHAKRAS  (%d / %d held)"), Boat->Chakras.Num(), ABRBoat::MaxChakras));
	for (int32 i = 0; i < 3; ++i)
	{
		Button(Left + i * (ThirdW + Gap), Y, ThirdW, FBRCardLibrary::ChakraDef(static_cast<EBRChakra>(i)).Name,
		       FLinearColor(0.25f, 0.10f, 0.35f, 1.f), EBRHudAction::CheatChakra, i);
	}
	Y += 66.f * S;

	Heading(TEXT("UPGRADES"));
	for (int32 i = 0; i < 7; ++i)
	{
		Button(Left + (i % 4) * (QuarterW + Gap), Y + (i / 4) * 58.f * S, QuarterW,
		       FBRCardLibrary::UpgradeDef(static_cast<EBRStatUpgrade>(i), 0).Name,
		       FLinearColor(0.08f, 0.28f, 0.14f, 1.f), EBRHudAction::CheatUpgrade, i);
	}
	Y += 2.f * 58.f * S + 14.f * S;

	Button(Left, Y, ThirdW, TEXT("Remove all cards"), Off, EBRHudAction::CheatClearCards, 0);
	Button(Left + ThirdW + Gap, Y, ThirdW, TEXT("Start nightfall"), Plain, EBRHudAction::CheatNight, 0);
	Button(Left + 2.f * (ThirdW + Gap), Y, ThirdW, TEXT("Close"), Plain, EBRHudAction::CheatClose, 0);
	if (!CheatMessage.IsEmpty())
	{
		TxtCentered(CheatMessage, W * 0.5f, Y + 56.f * S, FLinearColor(1.f, 1.f, 0.6f), 1.0f * S);
	}
}

void ABRHUD::DoCheat(ABRGameMode* GM, EBRHudAction Action, int32 Index)
{
	ABRBoat* Boat = Cast<ABRBoat>(GetOwningPawn());
	if (!GM || !Boat) return;

	switch (Action)
	{
	case EBRHudAction::CheatInvincible: GM->bCheatInvincible = !GM->bCheatInvincible; break;
	case EBRHudAction::CheatMoney:      GM->bCheatMoney = !GM->bCheatMoney; break;
	case EBRHudAction::CheatSkip:
		if (GM->Phase == EBRPhase::Playing) { ToggleCheatMenu(); GM->CheatSkipToShop(); }
		else CheatMessage = TEXT("Only works during a round");
		break;
	case EBRHudAction::CheatCard:
		CheatMessage = Boat->AddCard(FBRCardLibrary::All()[Index].Type) ? TEXT("Card added") : TEXT("Hand is full");
		break;
	case EBRHudAction::CheatChakra:
		CheatMessage = Boat->AddChakra(static_cast<EBRChakra>(Index)) ? TEXT("Chakra added") : TEXT("Chakra slots full");
		break;
	case EBRHudAction::CheatUpgrade:
		Boat->ApplyUpgrade(static_cast<EBRStatUpgrade>(Index));
		CheatMessage = TEXT("Upgrade applied");
		break;
	case EBRHudAction::CheatNight:
		GM->CycleTime = GM->DaySeconds; // the start of dusk
		GM->bNightSight = false;
		CheatMessage = TEXT("Night starts when you close the menu");
		break;
	case EBRHudAction::CheatClearCards: Boat->Hand.Reset(); Boat->SyncMaxHealth(); CardPos.Reset(); break;
	case EBRHudAction::CheatClose:      ToggleCheatMenu(); break;
	default: break;
	}
}

// ---------------------------------------------------------------- reticle

// While playing, your own picture replaces the Windows crosshair. Menus keep the normal cursor.
void ABRHUD::DrawReticle(ABRGameMode* GM, ABRBoat* Boat, float S)
{
	if (!bReticleLoaded)
	{
		bReticleLoaded = true;
		for (const TCHAR* Path : { TEXT("/Game/Icons/UI/ReticleIcon.ReticleIcon"), TEXT("/Game/Icon/Reticle.Reticle"), TEXT("/Game/Icons/Reticle.Reticle"),
		                           TEXT("/Game/Icon/Upgrades/Reticle.Reticle") })
		{
			Reticle = LoadObject<UTexture2D>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Reticle) break;
		}
	}
	if (!PlayerOwner) return;

	const bool bShow = Reticle && GM->Phase == EBRPhase::Playing && !bCheatMenu && MouseX >= 0.f;
	const EMouseCursor::Type Cursor = bShow ? EMouseCursor::None : EMouseCursor::Crosshairs;
	PlayerOwner->DefaultMouseCursor = Cursor;
	PlayerOwner->CurrentMouseCursor = Cursor;
	if (!bShow) return;

	const float Size = Boat->ReticleSize * S;
	const bool bShooting = Boat->Health > 0.f && !IsUsingCards() && PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton);
	if (bShooting) ReticleAngle = FMath::Fmod(ReticleAngle + Boat->ReticleSpinSpeed * GetWorld()->GetDeltaSeconds(), 360.f);
	DrawTexture(Reticle, MouseX - Size * 0.5f, MouseY - Size * 0.5f, Size, Size, 0.f, 0.f, 1.f, 1.f,
	            FLinearColor::White, BLEND_Translucent, 1.f, false, ReticleAngle, FVector2D(0.5f, 0.5f)); // turns around its middle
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

	if (bCheatMenu) // only the menu's buttons work while it is open
	{
		for (const FBRHudButton& B : Buttons)
		{
			if (X < B.X || X > B.X + B.W || Y < B.Y || Y > B.Y + B.H) continue;
			DoCheat(GM, B.Action, B.Index);
			return;
		}
		return;
	}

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

	if (bStatsOut) return; // the drawer is covering whatever is behind it

	for (const FBRHudButton& B : Buttons)
	{
		if (X < B.X || X > B.X + B.W || Y < B.Y || Y > B.Y + B.H) continue;
		switch (B.Action)
		{
		case EBRHudAction::Buy:       GM->BuyOffer(B.Index); break;
		case EBRHudAction::Reroll:    GM->RerollShop(); break;
		case EBRHudAction::NextRound: GM->StartNextRound(); break;
		case EBRHudAction::Restart:   GM->RestartRun(); break;
		default: break;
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
