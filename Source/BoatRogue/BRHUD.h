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
class UTexture2D;
class UFont;
class UTextureRenderTarget2D;

enum class EBRHudAction : uint8
{
	Buy, Reroll, NextRound, Restart,
	CheatInvincible, CheatMoney, CheatSkip, CheatCard, CheatChakra, CheatUpgrade, CheatClearCards, CheatClose, CheatNight
};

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
	// Draws the whole HUD through a small image so it comes out pixelated.
	// Put new on-screen things in DrawEverything and they get the effect too.
	virtual void DrawHUD() override;
	void HandleClick(float X, float Y);   // mouse button went down
	void HandleRelease(float X, float Y); // mouse button came back up
	bool IsDraggingCard() const { return DragIndex >= 0; }
	void ToggleCheatMenu();
	bool IsCheatMenuOpen() const { return bCheatMenu; }
	bool IsUsingCards() const;            // holding a card, or the mouse is over one

private:
	void DrawEverything(ABRGameMode* GM, ABRBoat* Boat, float W, float H);
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> PixelImage;
	UCanvas* ScreenCanvas = nullptr; // the real screen: use it to turn world positions into screen positions
	void DrawPlayingHud(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	void DrawNight(ABRBoat* Boat, float Night, float W, float H); // darkness outside the boat's light
	void DrawEnemyArrow(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	UPROPERTY(Transient) TObjectPtr<UTexture2D> DefaultArrow; // built-in red arrow image
	void DrawShop(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	void DrawStatsPanel(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	bool bStatsOut = false;
	float StatsSlide = 0.f; // 0 = only the tab shows, 1 = fully out
	void DrawUpgradeEffect(ABRBoat* Boat, float S);
	void LoadUpgradeIcons();
	UPROPERTY(Transient) TObjectPtr<UTexture2D> UpgradeArrow;
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> UpgradeIcons; // same order as EBRStatUpgrade
	bool bIconsLoaded = false;
	// The m6x11 pixel font from Content/Fonts, if it has been imported
	void LoadPixelFont();
	UFont* TextFont(float& Scale) const;
	UPROPERTY(Transient) TObjectPtr<UFont> PixelFont;
	float PixelFontFix = 1.f; // makes it the same height as the old font
	bool bFontLoaded = false;
	void DrawReticle(ABRGameMode* GM, ABRBoat* Boat, float S);
	float ReticleAngle = 0.f; // degrees
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Reticle;
	bool bReticleLoaded = false;
	void DrawCheatMenu(ABRGameMode* GM, ABRBoat* Boat, float S, float W, float H);
	void DoCheat(ABRGameMode* GM, EBRHudAction Action, int32 Index);
	bool bCheatMenu = false;
	FString CheatMessage;
	void DrawGameOver(ABRGameMode* GM, float S, float W, float H);

	void Txt(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale);
	void TxtCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale);
	void Panel(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Border, float Thickness);
	bool Hover(float X, float Y, float W, float H) const;
	void AddButton(float X, float Y, float W, float H, EBRHudAction Action, int32 Index);
	void DrawCardFace(float X, float Y, float W, float H, const FBRCardDef& Def, float S,
	                  bool bSelected, bool bHover, const FString& Footer, const FLinearColor& FooterColor, bool bSold);

	// Draws the hand (in the shop and during rounds). Returns the order it would have if you let go now.
	TArray<int32> DrawHand(ABRGameMode* GM, ABRBoat* Boat, float S);
	TArray<int32> HandOrder(ABRBoat* Boat, bool bShop) const;
	// The hand hides at the bottom of the screen and slides up on hover
	void UpdateHandRaise(float RaisedY, float PeekY, float Total, float S);
	TArray<FString> WrapText(const FString& Text, float MaxWidth, float Scale); // breaks text so it fits a narrow card
	void DrawDrawer(float Total, float S); // the drawer art behind the hand
	FBox2D DrawerRect(float TopOfCards, float Total, float S) const;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Drawer; // /Game/Icons/UI/CardDrawer
	bool bDrawerLoaded = false;
	bool bHandUp = false;
	float LastHandY = 0.f; // where the hand was last frame
	float HandRaise = 0.f; // 0 = tucked away, 1 = fully up
	// The held card is drawn last, tilting and swinging with the mouse
	void DrawHeldCard(ABRBoat* Boat, float S);
	void DrawHandCard(float X, float Y, EBRCardType Card, int32 Slot, float S, bool bShop, bool bHover, bool bHeld);

	FVector2D HeldPos = FVector2D::ZeroVector;
	float HeldTilt = 0.f;
	float LastMouseX = 0.f;
	EBRPhase LastPhase = EBRPhase::Playing;

	// Which slot would the dragged card land in? Returns its own slot if the mouse is away from the hand.
	int32 DropSlot(int32 NumCards) const;
	bool OverSellBar() const;

	// ---- Card dragging ----
	int32 DragIndex = -1;                   // which card is being held (-1 = none)
	FVector2D DragOffset = FVector2D::ZeroVector; // where on the card it was grabbed
	TArray<FVector2D> CardPos;              // where each card is drawn right now (they glide into place)
	float HandX = 0.f, HandY = 0.f, CardW = 0.f, CardH = 0.f, CardGap = 0.f, SellY = 0.f, SellH = 0.f;

	TArray<FBRHudButton> Buttons;
	float MouseX = -1.f;
	float MouseY = -1.f;
};
