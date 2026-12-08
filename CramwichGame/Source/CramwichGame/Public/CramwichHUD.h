// Owns the full-screen Slate widget that draws Cramwich's interface: title, HUD, cards, shop, pause, settings, game over.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CramwichHUD.generated.h"

class SCramwichScreen;

UCLASS()
class CRAMWICHGAME_API ACramwichHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Keyboard / gamepad navigation for menus. Returns true if consumed. */
	bool HandleMenuKey(const FKey& Key);
	void SetInteractive(bool bInteractive);
	void OnStateChanged();
	void ShowPanelForTest(int32 Panel);

private:
	TSharedPtr<SCramwichScreen> Screen;
	TSharedPtr<class SWidget> Container;
};
