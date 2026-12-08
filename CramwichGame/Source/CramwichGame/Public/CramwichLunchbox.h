// A lunchbox chest. None are out when a run starts: the game mode brings one out halfway through each stage,
// at a random spot. Walk up and press E and the lid flips open on three cards, one of them rare or better;
// then it vanishes until the game mode brings it out again.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CramwichLunchbox.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UPointLightComponent;

UCLASS()
class CRAMWICHGAME_API ACramwichLunchbox : public AActor
{
	GENERATED_BODY()

public:
	ACramwichLunchbox();
	virtual void Tick(float DeltaSeconds) override;

	bool IsReady() const { return bReady; }
	bool IsGone() const { return bGone; }
	void Open();
	// put away out of sight, with no effects (how every run starts)
	void Stow();
	// move there, closed and ready (Reappear also pops it in with a burst)
	void PlaceAt(const FVector& Loc, float Yaw);
	void Reappear(const FVector& Loc, float Yaw);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Glow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;

	bool bReady = true;
	bool bGone = false;      // put away, waiting for the game mode to bring it out
	float VanishIn = 0.f;
	float PopT = 1.f;        // 0..1 pop-in when it reappears
	float LastScale = 1.f;
	float LidAngle = 0.f;
	float Clock = 0.f;
};
