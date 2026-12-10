#include "CramwichPlayerController.h"
#include "CramwichCharacter.h"
#include "CramwichGameMode.h"
#include "CramwichHUD.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"

ACramwichPlayerController::ACramwichPlayerController()
{
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShowMouseCursor = false;
}

void ACramwichPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -72.f;
		PlayerCameraManager->ViewPitchMax = 20.f;
	}
}

void ACramwichPlayerController::SetMenuMode(bool bMenu)
{
	bMenuMode = bMenu;
	bShowMouseCursor = bMenu;
	if (bMenu)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
	if (ACramwichHUD* H = Cast<ACramwichHUD>(GetHUD()))
	{
		H->SetInteractive(bMenu);
	}
}

void ACramwichPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	ACramwichGameMode* GM = GetWorld()->GetAuthGameMode<ACramwichGameMode>();
	ACramwichCharacter* P = Cast<ACramwichCharacter>(GetPawn());
	if (!GM)
	{
		return;
	}
	ACramwichHUD* H = Cast<ACramwichHUD>(GetHUD());

	if (GM->GetState() != ECramwichState::Playing)
	{
		if (P)
		{
			P->SetMoveInput(FVector2D::ZeroVector);
		}
		static const FKey MenuKeys[] = {
			EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::W, EKeys::A, EKeys::S, EKeys::D,
			EKeys::Enter, EKeys::SpaceBar, EKeys::Escape, EKeys::P, EKeys::One, EKeys::Two, EKeys::Three, EKeys::R, EKeys::X, EKeys::E,
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
			EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_FaceButton_Left,
			EKeys::Gamepad_Special_Right,
		};
		// the question screen holds the keyboard itself (it takes typed answers): its keys reach it there, not from here
		const bool bQuizHasKeys = GM->GetState() == ECramwichState::Question && H && H->EnsureQuizFocus();
		for (const FKey& K : MenuKeys)
		{
			if (!bQuizHasKeys && Pressed(K) && H)
			{
				H->HandleMenuKey(K);
			}
		}
		// keep the cursor around in menus even if something captured it
		if (!bShowMouseCursor)
		{
			SetMenuMode(true);
		}
		return;
	}
	if (bMenuMode)
	{
		SetMenuMode(false);
	}
	if (!P)
	{
		return;
	}

	// move: keyboard + left stick
	FVector2D Move(0.f, 0.f);
	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up)) Move.Y += 1.f;
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)) Move.Y -= 1.f;
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) Move.X += 1.f;
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left)) Move.X -= 1.f;
	const float LX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float LY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	if (FMath::Abs(LX) > 0.15f) Move.X += LX;
	if (FMath::Abs(LY) > 0.15f) Move.Y += LY;
	P->SetMoveInput(Move);

	// look: mouse + right stick
	float MX = 0.f, MY = 0.f;
	GetInputMouseDelta(MX, MY);
	const float RX = GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const float RY = GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	float Yaw = MX * 2.5f;     // degrees; positive turns right
	float Pitch = MY * 2.5f;   // positive looks up
	if (FMath::Abs(RX) > 0.12f) Yaw += RX * 170.f * Dt;
	if (FMath::Abs(RY) > 0.12f) Pitch += RY * 120.f * Dt;
	if (!P->bAutoPilot)
	{
		P->AddLook(Yaw, Pitch);
	}

	if (Pressed(EKeys::SpaceBar) || Pressed(EKeys::Gamepad_FaceButton_Bottom)) P->JumpPressed();
	if (WasInputKeyJustReleased(EKeys::SpaceBar) || WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom)) P->JumpReleased();
	if (Pressed(EKeys::LeftShift) || Pressed(EKeys::RightMouseButton) || Pressed(EKeys::Gamepad_FaceButton_Right) || Pressed(EKeys::Gamepad_LeftTrigger))
	{
		P->SlidePressed();
	}
	if (Pressed(EKeys::E) || Pressed(EKeys::F) || Pressed(EKeys::Gamepad_FaceButton_Left))
	{
		GM->Interact();
	}
	if (Pressed(EKeys::Escape) || Pressed(EKeys::P) || Pressed(EKeys::Gamepad_Special_Right))
	{
		GM->TogglePause();
	}
}
