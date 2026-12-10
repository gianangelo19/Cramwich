// Keeps loaded assets alive, plays sounds, stores settings, and keeps each player's own data apart: every pasted Gemini
// key, every Google account, and the guest (neither) has a profile with its own question bank, reviewer report and best runs.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "CramwichQuiz.h"
#include "CramwichQuizAI.h"
#include "CramwichGoogle.h"
#include "CramwichGameInstance.generated.h"

class USoundBase;
class UTexture2D;

/** Where the player is with Google sign-in. */
enum class ECwSignIn : uint8
{
	SignedOut,
	/** Google's page is open in the browser. */
	SigningIn,
	SignedIn
};

/** The last key pasted this session, as far as the game knows. */
enum class ECwKeyState : uint8
{
	/** Not pasted or checked this session. */
	None,
	Checking,
	Works,
	/** Saved, but Google couldn't be reached to check it. */
	Unverified,
	/** The last paste wasn't a key, or Google rejected it (and it wasn't saved). */
	Rejected
};

/** This computer's settings, the same for every account. */
UCLASS()
class CRAMWICHGAME_API UCramwichSave : public USaveGame
{
	GENERATED_BODY()
public:
	/** 2: best runs moved out to each account's profile. */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() int32 RetroMode = 0;        // 0 full, 1 lite, 2 off
	UPROPERTY() int32 PixelLines = 270;
	UPROPERTY() float MouseSensitivity = 1.0f;
	UPROPERTY() float MusicVolume = 0.6f;
	UPROPERTY() float SfxVolume = 0.8f;
	UPROPERTY() bool bInvertY = false;
};

/** One account's best runs (Profiles/<id>/Records.sav). */
UCLASS()
class CRAMWICHGAME_API UCramwichRecords : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() float BestTime = 0.f;
	UPROPERTY() int32 BestKills = 0;
	UPROPERTY() int32 BestLevel = 0;
	UPROPERTY() int32 Runs = 0;
	UPROPERTY() TArray<FString> BestRecipe;
};

UCLASS()
class CRAMWICHGAME_API UCramwichGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	virtual void Shutdown() override;

	static UCramwichGameInstance* Get(const UObject* WorldContext);

	/** Load an asset by path and keep it referenced for the session. */
	UObject* LoadAsset(const FString& Path);
	template <typename T> T* Load(const FString& Path) { return Cast<T>(LoadAsset(Path)); }

	UTexture2D* Icon(const FString& Name);
	void PlaySfx(const FString& Name, float Volume = 1.f, float PitchJitter = 0.06f, float MinInterval = 0.03f);

	/** Saves the settings and this account's best runs. */
	void SaveSettings();
	UCramwichSave* GetSave() const { return Save; }
	/** The best runs of the account in use. */
	UCramwichRecords* GetRecords() const { return Records; }

	/** Shared Slate fonts, sized in Slate units: Crumb Pixel (display) or, with bText, Crumb Pixel Text (descriptions). */
	struct FSlateFontInfo Font(float Size, int32 Outline = 0, bool bText = false) const;

	// ---- the question bank: questions from the player's reviewer, or the built-in sample until one is uploaded

	FCwQuizBank& GetBank() { return Bank; }
	const FCwQuizBank& GetBank() const { return Bank; }
	/** Profiles/<id>/QuestionBank.json (keeps how often each question was asked). */
	void SaveBank();
	/** Back to the built-in sample reviewer (Stacks and Queues). */
	void UseSampleBank();
	/** Opens the system file picker and starts making questions from the chosen file. */
	bool UploadReviewer();
	/** Reads the file and starts the three passes. False with GetReviewerError() set if the file can't be used. */
	bool StartReviewer(const FString& Path);
	void CancelReviewer();
	bool IsMakingQuestions() const { return PendingFile.IsSet() || (Maker.IsValid() && Maker->IsBusy()); }
	const FCwQuizMakerStatus& GetMakerStatus() const;
	/** Why the last upload failed (empty when it worked or nothing was tried). */
	const FString& GetReviewerError() const { return ReviewerError; }
	/** A word about the last upload that worked ("40 questions from Big_Data.docx"). */
	const FString& GetReviewerNotice() const { return ReviewerNotice; }
	/** Signed in, a key pasted, or a developer's Gemini key set: uploads can work. */
	bool CanMakeQuestions() const { return IsSignedIn() || HasPlayerKey() || AISettings.HasKey(); }
	/** Questions from the player's own notes are loaded (not the sample the self-tests play with): PLAY is open. */
	bool HasOwnBank() const { return !Bank.IsEmpty() && !Bank.bSample; }
	/** How far a player is on the way to a first run, in the title screen's order: 0 add a key, 1 upload notes, 2 play.
	 *  A profile that already has its questions can play even when its key or sign-in needs doing again. */
	int32 GetSetupStep() const { return HasOwnBank() ? 2 : CanMakeQuestions() ? 1 : 0; }
	/** Re-reads Config/CramwichAI.ini and GEMINI_API_KEY (a developer's key, model and address). */
	void RefreshAISettings();
	/** Where a developer's key came from ("Config/CramwichAI.ini"), or empty when there is none. */
	FString GetDevKeySource() const { return AISettings.HasKey() ? AISettings.KeySource : FString(); }

	// ---- the player's own free Gemini key: each key has its own profile

	/** Opens Google AI Studio's key page in the browser. */
	void OpenGetKeyPage();
	/** Reads a key from the clipboard and checks it with Google. Only a key Google doesn't reject is saved, and the game
	 *  then switches to that key's profile: a new key starts fresh, a key pasted before brings its questions and runs back. */
	void PasteApiKey();
	void PasteApiKeyText(const FString& Text);
	/** Forgets the key and goes back to the guest profile (the key's profile stays, for the next time it is pasted). */
	void RemoveApiKey();
	bool HasPlayerKey() const { return !PlayerKey.IsEmpty(); }
	FString GetMaskedKey() const { return FCwQuizMaker::MaskKey(PlayerKey); }
	ECwKeyState GetKeyState() const { return KeyState; }
	const FString& GetKeyMessage() const { return KeyMessage; }
	/** When the last pasted key was saved (FPlatformTime seconds; 0 if none this session), for the screen's "saved" moment. */
	double GetKeySavedAt() const { return KeySavedAt; }
	/** The profile a key's questions and runs are kept in: "k-" and a hash of the key (never the key itself). */
	static FString KeyProfileId(const FString& Key);

	// ---- Google sign-in, and the profile of the account in use

	/** This copy has a Google sign-in client (Content/Cramwich/Auth/GoogleClient.json). */
	bool IsSignInSetUp() const { return GoogleClient.IsSet(); }
	ECwSignIn GetSignInState() const;
	bool IsSignedIn() const { return GetSignInState() == ECwSignIn::SignedIn; }
	/** Opens Google's sign-in page in the browser. Signing in to another account switches to that account's profile. */
	void SignIn(const FString& LoginHint = FString());
	void CancelSignIn();
	/** Forgets the sign-in (and asks Google to) and goes back to the guest profile. The account's profile stays for next time. */
	void SignOut();
	/** The account in use, or empty for the guest. */
	const FString& GetAccountEmail() const { return AccountEmail; }
	/** This account's profile is in use but Google ended its sign-in: signing in again brings uploads back. */
	bool NeedsSignInAgain() const { return ProfileId.StartsWith(TEXT("g-")) && RefreshToken.IsEmpty() && GetSignInState() != ECwSignIn::SigningIn; }
	/** Why the last sign-in didn't work. */
	const FString& GetSignInError() const { return SignInError; }
	const FString& GetProfileId() const { return ProfileId; }

	/** Saved/Cramwich/Profiles (Saved/Cramwich/Test/Profiles in the self-tests, so they never touch a player's data). */
	static FString ProfilesRoot();
	static const FString& GuestProfile();
	FString ProfileDir() const;
	FString BankPath() const;
	FString ReportPath() const;

private:
	void LoadBank();
	void OnReviewerDone(bool bOk, FCwQuizBank&& NewBank, const FString& Report);
	bool StartMaker(const FCwReviewerFile& File);
	/** Saves what is in use, then loads the profile's best runs, questions and account. */
	void SwitchProfile(const FString& Id);
	void LoadProfile();
	void SaveAccount() const;
	void SaveRecords();
	void OnSignInDone(bool bOk, const FCwGoogleUser& User, const FCwGoogleTokens& Tokens, const FString& Error);
	/** Calls Then once the sign-in has an access token good for a few more minutes. */
	void WithAccessToken(TFunction<void(bool bOk, const FString& Error)> Then);

	FCwQuizBank Bank;
	TSharedPtr<FCwQuizMaker, ESPMode::ThreadSafe> Maker;
	FCwAISettings AISettings;
	FString ReviewerError;
	FString ReviewerNotice;
	bool bQuitWhenReviewerDone = false;
	/** An upload waiting for a fresh access token (shown as making questions). */
	TOptional<FCwReviewerFile> PendingFile;
	FCwQuizMakerStatus PendingStatus;
	int32 PendingGen = 0;

	FCwGoogleClient GoogleClient;
	TSharedPtr<FCwGoogleSignIn, ESPMode::ThreadSafe> SignInFlow;
	FString ProfileId;
	FString AccountEmail;
	FString AccountName;
	FString RefreshToken;
	FString AccessToken;
	double AccessExpiresAt = 0.0;
	FString SignInError;
	/** The pasted key of the profile in use (a "k-" profile). */
	FString PlayerKey;
	ECwKeyState KeyState = ECwKeyState::None;
	FString KeyMessage;
	int32 KeyCheckGen = 0;
	double KeySavedAt = 0.0;
	bool bRefreshing = false;
	TArray<TFunction<void(bool, const FString&)>> TokenWaiters;

	UPROPERTY() TMap<FString, TObjectPtr<UObject>> Cache;
	UPROPERTY() TObjectPtr<UCramwichSave> Save;
	UPROPERTY() TObjectPtr<UCramwichRecords> Records;
	TMap<FString, double> LastPlayed;
	TSharedPtr<struct FCompositeFont> CompositeFont;
	TSharedPtr<struct FCompositeFont> TextCompositeFont;
};
