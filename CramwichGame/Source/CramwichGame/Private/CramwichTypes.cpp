#include "CramwichTypes.h"

namespace Cramwich
{
	FLinearColor RarityColor(ERarity R)
	{
		switch (R)
		{
		case ERarity::Common: return FLinearColor(0.85f, 0.85f, 0.82f);
		case ERarity::Uncommon: return FLinearColor(0.30f, 0.90f, 0.35f);
		case ERarity::Rare: return FLinearColor(0.25f, 0.62f, 1.0f);
		case ERarity::Epic: return FLinearColor(0.78f, 0.35f, 1.0f);
		case ERarity::Legendary: return FLinearColor(1.0f, 0.72f, 0.12f);
		default: return FLinearColor::White;
		}
	}

	FString RarityName(ERarity R)
	{
		static const TCHAR* Names[] = { TEXT("COMMON"), TEXT("UNCOMMON"), TEXT("RARE"), TEXT("EPIC"), TEXT("LEGENDARY") };
		return Names[FMath::Clamp((int32)R, 0, 4)];
	}

	float RarityMult(ERarity R)
	{
		static const float M[] = { 1.0f, 1.25f, 1.5f, 2.0f, 2.6f };
		return M[FMath::Clamp((int32)R, 0, 4)];
	}

	const FUpgradeInfo& FillingInfo(EFilling F)
	{
		static const FUpgradeInfo Info[] = {
			{ TEXT("LETTUCE"), TEXT("Lettuce"), FLinearColor(0.45f, 0.9f, 0.3f), 5 },
			{ TEXT("TOMATO"), TEXT("Tomato"), FLinearColor(1.0f, 0.3f, 0.2f), 5 },
			{ TEXT("CHEESE"), TEXT("Cheese"), FLinearColor(1.0f, 0.82f, 0.2f), 5 },
			{ TEXT("PICKLE"), TEXT("Pickle"), FLinearColor(0.4f, 0.75f, 0.2f), 5 },
			{ TEXT("HAM"), TEXT("Ham"), FLinearColor(1.0f, 0.55f, 0.6f), 5 },
			{ TEXT("BUTTER"), TEXT("Butter"), FLinearColor(1.0f, 0.92f, 0.5f), 5 },
		};
		return Info[FMath::Clamp((int32)F, 0, 5)];
	}

	const FUpgradeInfo& CondimentInfo(ECondiment C)
	{
		static const FUpgradeInfo Info[] = {
			{ TEXT("KETCHUP"), TEXT("Ketchup"), FLinearColor(0.95f, 0.2f, 0.15f), 5 },
			{ TEXT("HOT SAUCE"), TEXT("HotSauce"), FLinearColor(1.0f, 0.35f, 0.1f), 5 },
			{ TEXT("SPICY MUSTARD"), TEXT("Mustard"), FLinearColor(1.0f, 0.85f, 0.15f), 5 },
			{ TEXT("ORANGE JUICE"), TEXT("Juice"), FLinearColor(1.0f, 0.6f, 0.1f), 5 },
			{ TEXT("COOKIE"), TEXT("Cookie"), FLinearColor(0.85f, 0.6f, 0.3f), 5 },
			{ TEXT("GRAPES"), TEXT("Grapes"), FLinearColor(0.6f, 0.3f, 0.85f), 5 },
			{ TEXT("ICE CUBE"), TEXT("IceCube"), FLinearColor(0.6f, 0.9f, 1.0f), 5 },
			{ TEXT("CRACKED EGG"), TEXT("Egg"), FLinearColor(1.0f, 0.95f, 0.8f), 5 },
			{ TEXT("SHARP CHEDDAR"), TEXT("Cheddar"), FLinearColor(1.0f, 0.6f, 0.15f), 5 },
			{ TEXT("CHOPSTICKS"), TEXT("Chopsticks"), FLinearColor(0.9f, 0.75f, 0.5f), 5 },
			{ TEXT("JELLO"), TEXT("Jello"), FLinearColor(0.95f, 0.15f, 0.25f), 3 },
			{ TEXT("LUCKY CAP"), TEXT("GoldCap"), FLinearColor(1.0f, 0.8f, 0.2f), 5 },
			{ TEXT("EXTRA HELPING"), TEXT("Milk"), FLinearColor(0.4f, 0.6f, 1.0f), 3 },
			{ TEXT("CARROT"), TEXT("Carrot"), FLinearColor(1.0f, 0.5f, 0.1f), 5 },
		};
		return Info[FMath::Clamp((int32)C, 0, (int32)ECondiment::MAX - 1)];
	}

	const FUpgradeInfo& ToothpickInfo()
	{
		static const FUpgradeInfo Info = { TEXT("TOOTHPICK"), TEXT("Toothpick"), FLinearColor(0.95f, 0.8f, 0.5f), 5 };
		return Info;
	}

	float CondimentStep(ECondiment C)
	{
		switch (C)
		{
		case ECondiment::Ketchup: return 0.10f;     // +10% damage
		case ECondiment::HotSauce: return 0.08f;    // -8% cooldowns
		case ECondiment::Mustard: return 0.10f;     // +10% area
		case ECondiment::Juice: return 0.06f;       // +6% move speed
		case ECondiment::Cookie: return 15.f;       // +15 max HP
		case ECondiment::Grapes: return 0.4f;       // +0.4 HP/s
		case ECondiment::IceCube: return 0.05f;     // +5% armor
		case ECondiment::Egg: return 0.10f;         // +10% XP
		case ECondiment::Cheddar: return 0.05f;     // +5% crit chance
		case ECondiment::Chopsticks: return 0.25f;  // +25% pickup range
		case ECondiment::Jello: return 1.f;         // +1 jump
		case ECondiment::GoldCap: return 0.10f;     // +10% luck
		case ECondiment::Milk: return 1.f;          // +1 projectile
		case ECondiment::Carrot: return 0.10f;      // +10% projectile speed and duration
		default: return 0.f;
		}
	}

	static FString Pct(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }

	FString OfferName(const FUpgradeOffer& O)
	{
		switch (O.Kind)
		{
		case EUpgradeKind::Toothpick: return ToothpickInfo().Name;
		case EUpgradeKind::Filling: return FillingInfo((EFilling)O.Index).Name;
		default: return CondimentInfo((ECondiment)O.Index).Name;
		}
	}

	FString OfferIcon(const FUpgradeOffer& O)
	{
		switch (O.Kind)
		{
		case EUpgradeKind::Toothpick: return ToothpickInfo().Icon;
		case EUpgradeKind::Filling: return FillingInfo((EFilling)O.Index).Icon;
		default: return CondimentInfo((ECondiment)O.Index).Icon;
		}
	}

	TArray<FString> DescribeOffer(const FUpgradeOffer& O)
	{
		TArray<FString> L;
		const float RM = RarityMult(O.Rarity);
		const int32 Next = O.CurrentLevel + 1;
		if (O.Kind == EUpgradeKind::Toothpick)
		{
			switch (Next)
			{
			case 2: L.Add(TEXT("+1 TOOTHPICK")); break;
			case 3: L.Add(TEXT("+1 PIERCE")); L.Add(TEXT("+20% DAMAGE")); break;
			case 4: L.Add(TEXT("+1 TOOTHPICK")); break;
			default: L.Add(TEXT("+2 PIERCE")); L.Add(TEXT("-20% COOLDOWN")); break;
			}
			L.Add(FString::Printf(TEXT("+%s TOOTHPICK DMG"), *Pct(0.08f * RM)));
			return L;
		}
		if (O.Kind == EUpgradeKind::Filling)
		{
			const EFilling F = (EFilling)O.Index;
			if (O.CurrentLevel == 0)
			{
				switch (F)
				{
				case EFilling::Lettuce: L.Add(TEXT("LEAF BLADES ORBIT")); L.Add(TEXT("YOUR SANDWICH")); L.Add(TEXT("HOLD JUMP TO GLIDE")); break;
				case EFilling::Tomato: L.Add(TEXT("LOBS TOMATO SLICES")); L.Add(TEXT("THAT SPLAT AND")); L.Add(TEXT("LEAVE STICKY PUDDLES")); break;
				case EFilling::Cheese: L.Add(TEXT("A CHEESE SHIELD")); L.Add(TEXT("ABSORBS THE NEXT HIT")); L.Add(TEXT("RECHARGES OVER TIME")); break;
				case EFilling::Pickle: L.Add(TEXT("THROWS PICKLE CHIPS")); L.Add(TEXT("THAT CURVE BACK")); L.Add(TEXT("LIKE BOOMERANGS")); break;
				case EFilling::Ham: L.Add(TEXT("HAM SLAM SHOCKWAVE")); L.Add(TEXT("EVERY FEW SECONDS")); L.Add(TEXT("+15 MAX HP")); break;
				case EFilling::Butter: L.Add(TEXT("SHIFT SLIDE DEALS")); L.Add(TEXT("DAMAGE AND KNOCKBACK")); L.Add(TEXT("+6% MOVE SPEED")); break;
				default: break;
				}
				L.Add(TEXT("ADDS A LAYER!"));
				return L;
			}
			switch (F)
			{
			case EFilling::Lettuce: L.Add(TEXT("+1 LEAF BLADE")); break;
			case EFilling::Tomato: L.Add(Next % 2 ? TEXT("+1 TOMATO") : TEXT("+25% SPLAT SIZE")); break;
			case EFilling::Cheese: L.Add(TEXT("FASTER RECHARGE")); if (Next == 3) L.Add(TEXT("SHIELD BURST")); if (Next == 4) L.Add(TEXT("+1 CHARGE")); break;
			case EFilling::Pickle: L.Add(Next % 2 ? TEXT("+1 PICKLE CHIP") : TEXT("+30% RANGE")); break;
			case EFilling::Ham: L.Add(TEXT("+BIGGER SLAM")); L.Add(TEXT("+15 MAX HP")); break;
			case EFilling::Butter: L.Add(TEXT("SHORTER SLIDE COOLDOWN")); L.Add(TEXT("+6% MOVE SPEED")); break;
			default: break;
			}
			L.Add(FString::Printf(TEXT("+%s DAMAGE"), *Pct(0.15f * RM)));
			L.Add(TEXT("ADDS A LAYER!"));
			return L;
		}
		const ECondiment C = (ECondiment)O.Index;
		const float S = CondimentStep(C) * RM;
		switch (C)
		{
		case ECondiment::Ketchup: L.Add(FString::Printf(TEXT("+%s DAMAGE"), *Pct(S))); break;
		case ECondiment::HotSauce: L.Add(FString::Printf(TEXT("+%s ATTACK SPEED"), *Pct(S))); break;
		case ECondiment::Mustard: L.Add(FString::Printf(TEXT("+%s AREA"), *Pct(S))); break;
		case ECondiment::Juice: L.Add(FString::Printf(TEXT("+%s MOVE SPEED"), *Pct(S))); break;
		case ECondiment::Cookie: L.Add(FString::Printf(TEXT("+%d MAX HP"), FMath::RoundToInt(S))); L.Add(TEXT("AND HEALS IT")); break;
		case ECondiment::Grapes: L.Add(FString::Printf(TEXT("+%.1f HP REGEN/S"), S)); break;
		case ECondiment::IceCube: L.Add(FString::Printf(TEXT("+%s ARMOR"), *Pct(S))); break;
		case ECondiment::Egg: L.Add(FString::Printf(TEXT("+%s XP GAIN"), *Pct(S))); break;
		case ECondiment::Cheddar: L.Add(FString::Printf(TEXT("+%s CRIT CHANCE"), *Pct(S))); L.Add(TEXT("+10% CRIT DAMAGE")); break;
		case ECondiment::Chopsticks: L.Add(FString::Printf(TEXT("+%s PICKUP RANGE"), *Pct(S))); break;
		case ECondiment::Jello: L.Add(TEXT("+1 JUMP IN THE AIR")); break;
		case ECondiment::GoldCap: L.Add(FString::Printf(TEXT("+%s LUCK"), *Pct(S))); L.Add(TEXT("RARER CARDS, MORE TIPS")); break;
		case ECondiment::Milk: L.Add(TEXT("+1 PROJECTILE")); L.Add(TEXT("FOR EVERY WEAPON")); break;
		case ECondiment::Carrot: L.Add(FString::Printf(TEXT("+%s PROJECTILE SPEED"), *Pct(S))); L.Add(FString::Printf(TEXT("+%s DURATION"), *Pct(S))); break;
		default: break;
		}
		return L;
	}

	FString FormatTime(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
	}

	FString IconPath(const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Cramwich/UI/Icons/T_Icon_%s.T_Icon_%s"), *Name, *Name);
	}

	FString SoundPath(const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Cramwich/Audio/%s.%s"), *Name, *Name);
	}
}
