// Reads keyboard, mouse and gamepad every frame and routes them to the sandwich or to the menus.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CramwichPlayerController.generated.h"

UCLASS()
class CRAMWICHGAME_API ACramwichPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACramwichPlayerController();
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

	/** Show the cursor and let Slate take clicks (menus), or capture the mouse for play. */
	void SetMenuMode(bool bMenu);

private:
	bool Pressed(const FKey& K) const { return WasInputKeyJustPressed(K); }
	bool bMenuMode = false;
};
