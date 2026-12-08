// Cramwich's whole interface in one immediate-mode Slate widget: every frame it reads the game state and paints the
// title screen, the run HUD, level-up cards, the Deli Counter, pause, settings, how-to-play and game over.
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
	Play, HowTo, Settings, Quit,
	SetRetro, SetPixels, SetSens, SetMusic, SetSfx, SetInvert, Back,
	Card0, Card1, Card2, Reroll, Skip,
	Shop0, Shop1, Shop2, Shop3, Shop4, Shop5, Leave,
	Resume, Restart, Title, Again
};

enum class ECwPanel : uint8
{
	None,
	Settings,
	HowTo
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
	virtual bool SupportsKeyboardFocus() const override { return false; }

	/** Keyboard / gamepad in menus. */
	bool HandleKey(const FKey& Key);
	void OnStateChanged();
	/** Self-test only: open settings (1), how to play (2) or nothing (0). */
	void ShowPanelForTest(int32 InPanel) { Panel = InPanel == 1 ? ECwPanel::Settings : InPanel == 2 ? ECwPanel::HowTo : ECwPanel::None; Sel = 0; }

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

	// ---- painting (all coordinates in virtual units)
	struct FPainter;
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
	void PaintMenuButton(FPainter& P, const FItem& It, const FString& Label, bool bSel, float FontSize) const;
	const FSlateBrush* IconBrush(const FString& Name) const;
	const FSlateBrush* TexBrush(const FString& Path, FVector2D Size) const;
	bool Project(const FVector& World, FVector2D& OutVirtual, bool& bBehind) const;

	TWeakObjectPtr<ACramwichHUD> Owner;
	FSlateColorBrush White = FSlateColorBrush(FLinearColor::White);
	mutable TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	mutable float Scale = 1.f;
	mutable float VW = 1920.f;
	mutable FVector2D LocalSize = FVector2D(1920, 1080);

	int32 Sel = 0;
	ECwPanel Panel = ECwPanel::None;
	double StateChangedAt = 0.0;
	double HoverSoundAt = 0.0;
};
