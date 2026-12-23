// BRHUD.h
// Draws the in-game HUD AND the whole shop screen with plain rectangles + text (no UMG needed).
// Replace with real UI art later; the shop LOGIC lives in BRGameMode.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BRTypes.h"
#include "BRHUD.generated.h"

class ABRGameMode;
class ABRBoat;

enum class EBRHudAction : uint8 { Buy, Reroll, NextRound, SelectHand, Sell, Restart };

struct FBRHudButton
{
	float X = 0, Y = 0, W = 0, H = 0;
	EBRHudAction Action = EBRHudAction::Buy;
	int32 Index = 0;
};

UCLASS()
class ABRHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	void HandleClick(float X, float Y);

private:
	void DrawPlayingHud(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	void DrawShop(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	void DrawGameOver(ABRGameMode* GM, float S, float W, float H);

	void Txt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale);
	void TxtCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale);
	void Panel(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border, float Thickness);
	bool Hover(float X, float Y, float W, float H) const;
	void AddButton(float X, float Y, float W, float H, EBRHudAction Action, int32 Index);
	void DrawCardFace(float X, float Y, float W, float H, const FBRCardDef& Def, float S,
	                  bool bSelected, bool bHover, const FString& Footer, const FLinearColor& FooterColor, bool bSold);

	TArray<FBRHudButton> Buttons;
	float MouseX = -1.f;
	float MouseY = -1.f;
};
