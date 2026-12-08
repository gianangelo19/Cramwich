#include "CramwichGameInstance.h"
#include "CramwichTypes.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"

static const TCHAR* SaveSlot = TEXT("CramwichSave");

void UCramwichGameInstance::Init()
{
	Super::Init();
	Save = Cast<UCramwichSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Save)
	{
		Save = Cast<UCramwichSave>(UGameplayStatics::CreateSaveGameObject(UCramwichSave::StaticClass()));
	}
	const FString FontDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Cramwich/Fonts"));
	CompositeFont = MakeShared<FStandaloneCompositeFont>(FName("CrumbPixel"), FontDir / TEXT("CrumbPixel.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
	TextCompositeFont = MakeShared<FStandaloneCompositeFont>(FName("CrumbPixelText"), FontDir / TEXT("CrumbPixelText.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
}

UCramwichGameInstance* UCramwichGameInstance::Get(const UObject* WorldContext)
{
	return WorldContext ? Cast<UCramwichGameInstance>(UGameplayStatics::GetGameInstance(WorldContext)) : nullptr;
}

UObject* UCramwichGameInstance::LoadAsset(const FString& Path)
{
	if (TObjectPtr<UObject>* Found = Cache.Find(Path))
	{
		return Found->Get();
	}
	UObject* Obj = StaticLoadObject(UObject::StaticClass(), nullptr, *Path);
	if (!Obj)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Cramwich] missing asset %s"), *Path);
	}
	Cache.Add(Path, Obj);
	return Obj;
}

UTexture2D* UCramwichGameInstance::Icon(const FString& Name)
{
	return Load<UTexture2D>(Cramwich::IconPath(Name));
}

void UCramwichGameInstance::PlaySfx(const FString& Name, float Volume, float PitchJitter, float MinInterval)
{
	const double Now = FPlatformTime::Seconds();
	if (double* Last = LastPlayed.Find(Name))
	{
		if (Now - *Last < MinInterval)
		{
			return;
		}
	}
	LastPlayed.Add(Name, Now);
	if (USoundBase* S = Load<USoundBase>(Cramwich::SoundPath(Name)))
	{
		const float Pitch = 1.f + FMath::FRandRange(-PitchJitter, PitchJitter);
		UGameplayStatics::PlaySound2D(this, S, Volume * (Save ? Save->SfxVolume : 0.8f), Pitch);
	}
}

void UCramwichGameInstance::SaveSettings()
{
	if (Save)
	{
		UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
	}
}

FSlateFontInfo UCramwichGameInstance::Font(float Size, int32 Outline, bool bText) const
{
	FSlateFontInfo Info(bText && TextCompositeFont.IsValid() ? TextCompositeFont : CompositeFont, Size);
	if (Outline > 0)
	{
		Info.OutlineSettings.OutlineSize = Outline;
		Info.OutlineSettings.OutlineColor = FLinearColor(0.04f, 0.02f, 0.06f, 1.f);
	}
	return Info;
}
