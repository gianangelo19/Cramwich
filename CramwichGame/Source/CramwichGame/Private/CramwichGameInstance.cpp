#include "CramwichGameInstance.h"
#include "CramwichTypes.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"
#include "CramwichReviewer.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"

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

	LoadBank();
	RefreshApiKey();
	Maker = MakeShared<FCwQuizMaker, ESPMode::ThreadSafe>();
	if (FParse::Param(FCommandLine::Get(), TEXT("cramwichdumprequests")))
	{
		Maker->DumpDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cramwich/Debug"));
		IFileManager::Get().MakeDirectory(*Maker->DumpDir, true);
	}
	// -cramwichreviewer="path/to/file" makes questions from that file at start-up (with -cramwichquit, then quits)
	FString ReviewerArg;
	if (FParse::Value(FCommandLine::Get(), TEXT("cramwichreviewer="), ReviewerArg, false))
	{
		ReviewerArg.TrimQuotesInline();
		bQuitWhenReviewerDone = FParse::Param(FCommandLine::Get(), TEXT("cramwichquit"));
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer from the command line: %s"), *ReviewerArg);
		if (!StartReviewer(ReviewerArg) && bQuitWhenReviewerDone)
		{
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer result ok=0 error=%s"), *ReviewerError);
			FPlatformMisc::RequestExit(false, TEXT("cramwichquit"));
		}
	}
}

void UCramwichGameInstance::Shutdown()
{
	if (Maker.IsValid())
	{
		Maker->Cancel();
	}
	Super::Shutdown();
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

// ------------------------------------------------------------------------------------------------ question bank

FString UCramwichGameInstance::BankPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cramwich/QuestionBank.json"));
}

FString UCramwichGameInstance::ReportPath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cramwich/ReviewerReport.txt"));
}

void UCramwichGameInstance::LoadBank()
{
	FString Json;
	FString Error;
	if (FFileHelper::LoadFileToString(Json, *BankPath()))
	{
		FCwQuizBank Loaded;
		if (FCwQuizBank::FromJson(Json, Loaded, Error) && !Loaded.IsEmpty())
		{
			Bank = MoveTemp(Loaded);
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] question bank: %d questions from %s"), Bank.Questions.Num(), *Bank.SourceFile);
			return;
		}
		UE_LOG(LogTemp, Warning, TEXT("[Cramwich] saved question bank unreadable (%s); using the sample"), *Error);
	}
	UseSampleBank();
}

void UCramwichGameInstance::UseSampleBank()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Cramwich/Quiz/SampleBank.json"));
	FString Json;
	FString Error;
	FCwQuizBank Sample;
	if (!FFileHelper::LoadFileToString(Json, *Path) || !FCwQuizBank::FromJson(Json, Sample, Error))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Cramwich] sample question bank missing or unreadable at %s (%s)"), *Path, *Error);
		return;
	}
	Sample.bSample = true;
	Bank = MoveTemp(Sample);
	// The sample is never saved: a saved bank always means the player's own reviewer. Theirs is set aside, not deleted.
	if (IFileManager::Get().FileSize(*BankPath()) >= 0)
	{
		const FString Prev = FPaths::GetPath(BankPath()) / TEXT("QuestionBank.prev.json");
		if (IFileManager::Get().Move(*Prev, *BankPath(), true, true))
		{
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] the saved question bank was moved to %s"), *Prev);
		}
	}
	ReviewerNotice.Reset();
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] question bank: the sample (%d questions)"), Bank.Questions.Num());
}

void UCramwichGameInstance::SaveBank()
{
	if (Bank.bSample || Bank.IsEmpty())
	{
		return;
	}
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(BankPath()), true);
	FFileHelper::SaveStringToFile(Bank.ToJson(), *BankPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UCramwichGameInstance::RefreshApiKey()
{
	AISettings = FCwQuizMaker::LoadSettings();
}

bool UCramwichGameInstance::HasApiKey() const
{
	return AISettings.HasKey();
}

void UCramwichGameInstance::OpenGetKeyPage()
{
	FString Error;
	FPlatformProcess::LaunchURL(*FCwQuizMaker::GetKeyUrl(), nullptr, &Error);
	if (!Error.IsEmpty())
	{
		KeyState = ECwKeyState::Rejected;
		KeyMessage = FString::Printf(TEXT("Couldn't open the browser. Go to %s yourself."), *FCwQuizMaker::GetKeyUrl());
	}
}

void UCramwichGameInstance::PasteApiKey()
{
	FString Text;
	FPlatformApplicationMisc::ClipboardPaste(Text);
	PasteApiKeyText(Text);
}

void UCramwichGameInstance::PasteApiKeyText(const FString& Text)
{
	if (KeyState == ECwKeyState::Checking || IsMakingQuestions())
	{
		return;
	}
	ReviewerError.Reset();
	FString Why;
	if (!FCwQuizMaker::IsPlausibleKey(Text, Why))
	{
		KeyState = ECwKeyState::Rejected;
		KeyMessage = Why;
		PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f); // the message may not change between presses: the sound says it was refused again
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] pasted text is not a key (%d characters)"), Text.Len());
		return;
	}
	const FString Key = Text.TrimStartAndEnd();
	FCwAISettings S = FCwQuizMaker::LoadSettings();
	S.ApiKey = Key;
	KeyState = ECwKeyState::Checking;
	KeyMessage = TEXT("Asking Google whether the key works.");
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] checking the pasted key %s"), *FCwQuizMaker::MaskKey(Key));
	const int32 Gen = ++KeyCheckGen;
	TWeakObjectPtr<UCramwichGameInstance> WeakThis(this);
	FCwQuizMaker::CheckKey(S, [WeakThis, Key, Gen](ECwKeyCheck Result, const FString& Message)
	{
		UCramwichGameInstance* Self = WeakThis.Get();
		if (!Self || Gen != Self->KeyCheckGen)
		{
			return;
		}
		switch (Result)
		{
		case ECwKeyCheck::Works:
			FCwQuizMaker::SaveKey(Key);
			Self->KeyState = ECwKeyState::Works;
			Self->KeyMessage = TEXT("Your Gemini key works and is saved.");
			Self->PlaySfx(TEXT("SFX_Select"), 0.6f, 0.f, 0.f);
			break;
		case ECwKeyCheck::Unreachable:
			// probably offline: keep it, the upload will find out
			FCwQuizMaker::SaveKey(Key);
			Self->KeyState = ECwKeyState::Unverified;
			Self->KeyMessage = Message + TEXT(" The key is saved and will be checked when you upload.");
			break;
		default:
			Self->KeyState = ECwKeyState::Rejected;
			Self->KeyMessage = FString::Printf(TEXT("Google didn't accept that key, so it wasn't saved. Copy it again from Google AI Studio. (%s)"), *Message);
			Self->PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
			break;
		}
		Self->RefreshApiKey();
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] key check: %s (%s)"), Result == ECwKeyCheck::Works ? TEXT("works") : Result == ECwKeyCheck::Unreachable ? TEXT("unreachable") : TEXT("rejected"), *Message);
	});
}

void UCramwichGameInstance::RemoveApiKey()
{
	if (IsMakingQuestions())
	{
		return;
	}
	++KeyCheckGen;
	FCwQuizMaker::RemoveSavedKey();
	KeyState = ECwKeyState::None;
	KeyMessage.Reset();
	ReviewerError.Reset();
	RefreshApiKey();
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] pasted key removed; a key is %s"), HasApiKey() ? TEXT("still set elsewhere") : TEXT("no longer set"));
}

const FCwQuizMakerStatus& UCramwichGameInstance::GetMakerStatus() const
{
	static const FCwQuizMakerStatus None;
	return Maker.IsValid() ? Maker->GetStatus() : None;
}

bool UCramwichGameInstance::UploadReviewer()
{
	if (IsMakingQuestions())
	{
		return false;
	}
	// no key: say so now, before the player picks a file that can't be used yet
	RefreshApiKey();
	if (!HasApiKey())
	{
		ReviewerError = FCwQuizMaker::NoKeyMessage();
		ReviewerNotice.Reset();
		return false;
	}
	FString Path;
	if (!Cramwich::PickReviewerFile(Path))
	{
		return false;
	}
	return StartReviewer(Path);
}

void UCramwichGameInstance::CancelReviewer()
{
	if (Maker.IsValid())
	{
		Maker->Cancel();
	}
}

bool UCramwichGameInstance::StartReviewer(const FString& Path)
{
	ReviewerError.Reset();
	if (KeyState == ECwKeyState::Rejected)
	{
		// an upload moves on from a paste that failed: its message has done its job
		KeyState = ECwKeyState::None;
		KeyMessage.Reset();
	}
	RefreshApiKey();
	if (!Maker.IsValid() || Maker->IsBusy())
	{
		ReviewerError = TEXT("Already making questions from a reviewer.");
		return false;
	}
	FCwReviewerFile File;
	if (!Cramwich::ReadReviewer(Path, File, ReviewerError))
	{
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer not used: %s"), *ReviewerError);
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer read: %s (%s), %d characters of text, %d bytes of PDF, %d parts"),
		*File.Name, *File.Type, File.Text.Len(), File.Pdf.Num(), File.Parts);
	TWeakObjectPtr<UCramwichGameInstance> WeakThis(this);
	if (!Maker->Start(File, [WeakThis](bool bOk, FCwQuizBank&& NewBank, const FString& Report)
		{
			if (UCramwichGameInstance* Self = WeakThis.Get())
			{
				Self->OnReviewerDone(bOk, MoveTemp(NewBank), Report);
			}
		}))
	{
		ReviewerError = Maker->GetStatus().Error;
		return false;
	}
	return true;
}

void UCramwichGameInstance::OnReviewerDone(bool bOk, FCwQuizBank&& NewBank, const FString& Report)
{
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath()), true);
	FFileHelper::SaveStringToFile(Report, *ReportPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	if (bOk)
	{
		Bank = MoveTemp(NewBank);
		SaveBank();
		ReviewerError.Reset();
		ReviewerNotice = FString::Printf(TEXT("%d questions from %s"), Bank.Questions.Num(), *Bank.SourceFile);
		PlaySfx(TEXT("SFX_LevelUp"), 0.7f);
	}
	else
	{
		// The questions the player already had stay
		ReviewerError = Maker.IsValid() ? Maker->GetStatus().Error : FString();
	}
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer result ok=%d questions=%d dropped=%d quotes=%d/%d error=%s report=%s"),
		bOk ? 1 : 0, Bank.Questions.Num(), Bank.Dropped, Bank.QuotesFound, Bank.QuotesChecked, *ReviewerError, *ReportPath());
	if (bQuitWhenReviewerDone)
	{
		FPlatformMisc::RequestExit(false, TEXT("cramwichquit"));
	}
}
