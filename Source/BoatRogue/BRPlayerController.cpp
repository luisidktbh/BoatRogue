// BRPlayerController.cpp
// Shows the mouse cursor and forwards clicks / hotkeys. Keys are read directly,
// so you do NOT need to set up any Input Mappings in Project Settings.
#include "BRPlayerController.h"
#include "BRGameMode.h"
#include "BRHUD.h"
#include "BRBoat.h"
#include "InputCoreTypes.h"

ABRPlayerController::ABRPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	bShouldPerformFullTickWhenPaused = true; // the cheat menu pauses the game but must still take clicks
}

void ABRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
}

void ABRPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	ABRGameMode* GM = GetWorld()->GetAuthGameMode<ABRGameMode>();
	if (!GM) return;

	ABRHUD* Menu = Cast<ABRHUD>(GetHUD());
	if (Menu && WasInputKeyJustPressed(EKeys::P)) Menu->ToggleCheatMenu();

	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		float X, Y;
		if (ABRHUD* Hud = Cast<ABRHUD>(GetHUD()))
		{
			if (GetMousePosition(X, Y)) Hud->HandleClick(X, Y);
		}
	}

	// Let go of a dragged card
	if (ABRHUD* Hud = Cast<ABRHUD>(GetHUD()))
	{
		float X, Y;
		if (Hud->IsDraggingCard() && !IsInputKeyDown(EKeys::LeftMouseButton) && GetMousePosition(X, Y))
		{
			Hud->HandleRelease(X, Y);
		}
	}

	if (Menu && Menu->IsCheatMenuOpen()) return; // no hotkeys while the menu is up

	if (ABRBoat* Boat = Cast<ABRBoat>(GetPawn()))
	{
		if (WasInputKeyJustPressed(EKeys::One)) Boat->UseChakra(0);
		if (WasInputKeyJustPressed(EKeys::Two)) Boat->UseChakra(1);
	}

	if (GM->Phase == EBRPhase::Shop && (WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Enter)))
	{
		GM->StartNextRound();
	}
	if (GM->Phase == EBRPhase::GameOver && WasInputKeyJustPressed(EKeys::R))
	{
		GM->RestartRun();
	}
}
