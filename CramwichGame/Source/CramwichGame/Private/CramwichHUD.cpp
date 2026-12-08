#include "CramwichHUD.h"
#include "SCramwichScreen.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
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
