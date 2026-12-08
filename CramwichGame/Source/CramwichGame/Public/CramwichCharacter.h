// Toast, the player: a pair of bread slices that slashes with a toothpick. Fillings earned during the run stack between the
// slices as separate meshes (never baked in), and each filling is also a weapon or ability.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CramwichTypes.h"
#include "CramwichCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UCramwichAnimInstance;
class ACramwichCombat;
class UMaterialInstanceDynamic;

UCLASS()
class CRAMWICHGAME_API ACramwichCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACramwichCharacter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	// ---- input (fed by the player controller)
	void SetMoveInput(const FVector2D& In) { MoveInput = In; }
	void AddLook(float Yaw, float Pitch);
	void JumpPressed();
	void JumpReleased();
	void SlidePressed();
	bool bAutoPilot = false; // test bot

	// ---- run progress
	FPlayerStats Stats;
	float HP = 100.f;
	int32 Level = 1;
	float XP = 0.f;
	float XPToNext = 8.f;
	int32 Tips = 0;
	int32 Rerolls = 2;
	int32 PendingLevelUps = 0;

	int32 ToothpickLevel = 1;
	float ToothpickBonus = 0.f;
	int32 FillingLevel[(int32)EFilling::MAX] = {};
	float FillingBonus[(int32)EFilling::MAX] = {};
	int32 CondimentLevel[(int32)ECondiment::MAX] = {};
	float CondimentValue[(int32)ECondiment::MAX] = {};
	float ShopDamageBonus = 0.f;
	TArray<EFilling> StackOrder;

	void ApplyOffer(const FUpgradeOffer& Offer);
	void RecomputeStats();
	void GainXP(float Amount);
	void AddTips(int32 N);
	void Heal(float Amount);
	/** Returns true if the hit landed (not blocked by i-frames or the cheese shield). */
	bool ApplyDamage(float Amount, const FVector& FromLocation);
	bool IsDead() const { return bDead; }
	bool HasFilling(EFilling F) const { return FillingLevel[(int32)F] > 0; }
	int32 NumLayers() const { return StackOrder.Num(); }
	float GetStackHeight() const { return StackHeightTarget; }
	float GetDashCooldownFrac() const { return DashCooldown > 0 ? FMath::Clamp(DashLeft / DashCooldown, 0.f, 1.f) : 0.f; }
	float GetShieldCharges() const { return ShieldCharges; }
	int32 GetShieldMax() const { return ShieldMax; }
	float GetShieldRechargeFrac() const;
	float GetHurtFlash() const { return HurtFlash; }
	bool IsGliding() const { return bGliding; }
	FVector GetAimPoint() const { return GetActorLocation() + FVector(0, 0, 20.f + StackHeight * 0.5f); }
	void ResetForMenu();
	void SetCameraIntro(float Alpha) { CameraIntro = Alpha; }
	void SetSensitivity(float S, bool bInvert) { Sensitivity = S; bInvertY = bInvert; }

	/** Zone effects from the level (jam slows, milk/yolk/fizz are slippery). Set by the game mode each frame. */
	void SetGroundZone(float SpeedMult, bool bSlippery) { ZoneSpeed = SpeedMult; bZoneSlip = bSlippery; }

private:
	void TickMovement(float Dt);
	void TickWeapons(float Dt);
	void TickVisuals(float Dt);
	void AddLayer(EFilling F);
	void HamSlam(float Mult);
	ACramwichCombat* Combat() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Bubble;
	UPROPERTY() TObjectPtr<UCramwichAnimInstance> Anim;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> StackLayers;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Overlay;

	FVector2D MoveInput = FVector2D::ZeroVector;
	float Sensitivity = 1.f;
	bool bInvertY = false;
	bool bJumpHeld = false;
	bool bGliding = false;
	bool bDead = false;
	float DeathTime = 0.f;

	float StackHeight = 0.f;          // animated toward the target with a bounce
	float StackHeightTarget = 0.f;
	float StackVel = 0.f;
	float Squash = 0.f;
	float SquashVel = 0.f;
	float CameraIntro = 1.f;
	float CameraDist = 560.f;

	float IFrames = 0.f;
	float HurtFlash = 0.f;
	float RegenAcc = 0.f;
	float FallStartZ = 0.f;
	bool bWasFalling = false;

	float DashLeft = 0.f;
	float DashCooldown = 2.f;
	float DashActive = 0.f;
	FVector DashDir = FVector::ZeroVector;
	TArray<TWeakObjectPtr<AActor>> DashHit;

	float ZoneSpeed = 1.f;
	bool bZoneSlip = false;

	// weapon timers
	float ToothpickTimer = 0.5f;
	float SlashSign = 1.f;          // alternates so swings go back and forth
	float SlashFaceYaw = 0.f;
	float SlashFaceTime = 0.f;
	static constexpr float SlashGap = 0.13f; // between the swings of one volley
	float PickleTimer = 1.f;
	float TomatoTimer = 1.5f;
	float HamTimer = 2.f;
	float ShieldCharges = 0.f;
	int32 ShieldMax = 0;
	float ShieldTimer = 0.f;
	float LeafAngle = 0.f;
	TMap<TWeakObjectPtr<AActor>, float> LeafHits;
	float AttackAnimCooldown = 0.f;

	// stack layers: pop-in animation and thickness (cm, from each filling's Top socket)
	TArray<float> LayerPop;
	TArray<float> LayerThick;
	FRotator StackBaseFix = FRotator::ZeroRotator;
	float StackBaseInvScale = 1.f;   // undoes the stack bone's rest scale
	TArray<float> LayerBaseScale;
	float Shake = 0.f;
	FVector SpawnPoint = FVector::ZeroVector;
	float FallSpeed = 0.f;

	// test bot
	float BotTime = 0.f;
	FVector BotDir = FVector::ForwardVector;
	float BotTurn = 0.f;

public:
	void AddShake(float Amount) { Shake = FMath::Max(Shake, Amount); }
	void DebugKill() { IFrames = 0.f; ShieldCharges = 0.f; ApplyDamage(1e6f, GetActorLocation() + FVector(100, 0, 0)); }
	float GetLeafRadius() const;
	float GetSlashReach() const;
	void DebugSlashNow() { ToothpickTimer = 0.f; }
};
