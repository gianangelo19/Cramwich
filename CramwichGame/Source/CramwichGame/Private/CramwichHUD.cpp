#include "CramwichHUD.h"
#include "SCramwichScreen.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWeakWidget.h"

void ACramwichHUD::BeginPlay()
{
	Super::BeginPlay();
	if (GEngine && GEngine->GameViewport)
	{
		SAssignNew(Screen, SCramwichScreen).Owner(this);
		Container = SNew(SWeakWidget).PossiblyNullContent(Screen);
		GEngine->GameViewport->AddViewportWidgetContent(Container.ToSharedRef(), 10);
		SetInteractive(true);
	}
}

void ACramwichHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GEngine && GEngine->GameViewport && Container.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Container.ToSharedRef());
	}
	Container.Reset();
	Screen.Reset();
	Super::EndPlay(Reason);
}

bool ACramwichHUD::HandleMenuKey(const FKey& Key)
{
	return Screen.IsValid() && Screen->HandleKey(Key);
}

void ACramwichHUD::SetInteractive(bool bInteractive)
{
	if (Screen.IsValid())
	{
		Screen->SetVisibility(bInteractive ? EVisibility::Visible : EVisibility::HitTestInvisible);
	}
}

void ACramwichHUD::ShowPanelForTest(int32 Panel)
{
	if (Screen.IsValid())
	{
		Screen->ShowPanelForTest(Panel);
	}
}

void ACramwichHUD::OnStateChanged()
{
	if (Screen.IsValid())
	{
		Screen->OnStateChanged();
	}
}

bool ACramwichHUD::EnsureQuizFocus()
{
	return Screen.IsValid() && Screen->EnsureFocus();
}

bool ACramwichHUD::TestHasItem(uint8 Item) const
{
	FVector2D Pos;
	return Screen.IsValid() && Screen->TestItemScreenPos((ECwItem)Item, Pos);
}

bool ACramwichHUD::TestClickItem(uint8 Item)
{
	FVector2D Pos;
	if (!Screen.IsValid() || !FSlateApplication::IsInitialized() || !Screen->TestItemScreenPos((ECwItem)Item, Pos))
	{
		return false;
	}
	FSlateApplication& App = FSlateApplication::Get();
	TSet<FKey> Held;
	Held.Add(EKeys::LeftMouseButton);
	const FPointerEvent Down((uint32)0, FSlateApplication::CursorPointerIndex, Pos, Pos, Held, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	App.ProcessMouseButtonDownEvent(nullptr, Down);
	const FPointerEvent Up((uint32)0, FSlateApplication::CursorPointerIndex, Pos, Pos, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	App.ProcessMouseButtonUpEvent(Up);
	return true;
}

void ACramwichHUD::TestType(const FString& Text)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	for (const TCHAR C : Text)
	{
		const FCharacterEvent Ev(C, FModifierKeysState(), 0, false);
		FSlateApplication::Get().ProcessKeyCharEvent(Ev);
	}
}

void ACramwichHUD::TestKey(const FKey& Key)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	const FKeyEvent Ev(Key, FModifierKeysState(), 0, false, 0, 0);
	FSlateApplication::Get().ProcessKeyDownEvent(Ev);
	FSlateApplication::Get().ProcessKeyUpEvent(Ev);
}
