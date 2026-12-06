// Fridge food that fights back. Lightweight actor with its own simple movement (no CharacterMovement),
// so a couple hundred can chase the sandwich at once.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CramwichTypes.h"
#include "CramwichEnemy.generated.h"

class USkeletalMeshComponent;
class UCramwichAnimInstance;
class UMaterialInstanceDynamic;

UCLASS()
class CRAMWICHGAME_API ACramwichEnemy : public AActor
{
	GENERATED_BODY()

public:
	ACramwichEnemy();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void Init(EEnemyKind InKind, float HPScale, float DamageScale, bool bInElite);

	/** Returns true if this hit killed it. */
	bool TakeHit(float Amount, const FVector& KnockDir, float Knock);
	void ApplySlow(float Fraction, float Seconds);

	bool IsAlive() const { return !bDead; }
	float GetRadius() const { return Radius; }
	FVector GetCenter() const { return GetActorLocation() + FVector(0, 0, Height * 0.5f); }
	float GetHeight() const { return Height; }

	EEnemyKind Kind = EEnemyKind::Pickle;
	bool bElite = false;
	bool bBoss = false;
	float HP = 10.f;
	float MaxHP = 10.f;
	float XPValue = 1.f;
	FString DisplayName;

private:
	void Move(float Dt);
	void Think(float Dt);
	void Die();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UCramwichAnimInstance> Anim;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Overlay;

	FVector Vel = FVector::ZeroVector;
	FVector Knockback = FVector::ZeroVector;
	float VelZ = 0.f;
	float Speed = 400.f;
	float Damage = 5.f;
	float Radius = 40.f;
	float Height = 100.f;
	float Scale = 1.f;
	float AttackCooldown = 0.f;
	float AttackWindup = -1.f;
	float Flash = 0.f;
	float RimBase = 0.f;
	float DeadTime = 0.f;
	float SlowTime = 0.f;
	float SlowFrac = 0.f;
	float StuckTime = 0.f;
	float RangedCooldown = 2.f;
	float BossTimer = 4.f;
	float DashTime = 0.f;
	float SpawnTime = 0.f;
	float GroundZ = 0.f;
	FVector DashDir = FVector::ZeroVector;
	bool bDead = false;
	bool bGrounded = true;
	int32 ThinkFrame = 0;
};
