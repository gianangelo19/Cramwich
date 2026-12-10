// Turns an uploaded reviewer into a question bank with Google's Gemini API, in three passes:
//   1. Read: map the topics and key facts, each with a quote copied from the reviewer (the game checks the quotes).
//   2. Write: 10 true/false, 10 multiple choice, 6 matching, 6 enumeration and 8 identification questions.
//   3. Check: a separate call checks every answer against the reviewer; questions that fail are dropped.
// The requests carry one of: the player's Google sign-in (CramwichGoogle.h, when the game has a Cloud project set up), the
// player's own free Gemini API key pasted in the Reviewer (https://aistudio.google.com/apikey), or a developer's key:
// ApiKey= in Config/CramwichAI.ini, or GEMINI_API_KEY (never shipped in a packaged game).
#pragma once

#include "CoreMinimal.h"
#include "CramwichQuiz.h"
#include "CramwichReviewer.h"

class IHttpRequest;
class IHttpResponse;
class FJsonObject;

enum class EQuizMakerStage : uint8
{
	Idle,
	Reading,
	Writing,
	Checking,
	Done,
	Failed
};

/** What checking a pasted key found. */
enum class ECwKeyCheck : uint8
{
	Works,
	Rejected,
	/** Google could not be reached, so the key could not be checked. */
	Unreachable
};

struct FCwAISettings
{
	/** A Gemini API key: the player's pasted one, or a developer's. */
	FString ApiKey;
	/** The player's Google sign-in (an OAuth access token): used instead of ApiKey when set. */
	FString AccessToken;
	FString Model = TEXT("gemini-3.8-flash");
	FString BaseUrl = TEXT("https://generativelanguage.googleapis.com");
	/** Where the key came from ("pasted in the game", "Config/CramwichAI.ini", "GEMINI_API_KEY"), or the sign-in. */
	FString KeySource;
	bool HasKey() const { return !ApiKey.IsEmpty() || !AccessToken.IsEmpty(); }
	bool IsSignIn() const { return !AccessToken.IsEmpty(); }
};

struct FCwQuizMakerStatus
{
	EQuizMakerStage Stage = EQuizMakerStage::Idle;
	FString FileName;
	/** What is happening, in words for the player. */
	FString Message;
	/** Why it failed. */
	FString Error;
	double StartedAt = 0.0;
	double StageStartedAt = 0.0;
	double FinishedAt = 0.0;
	int64 BytesReceived = 0;
};

class CRAMWICHGAME_API FCwQuizMaker : public TSharedFromThis<FCwQuizMaker, ESPMode::ThreadSafe>
{
public:
	/** Bank is only filled when bOk. Report is a readable account of every pass (also written to disk by the caller). */
	using FOnDone = TFunction<void(bool bOk, FCwQuizBank&& Bank, const FString& Report)>;

	/** The model and address, and a developer key if there is one (the sign-in is added by the game instance). */
	static FCwAISettings LoadSettings();
	/** LoadSettings from given files. bTestSettings: name the settings file by its full path and ignore GEMINI_API_KEY. */
	static FCwAISettings LoadSettingsFrom(const TArray<FString>& IniPaths, bool bTestSettings);
	/** Config/CramwichAI.ini */
	static FString SettingsPath();
	/** "AQ.A...k3Q9": the most of a key the game ever shows or writes down. */
	static FString MaskKey(const FString& Key);
	/** Rejects what is clearly not a key (empty, a sentence, a link) before anything is sent; OutWhy says so for the player. */
	static bool IsPlausibleKey(const FString& Key, FString& OutWhy);
	/** Google AI Studio's page for making a key. */
	static FString GetKeyUrl();
	/** What the player is told when they try to upload with no key or sign-in. */
	static FString NoKeyMessage();
	/** Asks Google whether the key works (lists the models: no generation, nothing spent). OnDone runs on the game thread. */
	static void CheckKey(const FCwAISettings& Settings, TFunction<void(ECwKeyCheck Result, const FString& Message)> OnDone);
	/** KeySource of a key the player pasted. */
	static const TCHAR* PastedKeySource() { return TEXT("pasted in the game"); }

	/** Starts the three passes. False (with Status.Error set) if it is already busy or there is no sign-in or key. */
	bool Start(const FCwReviewerFile& InFile, FOnDone InOnDone);
	void Cancel();
	bool IsBusy() const;
	const FCwQuizMakerStatus& GetStatus() const { return Status; }

	/** Save every request body and raw response under this folder (-cramwichdumprequests). */
	FString DumpDir;
	/** Overrides for tests. */
	TOptional<FCwAISettings> SettingsOverride;

	// Exposed for tests: a reply (streamed or whole, or an error) read into its parts.
	struct FReply
	{
		FString Text;
		FString FinishReason;
		/** promptFeedback.blockReason: the whole request was blocked. */
		FString BlockReason;
		/** error.status, or error.code when that is a word ("quota_exceeded"). */
		FString ErrorStatus;
		/** The first reason in error.details ("API_KEY_INVALID"). */
		FString ErrorReason;
		FString ErrorMessage;
		/** error.code when it is a number. */
		int32 ErrorCode = 0;
		/** Seconds Google asks to wait before trying again, or -1. */
		float RetryDelay = -1.f;
		/** The limit hit is the daily one: trying again today will not help. */
		bool bDaily = false;
		int32 PromptTokens = 0;
		int32 CachedTokens = 0;
		int32 OutputTokens = 0;
		int32 ThoughtTokens = 0;
		/** A finish reason arrived. */
		bool bComplete = false;
	};
	static FReply ParseReply(const FString& Body);
	FString BuildBody(EQuizMakerStage Pass) const;
	static FString BuildBodyForTest(const FCwReviewerFile& InFile, EQuizMakerStage Pass, const FString& InNotesJson);

private:
	void SendPass(EQuizMakerStage Pass);
	void OnHttpDone(TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Req, TSharedPtr<IHttpResponse, ESPMode::ThreadSafe> Resp, bool bConnected, EQuizMakerStage Pass, int32 Gen);
	void Retry(EQuizMakerStage Pass, float Delay, const FString& Why);
	bool HandleRead(const TSharedPtr<FJsonObject>& O, FString& Why);
	bool HandleWrite(const TSharedPtr<FJsonObject>& O, FString& Why);
	bool HandleCheck(const TSharedPtr<FJsonObject>& O, FString& Why);
	void SetStage(EQuizMakerStage Stage, const FString& Message);
	void Fail(const FString& Error);
	void Finish();
	void Log(const FString& Line);
	void Dump(const FString& Name, const FString& Content) const;

	FCwAISettings Settings;
	FCwReviewerFile File;
	FString PdfBase64;
	FCwQuizMakerStatus Status;
	FOnDone OnDone;
	FCwQuizBank Draft;
	/** The read pass's answer, sent back in passes 2 and 3. */
	FString NotesJson;
	FString Report;
	int32 Generation = 0;
	int32 NetRetries = 0;
	int32 RateRetries = 0;
	int32 ParseRetries = 0;
	/** Cleared if the model refuses thinkingConfig (an older model named in Model=). */
	bool bUseThinking = true;
	/** The check pass worked but too few questions survived: asking again would not help. */
	bool bFinalVerdict = false;
	int32 WrittenCount = 0;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Request;
};
