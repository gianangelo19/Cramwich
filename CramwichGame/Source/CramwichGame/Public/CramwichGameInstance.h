// Keeps loaded assets alive, plays sounds, and stores settings + best runs between sessions.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "CramwichGameInstance.generated.h"

class USoundBase;
class UTexture2D;

UCLASS()
class CRAMWICHGAME_API UCramwichSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() float BestTime = 0.f;
	UPROPERTY() int32 BestKills = 0;
	UPROPERTY() int32 BestLevel = 0;
	UPROPERTY() int32 Runs = 0;
	UPROPERTY() int32 RetroMode = 0;        // 0 full, 1 lite, 2 off
	UPROPERTY() int32 PixelLines = 270;
	UPROPERTY() float MouseSensitivity = 1.0f;
	UPROPERTY() float MusicVolume = 0.6f;
	UPROPERTY() float SfxVolume = 0.8f;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() TArray<FString> BestRecipe;
};

UCLASS()
class CRAMWICHGAME_API UCramwichGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;

	static UCramwichGameInstance* Get(const UObject* WorldContext);

	/** Load an asset by path and keep it referenced for the session. */
	UObject* LoadAsset(const FString& Path);
	template <typename T> T* Load(const FString& Path) { return Cast<T>(LoadAsset(Path)); }

	UTexture2D* Icon(const FString& Name);
	void PlaySfx(const FString& Name, float Volume = 1.f, float PitchJitter = 0.06f, float MinInterval = 0.03f);

	void SaveSettings();
	UCramwichSave* GetSave() const { return Save; }

	/** Shared Slate fonts, sized in Slate units: Crumb Pixel (display) or, with bText, Crumb Pixel Text (descriptions). */
	struct FSlateFontInfo Font(float Size, int32 Outline = 0, bool bText = false) const;

private:
	UPROPERTY() TMap<FString, TObjectPtr<UObject>> Cache;
	UPROPERTY() TObjectPtr<UCramwichSave> Save;
	TMap<FString, double> LastPlayed;
	TSharedPtr<struct FCompositeFont> CompositeFont;
	TSharedPtr<struct FCompositeFont> TextCompositeFont;
};
