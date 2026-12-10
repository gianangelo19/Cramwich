// Cramwich's whole interface in one immediate-mode Slate widget: every frame it reads the game state and paints the
// title screen, the run HUD, level-up cards, the question that follows a card, the Deli Counter, pause, settings,
// how-to-play, the Reviewer panel and game over.
// Laid out on a 1080-unit-tall virtual canvas and scaled to the window.
#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/SLeafWidget.h"

class ACramwichHUD;
class ACramwichGameMode;
class ACramwichCharacter;
class UCramwichGameInstance;
class UTexture2D;

enum class ECwItem : uint8
{
	None,
	Play, Reviewer, HowTo, Settings, Quit,
	// the title's first step, and the panel it opens: the Gemini key (or a Google sign-in)
	Key, KeyNext,
	RevUpload, RevSample, RevSignIn, RevSignOut, RevGetKey, RevPasteKey, RevRemoveKey, RevPlay,
	SetRetro, SetPixels, SetSens, SetMusic, SetSfx, SetInvert, Back,
	Card0, Card1, Card2, Reroll, Skip,
	Shop0, Shop1, Shop2, Shop3, Shop4, Shop5, Leave,
	Resume, Restart, Title, Again,
	// the question screen: answer buttons and boxes, matching terms and meanings, the typed answer
	QAns0, QAns1, QAns2, QAns3, QAns4, QAns5, QAns6, QAns7,
	QTerm0, QTerm1, QTerm2, QTerm3,
	QMatch0, QMatch1, QMatch2, QMatch3,
	QInput, QCheck, QContinue
};

enum class ECwPanel : uint8
{
	None,
	Settings,
	HowTo,
	Reviewer,
	Key
};

class SCramwichScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCramwichScreen) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ACramwichHUD>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	/** Only the question screen takes keyboard focus (to type an answer); everywhere else keys go to the game. */
	virtual bool SupportsKeyboardFocus() const override { return bWantsFocus; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent) override;
	virtual FNavigationReply OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent) override;

	/** Keyboard / gamepad in menus. */
	bool HandleKey(const FKey& Key);
	void OnStateChanged();
	bool WantsFocus() const { return bWantsFocus; }
	/** On the question screen, takes keyboard focus back if something else took it; true while this widget has it. */
	bool EnsureFocus();
	/** Self-test only: where an item's centre is, in desktop coordinates (false if it isn't on screen now). */
	bool TestItemScreenPos(ECwItem Id, FVector2D& OutScreen) const;
	/** Self-test only: open settings (1), how to play (2), the reviewer panel (3), the key panel (4) or nothing (0). */
	void ShowPanelForTest(int32 InPanel)
	{
		Panel = InPanel == 1 ? ECwPanel::Settings : InPanel == 2 ? ECwPanel::HowTo : InPanel == 3 ? ECwPanel::Reviewer
			: InPanel == 4 ? ECwPanel::Key : ECwPanel::None;
		Sel = Panel == ECwPanel::None ? TitleStartSel() : 0;
	}
	/** Self-test only: a point on the 1080-unit canvas in desktop coordinates, for synthetic clicks. */
	FVector2D VirtualToScreen(const FVector2D& V) const;

private:
	struct FItem
	{
		ECwItem Id = ECwItem::None;
		FVector2D Pos;   // virtual units
		FVector2D Size;
		bool bAdjust = false; // left/right changes it
	};

	// ---- state access
	ACramwichGameMode* GM() const;
	ACramwichCharacter* Player() const;
	UCramwichGameInstance* GI() const;

	// ---- menus
	void BuildItems(TArray<FItem>& Out) const;
	void Activate(ECwItem Id);
	void Adjust(ECwItem Id, int32 Dir);
	int32 FindItem(const TArray<FItem>& Items, const FVector2D& V) const;
	void SetSel(int32 NewSel);

	// ---- the question screen
	struct FQuizLayout
	{
		float X = 0.f, Y = 0.f, W = 0.f, H = 0.f, Pad = 44.f;
		float PromptY = 0.f, PromptSize = 30.f, PromptLH = 45.f;
		TArray<FString> PromptLines;
		float AnswerY = 0.f, AnswerH = 0.f;
		/** Enumeration: centre line of the PICK N row. */
		float CountY = 0.f;
		/** Top of the verdict and explanation once answered. */
		float ResultY = 0.f;
		/** Panel height before the answer (H is the height now: it grows once the answer is in). */
		float H0 = 0.f;
		/** Once answered: top of the explanation, and how many lines it and the line of notes get (0: no notes line). */
		float TextY = 0.f;
		int32 ExLines = 0, QuoteLines = 0;
		TArray<FItem> Answers;
		FItem Check;
		FItem Continue;
	};
	void QuizLayout(FQuizLayout& L) const;
	void ActivateQuiz(ECwItem Id, bool bFromKey = false);
	bool HandleQuizKey(const FKey& Key);
	int32 SpatialStep(const TArray<FItem>& Items, int32 From, const FVector2D& Dir) const;
	int32 ItemIndex(const TArray<FItem>& Items, ECwItem Id) const;
	bool IsTyping() const;
	void TypeText(const FString& Text);
	void DeleteTyped(int32 Mode);

	// ---- painting (all coordinates in virtual units)
	struct FPainter;
	void PaintQuestion(FPainter& P) const;
	void PaintReviewer(FPainter& P) const;
	void PaintKey(FPainter& P) const;
	/** A step's number in a square: done (green, ticked), now (mustard), or still to do. */
	void PaintStepBadge(FPainter& P, float CX, float CY, float Size, int32 Num, int32 Look) const;
	/** Look: 0 rest, 1 picked, 2 active, 3 right, 4 wrong, 5 missed (should have been picked), 6 dimmed. */
	void PaintQuizBox(FPainter& P, const FItem& It, int32 Look, bool bFocus) const;
	void PaintTitle(FPainter& P) const;
	void PaintHUD(FPainter& P) const;
	void PaintWorldMarkers(FPainter& P) const;
	void PaintMinimap(FPainter& P, float X, float Y, float W, float H) const;
	void PaintLevelUp(FPainter& P) const;
	void PaintShop(FPainter& P) const;
	void PaintPause(FPainter& P) const;
	void PaintGameOver(FPainter& P) const;
	void PaintSettings(FPainter& P) const;
	void PaintHowTo(FPainter& P) const;
	void PaintBuild(FPainter& P, float X, float Y, bool bLarge) const;
	void PaintMenuButton(FPainter& P, const FItem& It, const FString& Label, bool bSel, float FontSize, bool bLocked = false) const;
	/** The title's button for the next step to do: the key, the Reviewer, or PLAY. */
	int32 TitleStartSel() const;
	const FSlateBrush* IconBrush(const FString& Name) const;
	const FSlateBrush* TexBrush(const FString& Path, FVector2D Size) const;
	bool Project(const FVector& World, FVector2D& OutVirtual, bool& bBehind) const;

	TWeakObjectPtr<ACramwichHUD> Owner;
	FSlateColorBrush White = FSlateColorBrush(FLinearColor::White);
	mutable TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	mutable float Scale = 1.f;
	mutable float VW = 1920.f;
	mutable FVector2D LocalSize = FVector2D(1920, 1080);

	mutable int32 Sel = 0; // mutable: the Reviewer's buttons pick their main action again when they change (BuildItems)
	mutable uint32 RevButtons = 0;
	/** The title's step when it was last painted: when it moves on, the next step's button is picked out. */
	mutable int32 TitleStep = -1;
	/** A locked step was pressed: the button shakes and the title says what comes first. */
	ECwItem LockedItem = ECwItem::None;
	double LockedAt = 0.0;
	/** GET KEY was pressed this session: the key panel ticks that step and points at PASTE KEY. */
	bool bKeyPageOpened = false;
	ECwPanel Panel = ECwPanel::None;
	double StateChangedAt = 0.0;
	bool bWantsFocus = false;
	double HoverSoundAt = 0.0;
};
