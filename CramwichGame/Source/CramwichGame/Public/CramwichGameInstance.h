// Keeps loaded assets alive, plays sounds, and stores settings + best runs between sessions.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "CramwichQuiz.h"
#include "CramwichQuizAI.h"
#include "CramwichGameInstance.generated.h"

class USoundBase;
class UTexture2D;

/** The pasted key, as far as this session knows. */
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
	virtual void Shutdown() override;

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

	// ---- the question bank: questions from the player's reviewer, or the built-in sample until one is uploaded

	FCwQuizBank& GetBank() { return Bank; }
	const FCwQuizBank& GetBank() const { return Bank; }
	/** Saved/Cramwich/QuestionBank.json (keeps how often each question was asked). */
	void SaveBank();
	/** Back to the built-in sample reviewer (Stacks and Queues). */
	void UseSampleBank();
	/** Opens the system file picker and starts making questions from the chosen file. */
	bool UploadReviewer();
	/** Reads the file and starts the three passes. False with GetReviewerError() set if the file can't be used. */
	bool StartReviewer(const FString& Path);
	void CancelReviewer();
	bool IsMakingQuestions() const { return Maker.IsValid() && Maker->IsBusy(); }
	const FCwQuizMakerStatus& GetMakerStatus() const;
	/** Why the last upload failed (empty when it worked or nothing was tried). */
	const FString& GetReviewerError() const { return ReviewerError; }
	/** A word about the last upload that worked ("40 questions from Big_Data.docx"). */
	const FString& GetReviewerNotice() const { return ReviewerNotice; }
	bool HasApiKey() const;
	/** Re-reads the pasted key and Config/CramwichAI.ini, so a key added while the game is open is picked up. */
	void RefreshApiKey();

	// ---- the player's own free Gemini key
	/** Opens Google AI Studio's key page in the browser. */
	void OpenGetKeyPage();
	/** Reads a key from the clipboard and checks it with Google; it is saved only if Google doesn't reject it. */
	void PasteApiKey();
	void PasteApiKeyText(const FString& Text);
	/** Forgets the pasted key. */
	void RemoveApiKey();
	ECwKeyState GetKeyState() const { return KeyState; }
	/** What the last paste found, in words for the player. */
	const FString& GetKeyMessage() const { return KeyMessage; }
	FString GetMaskedKey() const { return FCwQuizMaker::MaskKey(AISettings.ApiKey); }
	const FString& GetKeySource() const { return AISettings.KeySource; }
	bool IsKeyPasted() const { return AISettings.KeySource == TEXT("pasted in the game"); }

	static FString BankPath();
	static FString ReportPath();

private:
	void LoadBank();
	void OnReviewerDone(bool bOk, FCwQuizBank&& NewBank, const FString& Report);

	FCwQuizBank Bank;
	TSharedPtr<FCwQuizMaker, ESPMode::ThreadSafe> Maker;
	FCwAISettings AISettings;
	ECwKeyState KeyState = ECwKeyState::None;
	FString KeyMessage;
	int32 KeyCheckGen = 0;
	FString ReviewerError;
	FString ReviewerNotice;
	bool bQuitWhenReviewerDone = false;

	UPROPERTY() TMap<FString, TObjectPtr<UObject>> Cache;
	UPROPERTY() TObjectPtr<UCramwichSave> Save;
	TMap<FString, double> LastPlayed;
	TSharedPtr<struct FCompositeFont> CompositeFont;
	TSharedPtr<struct FCompositeFont> TextCompositeFont;
};
