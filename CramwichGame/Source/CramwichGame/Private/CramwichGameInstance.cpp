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
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformApplicationMisc.h"

static const TCHAR* SaveSlot = TEXT("CramwichSave");

namespace Cramwich
{
	/** The Dock shows the Cramwich icon while playing from the editor build (CramwichFilePicker.cpp; Mac only). */
	void SetDockIcon(const FString& PngPath);
}

namespace
{
	/** Key=Value lines (keys lower case); ; and # start comments. */
	TMap<FString, FString> ReadValues(const FString& Path)
	{
		TMap<FString, FString> Out;
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			return Out;
		}
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			FString Key, Value;
			const FString L = Line.TrimStartAndEnd();
			if (!L.StartsWith(TEXT(";")) && !L.StartsWith(TEXT("#")) && L.Split(TEXT("="), &Key, &Value))
			{
				Out.Add(Key.TrimStartAndEnd().ToLower(), Value.TrimStartAndEnd());
			}
		}
		return Out;
	}

	bool WriteValues(const FString& Path, const FString& Comment, const TArray<TPair<FString, FString>>& Values)
	{
		FString Text = Comment + TEXT("\n");
		for (const TPair<FString, FString>& V : Values)
		{
			// one line each: a value can't carry a line break into the next key
			Text += V.Key + TEXT("=") + V.Value.Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")) + TEXT("\n");
		}
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	bool IsProfileName(const FString& Id)
	{
		if (Id.IsEmpty() || Id.Len() > 40)
		{
			return false;
		}
		for (const TCHAR C : Id)
		{
			if (!(FChar::IsAlnum(C) && C < 128) && C != TEXT('-'))
			{
				return false;
			}
		}
		return true;
	}
}

void UCramwichGameInstance::Init()
{
	Super::Init();
	Save = Cast<UCramwichSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
	if (!Save)
	{
		Save = Cast<UCramwichSave>(UGameplayStatics::CreateSaveGameObject(UCramwichSave::StaticClass()));
	}
	if (Save->Version < 2)
	{
		// Best runs used to be kept here for everyone on this computer; they now belong to each account's profile.
		// Saving again leaves the old ones behind (the settings stay).
		Save->Version = 2;
		UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0);
	}
	const FString FontDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Cramwich/Fonts"));
	CompositeFont = MakeShared<FStandaloneCompositeFont>(FName("CrumbPixel"), FontDir / TEXT("CrumbPixel.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
	TextCompositeFont = MakeShared<FStandaloneCompositeFont>(FName("CrumbPixelText"), FontDir / TEXT("CrumbPixelText.ttf"), EFontHinting::None, EFontLoadingPolicy::LazyLoad);
	if (!GIsEditor)
	{
		Cramwich::SetDockIcon(FPaths::ProjectContentDir() / TEXT("Cramwich/Icon/CramwichIcon.png"));
	}

	Maker = MakeShared<FCwQuizMaker, ESPMode::ThreadSafe>();
	if (FParse::Param(FCommandLine::Get(), TEXT("cramwichdumprequests")))
	{
		Maker->DumpDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Cramwich/Debug"));
		IFileManager::Get().MakeDirectory(*Maker->DumpDir, true);
	}
	RefreshAISettings();
	GoogleClient = FCwGoogle::LoadClient();
	// the profile in use when the game last closed
	ProfileId = ReadValues(ProfilesRoot() / TEXT("Current.ini")).FindRef(TEXT("profile"));
	if (!IsProfileName(ProfileId))
	{
		ProfileId = GuestProfile();
	}
	LoadProfile();
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] profile %s (%s); Google sign-in %s"), *ProfileId,
		ProfileId == GuestProfile() ? TEXT("guest") : HasPlayerKey() ? TEXT("pasted key") : IsSignedIn() ? TEXT("signed in") : TEXT("needs signing in again"),
		IsSignInSetUp() ? TEXT("set up") : TEXT("not set up in this copy"));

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
	CancelSignIn();
	CancelReviewer();
	SaveRecords();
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
	SaveRecords();
}

void UCramwichGameInstance::SaveRecords()
{
	TArray<uint8> Bytes;
	if (Records && UGameplayStatics::SaveGameToMemory(Records, Bytes))
	{
		IFileManager::Get().MakeDirectory(*ProfileDir(), true);
		FFileHelper::SaveArrayToFile(Bytes, *(ProfileDir() / TEXT("Records.sav")));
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

// ------------------------------------------------------------------------------------------------ profiles

FString UCramwichGameInstance::ProfilesRoot()
{
	// the self-tests keep to a folder of their own, so a test run never changes a player's questions or best runs
	const TCHAR* Cmd = FCommandLine::Get();
	FString TestIni;
	const bool bTest = FParse::Param(Cmd, TEXT("cramwichtest")) || FParse::Param(Cmd, TEXT("cramwichtour")) || FParse::Param(Cmd, TEXT("cramwichquiztest"))
		|| FParse::Param(Cmd, TEXT("cramwichaccounttest")) || FParse::Value(Cmd, TEXT("cramwichaiini="), TestIni);
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / (bTest ? TEXT("Cramwich/Test/Profiles") : TEXT("Cramwich/Profiles")));
}

const FString& UCramwichGameInstance::GuestProfile()
{
	static const FString Guest = TEXT("Guest");
	return Guest;
}

FString UCramwichGameInstance::ProfileDir() const
{
	return ProfilesRoot() / (ProfileId.IsEmpty() ? GuestProfile() : ProfileId);
}

FString UCramwichGameInstance::BankPath() const
{
	return ProfileDir() / TEXT("QuestionBank.json");
}

FString UCramwichGameInstance::ReportPath() const
{
	return ProfileDir() / TEXT("ReviewerReport.txt");
}

void UCramwichGameInstance::LoadProfile()
{
	AccountEmail.Reset();
	AccountName.Reset();
	RefreshToken.Reset();
	AccessToken.Reset();
	AccessExpiresAt = 0.0;
	PlayerKey.Reset();
	if (ProfileId != GuestProfile())
	{
		const TMap<FString, FString> Account = ReadValues(ProfileDir() / TEXT("Account.ini"));
		if (ProfileId.StartsWith(TEXT("k-")))
		{
			PlayerKey = Account.FindRef(TEXT("apikey"));
		}
		else
		{
			AccountEmail = Account.FindRef(TEXT("email"));
			AccountName = Account.FindRef(TEXT("name"));
			RefreshToken = Account.FindRef(TEXT("refreshtoken"));
		}
	}
	Records = nullptr;
	TArray<uint8> Bytes;
	if (FFileHelper::LoadFileToArray(Bytes, *(ProfileDir() / TEXT("Records.sav")), FILEREAD_Silent))
	{
		Records = Cast<UCramwichRecords>(UGameplayStatics::LoadGameFromMemory(Bytes));
	}
	if (!Records)
	{
		Records = Cast<UCramwichRecords>(UGameplayStatics::CreateSaveGameObject(UCramwichRecords::StaticClass()));
	}
	ReviewerError.Reset();
	ReviewerNotice.Reset();
	LoadBank();
}

void UCramwichGameInstance::SwitchProfile(const FString& Id)
{
	if (Id == ProfileId)
	{
		return;
	}
	CancelReviewer();
	SaveRecords();
	SaveBank();
	ProfileId = Id;
	WriteValues(ProfilesRoot() / TEXT("Current.ini"), TEXT("; The profile Cramwich opens with: Guest, a pasted key's folder or a signed-in account's."),
		{ { TEXT("Profile"), ProfileId } });
	LoadProfile();
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] profile %s: %d runs, %s"), *ProfileId, Records ? Records->Runs : 0,
		Bank.bSample ? TEXT("the sample questions") : *FString::Printf(TEXT("%d questions of its own"), Bank.Questions.Num()));
}

void UCramwichGameInstance::SaveAccount() const
{
	if (ProfileId == GuestProfile())
	{
		return;
	}
	if (ProfileId.StartsWith(TEXT("k-")))
	{
		WriteValues(ProfileDir() / TEXT("Account.ini"),
			TEXT("; The Gemini key this Cramwich profile belongs to. REMOVE KEY in the game forgets it; the questions and best runs stay."),
			{ { TEXT("ApiKey"), PlayerKey } });
		return;
	}
	WriteValues(ProfileDir() / TEXT("Account.ini"),
		TEXT("; The Google account this Cramwich profile belongs to. SIGN OUT in the game forgets the sign-in; the questions and best runs stay."),
		{ { TEXT("Email"), AccountEmail }, { TEXT("Name"), AccountName }, { TEXT("RefreshToken"), RefreshToken } });
}

// ------------------------------------------------------------------------------------------------ the player's own key

FString UCramwichGameInstance::KeyProfileId(const FString& Key)
{
	return TEXT("k-") + CwCrypto::Hex(CwCrypto::Sha256(TEXT("cramwich-key:") + Key.TrimStartAndEnd())).Left(16);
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
	if (KeyState == ECwKeyState::Checking || IsMakingQuestions() || GetSignInState() == ECwSignIn::SigningIn)
	{
		return;
	}
	ReviewerError.Reset();
	ReviewerNotice.Reset();
	SignInError.Reset();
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
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] key check: %s (%s)"),
			Result == ECwKeyCheck::Works ? TEXT("works") : Result == ECwKeyCheck::Unreachable ? TEXT("unreachable") : TEXT("rejected"), *Message);
		if (Result == ECwKeyCheck::Rejected)
		{
			Self->KeyState = ECwKeyState::Rejected;
			Self->KeyMessage = FString::Printf(TEXT("Google didn't accept that key, so it wasn't saved. Copy it again from Google AI Studio. (%s)"), *Message);
			Self->PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
			return;
		}
		// The key's own profile: a key seen before brings its questions and runs back. A Google sign-in in use is
		// signed out first (its profile stays for the next sign-in).
		if (Self->IsSignedIn())
		{
			FCwGoogle::Revoke(Self->GoogleClient, Self->RefreshToken);
			Self->RefreshToken.Reset();
			Self->AccessToken.Reset();
			Self->SaveAccount();
		}
		Self->SwitchProfile(KeyProfileId(Key));
		Self->PlayerKey = Key;
		Self->SaveAccount();
		Self->KeySavedAt = FPlatformTime::Seconds();
		if (Result == ECwKeyCheck::Works)
		{
			Self->KeyState = ECwKeyState::Works;
			Self->KeyMessage = TEXT("Your Gemini key works and is saved.");
			Self->PlaySfx(TEXT("SFX_LevelUp"), 0.7f); // a step done: the same sound as a level-up
		}
		else
		{
			// probably offline: keep it, the upload will find out
			Self->KeyState = ECwKeyState::Unverified;
			Self->KeyMessage = Message + TEXT(" The key is saved and will be checked when you upload.");
		}
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] key profile %s: %d runs, %s"), *Self->ProfileId, Self->Records ? Self->Records->Runs : 0,
			Self->Bank.bSample ? TEXT("the sample questions") : *FString::Printf(TEXT("%d questions of its own"), Self->Bank.Questions.Num()));
	});
}

void UCramwichGameInstance::RemoveApiKey()
{
	if (IsMakingQuestions())
	{
		return;
	}
	++KeyCheckGen;
	if (HasPlayerKey())
	{
		PlayerKey.Reset();
		SaveAccount();
	}
	KeyState = ECwKeyState::None;
	KeyMessage.Reset();
	KeySavedAt = 0.0;
	ReviewerError.Reset();
	SwitchProfile(GuestProfile());
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] pasted key removed"));
}

// ------------------------------------------------------------------------------------------------ Google sign-in

ECwSignIn UCramwichGameInstance::GetSignInState() const
{
	if (SignInFlow.IsValid() && SignInFlow->IsBusy())
	{
		return ECwSignIn::SigningIn;
	}
	return RefreshToken.IsEmpty() ? ECwSignIn::SignedOut : ECwSignIn::SignedIn;
}

void UCramwichGameInstance::SignIn(const FString& LoginHint)
{
	if (IsMakingQuestions() || GetSignInState() == ECwSignIn::SigningIn)
	{
		return;
	}
	SignInError.Reset();
	ReviewerError.Reset();
	GoogleClient = FCwGoogle::LoadClient(); // a client file added while the game is open counts
	if (!GoogleClient.IsSet())
	{
		SignInError = TEXT("Google sign-in isn't set up in this copy of Cramwich.");
		return;
	}
	// signing back in to the account in use: Google offers that account first
	const FString Hint = !LoginHint.IsEmpty() ? LoginHint : NeedsSignInAgain() ? AccountEmail : FString();
	SignInFlow = MakeShared<FCwGoogleSignIn, ESPMode::ThreadSafe>();
	TWeakObjectPtr<UCramwichGameInstance> WeakThis(this);
	FString Error;
	if (!SignInFlow->Start(GoogleClient, Hint, [WeakThis](bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Err)
		{
			if (UCramwichGameInstance* Self = WeakThis.Get())
			{
				Self->OnSignInDone(bOk, User, Tokens, Err);
			}
		}, Error))
	{
		SignInError = Error;
		SignInFlow.Reset();
		PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
	}
}

void UCramwichGameInstance::CancelSignIn()
{
	if (SignInFlow.IsValid())
	{
		SignInFlow->Cancel();
		SignInFlow.Reset();
	}
}

void UCramwichGameInstance::OnSignInDone(bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Error)
{
	if (!bOk)
	{
		SignInError = Error;
		PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
		return;
	}
	// each account has its own profile: a new one starts with the sample questions and no best runs
	SwitchProfile(FCwGoogle::ProfileIdFor(User.Subject));
	AccountEmail = User.Email;
	AccountName = User.Name;
	RefreshToken = Tokens.RefreshToken;
	AccessToken = Tokens.AccessToken;
	AccessExpiresAt = Tokens.ExpiresAt;
	SignInError.Reset();
	ReviewerError.Reset();
	KeyState = ECwKeyState::None;
	KeyMessage.Reset();
	SaveAccount();
	PlaySfx(TEXT("SFX_Select"), 0.6f, 0.f, 0.f);
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] signed in: profile %s, %d runs, %s"), *ProfileId, Records ? Records->Runs : 0,
		Bank.bSample ? TEXT("the sample questions") : *FString::Printf(TEXT("%d questions of its own"), Bank.Questions.Num()));
}

void UCramwichGameInstance::SignOut()
{
	if (IsMakingQuestions())
	{
		return;
	}
	CancelSignIn();
	FCwGoogle::Revoke(GoogleClient, RefreshToken);
	RefreshToken.Reset();
	AccessToken.Reset();
	AccessExpiresAt = 0.0;
	SaveAccount();
	SignInError.Reset();
	ReviewerError.Reset();
	KeyState = ECwKeyState::None;
	KeyMessage.Reset();
	SwitchProfile(GuestProfile());
	UE_LOG(LogTemp, Display, TEXT("[Cramwich] signed out"));
}

void UCramwichGameInstance::WithAccessToken(TFunction<void(bool bOk, const FString& Error)> Then)
{
	if (RefreshToken.IsEmpty())
	{
		Then(false, FCwQuizMaker::NoKeyMessage());
		return;
	}
	// an access token lasts an hour: one with five minutes left is good for one upload's first request
	if (!AccessToken.IsEmpty() && AccessExpiresAt - FPlatformTime::Seconds() > 300.0)
	{
		Then(true, FString());
		return;
	}
	TokenWaiters.Add(MoveTemp(Then));
	if (bRefreshing)
	{
		return;
	}
	bRefreshing = true;
	const FString ForProfile = ProfileId;
	TWeakObjectPtr<UCramwichGameInstance> WeakThis(this);
	FCwGoogle::Refresh(GoogleClient, RefreshToken, [WeakThis, ForProfile](bool bOk, const FCwGoogleTokens& T, bool bSignedOut, const FString& Error)
	{
		UCramwichGameInstance* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->bRefreshing = false;
		TArray<TFunction<void(bool, const FString&)>> Waiters = MoveTemp(Self->TokenWaiters);
		Self->TokenWaiters.Reset();
		FString Why = Error;
		const bool bSame = ForProfile == Self->ProfileId;
		if (!bSame)
		{
			Why = TEXT("The account changed while checking the sign-in. Try again.");
		}
		else if (bOk)
		{
			Self->AccessToken = T.AccessToken;
			Self->AccessExpiresAt = T.ExpiresAt;
			if (!T.RefreshToken.IsEmpty() && T.RefreshToken != Self->RefreshToken)
			{
				Self->RefreshToken = T.RefreshToken;
				Self->SaveAccount();
			}
		}
		else if (bSignedOut)
		{
			// Google ended it (revoked, or a test client's 7 days ran out): keep the profile, ask to sign in again
			Self->RefreshToken.Reset();
			Self->AccessToken.Reset();
			Self->SaveAccount();
		}
		UE_LOG(LogTemp, Display, TEXT("[Cramwich] sign-in refreshed: ok=%d %s"), bOk && bSame ? 1 : 0, *Why);
		for (TFunction<void(bool, const FString&)>& W : Waiters)
		{
			W(bOk && bSame, Why);
		}
	});
}

// ------------------------------------------------------------------------------------------------ question bank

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

void UCramwichGameInstance::RefreshAISettings()
{
	AISettings = FCwQuizMaker::LoadSettings();
}

const FCwQuizMakerStatus& UCramwichGameInstance::GetMakerStatus() const
{
	static const FCwQuizMakerStatus None;
	if (PendingFile.IsSet())
	{
		return PendingStatus;
	}
	return Maker.IsValid() ? Maker->GetStatus() : None;
}

bool UCramwichGameInstance::UploadReviewer()
{
	if (IsMakingQuestions())
	{
		return false;
	}
	// not signed in: say so now, before the player picks a file that can't be used yet
	RefreshAISettings();
	if (!CanMakeQuestions())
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
	if (PendingFile.IsSet())
	{
		PendingFile.Reset();
		++PendingGen;
	}
	if (Maker.IsValid())
	{
		Maker->Cancel();
	}
}

bool UCramwichGameInstance::StartReviewer(const FString& Path)
{
	ReviewerError.Reset();
	RefreshAISettings();
	if (!Maker.IsValid() || IsMakingQuestions())
	{
		ReviewerError = TEXT("Already making questions from a reviewer.");
		return false;
	}
	if (!CanMakeQuestions())
	{
		ReviewerError = FCwQuizMaker::NoKeyMessage();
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
	if (!IsSignedIn())
	{
		return StartMaker(File); // the pasted key, or a developer's
	}
	// The sign-in's access token lasts an hour: a nearly spent one is swapped for a fresh one first. Until then the
	// panel shows the upload as started.
	PendingFile = File;
	PendingStatus = FCwQuizMakerStatus();
	PendingStatus.Stage = EQuizMakerStage::Reading;
	PendingStatus.FileName = File.Name;
	PendingStatus.Message = TEXT("Checking your Google sign-in");
	PendingStatus.StartedAt = PendingStatus.StageStartedAt = FPlatformTime::Seconds();
	const int32 Gen = ++PendingGen;
	TWeakObjectPtr<UCramwichGameInstance> WeakThis(this);
	WithAccessToken([WeakThis, Gen](bool bOk, const FString& Error)
	{
		UCramwichGameInstance* Self = WeakThis.Get();
		if (!Self || Gen != Self->PendingGen || !Self->PendingFile.IsSet())
		{
			return;
		}
		const FCwReviewerFile Ready = MoveTemp(Self->PendingFile.GetValue());
		Self->PendingFile.Reset();
		if (!bOk || !Self->StartMaker(Ready))
		{
			if (!bOk)
			{
				Self->ReviewerError = Error;
			}
			Self->PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
			UE_LOG(LogTemp, Display, TEXT("[Cramwich] reviewer result ok=0 error=%s"), *Self->ReviewerError);
			if (Self->bQuitWhenReviewerDone)
			{
				FPlatformMisc::RequestExit(false, TEXT("cramwichquit"));
			}
		}
	});
	return true;
}

bool UCramwichGameInstance::StartMaker(const FCwReviewerFile& File)
{
	FCwAISettings S = AISettings;
	if (IsSignedIn())
	{
		S.AccessToken = AccessToken;
		S.ApiKey.Reset();
		S.KeySource = TEXT("Google sign-in");
	}
	else if (HasPlayerKey())
	{
		S.ApiKey = PlayerKey;
		S.KeySource = FCwQuizMaker::PastedKeySource();
	}
	Maker->SettingsOverride = S;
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
