// Runs a Cramwich run: title screen, waves and difficulty, level-up cards, lunchboxes, the Deli Counter,
// bosses, game over and best runs. Also owns the music and the retro post-process filter.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CramwichTypes.h"
#include "CramwichQuiz.h"
#include "CramwichGameMode.generated.h"

class ACramwichCombat;
class ACramwichCharacter;
class ACramwichEnemy;
class ACramwichLunchbox;
class ACameraActor;
class UAudioComponent;
class UMaterialInstanceDynamic;

struct FCwNotice
{
	FString Text;
	FString Sub;
	FLinearColor Color;
	float Age = 0.f;
	float Life = 2.5f;
	bool bBig = false;
};

struct FCwShopItem
{
	FString Name;
	FString Icon;
	FString Desc;
	int32 Price;
	int32 Bought = 0;
};

struct FCwBounce
{
	FVector Pos;
	float Radius;
	FVector Target;
	float Apex;
	float Cooldown = 0.f;
};

struct FCwZone
{
	FVector Pos;
	float Radius;
	bool bSlow;
};

UCLASS()
class CRAMWICHGAME_API ACramwichGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACramwichGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- flow
	void StartRun();
	void TogglePause();
	void ReturnToTitle();
	void Restart();
	void QuitGame();
	void OnPlayerDied();
	/** E: open a lunchbox or the Deli Counter when standing next to one. */
	void Interact();
	ECramwichState GetState() const { return State; }
	bool IsPlaying() const { return State == ECramwichState::Playing; }

	// ---- level up / lunchbox cards
	void RequestLevelUp();
	void OpenLunchbox(ACramwichLunchbox* Box);
	void ChooseOffer(int32 Index);
	void Reroll();
	void SkipOffer();
	const TArray<FUpgradeOffer>& GetOffers() const { return Offers; }
	bool IsLunchboxOffer() const { return bLunchboxOffer; }
	float GetOfferShownTime() const { return OfferShownAt; }

	// ---- questions: a picked card is earned by answering a question from the player's reviewer, in the format its
	// rarity sets (Common true or false, Uncommon A-D, Rare matching, Epic enumeration, Legendary identification)
	const FCwQuestion& GetQuiz() const { return Quiz; }
	const FUpgradeOffer& GetQuizOffer() const { return QuizOffer; }
	FCwAnswer& QuizInput() { return QuizAnswer; }
	const FCwAnswer& GetQuizInput() const { return QuizAnswer; }
	bool IsQuizAnswered() const { return bQuizAnswered; }
	bool WasQuizCorrect() const { return bQuizCorrect; }
	float GetQuizShownTime() const { return QuizShownAt; }
	float GetQuizAnsweredTime() const { return QuizAnsweredAt; }
	/** Every part of the answer is filled in (and the result is not showing yet). */
	bool CanSubmitQuiz() const;
	void SubmitQuiz();
	/** After the result: the card is granted if the answer was right, then the run carries on. */
	void FinishQuiz();

	// ---- deli counter
	void OpenShop();
	void CloseShop();
	void Buy(int32 Index);
	const TArray<FCwShopItem>& GetShopItems() const { return ShopItems; }

	// ---- events
	void OnEnemyKilled(ACramwichEnemy* E);
	void Notify(const FString& Text, const FLinearColor& Color, bool bBig = false, const FString& Sub = TEXT(""), float Life = 2.5f);
	void ApplyRetroSettings();
	void SetMusicVolume(float V);

	// ---- queries for the HUD
	float GetRunTime() const { return RunTime; }
	int32 GetWave() const { return 1 + FMath::FloorToInt(RunTime / 60.f); }
	ACramwichEnemy* GetBoss() const { return Boss.Get(); }
	const TArray<FCwNotice>& GetNotices() const { return Notices; }
	FString GetPrompt() const { return Prompt; }
	const TArray<TWeakObjectPtr<ACramwichLunchbox>>& GetLunchboxes() const { return Lunchboxes; }
	// a refilled lunchbox turns up somewhere new
	void RespawnLunchbox(ACramwichLunchbox* Box, bool bAnnounce);
	FVector GetDeliLocation() const { return DeliPos; }
	/** Corners of the fridge floor (from the ARENA_Min / ARENA_Max markers): the minimap and wave spawns use them. */
	FVector2D GetArenaMin() const { return ArenaMin; }
	FVector2D GetArenaMax() const { return ArenaMax; }
	float GetDeathTime() const { return DeathTime; }
	bool IsNewBest() const { return bNewBest; }
	float GetTitleTime() const { return TitleTime; }
	int32 GetBossesBeaten() const { return BossesBeaten; }
	int32 GetAliveEnemies() const;
	/** Seconds of real time (keeps running while the game is paused for menus). */
	float RealTime() const;
	/** Shaders and assets the editor build is still compiling (0 in a cooked build). Shown on the title screen. */
	int32 GetPendingCompiles() const;

	UPROPERTY() TObjectPtr<ACramwichCombat> Combat;
	ACramwichCharacter* GetPlayer() const;

	// test automation (-cramwichtest)
	bool bTestMode = false;
	float TestTime = 0.f;
	// -cramwichtour: a camera tour of the map's landmarks (screenshots, then quit)
	bool bTourMode = false;
	// -cramwichquiztest: the Reviewer panel and one question of each format, answered and photographed, then quit
	bool bQuizTest = false;
	// -cramwichaccounttest: Google sign-in against a mock server, and each account's own data, then quit
	bool bAccountTest = false;
	int32 AccountStep = 0;
	float AccountStepTime = 0.f;

private:
	void SetState(ECramwichState S);
	/** Draws a question for the offer's rarity and shows it. False if the bank has none of that format. */
	bool StartQuiz(const FUpgradeOffer& O);
	void GrantOffer(const FUpgradeOffer& O);
	/** The next pending level-up, or back to the run. */
	void ContinueAfterOffer();
	void TickQuizTest(float Dt);
	void TickAccountTest(float Dt);
	void ReadMarkers();
	void TickSpawning(float Dt);
	void TickWorld(float Dt);
	void TickTest(float Dt);
	void TickTour(float Dt);
	ACramwichEnemy* SpawnEnemy(EEnemyKind Kind, const FVector& Near, bool bElite);
	bool FindSpawnPoint(const FVector& Around, float MinR, float MaxR, FVector& Out) const;
	void GenerateOffers(bool bLunchbox);
	// Table: 0 level-up card, 1 a lunchbox's prize card (rare or better), 2 a lunchbox's other cards
	void RarityWeights(int32 Table, float OutW[5]) const;
	ERarity RollRarity(int32 Table) const;
	void SpawnStageLunchbox();
	bool FindLunchboxSpot(const ACramwichLunchbox* Box, const TArray<FVector>& Taken, FVector& OutLoc, float& OutYaw) const;
	void BuildShop();
	void PlayMusic(const FString& Name);
	void UpdateMenuCamera(float Dt);

	ECramwichState State = ECramwichState::Title;
	ECramwichState StateBeforePause = ECramwichState::Playing;
	float RunTime = 0.f;
	float TitleTime = 0.f;
	float SpawnBudget = 0.f;
	float NextBossTime = 180.f;
	float NextLunchboxTime = 90.f; // one lunchbox a stage, halfway to each boss
	float NextSwarmTime = 75.f;
	float NextEliteTime = 45.f;
	int32 BossesBeaten = 0;
	bool bAutoStart = false;
	bool bNewBest = false;
	float DeathTime = 0.f;
	TWeakObjectPtr<ACramwichEnemy> Boss;

	TArray<FUpgradeOffer> Offers;
	bool bLunchboxOffer = false;
	float OfferShownAt = 0.f;
	TArray<FCwShopItem> ShopItems;

	FCwQuestion Quiz;
	FCwAnswer QuizAnswer;
	FUpgradeOffer QuizOffer;
	bool bQuizAnswered = false;
	bool bQuizCorrect = false;
	float QuizShownAt = 0.f;
	float QuizAnsweredAt = 0.f;
	/** Topics of the last few questions, so the next one comes from somewhere else in the reviewer. */
	TArray<FString> RecentTopics;
	FRandomStream QuizRng;

	TArray<FCwNotice> Notices;
	FString Prompt;

	TArray<FVector> SpawnMarkers;
	TArray<FCwBounce> Bounces;
	TArray<FCwZone> Zones;
	FVector DeliPos = FVector::ZeroVector;
	FVector ArenaCenter = FVector::ZeroVector;
	FVector2D ArenaMin = FVector2D(-3600.f, -2800.f);
	FVector2D ArenaMax = FVector2D(3600.f, 2800.f);
	TArray<TWeakObjectPtr<ACramwichLunchbox>> Lunchboxes;
	TArray<FTransform> LunchboxPerches; // where the level placed them: the climb-up spots

	UPROPERTY() TObjectPtr<ACameraActor> MenuCamera;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RetroMID;
	FString CurrentMusic;
	float MenuOrbit = 0.f;
	int32 TestShots = 0;
	float BounceFlight = 0.f;
	float StateTime = 0.f;
	float LastNoticeAge = 0.f;
	double FpsTime = 0.0;
	int32 FpsFrames = 0;
	bool bDeathHandled = false;
	FVector StartLoc = FVector::ZeroVector;
	void TestShot(const FString& Name);
	void TestPanel(int32 Panel);   // 0 none, 1 settings, 2 how to play, 3 reviewer
};
