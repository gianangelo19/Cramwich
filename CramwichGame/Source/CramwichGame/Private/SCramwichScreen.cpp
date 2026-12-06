#include "SCramwichScreen.h"
#include "CramwichCharacter.h"
#include "CramwichCombat.h"
#include "CramwichEnemy.h"
#include "CramwichGameInstance.h"
#include "CramwichGameMode.h"
#include "CramwichHUD.h"
#include "CramwichLunchbox.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"

// ------------------------------------------------------------------------------------------------ palette

namespace CwCol
{
	const FLinearColor Ink(0.03f, 0.018f, 0.045f, 1.f);
	const FLinearColor Panel(0.075f, 0.05f, 0.095f, 0.94f);
	const FLinearColor Panel2(0.13f, 0.09f, 0.16f, 0.96f);
	const FLinearColor Crust(0.98f, 0.78f, 0.38f, 1.f);
	const FLinearColor Mustard(1.f, 0.8f, 0.18f, 1.f);
	const FLinearColor Tomato(0.96f, 0.26f, 0.2f, 1.f);
	const FLinearColor Lettuce(0.48f, 0.92f, 0.3f, 1.f);
	const FLinearColor Sky(0.35f, 0.82f, 1.f, 1.f);
	const FLinearColor Cream(1.f, 0.96f, 0.86f, 1.f);
	const FLinearColor Muted(0.62f, 0.57f, 0.68f, 1.f);
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.55f);

	FLinearColor A(const FLinearColor& C, float Alpha) { return FLinearColor(C.R, C.G, C.B, C.A * Alpha); }
}

static float EaseOut(float T)
{
	T = FMath::Clamp(T, 0.f, 1.f);
	return 1.f - FMath::Pow(1.f - T, 3.f);
}

static float EaseBack(float T)
{
	T = FMath::Clamp(T, 0.f, 1.f);
	const float C1 = 1.70158f, C3 = C1 + 1.f;
	return 1.f + C3 * FMath::Pow(T - 1.f, 3.f) + C1 * FMath::Pow(T - 1.f, 2.f);
}

// ------------------------------------------------------------------------------------------------ painter

struct SCramwichScreen::FPainter
{
	FSlateWindowElementList& Out;
	const FGeometry& Geo;
	int32 Layer;
	float S;
	float VW;
	const FSlateBrush* White;
	UCramwichGameInstance* GI;
	double Now;

	FPaintGeometry PG(float X, float Y, float W, float H) const
	{
		return Geo.ToPaintGeometry(FVector2f(W * S, H * S), FSlateLayoutTransform(FVector2f(X * S, Y * S)));
	}

	void Box(float X, float Y, float W, float H, const FLinearColor& C)
	{
		if (C.A <= 0.001f) return;
		FSlateDrawElement::MakeBox(Out, ++Layer, PG(X, Y, W, H), White, ESlateDrawEffect::None, C);
	}

	void Image(const FSlateBrush* B, float X, float Y, float W, float H, const FLinearColor& C = FLinearColor::White)
	{
		if (!B || C.A <= 0.001f) return;
		FSlateDrawElement::MakeBox(Out, ++Layer, PG(X, Y, W, H), B, ESlateDrawEffect::None, C);
	}

	FSlateFontInfo Font(float Size, bool bOutline = true) const
	{
		const int32 Outline = bOutline ? FMath::Max(1, FMath::RoundToInt(Size * S / 11.f)) : 0;
		return GI ? GI->Font(Size * S, Outline) : FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(Size * S));
	}

	FVector2D Measure(const FString& T, float Size, bool bOutline = true) const
	{
		const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		return M->Measure(T, Font(Size, bOutline)) / S;
	}

	/** AlignX: 0 left, 0.5 centre, 1 right. Y is the top of the text. */
	void Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, float AlignX = 0.f, bool bShadow = true)
	{
		if (T.IsEmpty() || C.A <= 0.001f) return;
		const FSlateFontInfo F = Font(Size);
		FVector2D Sz = Measure(T, Size);
		const float X0 = X - Sz.X * AlignX;
		if (bShadow)
		{
			const float O = FMath::Max(2.f, Size / 12.f);
			FSlateDrawElement::MakeText(Out, ++Layer, PG(X0 + O, Y + O, Sz.X, Sz.Y), T, F, ESlateDrawEffect::None, CwCol::A(CwCol::Shadow, C.A));
		}
		FSlateDrawElement::MakeText(Out, ++Layer, PG(X0, Y, Sz.X, Sz.Y), T, F, ESlateDrawEffect::None, C);
	}

	/** Text that shrinks to fit MaxW (keeping its vertical centre), for labels that may be long. */
	void TextFit(const FString& T, float X, float Y, float Size, float MaxW, const FLinearColor& C, float AlignX = 0.f, bool bShadow = true)
	{
		float S2 = Size;
		const float W = Measure(T, Size).X;
		if (MaxW > 0.f && W > MaxW)
		{
			S2 = FMath::Max(8.f, Size * MaxW / W);
			Y += (Size - S2) * 0.6f;
		}
		Text(T, X, Y, S2, C, AlignX, bShadow);
	}

	/** Chunky pixel panel: drop shadow, dark fill, two-tone border. */
	void Frame(float X, float Y, float W, float H, const FLinearColor& Border = CwCol::Crust, const FLinearColor& Fill = CwCol::Panel, float T = 4.f)
	{
		Box(X + 8, Y + 8, W, H, CwCol::A(CwCol::Shadow, Fill.A));
		Box(X, Y, W, H, CwCol::A(CwCol::Ink, Fill.A));
		Box(X + T, Y + T, W - 2 * T, H - 2 * T, Border * FLinearColor(1, 1, 1, Fill.A));
		Box(X + 2 * T, Y + 2 * T, W - 4 * T, H - 4 * T, Fill);
		// a lighter top edge so it reads like a bevel
		Box(X + 2 * T, Y + 2 * T, W - 4 * T, T, CwCol::A(FLinearColor(1, 1, 1, 0.07f), Fill.A));
	}

	void Bar(float X, float Y, float W, float H, float Frac, const FLinearColor& C, const FLinearColor& Back = FLinearColor(0.12f, 0.08f, 0.12f, 0.9f))
	{
		Box(X - 3, Y - 3, W + 6, H + 6, CwCol::Ink);
		Box(X, Y, W, H, Back);
		const float F = FMath::Clamp(Frac, 0.f, 1.f);
		if (F > 0.f)
		{
			Box(X, Y, W * F, H, C);
			Box(X, Y, W * F, FMath::Max(2.f, H * 0.28f), FLinearColor(1, 1, 1, 0.25f));
			Box(X, Y + H - FMath::Max(2.f, H * 0.2f), W * F, FMath::Max(2.f, H * 0.2f), FLinearColor(0, 0, 0, 0.22f));
		}
	}

	void Line(const FVector2D& A, const FVector2D& B, const FLinearColor& C, float Thick)
	{
		TArray<FVector2f> Pts;
		Pts.Add(FVector2f(A.X * S, A.Y * S));
		Pts.Add(FVector2f(B.X * S, B.Y * S));
		FSlateDrawElement::MakeLines(Out, ++Layer, Geo.ToPaintGeometry(), Pts, ESlateDrawEffect::None, C, false, Thick * S);
	}
};

// ------------------------------------------------------------------------------------------------ setup

void SCramwichScreen::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	ForceVolatile(true);
	SetCanTick(false);
	StateChangedAt = FPlatformTime::Seconds();
}

ACramwichGameMode* SCramwichScreen::GM() const
{
	return Owner.IsValid() && Owner->GetWorld() ? Owner->GetWorld()->GetAuthGameMode<ACramwichGameMode>() : nullptr;
}

ACramwichCharacter* SCramwichScreen::Player() const
{
	ACramwichGameMode* G = GM();
	return G ? G->GetPlayer() : nullptr;
}

UCramwichGameInstance* SCramwichScreen::GI() const
{
	return Owner.IsValid() ? UCramwichGameInstance::Get(Owner.Get()) : nullptr;
}

const FSlateBrush* SCramwichScreen::TexBrush(const FString& Path, FVector2D Size) const
{
	if (TSharedPtr<FSlateBrush>* B = Brushes.Find(Path))
	{
		return B->Get();
	}
	UCramwichGameInstance* G = GI();
	UTexture2D* Tex = G ? G->Load<UTexture2D>(Path) : nullptr;
	if (!Tex)
	{
		return nullptr;
	}
	TSharedPtr<FSlateBrush> B = MakeShared<FSlateBrush>();
	B->SetResourceObject(Tex);
	B->ImageSize = Size;
	B->DrawAs = ESlateBrushDrawType::Image;
	Brushes.Add(Path, B);
	return B.Get();
}

const FSlateBrush* SCramwichScreen::IconBrush(const FString& Name) const
{
	return TexBrush(Cramwich::IconPath(Name), FVector2D(96, 96));
}

void SCramwichScreen::OnStateChanged()
{
	Sel = 0;
	Panel = ECwPanel::None;
	StateChangedAt = FPlatformTime::Seconds();
}

bool SCramwichScreen::Project(const FVector& World, FVector2D& Out, bool& bBehind) const
{
	bBehind = false;
	APlayerController* PC = Owner.IsValid() ? Owner->GetOwningPlayerController() : nullptr;
	if (!PC || !GEngine || !GEngine->GameViewport)
	{
		return false;
	}
	FVector2D VP;
	GEngine->GameViewport->GetViewportSize(VP);
	if (VP.X <= 0.f)
	{
		return false;
	}
	FVector2D Screen;
	if (!PC->ProjectWorldLocationToScreen(World, Screen, false))
	{
		bBehind = true;
		return false;
	}
	Out = Screen * (LocalSize / VP) / Scale;
	return true;
}

// ------------------------------------------------------------------------------------------------ menus

void SCramwichScreen::BuildItems(TArray<FItem>& Out) const
{
	Out.Reset();
	ACramwichGameMode* G = GM();
	if (!G)
	{
		return;
	}
	auto Add = [&](ECwItem Id, float X, float Y, float W, float H, bool bAdjust = false)
	{
		FItem I;
		I.Id = Id;
		I.Pos = FVector2D(X, Y);
		I.Size = FVector2D(W, H);
		I.bAdjust = bAdjust;
		Out.Add(I);
	};
	const float CX = VW * 0.5f;
	if (Panel == ECwPanel::Settings)
	{
		const float X = CX - 430.f;
		const ECwItem Rows[] = { ECwItem::SetRetro, ECwItem::SetPixels, ECwItem::SetSens, ECwItem::SetMusic, ECwItem::SetSfx, ECwItem::SetInvert };
		for (int32 i = 0; i < 6; ++i)
		{
			Add(Rows[i], X + 30.f, 300.f + i * 78.f, 800.f, 64.f, true);
		}
		Add(ECwItem::Back, CX - 150.f, 800.f, 300.f, 66.f);
		return;
	}
	if (Panel == ECwPanel::HowTo)
	{
		Add(ECwItem::Back, CX - 150.f, 900.f, 300.f, 66.f);
		return;
	}
	switch (G->GetState())
	{
	case ECramwichState::Title:
	{
		const ECwItem Ids[] = { ECwItem::Play, ECwItem::HowTo, ECwItem::Settings, ECwItem::Quit };
		for (int32 i = 0; i < 4; ++i)
		{
			Add(Ids[i], 110.f, 470.f + i * 86.f, 520.f, 68.f);
		}
		break;
	}
	case ECramwichState::LevelUp:
	{
		const int32 N = G->GetOffers().Num();
		const float CW = 400.f, Gap = 50.f;
		const float X0 = CX - (N * CW + (N - 1) * Gap) * 0.5f;
		for (int32 i = 0; i < N; ++i)
		{
			Add((ECwItem)((int32)ECwItem::Card0 + i), X0 + i * (CW + Gap), 250.f, CW, 560.f);
		}
		Add(ECwItem::Reroll, CX - 330.f, 870.f, 310.f, 66.f);
		Add(ECwItem::Skip, CX + 20.f, 870.f, 310.f, 66.f);
		break;
	}
	case ECramwichState::Shop:
	{
		const float X0 = CX - 615.f;
		for (int32 i = 0; i < FMath::Min(6, G->GetShopItems().Num()); ++i)
		{
			Add((ECwItem)((int32)ECwItem::Shop0 + i), X0 + (i % 3) * 420.f, 330.f + (i / 3) * 270.f, 390.f, 245.f);
		}
		Add(ECwItem::Leave, CX - 150.f, 880.f, 300.f, 66.f);
		break;
	}
	case ECramwichState::Paused:
	{
		const ECwItem Ids[] = { ECwItem::Resume, ECwItem::Settings, ECwItem::Restart, ECwItem::Title };
		for (int32 i = 0; i < 4; ++i)
		{
			Add(Ids[i], CX - 640.f, 380.f + i * 86.f, 460.f, 68.f);
		}
		break;
	}
	case ECramwichState::GameOver:
		if (G->GetDeathTime() >= 0.f)
		{
			Add(ECwItem::Again, CX - 330.f, 900.f, 310.f, 70.f);
			Add(ECwItem::Title, CX + 20.f, 900.f, 310.f, 70.f);
		}
		break;
	default:
		break;
	}
}

int32 SCramwichScreen::FindItem(const TArray<FItem>& Items, const FVector2D& V) const
{
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& I = Items[i];
		if (V.X >= I.Pos.X && V.Y >= I.Pos.Y && V.X <= I.Pos.X + I.Size.X && V.Y <= I.Pos.Y + I.Size.Y)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void SCramwichScreen::SetSel(int32 NewSel)
{
	if (NewSel != Sel)
	{
		Sel = NewSel;
		const double Now = FPlatformTime::Seconds();
		if (Now - HoverSoundAt > 0.04)
		{
			HoverSoundAt = Now;
			if (UCramwichGameInstance* G = GI()) G->PlaySfx(TEXT("SFX_Hover"), 0.35f, 0.f, 0.f);
		}
	}
}

void SCramwichScreen::Adjust(ECwItem Id, int32 Dir)
{
	UCramwichGameInstance* G = GI();
	UCramwichSave* Sv = G ? G->GetSave() : nullptr;
	ACramwichGameMode* Mode = GM();
	if (!Sv)
	{
		return;
	}
	switch (Id)
	{
	case ECwItem::SetRetro:
		Sv->RetroMode = (Sv->RetroMode + Dir + 3) % 3;
		if (Mode) Mode->ApplyRetroSettings();
		break;
	case ECwItem::SetPixels:
	{
		static const int32 Opts[] = { 180, 225, 270, 360, 480 };
		int32 Idx = 2;
		for (int32 i = 0; i < 5; ++i) if (Opts[i] == Sv->PixelLines) Idx = i;
		Sv->PixelLines = Opts[FMath::Clamp(Idx + Dir, 0, 4)];
		if (Mode) Mode->ApplyRetroSettings();
		break;
	}
	case ECwItem::SetSens:
		Sv->MouseSensitivity = FMath::Clamp(FMath::RoundToFloat((Sv->MouseSensitivity + Dir * 0.1f) * 10.f) / 10.f, 0.2f, 3.f);
		if (ACramwichCharacter* P = Player()) P->SetSensitivity(Sv->MouseSensitivity, Sv->bInvertY);
		break;
	case ECwItem::SetMusic:
		Sv->MusicVolume = FMath::Clamp(FMath::RoundToFloat((Sv->MusicVolume + Dir * 0.1f) * 10.f) / 10.f, 0.f, 1.f);
		if (Mode) Mode->SetMusicVolume(Sv->MusicVolume);
		break;
	case ECwItem::SetSfx:
		Sv->SfxVolume = FMath::Clamp(FMath::RoundToFloat((Sv->SfxVolume + Dir * 0.1f) * 10.f) / 10.f, 0.f, 1.f);
		break;
	case ECwItem::SetInvert:
		Sv->bInvertY = !Sv->bInvertY;
		if (ACramwichCharacter* P = Player()) P->SetSensitivity(Sv->MouseSensitivity, Sv->bInvertY);
		break;
	default:
		return;
	}
	G->PlaySfx(TEXT("SFX_Hover"), 0.6f, 0.f, 0.f);
}

void SCramwichScreen::Activate(ECwItem Id)
{
	ACramwichGameMode* G = GM();
	UCramwichGameInstance* I = GI();
	if (!G)
	{
		return;
	}
	// ignore clicks in the first moment after a screen appears, so a held key doesn't pick by accident
	if (FPlatformTime::Seconds() - StateChangedAt < 0.2)
	{
		return;
	}
	auto Click = [&]() { if (I) I->PlaySfx(TEXT("SFX_Select"), 0.6f, 0.f, 0.f); };
	switch (Id)
	{
	case ECwItem::Play: G->StartRun(); break;
	case ECwItem::HowTo: Click(); Panel = ECwPanel::HowTo; Sel = 0; break;
	case ECwItem::Settings: Click(); Panel = ECwPanel::Settings; Sel = 0; break;
	case ECwItem::Quit: G->QuitGame(); break;
	case ECwItem::Back:
		Click();
		Panel = ECwPanel::None;
		Sel = 0;
		if (I) I->SaveSettings();
		break;
	case ECwItem::Card0: case ECwItem::Card1: case ECwItem::Card2:
		G->ChooseOffer((int32)Id - (int32)ECwItem::Card0);
		break;
	case ECwItem::Reroll: G->Reroll(); break;
	case ECwItem::Skip: G->SkipOffer(); break;
	case ECwItem::Shop0: case ECwItem::Shop1: case ECwItem::Shop2: case ECwItem::Shop3: case ECwItem::Shop4: case ECwItem::Shop5:
		G->Buy((int32)Id - (int32)ECwItem::Shop0);
		break;
	case ECwItem::Leave: Click(); G->CloseShop(); break;
	case ECwItem::Resume: G->TogglePause(); break;
	case ECwItem::Restart: case ECwItem::Again: Click(); G->Restart(); break;
	case ECwItem::Title: Click(); G->ReturnToTitle(); break;
	default:
		Adjust(Id, 1);
		break;
	}
}

bool SCramwichScreen::HandleKey(const FKey& K)
{
	ACramwichGameMode* G = GM();
	if (!G)
	{
		return false;
	}
	TArray<FItem> Items;
	BuildItems(Items);
	const bool bPrev = K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up;
	const bool bNext = K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down;
	const bool bLeft = K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left;
	const bool bRight = K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right;
	const bool bOk = K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom;
	const bool bBack = K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::P || K == EKeys::Gamepad_Special_Right;
	const ECramwichState St = G->GetState();

	if (Items.Num() > 0)
	{
		Sel = FMath::Clamp(Sel, 0, Items.Num() - 1);
		const bool bAdjust = Items[Sel].bAdjust;
		const bool bGrid = St == ECramwichState::LevelUp || St == ECramwichState::Shop;
		if (bAdjust && (bLeft || bRight))
		{
			Adjust(Items[Sel].Id, bLeft ? -1 : 1);
			return true;
		}
		if (bPrev || (bLeft && bGrid) || (bLeft && !bAdjust && St == ECramwichState::GameOver))
		{
			int32 Step = 1;
			if (St == ECramwichState::Shop && bPrev && Sel >= 3 && Sel < 6) Step = 3;
			SetSel((Sel - Step + Items.Num()) % Items.Num());
			return true;
		}
		if (bNext || (bRight && bGrid) || (bRight && !bAdjust && St == ECramwichState::GameOver))
		{
			int32 Step = 1;
			if (St == ECramwichState::Shop && bNext && Sel < 3) Step = 3;
			SetSel((Sel + Step) % Items.Num());
			return true;
		}
		if (bOk)
		{
			Activate(Items[Sel].Id);
			return true;
		}
	}
	if (St == ECramwichState::LevelUp && Panel == ECwPanel::None)
	{
		if (K == EKeys::One) { G->ChooseOffer(0); return true; }
		if (K == EKeys::Two) { G->ChooseOffer(1); return true; }
		if (K == EKeys::Three) { G->ChooseOffer(2); return true; }
		if (K == EKeys::R || K == EKeys::Gamepad_FaceButton_Top) { G->Reroll(); return true; }
		if (K == EKeys::X || K == EKeys::Gamepad_FaceButton_Left) { G->SkipOffer(); return true; }
	}
	if (bBack)
	{
		if (Panel != ECwPanel::None)
		{
			Activate(ECwItem::Back);
		}
		else if (St == ECramwichState::Paused)
		{
			G->TogglePause();
		}
		else if (St == ECramwichState::Shop)
		{
			G->CloseShop();
		}
		return true;
	}
	return false;
}

FReply SCramwichScreen::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	TArray<FItem> Items;
	BuildItems(Items);
	const FVector2D V = FVector2D(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition())) / Scale;
	const int32 Hit = FindItem(Items, V);
	if (Hit != INDEX_NONE)
	{
		SetSel(Hit);
	}
	return FReply::Unhandled();
}

FReply SCramwichScreen::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	TArray<FItem> Items;
	BuildItems(Items);
	const FVector2D V = FVector2D(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition())) / Scale;
	const int32 Hit = FindItem(Items, V);
	if (Hit != INDEX_NONE)
	{
		Sel = Hit;
		const FItem& I = Items[Hit];
		if (I.bAdjust)
		{
			const bool bLeft = V.X < I.Pos.X + I.Size.X * 0.62f;
			Adjust(I.Id, (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton || bLeft) ? -1 : 1);
		}
		else if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
		{
			Activate(I.Id);
		}
	}
	return FReply::Handled();
}

// ------------------------------------------------------------------------------------------------ paint

int32 SCramwichScreen::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LocalSize = FVector2D(AllottedGeometry.GetLocalSize());
	if (LocalSize.Y < 10.f)
	{
		return LayerId;
	}
	Scale = LocalSize.Y / 1080.f;
	VW = LocalSize.X / Scale;
	ACramwichGameMode* G = GM();
	if (!G)
	{
		return LayerId;
	}
	FPainter P{ OutDrawElements, AllottedGeometry, LayerId, Scale, VW, &White, GI(), FPlatformTime::Seconds() };

	switch (G->GetState())
	{
	case ECramwichState::Title:
		PaintTitle(P);
		break;
	case ECramwichState::Playing:
		PaintHUD(P);
		break;
	case ECramwichState::LevelUp:
		PaintHUD(P);
		PaintLevelUp(P);
		break;
	case ECramwichState::Shop:
		PaintHUD(P);
		PaintShop(P);
		break;
	case ECramwichState::Paused:
		PaintHUD(P);
		PaintPause(P);
		break;
	case ECramwichState::GameOver:
		PaintGameOver(P);
		break;
	}
	if (Panel == ECwPanel::Settings) PaintSettings(P);
	if (Panel == ECwPanel::HowTo) PaintHowTo(P);
	return P.Layer;
}

void SCramwichScreen::PaintMenuButton(FPainter& P, const FItem& It, const FString& Label, bool bSel, float FontSize, bool bCentered) const
{
	const float X = It.Pos.X, Y = It.Pos.Y, W = It.Size.X, H = It.Size.Y;
	const float Bob = bSel ? FMath::Sin(P.Now * 8.0) * 2.f : 0.f;
	if (bSel)
	{
		P.Frame(X, Y + Bob, W, H, CwCol::Mustard, FLinearColor(0.22f, 0.13f, 0.08f, 0.96f), 4.f);
		P.Text(TEXT("▶"), X + 22.f + FMath::Sin(P.Now * 10.0) * 4.f, Y + Bob + (H - FontSize * 1.3f) * 0.5f, FontSize, CwCol::Mustard);
	}
	else
	{
		P.Frame(X, Y, W, H, FLinearColor(0.35f, 0.27f, 0.4f), CwCol::Panel, 4.f);
	}
	const FLinearColor C = bSel ? CwCol::Cream : CwCol::Muted * FLinearColor(1.15f, 1.15f, 1.15f, 1.f);
	if (bCentered)
	{
		// leave room for the selection arrow on the left
		P.TextFit(Label, X + W * 0.5f + (bSel ? 18.f : 0.f), Y + Bob + (H - FontSize * 1.3f) * 0.5f, FontSize, W - (bSel ? 110.f : 48.f), C, 0.5f);
	}
	else
	{
		P.TextFit(Label, X + 66.f, Y + Bob + (H - FontSize * 1.3f) * 0.5f, FontSize, W - 66.f - 24.f, C);
	}
}

// ---------------------------------------------------------------- title

void SCramwichScreen::PaintTitle(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	const float T = G->GetTitleTime();
	// darken the left of the frame so the menu reads over the fridge
	for (int32 i = 0; i < 16; ++i)
	{
		const float A = 0.62f * (1.f - i / 16.f);
		P.Box(i * 60.f, 0, 60.f, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, A));
	}
	P.Box(0, 0, P.VW, 70.f, FLinearColor(0, 0, 0, 0.35f));
	P.Box(0, 1010.f, P.VW, 70.f, FLinearColor(0, 0, 0, 0.45f));

	if (Panel == ECwPanel::None)
	{
		const float In = EaseBack(T / 0.8f);
		const float Bob = FMath::Sin(T * 2.2f) * 6.f;
		const float LW = 820.f, LH = LW * 440.f / 1600.f;
		P.Image(TexBrush(TEXT("/Game/Cramwich/UI/T_Logo.T_Logo"), FVector2D(1600, 440)), 70.f - (1.f - In) * 300.f, 92.f + Bob, LW, LH,
			FLinearColor(1, 1, 1, FMath::Clamp(T * 3.f, 0.f, 1.f)));
		P.Text(TEXT("A SANDWICH SURVIVOR  •  FRIDGE EDITION"), 116.f, 92.f + LH + 10.f, 26.f, CwCol::Mustard);

		TArray<FItem> Items;
		BuildItems(Items);
		const TCHAR* Labels[] = { TEXT("PLAY"), TEXT("HOW TO PLAY"), TEXT("SETTINGS"), TEXT("QUIT") };
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			FItem It = Items[i];
			const float D = EaseOut((T - 0.3f - i * 0.07f) / 0.35f);
			It.Pos.X -= (1.f - D) * 600.f;
			PaintMenuButton(P, It, Labels[i], i == Sel, 36.f, false);
		}
	}
	if (UCramwichGameInstance* I = GI())
	{
		if (UCramwichSave* S = I->GetSave())
		{
			if (S->Runs > 0)
			{
				P.Text(FString::Printf(TEXT("BEST RUN  %s   •   LV %d   •   %d KILLS"), *Cramwich::FormatTime(S->BestTime), S->BestLevel, S->BestKills),
					116.f, 1028.f, 22.f, CwCol::Cream);
			}
			else
			{
				P.Text(TEXT("FIRST TIME? READ HOW TO PLAY"), 116.f, 1028.f, 22.f, CwCol::Cream);
			}
		}
	}
	if (const int32 Pending = G->GetPendingCompiles(); Pending > 0)
	{
		// first launch from the editor build: materials look flat until this reaches zero
		P.Text(FString::Printf(TEXT("PREPARING ASSETS  %d"), Pending), P.VW - 40.f, 984.f, 20.f,
			CwCol::A(CwCol::Mustard, 0.6f + 0.4f * FMath::Sin(P.Now * 5.0)), 1.f);
	}
	P.Text(TEXT("PROTOTYPE 0.2"), P.VW - 40.f, 1028.f, 22.f, CwCol::Muted, 1.f);
	P.Text(TEXT("ENTER  SELECT    ▲▼  MOVE"), P.VW - 40.f, 24.f, 20.f, CwCol::Muted, 1.f);
}

// ---------------------------------------------------------------- run HUD

void SCramwichScreen::PaintHUD(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	if (!G || !Pl)
	{
		return;
	}
	const float VW_ = P.VW;
	ACramwichCombat* C = G->Combat;

	PaintWorldMarkers(P);

	// hurt / low-HP vignette
	const float HPFrac = Pl->HP / FMath::Max(1.f, Pl->Stats.MaxHP);
	const float Low = HPFrac < 0.3f ? (0.3f - HPFrac) / 0.3f * (0.6f + 0.4f * FMath::Sin(P.Now * 6.0)) : 0.f;
	const float Hurt = FMath::Max(Pl->GetHurtFlash(), Low * 0.7f);
	if (Hurt > 0.01f)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = Hurt * 0.32f * (1.f - i / 8.f);
			const float B = 14.f * i;
			const FLinearColor Red(0.85f, 0.05f, 0.05f, A);
			P.Box(0, B, VW_, 14.f, Red);
			P.Box(0, 1080.f - B - 14.f, VW_, 14.f, Red);
			P.Box(B, 0, 14.f, 1080.f, Red);
			P.Box(VW_ - B - 14.f, 0, 14.f, 1080.f, Red);
		}
	}

	// damage numbers
	if (C)
	{
		for (const FCwDamageNumber& D : C->GetDamageNumbers())
		{
			FVector2D V;
			bool bBehind;
			if (!Project(D.Pos, V, bBehind))
			{
				continue;
			}
			const float T = D.Age;
			const float Pop = T < 0.12f ? 1.f + (0.12f - T) * 4.f : 1.f;
			const float Alpha = T < 0.55f ? 1.f : FMath::Max(0.f, 1.f - (T - 0.55f) / 0.35f);
			const float Size = (D.bPlayer ? 34.f : (D.bCrit ? 32.f : (D.Value >= 40.f ? 26.f : 22.f))) * Pop;
			const FLinearColor Col = D.bPlayer ? CwCol::Tomato : (D.bCrit ? CwCol::Mustard : CwCol::Cream);
			const FString Txt = D.bPlayer ? FString::Printf(TEXT("-%d"), FMath::RoundToInt(D.Value))
				: (D.bCrit ? FString::Printf(TEXT("%d!"), FMath::RoundToInt(D.Value)) : FString::FromInt(FMath::Max(1, FMath::RoundToInt(D.Value))));
			P.Text(Txt, V.X + D.Drift.X * T, V.Y - 70.f * T - 20.f, Size, CwCol::A(Col, Alpha), 0.5f, false);
		}
	}

	// XP bar across the very top
	const float XPFrac = Pl->XP / FMath::Max(1.f, Pl->XPToNext);
	P.Box(0, 0, VW_, 16.f, CwCol::Ink);
	P.Box(0, 2, VW_ * XPFrac, 11.f, CwCol::Sky);
	P.Box(0, 2, VW_ * XPFrac, 3.f, FLinearColor(1, 1, 1, 0.35f));

	// health + level
	const float HX = 32.f, HY = 36.f;
	P.Frame(HX - 14.f, HY - 12.f, 476.f, 112.f, FLinearColor(0.35f, 0.27f, 0.4f), FLinearColor(0.06f, 0.04f, 0.08f, 0.82f), 3.f);
	P.Text(TEXT("♥"), HX + 4.f, HY + 2.f, 30.f, CwCol::Tomato);
	P.Bar(HX + 46.f, HY + 4.f, 390.f, 30.f, HPFrac, HPFrac < 0.3f ? FLinearColor(1.f, 0.2f, 0.15f) : FLinearColor(0.9f, 0.22f, 0.25f));
	P.Text(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Pl->HP), FMath::RoundToInt(Pl->Stats.MaxHP)), HX + 241.f, HY + 7.f, 20.f, CwCol::Cream, 0.5f);
	P.Text(FString::Printf(TEXT("LV %d"), Pl->Level), HX + 4.f, HY + 50.f, 30.f, CwCol::Sky);
	// cheese shield charges + slide cooldown
	float SX = HX + 140.f;
	if (Pl->GetShieldMax() > 0)
	{
		for (int32 i = 0; i < Pl->GetShieldMax(); ++i)
		{
			const bool bFull = Pl->GetShieldCharges() >= i + 1;
			P.Image(IconBrush(TEXT("Cheese")), SX, HY + 46.f, 38.f, 38.f, bFull ? FLinearColor::White : FLinearColor(0.3f, 0.3f, 0.3f, 0.7f));
			if (!bFull && Pl->GetShieldCharges() > i)
			{
				P.Bar(SX + 2.f, HY + 86.f, 34.f, 4.f, Pl->GetShieldRechargeFrac(), CwCol::Mustard);
			}
			SX += 44.f;
		}
	}
	const float DashF = 1.f - Pl->GetDashCooldownFrac();
	P.Text(TEXT("SLIDE"), SX + 8.f, HY + 54.f, 18.f, DashF >= 1.f ? CwCol::Cream : CwCol::Muted);
	const float SlideBarX = SX + 8.f + P.Measure(TEXT("SLIDE"), 18.f).X + 16.f;
	const float SlideBarW = FMath::Max(50.f, FMath::Min(150.f, HX + 446.f - SlideBarX));
	P.Bar(SlideBarX, HY + 58.f, SlideBarW, 12.f, DashF, DashF >= 1.f ? CwCol::Lettuce : FLinearColor(0.5f, 0.5f, 0.55f));
	if (Pl->IsGliding())
	{
		P.Text(TEXT("GLIDING"), HX + 4.f, HY + 104.f, 20.f, CwCol::Lettuce);
	}

	const bool bPlaying = G->GetState() == ECramwichState::Playing;
	// minimap
	const float MW = 300.f, MH = MW * 448.f / 576.f;
	PaintMinimap(P, VW_ - MW - 34.f, 36.f, MW, MH);
	if (bPlaying)
	{
	// timer, kills, wave
	const float RT = G->GetRunTime();
	P.Text(Cramwich::FormatTime(RT), VW_ * 0.5f, 26.f, 54.f, CwCol::Cream, 0.5f);
	P.Text(FString::Printf(TEXT("KILLS %d   •   WAVE %d"), C ? C->Kills : 0, G->GetWave()), VW_ * 0.5f, 98.f, 20.f, CwCol::Muted, 0.5f);
	const float ToBoss = 180.f - FMath::Fmod(RT, 180.f);
	if (!G->GetBoss() && ToBoss < 20.f)
	{
		P.Text(FString::Printf(TEXT("THE CLUB IN %d"), FMath::CeilToInt(ToBoss)), VW_ * 0.5f, 128.f, 24.f,
			CwCol::A(CwCol::Tomato, 0.6f + 0.4f * FMath::Sin(P.Now * 8.0)), 0.5f);
	}

	// boss bar
	if (ACramwichEnemy* Boss = G->GetBoss())
	{
		if (Boss->IsAlive())
		{
			const float BW = FMath::Min(900.f, VW_ - 760.f);
			const float BX = VW_ * 0.5f - BW * 0.5f;
			P.Image(IconBrush(TEXT("ClubSandwich")), BX - 64.f, 140.f, 56.f, 56.f);
			P.Text(Boss->DisplayName, BX, 140.f, 24.f, CwCol::Tomato);
			P.Bar(BX, 172.f, BW, 22.f, Boss->HP / FMath::Max(1.f, Boss->MaxHP), FLinearColor(0.85f, 0.15f, 0.12f));
		}
	}

	// notices: big ones in the middle, small ones down the right side
	int32 Small = 0;
	for (const FCwNotice& N : G->GetNotices())
	{
		const float A = N.Age < N.Life - 0.4f ? 1.f : FMath::Max(0.f, (N.Life - N.Age) / 0.4f);
		if (N.bBig)
		{
			const float Pop = EaseBack(N.Age / 0.35f);
			const float Size = 64.f * (0.6f + 0.4f * Pop);
			P.Text(N.Text, VW_ * 0.5f, 250.f, Size, CwCol::A(N.Color, A), 0.5f);
			P.Text(N.Sub, VW_ * 0.5f, 250.f + Size * 1.25f, 24.f, CwCol::A(CwCol::Cream, A), 0.5f);
		}
		else
		{
			const float Slide = (1.f - EaseOut(N.Age / 0.25f)) * 200.f;
			const float Y = 40.f + MH + 30.f + Small * 44.f;
			P.Text(N.Text, VW_ - 36.f + Slide, Y, 24.f, CwCol::A(N.Color, A), 1.f);
			if (!N.Sub.IsEmpty())
			{
				const FVector2D Sz = P.Measure(N.Text, 24.f);
				P.Text(N.Sub, VW_ - 50.f - Sz.X + Slide, Y + 4.f, 18.f, CwCol::A(CwCol::Cream, A * 0.9f), 1.f);
			}
			++Small;
		}
	}
	} // bPlaying

	// build: toothpick + fillings, and condiments above
	PaintBuild(P, 32.f, 1080.f - 196.f, false);

	// tips
	P.Image(IconBrush(TEXT("TipCoin")), VW_ - 112.f, 1080.f - 116.f, 72.f, 72.f);
	P.Text(FString::FromInt(Pl->Tips), VW_ - 124.f, 1080.f - 106.f, 46.f, CwCol::Mustard, 1.f);
	P.Text(FString::Printf(TEXT("REROLLS %d"), Pl->Rerolls), VW_ - 40.f, 1080.f - 36.f, 18.f, CwCol::Muted, 1.f);

	// interaction prompt
	const FString Prompt = G->GetPrompt();
	if (!Prompt.IsEmpty() && G->GetState() == ECramwichState::Playing)
	{
		const FVector2D Sz = P.Measure(Prompt, 28.f);
		const float W = Sz.X + 60.f;
		const float Y = 1080.f - 290.f + FMath::Sin(P.Now * 5.0) * 3.f;
		P.Frame(VW_ * 0.5f - W * 0.5f, Y, W, 62.f, CwCol::Mustard, FLinearColor(0.1f, 0.06f, 0.08f, 0.9f), 3.f);
		P.Text(Prompt, VW_ * 0.5f, Y + 14.f, 28.f, CwCol::Cream, 0.5f);
	}
}

void SCramwichScreen::PaintBuild(FPainter& P, float X, float Y, bool bLarge) const
{
	ACramwichCharacter* Pl = Player();
	if (!Pl)
	{
		return;
	}
	const float Sz = bLarge ? 76.f : 64.f;
	const float Gap = bLarge ? 14.f : 10.f;
	float CX = X;
	auto Slot = [&](const FString& Icon, int32 Level, int32 MaxLevel, const FLinearColor& Col)
	{
		P.Box(CX - 3.f, Y - 3.f, Sz + 6.f, Sz + 16.f, CwCol::Ink);
		P.Box(CX, Y, Sz, Sz + 10.f, FLinearColor(0.14f, 0.1f, 0.17f, 0.9f));
		P.Image(IconBrush(Icon), CX + 4.f, Y + 2.f, Sz - 8.f, Sz - 8.f);
		const float PW = (Sz - 8.f) / MaxLevel;
		for (int32 i = 0; i < MaxLevel; ++i)
		{
			P.Box(CX + 4.f + i * PW, Y + Sz - 2.f, PW - 2.f, 7.f, i < Level ? Col : FLinearColor(0.25f, 0.22f, 0.28f));
		}
		CX += Sz + Gap;
	};
	Slot(TEXT("Toothpick"), Pl->ToothpickLevel, 5, Cramwich::ToothpickInfo().Color);
	for (int32 F = 0; F < (int32)EFilling::MAX; ++F)
	{
		if (Pl->FillingLevel[F] > 0)
		{
			const FUpgradeInfo& Info = Cramwich::FillingInfo((EFilling)F);
			Slot(Info.Icon, Pl->FillingLevel[F], Info.MaxLevel, Info.Color);
		}
	}
	// condiments: small icons with their level
	float KX = X;
	const float KS = bLarge ? 48.f : 42.f;
	for (int32 Cd = 0; Cd < (int32)ECondiment::MAX; ++Cd)
	{
		const int32 L = Pl->CondimentLevel[Cd];
		if (L > 0)
		{
			const float KY = Y - KS - 22.f;
			P.Box(KX - 2.f, KY - 2.f, KS + 4.f, KS + 4.f, CwCol::Ink);
			P.Box(KX, KY, KS, KS, FLinearColor(0.14f, 0.1f, 0.17f, 0.85f));
			P.Image(IconBrush(Cramwich::CondimentInfo((ECondiment)Cd).Icon), KX + 2.f, KY + 2.f, KS - 4.f, KS - 4.f);
			P.Text(FString::FromInt(L), KX + KS - 4.f, KY + KS - 20.f, 18.f, CwCol::Cream, 1.f);
			KX += KS + 8.f;
		}
	}
}

void SCramwichScreen::PaintMinimap(FPainter& P, float X, float Y, float W, float H) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	P.Frame(X - 10.f, Y - 10.f, W + 20.f, H + 20.f, FLinearColor(0.35f, 0.27f, 0.4f), FLinearColor(0.05f, 0.04f, 0.07f, 0.9f), 3.f);
	P.Image(TexBrush(TEXT("/Game/Cramwich/UI/T_Minimap.T_Minimap"), FVector2D(576, 448)), X, Y, W, H, FLinearColor(1, 1, 1, 0.92f));
	// the map was rendered top-down over the 72 m x 56 m floor, centred on the origin, +X right and +Y down
	auto ToMap = [&](const FVector& L) { return FVector2D(X + (L.X / 7200.f + 0.5f) * W, Y + (L.Y / 5600.f + 0.5f) * H); };
	auto Inside = [&](const FVector2D& M) { return M.X >= X && M.Y >= Y && M.X <= X + W && M.Y <= Y + H; };
	if (G->Combat)
	{
		for (ACramwichEnemy* E : G->Combat->GetEnemies())
		{
			const FVector2D M = ToMap(E->GetActorLocation());
			if (!Inside(M)) continue;
			const float D = E->bBoss ? 12.f : (E->bElite ? 8.f : 4.f);
			P.Box(M.X - D * 0.5f, M.Y - D * 0.5f, D, D, E->bBoss ? FLinearColor(1.f, 0.2f, 0.1f) : (E->bElite ? FLinearColor(0.9f, 0.3f, 1.f) : FLinearColor(0.95f, 0.25f, 0.2f, 0.9f)));
		}
	}
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : G->GetLunchboxes())
	{
		if (!LB.IsValid()) continue;
		const FVector2D M = ToMap(LB->GetActorLocation());
		const bool bReady = LB->IsReady();
		const float Pulse = bReady ? 1.f + 0.2f * FMath::Sin(P.Now * 5.0) : 1.f;
		P.Image(IconBrush(TEXT("Lunchbox")), M.X - 13.f * Pulse, M.Y - 13.f * Pulse, 26.f * Pulse, 26.f * Pulse,
			bReady ? FLinearColor::White : FLinearColor(0.35f, 0.35f, 0.35f, 0.8f));
	}
	if (!G->GetDeliLocation().IsZero())
	{
		const FVector2D M = ToMap(G->GetDeliLocation());
		P.Image(IconBrush(TEXT("DeliCounter")), M.X - 14.f, M.Y - 14.f, 28.f, 28.f);
	}
	if (Pl)
	{
		const FVector2D M = ToMap(Pl->GetActorLocation());
		const float Yaw = FMath::DegreesToRadians(Pl->GetControlRotation().Yaw);
		const FVector2D Dir(FMath::Cos(Yaw), FMath::Sin(Yaw));
		P.Line(M, M + Dir * 22.f, CwCol::Ink, 7.f);
		P.Line(M, M + Dir * 20.f, CwCol::Mustard, 4.f);
		P.Box(M.X - 7.f, M.Y - 7.f, 14.f, 14.f, CwCol::Ink);
		P.Box(M.X - 5.f, M.Y - 5.f, 10.f, 10.f, CwCol::Mustard);
	}
}

void SCramwichScreen::PaintWorldMarkers(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	if (!Pl)
	{
		return;
	}
	auto Marker = [&](const FVector& World, const FString& Icon, const FLinearColor& Col, bool bEdge)
	{
		FVector2D V;
		bool bBehind;
		const float Dist = FVector::Dist(World, Pl->GetActorLocation()) / 100.f;
		const bool bOn = Project(World, V, bBehind) && V.X > 40.f && V.Y > 140.f && V.X < P.VW - 40.f && V.Y < 1080.f - 160.f;
		if (bOn)
		{
			const float Bob = FMath::Sin(P.Now * 4.0) * 6.f;
			P.Image(IconBrush(Icon), V.X - 26.f, V.Y - 72.f + Bob, 52.f, 52.f);
			P.Text(FString::Printf(TEXT("%dM"), FMath::RoundToInt(Dist)), V.X, V.Y - 18.f + Bob, 18.f, Col, 0.5f);
		}
		else if (bEdge && Dist > 6.f)
		{
			// clamp to the screen edge in the direction of the target
			APlayerController* PC = Owner.IsValid() ? Owner->GetOwningPlayerController() : nullptr;
			if (!PC) return;
			FVector CamLoc;
			FRotator CamRot;
			PC->GetPlayerViewPoint(CamLoc, CamRot);
			const FVector Local = CamRot.UnrotateVector(World - CamLoc);
			FVector2D D(Local.Y, -Local.Z * 0.4f);
			if (Local.X < 0.f && FMath::Abs(D.X) < 1.f) D.X = 1.f;
			if (Local.X < 0.f) D.Y = FMath::Abs(D.Y) + FMath::Abs(D.X) * 0.3f; // behind: push toward the bottom corners
			D = D.GetSafeNormal();
			const FVector2D Ctr(P.VW * 0.5f, 560.f);
			const float RX = P.VW * 0.5f - 70.f, RY = 380.f;
			const float K = FMath::Min(RX / FMath::Max(0.001f, FMath::Abs(D.X)), RY / FMath::Max(0.001f, FMath::Abs(D.Y)));
			const FVector2D E = Ctr + D * K;
			P.Image(IconBrush(Icon), E.X - 20.f, E.Y - 20.f, 40.f, 40.f, FLinearColor(1, 1, 1, 0.85f));
			P.Text(FString::Printf(TEXT("%dM"), FMath::RoundToInt(Dist)), E.X, E.Y + 22.f, 16.f, CwCol::A(Col, 0.85f), 0.5f);
		}
	};
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : G->GetLunchboxes())
	{
		if (LB.IsValid() && LB->IsReady())
		{
			Marker(LB->GetActorLocation() + FVector(0, 0, 170.f), TEXT("Lunchbox"), CwCol::Mustard, true);
		}
	}
	if (!G->GetDeliLocation().IsZero())
	{
		Marker(G->GetDeliLocation() + FVector(0, 0, 260.f), TEXT("DeliCounter"), CwCol::Cream, false);
	}
	if (ACramwichEnemy* Boss = G->GetBoss())
	{
		if (Boss->IsAlive())
		{
			Marker(Boss->GetActorLocation() + FVector(0, 0, Boss->GetHeight() + 40.f), TEXT("ClubSandwich"), CwCol::Tomato, true);
		}
	}
}

// ---------------------------------------------------------------- level up cards

void SCramwichScreen::PaintLevelUp(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	const float T = G->RealTime() - G->GetOfferShownTime();
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f * EaseOut(T / 0.2f)));
	const bool bBox = G->IsLunchboxOffer();
	const float HeadPop = EaseBack(T / 0.3f);
	P.Text(bBox ? TEXT("LUNCHBOX!") : TEXT("LEVEL UP!"), P.VW * 0.5f, 78.f, 60.f + 14.f * HeadPop, bBox ? CwCol::Mustard : CwCol::Sky, 0.5f);
	P.Text(bBox ? TEXT("SOMETHING GOOD WAS PACKED FOR YOU") : TEXT("PICK A TOPPING FOR YOUR SANDWICH"), P.VW * 0.5f, 190.f, 24.f, CwCol::Cream, 0.5f);

	TArray<FItem> Items;
	BuildItems(Items);
	const TArray<FUpgradeOffer>& Offers = G->GetOffers();
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		const bool bSelected = i == Sel;
		if (It.Id >= ECwItem::Card0 && It.Id <= ECwItem::Card2)
		{
			const int32 Idx = (int32)It.Id - (int32)ECwItem::Card0;
			if (!Offers.IsValidIndex(Idx)) continue;
			const FUpgradeOffer& O = Offers[Idx];
			const float In = EaseBack((T - 0.08f * Idx) / 0.35f);
			if (In <= 0.f) continue;
			const float Lift = bSelected ? -18.f + FMath::Sin(P.Now * 4.0) * 4.f : 0.f;
			const float X = It.Pos.X, Y = It.Pos.Y + (1.f - In) * 260.f + Lift, W = It.Size.X, H = It.Size.Y;
			const FLinearColor RC = Cramwich::RarityColor(O.Rarity);
			if (bSelected)
			{
				P.Box(X - 10.f, Y - 10.f, W + 20.f, H + 20.f, CwCol::A(RC, 0.25f + 0.1f * FMath::Sin(P.Now * 6.0)));
			}
			P.Frame(X, Y, W, H, RC, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), bSelected ? 6.f : 4.f);
			// rarity band
			P.Box(X + 12.f, Y + 12.f, W - 24.f, 40.f, CwCol::A(RC, 0.9f));
			P.Text(Cramwich::RarityName(O.Rarity), X + W * 0.5f, Y + 18.f, 22.f, CwCol::Ink, 0.5f, false);
			// icon on a little plate
			const float IS = 132.f;
			P.Box(X + W * 0.5f - IS * 0.5f - 10.f, Y + 72.f, IS + 20.f, IS + 20.f, FLinearColor(0.16f, 0.11f, 0.2f, 1.f));
			P.Image(IconBrush(Cramwich::OfferIcon(O)), X + W * 0.5f - IS * 0.5f, Y + 82.f + (bSelected ? FMath::Sin(P.Now * 5.0) * 4.f : 0.f), IS, IS);
			P.TextFit(Cramwich::OfferName(O), X + W * 0.5f, Y + 236.f, 32.f, W - 56.f, CwCol::Cream, 0.5f);
			const FString Lv = O.CurrentLevel == 0 ? TEXT("NEW!") : FString::Printf(TEXT("LV %d  ▶  %d"), O.CurrentLevel, O.CurrentLevel + 1);
			P.Text(Lv, X + W * 0.5f, Y + 282.f, 22.f, O.CurrentLevel == 0 ? CwCol::Lettuce : CwCol::Mustard, 0.5f);
			const FString Kind = O.Kind == EUpgradeKind::Condiment ? TEXT("CONDIMENT") : (O.Kind == EUpgradeKind::Filling ? TEXT("FILLING") : TEXT("WEAPON"));
			P.Text(Kind, X + W * 0.5f, Y + 314.f, 16.f, CwCol::Muted, 0.5f);
			const TArray<FString> Lines = Cramwich::DescribeOffer(O);
			for (int32 L = 0; L < Lines.Num(); ++L)
			{
				const bool bLayer = Lines[L].Contains(TEXT("LAYER"));
				P.TextFit(Lines[L], X + W * 0.5f, Y + 356.f + L * 36.f, 21.f, W - 64.f, bLayer ? CwCol::Lettuce : CwCol::Cream, 0.5f);
			}
			P.Text(FString::Printf(TEXT("[%d]"), Idx + 1), X + W * 0.5f, Y + H - 44.f, 20.f, bSelected ? CwCol::Mustard : CwCol::Muted, 0.5f);
		}
		else
		{
			const FString Label = It.Id == ECwItem::Reroll ? FString::Printf(TEXT("REROLL (%d)  [R]"), Pl ? Pl->Rerolls : 0) : FString(TEXT("SKIP  [X]"));
			FItem B = It;
			B.Pos.Y += (1.f - EaseOut((T - 0.3f) / 0.3f)) * 200.f;
			PaintMenuButton(P, B, Label, bSelected, 26.f, true);
		}
	}
	P.Text(TEXT("SKIP: HEAL 15% AND +3 TIPS"), P.VW * 0.5f + 175.f, 950.f, 16.f, CwCol::Muted, 0.5f);
	PaintBuild(P, 32.f, 1080.f - 196.f, false);
}

// ---------------------------------------------------------------- deli counter

void SCramwichScreen::PaintShop(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	const float T = FPlatformTime::Seconds() - StateChangedAt;
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f));
	const float In = EaseBack(T / 0.35f);
	const float PY = 140.f + (1.f - In) * 300.f;
	P.Frame(CX - 680.f, PY, 1360.f, 840.f, CwCol::Crust, FLinearColor(0.09f, 0.06f, 0.1f, 0.97f), 6.f);
	// striped awning
	for (int32 i = 0; i < 17; ++i)
	{
		P.Box(CX - 656.f + i * 77.f, PY + 18.f, 77.f, 34.f, i % 2 ? CwCol::Cream : CwCol::Tomato);
	}
	P.Image(IconBrush(TEXT("DeliCounter")), CX - 640.f, PY + 64.f, 96.f, 96.f);
	P.Text(TEXT("DELI COUNTER"), CX - 520.f, PY + 64.f, 52.f, CwCol::Mustard);
	P.Text(TEXT("\"SQUEAK! FRESH STOCK. BOTTLE CAPS ONLY.\""), CX - 520.f, PY + 146.f, 20.f, CwCol::Cream);
	P.Image(IconBrush(TEXT("TipCoin")), CX + 520.f, PY + 76.f, 64.f, 64.f);
	P.Text(FString::FromInt(Pl ? Pl->Tips : 0), CX + 508.f, PY + 84.f, 44.f, CwCol::Mustard, 1.f);

	TArray<FItem> Items;
	BuildItems(Items);
	const TArray<FCwShopItem>& Shop = G->GetShopItems();
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		const bool bSelected = i == Sel;
		if (It.Id == ECwItem::Leave)
		{
			FItem B = It;
			B.Pos.Y += (1.f - In) * 300.f;
			PaintMenuButton(P, B, TEXT("LEAVE  [ESC]"), bSelected, 26.f, true);
			continue;
		}
		const int32 Idx = (int32)It.Id - (int32)ECwItem::Shop0;
		if (!Shop.IsValidIndex(Idx)) continue;
		const FCwShopItem& S = Shop[Idx];
		const bool bAfford = Pl && Pl->Tips >= S.Price;
		const float X = It.Pos.X, Y = It.Pos.Y + (1.f - In) * 300.f + (bSelected ? -6.f : 0.f), W = It.Size.X, H = It.Size.Y;
		P.Frame(X, Y, W, H, bSelected ? CwCol::Mustard : FLinearColor(0.35f, 0.27f, 0.4f), FLinearColor(0.13f, 0.09f, 0.15f, 0.98f), bSelected ? 5.f : 4.f);
		P.Image(IconBrush(S.Icon), X + 20.f, Y + 20.f, 84.f, 84.f, bAfford ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		P.TextFit(S.Name, X + 118.f, Y + 30.f, 24.f, W - 118.f - 22.f, CwCol::Cream);
		if (S.Bought > 0)
		{
			P.Text(FString::Printf(TEXT("BOUGHT x%d"), S.Bought), X + 118.f, Y + 70.f, 15.f, CwCol::Lettuce);
		}
		P.TextFit(S.Desc, X + 24.f, Y + 120.f, 17.f, W - 48.f, CwCol::Muted);
		P.Box(X + 18.f, Y + H - 72.f, W - 36.f, 52.f, bAfford ? FLinearColor(0.25f, 0.18f, 0.05f, 1.f) : FLinearColor(0.15f, 0.12f, 0.15f, 1.f));
		P.Image(IconBrush(TEXT("TipCoin")), X + 30.f, Y + H - 66.f, 40.f, 40.f);
		P.Text(FString::FromInt(S.Price), X + 80.f, Y + H - 62.f, 28.f, bAfford ? CwCol::Mustard : CwCol::Tomato);
		P.Text(bAfford ? TEXT("BUY") : TEXT("NEED MORE"), X + W - 36.f, Y + H - 58.f, 20.f, bAfford ? CwCol::Cream : CwCol::Muted, 1.f);
	}
}

// ---------------------------------------------------------------- pause

void SCramwichScreen::PaintPause(FPainter& P) const
{
	if (Panel != ECwPanel::None)
	{
		P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.7f));
		return;
	}
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.68f));
	P.Text(TEXT("PAUSED"), CX, 180.f, 84.f, CwCol::Cream, 0.5f);
	TArray<FItem> Items;
	BuildItems(Items);
	const TCHAR* Labels[] = { TEXT("RESUME"), TEXT("SETTINGS"), TEXT("RESTART RUN"), TEXT("QUIT TO TITLE") };
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		PaintMenuButton(P, Items[i], Labels[i], i == Sel, 32.f, false);
	}
	// this run so far
	const float X = CX - 120.f, Y = 360.f, W = 760.f;
	P.Frame(X, Y, W, 520.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.95f), 4.f);
	P.Text(TEXT("THIS RUN"), X + 30.f, Y + 26.f, 30.f, CwCol::Mustard);
	if (Pl && G->Combat)
	{
		P.TextFit(FString::Printf(TEXT("%s   •   LV %d   •   %d KILLS   •   %d LAYERS"), *Cramwich::FormatTime(G->GetRunTime()), Pl->Level,
			G->Combat->Kills, Pl->NumLayers()), X + 30.f, Y + 76.f, 20.f, W - 60.f, CwCol::Cream);
		struct FRow { FString Icon; FString Name; float Dmg; };
		TArray<FRow> Rows;
		static const TCHAR* Icons[] = { TEXT("Toothpick"), TEXT("Lettuce"), TEXT("Tomato"), TEXT("Cheese"), TEXT("Pickle"), TEXT("Ham"), TEXT("Butter") };
		static const TCHAR* Names[] = { TEXT("TOOTHPICK"), TEXT("LETTUCE BLADES"), TEXT("TOMATO SPLAT"), TEXT("CHEESE BURST"), TEXT("PICKLE CHIPS"), TEXT("HAM SLAM"), TEXT("BUTTER SLIDE") };
		float Max = 1.f;
		for (int32 i = 0; i < (int32)EDamageSource::MAX; ++i)
		{
			if (G->Combat->DamageBySource[i] > 0.f)
			{
				Rows.Add({ Icons[i], Names[i], G->Combat->DamageBySource[i] });
				Max = FMath::Max(Max, G->Combat->DamageBySource[i]);
			}
		}
		Rows.Sort([](const FRow& A, const FRow& B) { return A.Dmg > B.Dmg; });
		P.Text(TEXT("DAMAGE DEALT"), X + 30.f, Y + 126.f, 18.f, CwCol::Muted);
		for (int32 i = 0; i < FMath::Min(6, Rows.Num()); ++i)
		{
			const float RY = Y + 160.f + i * 52.f;
			P.Image(IconBrush(Rows[i].Icon), X + 30.f, RY, 42.f, 42.f);
			P.Text(Rows[i].Name, X + 86.f, RY + 2.f, 18.f, CwCol::Cream);
			P.Bar(X + 86.f, RY + 33.f, 470.f, 9.f, Rows[i].Dmg / Max, CwCol::Mustard);
			P.Text(FString::FromInt(FMath::RoundToInt(Rows[i].Dmg)), X + W - 30.f, RY + 8.f, 20.f, CwCol::Cream, 1.f);
		}
		if (Rows.Num() == 0)
		{
			P.Text(TEXT("NOTHING YET. GO GET THEM."), X + 30.f, Y + 170.f, 20.f, CwCol::Muted);
		}
	}
	P.Text(TEXT("WASD MOVE  •  MOUSE LOOK  •  SPACE JUMP  •  SHIFT SLIDE  •  E USE"), CX, 1000.f, 18.f, CwCol::Muted, 0.5f);
}

// ---------------------------------------------------------------- game over

void SCramwichScreen::PaintGameOver(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	const float T = FPlatformTime::Seconds() - StateChangedAt;
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.1f, 0.01f, 0.02f, 0.72f * EaseOut(T / 0.5f)));
	const float Shake = T < 0.4f ? (0.4f - T) * 30.f : 0.f;
	const float Pop = EaseBack(T / 0.45f);
	P.Text(TEXT("YOU GOT EATEN!"), CX + FMath::FRandRange(-Shake, Shake), 110.f, 50.f + 34.f * Pop, CwCol::Tomato, 0.5f);
	if (!Pl || !G->Combat)
	{
		return;
	}
	const float A = EaseOut((T - 0.35f) / 0.4f);
	const float PX = CX - 640.f, PY = 280.f + (1.f - A) * 120.f;
	// recipe: the sandwich you built, drawn as a stack of icons
	P.Frame(PX, PY, 440.f, 560.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.96f), 4.f);
	P.Text(TEXT("YOUR RECIPE"), PX + 220.f, PY + 24.f, 26.f, CwCol::Mustard, 0.5f);
	const int32 N = Pl->StackOrder.Num();
	const float Step = N > 0 ? FMath::Min(30.f, 330.f / N) : 30.f;
	float SY = PY + 470.f;
	P.Image(IconBrush(TEXT("Toast")), PX + 160.f, SY - 30.f, 120.f, 120.f);
	for (int32 i = 0; i < N; ++i)
	{
		SY -= Step;
		const float Wob = FMath::Sin(P.Now * 2.0 + i * 0.7f) * 3.f;
		P.Image(IconBrush(Cramwich::FillingInfo(Pl->StackOrder[i]).Icon), PX + 170.f + Wob, SY - 20.f, 100.f, 100.f);
	}
	P.Image(IconBrush(TEXT("Toast")), PX + 160.f, SY - 70.f, 120.f, 120.f);
	P.Text(FString::Printf(TEXT("%d LAYERS"), N), PX + 220.f, PY + 520.f, 20.f, CwCol::Cream, 0.5f);

	// numbers
	const float SX = PX + 480.f, W = 800.f;
	P.Frame(SX, PY, W, 560.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.96f), 4.f);
	auto Row = [&](int32 i, const FString& Label, const FString& Value, const FLinearColor& C)
	{
		const float RY = PY + 40.f + i * 70.f;
		P.Text(Label, SX + 40.f, RY, 26.f, CwCol::Muted);
		P.Text(Value, SX + W - 40.f, RY - 4.f, 34.f, C, 1.f);
	};
	Row(0, TEXT("SURVIVED"), Cramwich::FormatTime(G->GetRunTime()), CwCol::Cream);
	Row(1, TEXT("LEVEL"), FString::FromInt(Pl->Level), CwCol::Sky);
	Row(2, TEXT("KILLS"), FString::FromInt(G->Combat->Kills), CwCol::Cream);
	Row(3, TEXT("CLUBS BEATEN"), FString::FromInt(G->GetBossesBeaten()), CwCol::Tomato);
	Row(4, TEXT("TIPS LEFT"), FString::FromInt(Pl->Tips), CwCol::Mustard);
	if (UCramwichGameInstance* I = GI())
	{
		if (UCramwichSave* S = I->GetSave())
		{
			Row(5, TEXT("BEST TIME"), Cramwich::FormatTime(S->BestTime), CwCol::Cream);
		}
	}
	if (G->IsNewBest())
	{
		P.Text(TEXT("NEW BEST!"), SX + W * 0.5f, PY + 470.f, 40.f * (1.f + 0.06f * FMath::Sin(P.Now * 8.0)), CwCol::Mustard, 0.5f);
	}
	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		FItem B = Items[i];
		B.Pos.Y += (1.f - EaseOut((T - 0.6f) / 0.4f)) * 260.f;
		PaintMenuButton(P, B, B.Id == ECwItem::Again ? TEXT("TRY AGAIN") : TEXT("TITLE"), i == Sel, 30.f, true);
	}
}

// ---------------------------------------------------------------- settings / how to play

void SCramwichScreen::PaintSettings(FPainter& P) const
{
	UCramwichGameInstance* I = GI();
	UCramwichSave* S = I ? I->GetSave() : nullptr;
	if (!S)
	{
		return;
	}
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.55f));
	P.Frame(CX - 460.f, 150.f, 920.f, 770.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);
	P.Text(TEXT("SETTINGS"), CX, 190.f, 48.f, CwCol::Mustard, 0.5f);
	TArray<FItem> Items;
	BuildItems(Items);
	static const TCHAR* RetroNames[] = { TEXT("FULL RETRO"), TEXT("LITE"), TEXT("OFF") };
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		const bool bSel = i == Sel;
		if (It.Id == ECwItem::Back)
		{
			PaintMenuButton(P, It, TEXT("BACK"), bSel, 28.f, true);
			continue;
		}
		FString Label, Value;
		float Frac = -1.f;
		switch (It.Id)
		{
		case ECwItem::SetRetro: Label = TEXT("RETRO FILTER"); Value = RetroNames[FMath::Clamp(S->RetroMode, 0, 2)]; break;
		case ECwItem::SetPixels: Label = TEXT("PIXEL SIZE"); Value = S->PixelLines <= 180 ? TEXT("CHUNKY") : S->PixelLines <= 225 ? TEXT("BIG")
			: S->PixelLines <= 270 ? TEXT("CLASSIC") : S->PixelLines <= 360 ? TEXT("FINE") : TEXT("CRISP"); break;
		case ECwItem::SetSens: Label = TEXT("MOUSE SPEED"); Value = FString::Printf(TEXT("%.1f"), S->MouseSensitivity); Frac = (S->MouseSensitivity - 0.2f) / 2.8f; break;
		case ECwItem::SetMusic: Label = TEXT("MUSIC"); Value = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(S->MusicVolume * 100.f)); Frac = S->MusicVolume; break;
		case ECwItem::SetSfx: Label = TEXT("SOUND FX"); Value = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(S->SfxVolume * 100.f)); Frac = S->SfxVolume; break;
		case ECwItem::SetInvert: Label = TEXT("INVERT LOOK Y"); Value = S->bInvertY ? TEXT("ON") : TEXT("OFF"); break;
		default: break;
		}
		const float X = It.Pos.X, Y = It.Pos.Y, W = It.Size.X, H = It.Size.Y;
		P.Box(X, Y, W, H, bSel ? FLinearColor(0.24f, 0.15f, 0.08f, 0.95f) : FLinearColor(0.13f, 0.09f, 0.15f, 0.9f));
		if (bSel) P.Box(X, Y, 6.f, H, CwCol::Mustard);
		P.Text(Label, X + 30.f, Y + 18.f, 24.f, bSel ? CwCol::Cream : CwCol::Muted);
		const float VX = X + W - 300.f;
		P.Text(TEXT("◀"), VX, Y + 18.f, 24.f, bSel ? CwCol::Mustard : CwCol::Muted);
		P.Text(TEXT("▶"), X + W - 44.f, Y + 18.f, 24.f, bSel ? CwCol::Mustard : CwCol::Muted);
		if (Frac >= 0.f)
		{
			P.Bar(VX + 46.f, Y + 26.f, 130.f, 12.f, Frac, CwCol::Mustard);
			P.Text(Value, X + W - 62.f, Y + 18.f, 22.f, CwCol::Cream, 1.f);
		}
		else
		{
			P.Text(Value, VX + 120.f, Y + 18.f, 22.f, CwCol::Cream, 0.5f);
		}
	}
	P.Text(TEXT("◀ ▶  CHANGE    ENTER / CLICK  TOGGLE    ESC  BACK"), CX, 890.f, 16.f, CwCol::Muted, 0.5f);
}

void SCramwichScreen::PaintHowTo(FPainter& P) const
{
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f));
	const float X = CX - 760.f, Y = 90.f, W = 1520.f;
	P.Frame(X, Y, W, 900.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);
	P.Text(TEXT("HOW TO PLAY"), CX, Y + 30.f, 48.f, CwCol::Mustard, 0.5f);

	const float LX = X + 50.f;
	P.Text(TEXT("CONTROLS"), LX, Y + 120.f, 26.f, CwCol::Sky);
	const TCHAR* Keys[][2] = {
		{ TEXT("WASD / STICK"), TEXT("MOVE") },
		{ TEXT("MOUSE / STICK"), TEXT("LOOK AROUND") },
		{ TEXT("SPACE"), TEXT("JUMP (HOLD TO GLIDE)") },
		{ TEXT("SHIFT / RMB"), TEXT("SLIDE DASH") },
		{ TEXT("E"), TEXT("LUNCHBOX / DELI") },
		{ TEXT("ESC"), TEXT("PAUSE") },
	};
	for (int32 i = 0; i < 6; ++i)
	{
		P.Text(Keys[i][0], LX, Y + 168.f + i * 44.f, 20.f, CwCol::Mustard);
		P.Text(Keys[i][1], LX + 230.f, Y + 168.f + i * 44.f, 20.f, CwCol::Cream);
	}
	P.Text(TEXT("THE RUN"), LX, Y + 450.f, 26.f, CwCol::Sky);
	const TCHAR* Rules[] = {
		TEXT("YOUR TOOTHPICK THROWS ITSELF. JUST MOVE."),
		TEXT("CRUMBS = XP. LEVEL UP AND PICK A CARD."),
		TEXT("FILLINGS ARE WEAPONS. EACH ONE IS A LAYER."),
		TEXT("CONDIMENTS BOOST YOUR STATS."),
		TEXT("JELLO PADS LAUNCH YOU UP TO LUNCHBOXES."),
		TEXT("LUNCHBOXES GIVE RARE CARDS. THEY REFILL."),
		TEXT("SPEND BOTTLE CAPS AT THE DELI COUNTER."),
		TEXT("THE CLUB SANDWICH COMES EVERY 3 MINUTES."),
	};
	for (int32 i = 0; i < 8; ++i)
	{
		P.Text(Rules[i], LX, Y + 498.f + i * 40.f, 19.f, CwCol::Cream);
	}

	const float RX = X + 800.f;
	P.Text(TEXT("FILLINGS"), RX, Y + 120.f, 26.f, CwCol::Sky);
	const TCHAR* Fill[][3] = {
		{ TEXT("Lettuce"), TEXT("LETTUCE"), TEXT("LEAF BLADES SPIN AROUND YOU. HOLD JUMP TO GLIDE") },
		{ TEXT("Tomato"), TEXT("TOMATO"), TEXT("LOBBED SLICES SPLAT AND LEAVE STICKY PUDDLES") },
		{ TEXT("Cheese"), TEXT("CHEESE"), TEXT("A SHIELD THAT EATS ONE HIT, THEN RECHARGES") },
		{ TEXT("Pickle"), TEXT("PICKLE"), TEXT("CHIPS THAT FLY OUT AND BOOMERANG BACK") },
		{ TEXT("Ham"), TEXT("HAM"), TEXT("SLAM SHOCKWAVES. BIG FALLS SLAM HARDER") },
		{ TEXT("Butter"), TEXT("BUTTER"), TEXT("YOUR SLIDE HURTS AND YOU RUN FASTER") },
	};
	for (int32 i = 0; i < 6; ++i)
	{
		const float RY = Y + 170.f + i * 92.f;
		P.Box(RX - 4.f, RY - 4.f, 80.f, 80.f, FLinearColor(0.16f, 0.11f, 0.2f, 1.f));
		P.Image(IconBrush(Fill[i][0]), RX, RY, 72.f, 72.f);
		P.Text(Fill[i][1], RX + 96.f, RY + 4.f, 24.f, Cramwich::FillingInfo((EFilling)i).Color);
		P.Text(Fill[i][2], RX + 96.f, RY + 40.f, 16.f, CwCol::Cream);
	}
	P.Text(TEXT("ENEMIES: GHERKINS, PICKLES, SODA CANS, BURNT TOAST... AND THE CLUB"), RX, Y + 740.f, 16.f, CwCol::Muted);
	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		PaintMenuButton(P, Items[i], TEXT("GOT IT"), true, 28.f, true);
	}
}
