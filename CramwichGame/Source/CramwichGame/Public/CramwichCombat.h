// One actor that runs every toothpick swing, projectile, pickup, particle, shockwave, puddle and damage number in the arena.
// All of them are drawn with instanced static meshes so hundreds of crumbs and pickle chips cost almost nothing.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CramwichTypes.h"
#include "CramwichCombat.generated.h"

class ACramwichEnemy;
class ACramwichCharacter;
class UInstancedStaticMeshComponent;
class UMaterialInterface;

UENUM()
enum class EDamageSource : uint8
{
	Toothpick,
	Lettuce,
	Tomato,
	Cheese,
	Pickle,
	Ham,
	Butter,
	MAX
};

UENUM()
enum class EProjKind : uint8
{
	Toothpick,
	PickleChip,
	Tomato,
	EnemyPick
};

UENUM()
enum class EPickupKind : uint8
{
	Crumb,     // value 1, small
	Toasted,   // value 4
	Crouton,   // value 15
	Tip,
	Jam,
	Magnet
};

struct FCwProjectile
{
	EProjKind Kind = EProjKind::Toothpick;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	FVector Origin = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	float Damage = 10.f;
	float Life = 2.f;
	float Age = 0.f;
	float Radius = 40.f;
	float Range = 1000.f;
	float AoE = 200.f;
	float Spin = 0.f;
	int32 Pierce = 1;
	bool bReturning = false;
	EDamageSource Source = EDamageSource::Toothpick;
	TArray<TWeakObjectPtr<ACramwichEnemy>, TInlineAllocator<6>> Hit;
};

struct FCwParticle
{
	FVector Pos, Vel;
	FRotator Rot, Spin;
	FLinearColor Color;
	float Life, MaxLife, Size, Gravity;
	bool bGlow;
};

struct FCwRing
{
	FVector Pos;
	float R0, R1, Life, MaxLife;
	FLinearColor Color;
};

struct FCwPuddle
{
	FVector Pos;
	float Radius, Life, Dps, Tick, Yaw;
};

struct FCwPickup
{
	EPickupKind Kind;
	FVector Pos, Vel;
	float Value;
	float Age;
	float Phase;
	bool bMagnet;
	bool bGrounded;
};

struct FCwDamageNumber
{
	FVector Pos;
	float Value;
	float Age;
	bool bCrit;
	bool bPlayer;
	FVector2D Drift;
};

/** One swing of the toothpick: the blade sweeps an arc around Toast and hits whatever it passes. */
struct FCwSwing
{
	float Yaw = 0.f;       // middle of the arc
	float Arc = 150.f;     // degrees; 360 is a full spin
	float Reach = 230.f;   // cm from Toast's centre to the tip
	float Damage = 20.f;
	float Sign = 1.f;      // sweep direction
	float Delay = 0.f;     // follow-up swings wait their turn
	float Age = 0.f;
	float Dur = 0.16f;
	bool bStarted = false;
	bool bLanded = false;
	TArray<TWeakObjectPtr<ACramwichEnemy>, TInlineAllocator<16>> Hit;
};

struct FCwOrbiter
{
	FVector Pos;
	float Yaw;
	float Scale;
};

UCLASS()
class CRAMWICHGAME_API ACramwichCombat : public AActor
{
	GENERATED_BODY()

public:
	ACramwichCombat();
	virtual void Tick(float DeltaSeconds) override;

	// ---- enemies
	void RegisterEnemy(ACramwichEnemy* E);
	void UnregisterEnemy(ACramwichEnemy* E);
	const TArray<ACramwichEnemy*>& GetEnemies() const { return Enemies; }
	void QueryEnemies(const FVector& Center, float Radius, TArray<ACramwichEnemy*>& Out) const;
	ACramwichEnemy* NearestEnemy(const FVector& From, float MaxRange, const TArray<ACramwichEnemy*>* Exclude = nullptr) const;
	void NeighborsFor(const ACramwichEnemy* E, float Radius, TArray<ACramwichEnemy*>& Out) const;

	/** Player damage to an enemy: rolls crits, shows the number, records the damage per weapon. */
	void DamageEnemy(ACramwichEnemy* E, float Amount, EDamageSource Source, const FVector& KnockDir = FVector::ZeroVector, float Knock = 0.f);
	void DamageArea(const FVector& Center, float Radius, float Amount, EDamageSource Source, float Knock);

	// ---- the toothpick: melee swings that follow Toast
	void Slash(float Yaw, float Arc, float Reach, float Damage, float Sign, float Delay);
	bool IsSwinging() const { return Swings.Num() > 0; }
	float GetSwingAge() const { return Swings.Num() > 0 ? Swings[0].Age / Swings[0].Dur : -1.f; } // test log: 0..1 while cutting

	// ---- projectiles
	void FirePickle(const FVector& From, const FVector& Dir, float Damage, float Range, float Speed);
	void LobTomato(const FVector& From, const FVector& Target, float Damage, float AoE, float PuddleTime);
	void FireEnemyPick(const FVector& From, const FVector& Dir, float Damage, float Speed);

	// ---- effects
	void Burst(const FVector& At, const FLinearColor& Color, int32 Count, float Speed, float Size = 1.f, bool bGlow = false, float Gravity = 1.f);
	void Ring(const FVector& At, float R0, float R1, float Life, const FLinearColor& Color);
	void AddDamageNumber(const FVector& At, float Value, bool bCrit, bool bPlayer = false);
	void SetOrbiters(const TArray<FCwOrbiter>& In) { Orbiters = In; }

	// ---- pickups
	void DropCrumbs(const FVector& At, float XPValue);
	void DropPickup(EPickupKind Kind, const FVector& At, float Value = 1.f);
	void MagnetizeAll();
	int32 CountPickups(EPickupKind Kind) const;

	const TArray<FCwDamageNumber>& GetDamageNumbers() const { return DamageNumbers; }
	float DamageBySource[(int32)EDamageSource::MAX] = {};
	int32 Kills = 0;

	void ClearAll();

private:
	void TickSwings(float Dt);
	void TickProjectiles(float Dt);
	void TickParticles(float Dt);
	void TickPickups(float Dt);
	void TickPuddles(float Dt);
	void RebuildGrid();
	void Render();
	void Explode(const FCwProjectile& P);
	ACramwichCharacter* Player() const;

	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, const FString& MeshPath, UMaterialInterface* Override = nullptr,
		bool bShadow = false, int32 Stencil = 0);
	static void Sync(UInstancedStaticMeshComponent* ISM, const TArray<FTransform>& Xf, const TArray<FLinearColor>* Colors = nullptr);

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmToothpick;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmSlash;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmEnemyPick;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmChip;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmTomato;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmDebris;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmSpark;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmRing;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmSplat;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmCrumb;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmCrouton;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmTip;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmJam;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmMagnet;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> IsmLeaf;

	TArray<ACramwichEnemy*> Enemies;
	TMap<int64, TArray<ACramwichEnemy*>> Grid;
	TArray<FCwSwing> Swings;
	TArray<FCwProjectile> Projectiles;
	TArray<FCwParticle> Particles;
	TArray<FCwRing> Rings;
	TArray<FCwPuddle> Puddles;
	TArray<FCwPickup> Pickups;
	TArray<FCwDamageNumber> DamageNumbers;
	TArray<FCwOrbiter> Orbiters;
	float Clock = 0.f;
	static constexpr float CellSize = 400.f;
};
