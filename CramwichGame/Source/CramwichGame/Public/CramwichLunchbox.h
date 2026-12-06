// A lunchbox chest from the fridge level. Walk up and press E: the lid flips open and offers three Rare-or-better cards.
// It refills after a while, so the climb to reach it is worth repeating.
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
	float GetRefillFrac() const { return bReady ? 1.f : 1.f - RefillLeft / RefillTime; }
	void Open();
	void ResetBox();

	UPROPERTY(EditAnywhere) float RefillTime = 100.f;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Glow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;

	bool bReady = true;
	float RefillLeft = 0.f;
	float LidAngle = 0.f;
	float Clock = 0.f;
};
