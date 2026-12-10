// Shared types for Cramwich: run state, stats, upgrades (fillings, condiments, toothpick) and enemy kinds.
#pragma once

#include "CoreMinimal.h"
#include "CramwichTypes.generated.h"

UENUM()
enum class ECramwichState : uint8
{
	Title,
	Playing,
	LevelUp,
	Shop,
	Paused,
	GameOver,
	Question   // answering the question that earns the card the player picked
};

UENUM()
enum class ERarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary,
	MAX
};

/** The six fillings. Each one is a weapon or ability, and each level adds a visible layer to the sandwich. */
UENUM()
enum class EFilling : uint8
{
	Lettuce,  // orbiting leaf blades + glide
	Tomato,   // lobbed slices that splat
	Cheese,   // shield that absorbs hits
	Pickle,   // boomerang chips
	Ham,      // shockwave slam
	Butter,   // damaging slide
	MAX
};

/** Condiments: passive stat upgrades. They do not add layers. */
UENUM()
enum class ECondiment : uint8
{
	Ketchup,     // damage
	HotSauce,    // attack speed
	Mustard,     // area
	Juice,       // move speed
	Cookie,      // max HP
	Grapes,      // regen
	IceCube,     // armor
	Egg,         // XP gain
	Cheddar,     // crit
	Chopsticks,  // pickup range
	Jello,       // extra jump
	GoldCap,     // luck
	Milk,        // extra projectile
	Carrot,      // projectile speed + duration
	MAX
};

UENUM()
enum class EUpgradeKind : uint8
{
	Toothpick,
	Filling,
	Condiment
};

UENUM()
enum class EEnemyKind : uint8
{
	Gherkin,     // small fast pickle, swarm fodder
	Pickle,      // runner
	SodaCan,     // slow brute
	BurntToast,  // keeps its distance and throws toothpicks
	ClubSandwich // boss
};

USTRUCT()
struct FUpgradeOffer
{
	GENERATED_BODY()

	UPROPERTY() EUpgradeKind Kind = EUpgradeKind::Toothpick;
	UPROPERTY() uint8 Index = 0;          // EFilling / ECondiment
	UPROPERTY() ERarity Rarity = ERarity::Common;
	UPROPERTY() int32 CurrentLevel = 0;   // 0 = new
};

/** Everything that upgrades change. Recomputed from base values + condiments whenever the build changes. */
USTRUCT()
struct FPlayerStats
{
	GENERATED_BODY()

	float MaxHP = 100.f;
	float Regen = 0.f;            // HP per second
	float Armor = 0.f;            // 0..0.6 damage reduction
	float MoveSpeedMult = 1.f;
	float DamageMult = 1.f;
	float CooldownMult = 1.f;     // lower is faster
	float AreaMult = 1.f;
	int32 ExtraProjectiles = 0;
	float PickupRadius = 320.f;   // cm
	float XPMult = 1.f;
	float Luck = 0.f;
	float CritChance = 0.05f;
	float CritMult = 1.75f;
	int32 ExtraJumps = 0;
	float ProjectileSpeedMult = 1.f;
	float DurationMult = 1.f;
	int32 TipBonus = 0;
};

struct FUpgradeInfo
{
	FString Name;
	FString Icon;      // texture name under /Game/Cramwich/UI/Icons (without T_Icon_)
	FLinearColor Color;
	int32 MaxLevel = 5;
};

namespace Cramwich
{
	FLinearColor RarityColor(ERarity R);
	FString RarityName(ERarity R);
	float RarityMult(ERarity R);

	const FUpgradeInfo& FillingInfo(EFilling F);
	const FUpgradeInfo& CondimentInfo(ECondiment C);
	const FUpgradeInfo& ToothpickInfo();

	/** Card text: what picking this offer does, given the level it is at now. */
	TArray<FString> DescribeOffer(const FUpgradeOffer& Offer);
	FString OfferName(const FUpgradeOffer& Offer);
	FString OfferIcon(const FUpgradeOffer& Offer);

	/** Per-level stat bonus a condiment grants at rarity multiplier 1. */
	float CondimentStep(ECondiment C);

	FString FormatTime(float Seconds);

	/** Asset paths. */
	FString IconPath(const FString& Name);
	FString SoundPath(const FString& Name);
}
