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
	/** On the question screen the interface holds keyboard focus, so a typed answer reaches it. True while it does. */
	bool EnsureQuizFocus();

	// Self-test only: real Slate events sent at the interface, the way a player's mouse and keyboard send them.
	/** Clicks the centre of an item (an ECwItem value); false if that item isn't on screen. */
	/** Self-test only: whether an interface item is on screen now. */
	bool TestHasItem(uint8 Item) const;
	bool TestClickItem(uint8 Item);
	void TestType(const FString& Text);
	void TestKey(const FKey& Key);

private:
	TSharedPtr<SCramwichScreen> Screen;
	TSharedPtr<class SWidget> Container;
};
