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
	const FLinearColor Soft(0.71f, 0.66f, 0.78f, 1.f);   // resting button and row labels
	const FLinearColor Edge(0.35f, 0.27f, 0.4f, 1.f);    // resting borders
	const FLinearColor Shadow(0.f, 0.f, 0.f, 0.55f);

	FLinearColor A(const FLinearColor& C, float Alpha) { return FLinearColor(C.R, C.G, C.B, C.A * Alpha); }
}

// Two faces on one scale. Crumb Pixel (display) sets titles, headings, buttons, names and numbers in capitals;
// Crumb Pixel Text sets descriptions, rules and hints in sentence case. One font pixel is Size/6 units, so sizes on
// multiples of 6 stay on whole pixels at 1080p.
namespace CwType
{
	constexpr float Hero = 48.f;   // screen titles
	constexpr float Menu = 30.f;   // title-screen buttons
	constexpr float Head = 24.f;   // section headings, panel buttons, names
	constexpr float Label = 18.f;  // small display labels and key caps
	constexpr float Body = 18.f;   // text face: descriptions
	constexpr float Lede = 24.f;   // text face: subtitles that sit on the 3D scene
}

// Panels whose hit boxes (BuildItems) and drawing have to agree.
namespace CwLay
{
	constexpr float TitleX = 112.f;
	constexpr float SetW = 960.f, SetH = 724.f, SetRowW = 860.f, SetRowH = 64.f, SetRowPitch = 76.f, SetRowsTop = 128.f, SetBackTop = 616.f;
	constexpr float SetY = (1080.f - SetH) * 0.5f;
	constexpr float HowH = 940.f;
	inline float HowW(float VW) { return FMath::Min(1720.f, VW - 80.f); }
	constexpr float HowY = (1080.f - HowH) * 0.5f;
	constexpr float BackW = 300.f, BtnH = 64.f;
}

// In-game HUD: every group sits on its own plate, sized to what it holds, a fixed margin from the screen edge.
namespace CwHud
{
	constexpr float M = 24.f;                         // screen edge to plate
	constexpr float Top = 30.f;                       // first plate row, under the XP bar
	constexpr float Gap = 12.f;                       // between stacked plates
	constexpr float Timer = 36.f;                     // the run clock
	constexpr float MapW = 300.f;
	constexpr float NoteW = 420.f;                    // widest side notice
	constexpr float BuildX = M + 3.f, BuildY = 1080.f - M - 77.f; // fillings row (PaintBuild adds a 3-unit border)
	const FLinearColor Fill(0.06f, 0.04f, 0.08f, 0.84f);
	// markers stay in the open middle of the screen, clear of every plate
	constexpr float SafeTop = 290.f, SafeBottom = 780.f;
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

	FSlateFontInfo Font(float Size, bool bOutline = true, bool bText = false) const
	{
		const int32 Outline = bOutline ? FMath::Max(1, FMath::RoundToInt(Size * S / (bText ? 14.f : 11.f))) : 0;
		return GI ? GI->Font(Size * S, Outline, bText) : FCoreStyle::GetDefaultFontStyle(bText ? "Regular" : "Bold", FMath::RoundToInt(Size * S));
	}

	FVector2D Measure(const FString& T, float Size, bool bOutline = true, bool bText = false) const
	{
		const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		return M->Measure(T, Font(Size, bOutline, bText)) / S;
	}

	/** Top of a line whose capitals are centred on CY (both faces share these metrics). */
	static float CapTop(float CY, float Size) { return CY - 0.75f * Size; }

	void Draw(const FString& T, float X, float Y, float Size, const FLinearColor& C, float AlignX, bool bShadow, bool bOutline, bool bText)
	{
		if (T.IsEmpty() || C.A <= 0.001f) return;
		FSlateFontInfo F = Font(Size, bOutline, bText);
		F.OutlineSettings.OutlineColor.A *= C.A; // fade the outline with the text, or a fading line turns to a dark smudge
		const FVector2D Sz = Measure(T, Size, bOutline, bText);
		const float X0 = X - Sz.X * AlignX;
		if (bShadow)
		{
			const float O = FMath::Max(bText ? 1.5f : 2.f, Size / 12.f);
			FSlateDrawElement::MakeText(Out, ++Layer, PG(X0 + O, Y + O, Sz.X, Sz.Y), T, F, ESlateDrawEffect::None, CwCol::A(CwCol::Shadow, C.A));
		}
		FSlateDrawElement::MakeText(Out, ++Layer, PG(X0, Y, Sz.X, Sz.Y), T, F, ESlateDrawEffect::None, C);
	}

	float FitSize(const FString& T, float Size, float MaxW, bool bOutline, bool bText) const
	{
		const float W = Measure(T, Size, bOutline, bText).X;
		return (MaxW > 0.f && W > MaxW) ? FMath::Max(8.f, Size * MaxW / W) : Size;
	}

	/** Display face. AlignX: 0 left, 0.5 centre, 1 right. Y is the top of the text. */
	void Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, float AlignX = 0.f, bool bShadow = true)
	{
		Draw(T, X, Y, Size, C, AlignX, bShadow, true, false);
	}

	/** Display text that shrinks to fit MaxW, keeping its capitals on the same centre line. */
	void TextFit(const FString& T, float X, float Y, float Size, float MaxW, const FLinearColor& C, float AlignX = 0.f, bool bShadow = true)
	{
		const float S2 = FitSize(T, Size, MaxW, true, false);
		Draw(T, X, Y + (Size - S2) * 0.75f, S2, C, AlignX, bShadow, true, false);
	}

	/** Text face, for descriptions. It gets an outline only where it sits straight on the 3D scene. */
	void Body(const FString& T, float X, float Y, float Size, const FLinearColor& C, float AlignX = 0.f, bool bOutline = false)
	{
		Draw(T, X, Y, Size, C, AlignX, true, bOutline, true);
	}

	void BodyFit(const FString& T, float X, float Y, float Size, float MaxW, const FLinearColor& C, float AlignX = 0.f, bool bOutline = false)
	{
		const float S2 = FitSize(T, Size, MaxW, bOutline, true);
		Draw(T, X, Y + (Size - S2) * 0.75f, S2, C, AlignX, true, bOutline, true);
	}

	/** Breaks copy into lines no wider than MaxW (text face by default; display face is measured with its outline). */
	TArray<FString> Wrap(const FString& T, float Size, float MaxW, bool bText = true) const
	{
		TArray<FString> Lines, Words;
		T.ParseIntoArrayWS(Words);
		FString Cur;
		for (const FString& Wd : Words)
		{
			const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
			if (!Cur.IsEmpty() && Measure(Try, Size, !bText, bText).X > MaxW)
			{
				Lines.Add(Cur);
				Cur = Wd;
			}
			else
			{
				Cur = Try;
			}
		}
		if (!Cur.IsEmpty()) Lines.Add(Cur);
		return Lines;
	}

	/** A wrapped text-face paragraph; returns the height it used. Steps the size down a little past MaxLines. */
	float Para(const FString& T, float X, float Y, float Size, float MaxW, const FLinearColor& C, float AlignX = 0.f, int32 MaxLines = 0, float Leading = 1.7f)
	{
		float S2 = Size;
		TArray<FString> Lines = Wrap(T, S2, MaxW);
		while (MaxLines > 0 && Lines.Num() > MaxLines && S2 > Size * 0.75f)
		{
			S2 -= 1.f;
			Lines = Wrap(T, S2, MaxW);
		}
		const float LH = S2 * Leading;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			BodyFit(Lines[i], X, Y + i * LH, S2, MaxW, C, AlignX);
		}
		return Lines.Num() * LH;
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
		const float X = CX - CwLay::SetRowW * 0.5f;
		const ECwItem Rows[] = { ECwItem::SetRetro, ECwItem::SetPixels, ECwItem::SetSens, ECwItem::SetMusic, ECwItem::SetSfx, ECwItem::SetInvert };
		for (int32 i = 0; i < 6; ++i)
		{
			Add(Rows[i], X, CwLay::SetY + CwLay::SetRowsTop + i * CwLay::SetRowPitch, CwLay::SetRowW, CwLay::SetRowH, true);
		}
		Add(ECwItem::Back, CX - CwLay::BackW * 0.5f, CwLay::SetY + CwLay::SetBackTop, CwLay::BackW, CwLay::BtnH);
		return;
	}
	if (Panel == ECwPanel::HowTo)
	{
		Add(ECwItem::Back, CX - CwLay::BackW * 0.5f, CwLay::HowY + CwLay::HowH - 100.f, CwLay::BackW, CwLay::BtnH);
		return;
	}
	switch (G->GetState())
	{
	case ECramwichState::Title:
	{
		const ECwItem Ids[] = { ECwItem::Play, ECwItem::HowTo, ECwItem::Settings, ECwItem::Quit };
		for (int32 i = 0; i < 4; ++i)
		{
			Add(Ids[i], CwLay::TitleX, 470.f + i * 88.f, 520.f, 72.f);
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
		Add(ECwItem::Reroll, CX - 400.f, 860.f, 380.f, CwLay::BtnH);
		Add(ECwItem::Skip, CX + 20.f, 860.f, 380.f, CwLay::BtnH);
		break;
	}
	case ECramwichState::Shop:
	{
		const float X0 = CX - 615.f;
		for (int32 i = 0; i < FMath::Min(6, G->GetShopItems().Num()); ++i)
		{
			Add((ECwItem)((int32)ECwItem::Shop0 + i), X0 + (i % 3) * 420.f, 330.f + (i / 3) * 270.f, 390.f, 245.f);
		}
		Add(ECwItem::Leave, CX - CwLay::BackW * 0.5f, 880.f, CwLay::BackW, CwLay::BtnH);
		break;
	}
	case ECramwichState::Paused:
	{
		const ECwItem Ids[] = { ECwItem::Resume, ECwItem::Settings, ECwItem::Restart, ECwItem::Title };
		for (int32 i = 0; i < 4; ++i)
		{
			Add(Ids[i], CX - 640.f, 380.f + i * 84.f, 460.f, CwLay::BtnH);
		}
		break;
	}
	case ECramwichState::GameOver:
		if (G->GetDeathTime() >= 0.f)
		{
			Add(ECwItem::Again, CX - 420.f, 900.f, 400.f, CwLay::BtnH);
			Add(ECwItem::Title, CX + 20.f, 900.f, 400.f, CwLay::BtnH);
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
			const bool bLeft = V.X < I.Pos.X + I.Size.X - 218.f; // left half of the value control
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

void SCramwichScreen::PaintMenuButton(FPainter& P, const FItem& It, const FString& Label, bool bSel, float FontSize) const
{
	const float X = It.Pos.X, Y = It.Pos.Y, W = It.Size.X, H = It.Size.Y;
	const float Bob = bSel ? FMath::Sin(P.Now * 8.0) * 2.f : 0.f;
	const float CY = Y + Bob + H * 0.5f;
	// The label is centred. The selection arrow gets a gutter of its own on both sides, so the label keeps equal
	// padding left and right and the two never touch.
	const float Pad = 18.f;
	const float Gutter = Pad + P.Measure(TEXT("▶"), FontSize).X + 12.f;
	if (bSel)
	{
		P.Frame(X, Y + Bob, W, H, CwCol::Mustard, FLinearColor(0.22f, 0.13f, 0.08f, 0.96f), 4.f);
		const float Nudge = 3.f * (0.5f + 0.5f * FMath::Sin(P.Now * 10.0));
		P.Text(TEXT("▶"), X + Pad + Nudge, FPainter::CapTop(CY, FontSize), FontSize, CwCol::Mustard);
	}
	else
	{
		P.Frame(X, Y, W, H, CwCol::Edge, CwCol::Panel, 4.f);
	}
	P.TextFit(Label, X + W * 0.5f, FPainter::CapTop(CY, FontSize), FontSize, W - 2.f * Gutter, bSel ? CwCol::Cream : CwCol::Soft, 0.5f);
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
		P.Body(TEXT("A sandwich survivor  ·  Fridge edition"), CwLay::TitleX + 4.f, 92.f + LH + 14.f, CwType::Lede,
			CwCol::A(CwCol::Cream, FMath::Clamp(T * 2.f - 0.4f, 0.f, 1.f)), 0.f, true);

		TArray<FItem> Items;
		BuildItems(Items);
		const TCHAR* Labels[] = { TEXT("PLAY"), TEXT("HOW TO PLAY"), TEXT("SETTINGS"), TEXT("QUIT") };
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			FItem It = Items[i];
			const float D = EaseOut((T - 0.3f - i * 0.07f) / 0.35f);
			It.Pos.X -= (1.f - D) * 600.f;
			PaintMenuButton(P, It, Labels[i], i == Sel, CwType::Menu);
		}
	}
	const float FootCY = 1045.f;
	if (UCramwichGameInstance* I = GI())
	{
		if (UCramwichSave* S = I->GetSave(); S && S->Runs > 0)
		{
			P.Text(FString::Printf(TEXT("BEST RUN  %s   •   LV %d   •   %d KILLS"), *Cramwich::FormatTime(S->BestTime), S->BestLevel, S->BestKills),
				CwLay::TitleX, FPainter::CapTop(FootCY, CwType::Label), CwType::Label, CwCol::Cream);
		}
	}
	if (const int32 Pending = G->GetPendingCompiles(); Pending > 0)
	{
		// first launch from the editor build: materials look flat until this reaches zero
		P.Text(FString::Printf(TEXT("PREPARING ASSETS  %d"), Pending), P.VW - 40.f, FPainter::CapTop(980.f, CwType::Label), CwType::Label,
			CwCol::A(CwCol::Mustard, 0.6f + 0.4f * FMath::Sin(P.Now * 5.0)), 1.f);
	}
	P.Body(TEXT("Prototype 0.2"), P.VW - 40.f, FPainter::CapTop(FootCY, CwType::Body), CwType::Body, CwCol::Muted, 1.f);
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

	// damage numbers: small, so a crowd of them doesn't bury the fight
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
			const float Pop = T < 0.12f ? 1.f + (0.12f - T) * 3.f : 1.f;
			const float Alpha = T < 0.55f ? 1.f : FMath::Max(0.f, 1.f - (T - 0.55f) / 0.35f);
			const float Size = (D.bPlayer || D.bCrit || D.Value >= 40.f ? CwType::Head : CwType::Label) * Pop;
			const FLinearColor Col = D.bPlayer ? CwCol::Tomato : (D.bCrit ? CwCol::Mustard : CwCol::Cream);
			const FString Txt = D.bPlayer ? FString::Printf(TEXT("-%d"), FMath::RoundToInt(D.Value))
				: (D.bCrit ? FString::Printf(TEXT("%d!"), FMath::RoundToInt(D.Value)) : FString::FromInt(FMath::Max(1, FMath::RoundToInt(D.Value))));
			P.Text(Txt, V.X + D.Drift.X * T, V.Y - 60.f * T - 16.f, Size, CwCol::A(Col, Alpha), 0.5f, false);
		}
	}

	// XP bar across the very top
	const float XPFrac = Pl->XP / FMath::Max(1.f, Pl->XPToNext);
	P.Box(0, 0, VW_, 16.f, CwCol::Ink);
	P.Box(0, 2, VW_ * XPFrac, 11.f, CwCol::Sky);
	P.Box(0, 2, VW_ * XPFrac, 3.f, FLinearColor(1, 1, 1, 0.35f));

	// ---- health plate, top left: HP bar on one row; level, cheese charges and slide on the next
	const float PX = CwHud::M, PY = CwHud::Top, PH = 112.f, In = 22.f;
	const FString LvTxt = FString::Printf(TEXT("LV %d"), Pl->Level);
	const float LvW = P.Measure(LvTxt, CwType::Head).X;
	const float SlideW = P.Measure(TEXT("SLIDE"), CwType::Label).X;
	const int32 Shields = Pl->GetShieldMax();
	const float ShieldsW = Shields > 0 ? Shields * 40.f + 8.f : 0.f;
	const float PW = FMath::Max(440.f, In + LvW + 20.f + ShieldsW + SlideW + 12.f + 80.f + In);
	P.Frame(PX, PY, PW, PH, CwCol::Edge, CwHud::Fill, 3.f);
	const float InL = PX + In, InR = PX + PW - In;
	const float R1 = PY + 38.f;
	P.Text(TEXT("♥"), InL + 12.f, FPainter::CapTop(R1, CwType::Head), CwType::Head, CwCol::Tomato, 0.5f);
	const float HBX = InL + 40.f, HBW = InR - HBX, HBH = 30.f;
	P.Bar(HBX, R1 - HBH * 0.5f, HBW, HBH, HPFrac, HPFrac < 0.3f ? FLinearColor(1.f, 0.2f, 0.15f) : FLinearColor(0.9f, 0.22f, 0.25f));
	P.Text(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Pl->HP), FMath::RoundToInt(Pl->Stats.MaxHP)),
		HBX + HBW * 0.5f, FPainter::CapTop(R1, CwType::Label), CwType::Label, CwCol::Cream, 0.5f);
	const float R2 = PY + 80.f;
	P.Text(LvTxt, InL, FPainter::CapTop(R2, CwType::Head), CwType::Head, CwCol::Sky);
	float SX = InL + LvW + 20.f;
	for (int32 i = 0; i < Shields; ++i)
	{
		const bool bFull = Pl->GetShieldCharges() >= i + 1;
		P.Image(IconBrush(TEXT("Cheese")), SX, R2 - 16.f, 32.f, 32.f, bFull ? FLinearColor::White : FLinearColor(0.3f, 0.3f, 0.3f, 0.7f));
		if (!bFull && Pl->GetShieldCharges() > i)
		{
			P.Bar(SX + 2.f, R2 + 18.f, 28.f, 3.f, Pl->GetShieldRechargeFrac(), CwCol::Mustard);
		}
		SX += 40.f;
	}
	SX += Shields > 0 ? 8.f : 0.f;
	const float DashF = 1.f - Pl->GetDashCooldownFrac();
	P.Text(TEXT("SLIDE"), SX, FPainter::CapTop(R2, CwType::Label), CwType::Label, DashF >= 1.f ? CwCol::Cream : CwCol::Muted);
	const float SBX = SX + SlideW + 12.f;
	P.Bar(SBX, R2 - 5.f, FMath::Max(40.f, InR - SBX), 10.f, DashF, DashF >= 1.f ? CwCol::Lettuce : FLinearColor(0.5f, 0.5f, 0.55f));
	if (Pl->IsGliding())
	{
		const float GW = P.Measure(TEXT("GLIDING"), CwType::Label).X + 2.f * In;
		const float GY = PY + PH + CwHud::Gap;
		P.Frame(PX, GY, GW, 44.f, CwCol::Edge, CwHud::Fill, 3.f);
		P.Text(TEXT("GLIDING"), PX + GW * 0.5f, FPainter::CapTop(GY + 22.f, CwType::Label), CwType::Label, CwCol::Lettuce, 0.5f);
	}

	// ---- minimap, top right
	const FVector2D ArenaSize = G->GetArenaMax() - G->GetArenaMin();
	const float MW = CwHud::MapW, MH = MW * ArenaSize.Y / FMath::Max(1.f, ArenaSize.X);
	PaintMinimap(P, VW_ - CwHud::M - 10.f - MW, CwHud::Top + 10.f, MW, MH);
	const float MapBottom = CwHud::Top + MH + 20.f;
	// what's left between the two corner plates, for anything centred
	const float Side = FMath::Max(PX + PW, CwHud::M + MW + 20.f) + 24.f;
	const float MidW = FMath::Max(240.f, VW_ - 2.f * Side);

	const bool bPlaying = G->GetState() == ECramwichState::Playing;
	if (bPlaying)
	{
		// ---- run clock, top centre, with kills and wave under it
		const float RT = G->GetRunTime();
		const FString TimeTxt = Cramwich::FormatTime(RT);
		const FString KillTxt = FString::Printf(TEXT("KILLS %d  ·  WAVE %d"), C ? C->Kills : 0, G->GetWave());
		const float TW = FMath::Max(P.Measure(TimeTxt, CwHud::Timer).X, P.Measure(KillTxt, CwType::Label).X) + 2.f * 28.f;
		const float TH = 108.f;
		P.Frame(VW_ * 0.5f - TW * 0.5f, CwHud::Top, TW, TH, CwCol::Edge, CwHud::Fill, 3.f);
		P.Text(TimeTxt, VW_ * 0.5f, FPainter::CapTop(CwHud::Top + 42.f, CwHud::Timer), CwHud::Timer, CwCol::Cream, 0.5f);
		P.Text(KillTxt, VW_ * 0.5f, FPainter::CapTop(CwHud::Top + 84.f, CwType::Label), CwType::Label, CwCol::Soft, 0.5f);
		float Below = CwHud::Top + TH + CwHud::Gap;

		const float ToBoss = 180.f - FMath::Fmod(RT, 180.f);
		ACramwichEnemy* Boss = G->GetBoss();
		if (Boss && Boss->IsAlive())
		{
			// ---- boss plate: portrait, name, health
			const float BW = FMath::Min(760.f, MidW);
			const float BX = VW_ * 0.5f - BW * 0.5f, BH = 80.f;
			P.Frame(BX, Below, BW, BH, CwCol::Tomato * FLinearColor(0.6f, 0.6f, 0.6f, 1.f), CwHud::Fill, 3.f);
			P.Image(IconBrush(TEXT("ClubSandwich")), BX + 18.f, Below + BH * 0.5f - 24.f, 48.f, 48.f);
			const float NX = BX + 80.f, NW = BW - 80.f - In;
			P.TextFit(Boss->DisplayName, NX, FPainter::CapTop(Below + 28.f, CwType::Head), CwType::Head, NW, CwCol::Tomato);
			P.Bar(NX, Below + 48.f, NW, 16.f, Boss->HP / FMath::Max(1.f, Boss->MaxHP), FLinearColor(0.85f, 0.15f, 0.12f));
			Below += BH + CwHud::Gap;
		}
		else if (ToBoss < 20.f)
		{
			P.Text(FString::Printf(TEXT("THE CLUB IN %d"), FMath::CeilToInt(ToBoss)), VW_ * 0.5f, FPainter::CapTop(Below + 22.f, CwType::Head), CwType::Head,
				CwCol::A(CwCol::Tomato, 0.6f + 0.4f * FMath::Sin(P.Now * 8.0)), 0.5f);
		}

		// ---- notices: big ones across the middle, small ones stacked under the minimap
		const float BigW = FMath::Min(MidW, VW_ - 2.f * (CwHud::M + CwHud::NoteW + 24.f));
		float NoteY = MapBottom + CwHud::Gap;
		for (const FCwNotice& N : G->GetNotices())
		{
			const float A = N.Age < N.Life - 0.4f ? 1.f : FMath::Max(0.f, (N.Life - N.Age) / 0.4f);
			if (N.bBig)
			{
				const float CY = 312.f;
				const float Fit = P.FitSize(N.Text, CwType::Hero, BigW, true, false);
				const float Size = Fit * (0.6f + 0.4f * EaseBack(N.Age / 0.35f));
				P.Text(N.Text, VW_ * 0.5f, FPainter::CapTop(CY, Size), Size, CwCol::A(N.Color, A), 0.5f);
				if (!N.Sub.IsEmpty())
				{
					// a fixed line under the full-size headline, on a dark plate so the thin face reads over bright scenery
					const float SubCY = CY + CwType::Hero * 0.6f + 40.f;
					const float SubSize = P.FitSize(N.Sub, CwType::Lede, BigW - 48.f, false, true);
					const float SubW = P.Measure(N.Sub, SubSize, false, true).X;
					P.Box(VW_ * 0.5f - SubW * 0.5f - 24.f, SubCY - 24.f, SubW + 48.f, 48.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.7f * A));
					P.Body(N.Sub, VW_ * 0.5f, FPainter::CapTop(SubCY, SubSize), SubSize, CwCol::A(CwCol::Cream, A), 0.5f);
				}
			}
			else
			{
				const float NH = N.Sub.IsEmpty() ? 44.f : 76.f;
				if (NoteY + NH > CwHud::SafeBottom)
				{
					continue; // never down into the build and tips
				}
				const float TxtW = FMath::Max(P.Measure(N.Text, CwType::Label).X, N.Sub.IsEmpty() ? 0.f : P.Measure(N.Sub, CwType::Body, false, true).X);
				const float NW = FMath::Min(CwHud::NoteW, TxtW + 2.f * In);
				const float NX = VW_ - CwHud::M - NW + (1.f - EaseOut(N.Age / 0.25f)) * (NW + CwHud::M + 20.f);
				P.Frame(NX, NoteY, NW, NH, CwCol::Edge, CwCol::A(CwHud::Fill, A), 3.f);
				P.TextFit(N.Text, NX + In, FPainter::CapTop(NoteY + 22.f, CwType::Label), CwType::Label, NW - 2.f * In, CwCol::A(N.Color, A));
				if (!N.Sub.IsEmpty())
				{
					P.BodyFit(N.Sub, NX + In, FPainter::CapTop(NoteY + 52.f, CwType::Body), CwType::Body, NW - 2.f * In, CwCol::A(CwCol::Cream, A * 0.9f));
				}
				NoteY += NH + CwHud::Gap * 0.5f;
			}
		}
	}

	// ---- build, bottom left: toothpick + fillings, condiments above
	PaintBuild(P, CwHud::BuildX, CwHud::BuildY, false);

	// ---- tips and rerolls, bottom right, on one plate
	{
		const FString TipTxt = FString::FromInt(Pl->Tips);
		const FString RrTxt = FString::Printf(TEXT("REROLLS %d"), Pl->Rerolls);
		const float TipW = P.Measure(TipTxt, CwType::Menu).X, RrW = P.Measure(RrTxt, CwType::Label).X;
		const float W = In + 44.f + 12.f + TipW + 26.f + RrW + In, H = 68.f;
		const float X0 = VW_ - CwHud::M - W, Y0 = 1080.f - CwHud::M - H, CY = Y0 + H * 0.5f;
		P.Frame(X0, Y0, W, H, CwCol::Edge, CwHud::Fill, 3.f);
		P.Image(IconBrush(TEXT("TipCoin")), X0 + In, CY - 22.f, 44.f, 44.f);
		const float TX = X0 + In + 44.f + 12.f;
		P.Text(TipTxt, TX, FPainter::CapTop(CY, CwType::Menu), CwType::Menu, CwCol::Mustard);
		P.Box(TX + TipW + 12.f, CY - 14.f, 2.f, 28.f, CwCol::Edge);
		P.Text(RrTxt, X0 + W - In, FPainter::CapTop(CY, CwType::Label), CwType::Label, CwCol::Soft, 1.f);
	}

	// ---- interaction prompt, above the build row
	const FString Prompt = G->GetPrompt();
	if (!Prompt.IsEmpty() && bPlaying)
	{
		const float W = P.Measure(Prompt, CwType::Head).X + 2.f * 28.f, H = 56.f;
		const float Y = 1080.f - 250.f + FMath::Sin(P.Now * 5.0) * 3.f;
		P.Frame(VW_ * 0.5f - W * 0.5f, Y, W, H, CwCol::Mustard, FLinearColor(0.1f, 0.06f, 0.08f, 0.9f), 3.f);
		P.Text(Prompt, VW_ * 0.5f, FPainter::CapTop(Y + H * 0.5f, CwType::Head), CwType::Head, CwCol::Cream, 0.5f);
	}
}

void SCramwichScreen::PaintBuild(FPainter& P, float X, float Y, bool bLarge) const
{
	ACramwichCharacter* Pl = Player();
	if (!Pl)
	{
		return;
	}
	auto Pips = [&](float PX, float PY, float W, float H, int32 Level, int32 MaxLevel, const FLinearColor& Col)
	{
		const float PW = W / FMath::Max(1, MaxLevel);
		for (int32 i = 0; i < MaxLevel; ++i)
		{
			P.Box(PX + i * PW, PY, PW - 2.f, H, i < Level ? Col : FLinearColor(0.25f, 0.22f, 0.28f));
		}
	};
	const float Sz = bLarge ? 76.f : 64.f;
	const float Gap = bLarge ? 14.f : 10.f;
	float CX = X;
	auto Slot = [&](const FString& Icon, int32 Level, int32 MaxLevel, const FLinearColor& Col)
	{
		P.Box(CX - 3.f, Y - 3.f, Sz + 6.f, Sz + 16.f, CwCol::Ink);
		P.Box(CX, Y, Sz, Sz + 10.f, FLinearColor(0.14f, 0.1f, 0.17f, 0.9f));
		P.Image(IconBrush(Icon), CX + 4.f, Y + 2.f, Sz - 8.f, Sz - 8.f);
		Pips(CX + 4.f, Y + Sz - 2.f, Sz - 8.f, 7.f, Level, MaxLevel, Col);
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
	// condiments: smaller tiles above, level as pips like the fillings, seven to a row
	const float KS = bLarge ? 48.f : 42.f;
	const float KPitch = KS + 8.f;
	int32 K = 0;
	for (int32 Cd = 0; Cd < (int32)ECondiment::MAX; ++Cd)
	{
		const int32 L = Pl->CondimentLevel[Cd];
		if (L <= 0)
		{
			continue;
		}
		const FUpgradeInfo& Info = Cramwich::CondimentInfo((ECondiment)Cd);
		const float KX = X + (K % 7) * KPitch;
		const float KY = Y - 15.f - (KS + 10.f) - (K / 7) * (KS + 20.f);
		P.Box(KX - 2.f, KY - 2.f, KS + 4.f, KS + 12.f, CwCol::Ink);
		P.Box(KX, KY, KS, KS + 8.f, FLinearColor(0.14f, 0.1f, 0.17f, 0.85f));
		P.Image(IconBrush(Info.Icon), KX + 3.f, KY + 1.f, KS - 6.f, KS - 6.f);
		Pips(KX + 3.f, KY + KS - 2.f, KS - 6.f, 5.f, L, Info.MaxLevel, Info.Color);
		++K;
	}
}

void SCramwichScreen::PaintMinimap(FPainter& P, float X, float Y, float W, float H) const
{
	ACramwichGameMode* G = GM();
	ACramwichCharacter* Pl = Player();
	P.Frame(X - 10.f, Y - 10.f, W + 20.f, H + 20.f, FLinearColor(0.35f, 0.27f, 0.4f), FLinearColor(0.05f, 0.04f, 0.07f, 0.9f), 3.f);
	const FVector2D AMin = G->GetArenaMin(), ASize = G->GetArenaMax() - G->GetArenaMin();
	P.Image(TexBrush(TEXT("/Game/Cramwich/UI/T_Minimap.T_Minimap"), ASize / 20.f), X, Y, W, H, FLinearColor(1, 1, 1, 0.92f));
	// the map is a top-down render of exactly the floor (5 px per metre), +X right and +Y down
	auto ToMap = [&](const FVector& L) { return FVector2D(X + (L.X - AMin.X) / ASize.X * W, Y + (L.Y - AMin.Y) / ASize.Y * H); };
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
		if (!LB.IsValid() || LB->IsGone()) continue;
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
		// on screen it floats over the thing; it hides rather than sit on a HUD plate
		const bool bOn = Project(World, V, bBehind) && V.X > 60.f && V.X < P.VW - 60.f && V.Y > CwHud::SafeTop + 60.f && V.Y < CwHud::SafeBottom;
		if (bOn)
		{
			const float Bob = FMath::Sin(P.Now * 4.0) * 5.f;
			P.Image(IconBrush(Icon), V.X - 20.f, V.Y - 62.f + Bob, 40.f, 40.f);
			P.Text(FString::Printf(TEXT("%dM"), FMath::RoundToInt(Dist)), V.X, FPainter::CapTop(V.Y - 8.f + Bob, CwType::Label), CwType::Label, Col, 0.5f);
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
			const FVector2D Ctr(P.VW * 0.5f, (CwHud::SafeTop + CwHud::SafeBottom) * 0.5f);
			const float RX = P.VW * 0.5f - 70.f, RY = (CwHud::SafeBottom - CwHud::SafeTop) * 0.5f - 30.f;
			const float K = FMath::Min(RX / FMath::Max(0.001f, FMath::Abs(D.X)), RY / FMath::Max(0.001f, FMath::Abs(D.Y)));
			const FVector2D E = Ctr + D * K;
			P.Image(IconBrush(Icon), E.X - 18.f, E.Y - 24.f, 36.f, 36.f, FLinearColor(1, 1, 1, 0.85f));
			P.Text(FString::Printf(TEXT("%dM"), FMath::RoundToInt(Dist)), E.X, FPainter::CapTop(E.Y + 28.f, CwType::Label), CwType::Label, CwCol::A(Col, 0.85f), 0.5f);
		}
	};
	// every closed lunchbox in view gets a marker; only the two nearest get an arrow on the screen edge
	TArray<ACramwichLunchbox*> Ready;
	for (const TWeakObjectPtr<ACramwichLunchbox>& LB : G->GetLunchboxes())
	{
		if (LB.IsValid() && LB->IsReady())
		{
			Ready.Add(LB.Get());
		}
	}
	const FVector PL = Pl->GetActorLocation();
	Ready.Sort([&](const ACramwichLunchbox& A, const ACramwichLunchbox& B) { return FVector::DistSquared(A.GetActorLocation(), PL) < FVector::DistSquared(B.GetActorLocation(), PL); });
	for (int32 i = 0; i < Ready.Num(); ++i)
	{
		Marker(Ready[i]->GetActorLocation() + FVector(0, 0, 170.f), TEXT("Lunchbox"), CwCol::Mustard, i < 2);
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
	P.Text(bBox ? TEXT("LUNCHBOX!") : TEXT("LEVEL UP!"), P.VW * 0.5f, 56.f, 60.f + 12.f * HeadPop, bBox ? CwCol::Mustard : CwCol::Sky, 0.5f);
	P.Body(bBox ? TEXT("Something good was packed for you.") : TEXT("Pick a topping for your sandwich."), P.VW * 0.5f, 178.f, CwType::Lede,
		CwCol::Cream, 0.5f, true);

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
			const float MX = X + W * 0.5f;
			const FLinearColor RC = Cramwich::RarityColor(O.Rarity);
			if (bSelected)
			{
				P.Box(X - 10.f, Y - 10.f, W + 20.f, H + 20.f, CwCol::A(RC, 0.25f + 0.1f * FMath::Sin(P.Now * 6.0)));
			}
			P.Frame(X, Y, W, H, RC, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), bSelected ? 6.f : 4.f);
			// rarity band
			P.Box(X + 12.f, Y + 12.f, W - 24.f, 40.f, CwCol::A(RC, 0.9f));
			P.Text(Cramwich::RarityName(O.Rarity), MX, FPainter::CapTop(Y + 32.f, CwType::Label), CwType::Label, CwCol::Ink, 0.5f, false);
			// icon on a little plate
			const float IS = 132.f;
			P.Box(MX - IS * 0.5f - 10.f, Y + 72.f, IS + 20.f, IS + 20.f, FLinearColor(0.16f, 0.11f, 0.2f, 1.f));
			P.Image(IconBrush(Cramwich::OfferIcon(O)), MX - IS * 0.5f, Y + 82.f + (bSelected ? FMath::Sin(P.Now * 5.0) * 4.f : 0.f), IS, IS);
			// name, level and kind: display face; what it does: text face
			P.TextFit(Cramwich::OfferName(O), MX, FPainter::CapTop(Y + 256.f, 30.f), 30.f, W - 56.f, CwCol::Cream, 0.5f);
			const FString Lv = O.CurrentLevel == 0 ? TEXT("NEW!") : FString::Printf(TEXT("LV %d  ▶  %d"), O.CurrentLevel, O.CurrentLevel + 1);
			P.Text(Lv, MX, FPainter::CapTop(Y + 296.f, CwType::Label), CwType::Label, O.CurrentLevel == 0 ? CwCol::Lettuce : CwCol::Mustard, 0.5f);
			const TCHAR* Kind = O.Kind == EUpgradeKind::Condiment ? TEXT("Condiment") : (O.Kind == EUpgradeKind::Filling ? TEXT("Filling") : TEXT("Weapon"));
			P.Body(Kind, MX, FPainter::CapTop(Y + 326.f, CwType::Body), CwType::Body, CwCol::Muted, 0.5f);
			P.Box(X + 40.f, Y + 348.f, W - 80.f, 2.f, CwCol::A(CwCol::Edge, 0.9f));
			float DY = Y + 364.f;
			for (const FString& Line : Cramwich::DescribeOffer(O))
			{
				if (DY > Y + H - 84.f) break;
				const bool bLayer = Line.Contains(TEXT("layer"));
				DY += P.Para(Line, MX, DY, CwType::Body, W - 56.f, bLayer ? CwCol::Lettuce : CwCol::Cream, 0.5f, 3, 1.6f) + 4.f;
			}
			P.Text(FString::Printf(TEXT("[%d]"), Idx + 1), MX, FPainter::CapTop(Y + H - 34.f, CwType::Label), CwType::Label,
				bSelected ? CwCol::Mustard : CwCol::Muted, 0.5f);
		}
		else
		{
			const bool bReroll = It.Id == ECwItem::Reroll;
			FItem B = It;
			B.Pos.Y += (1.f - EaseOut((T - 0.3f) / 0.3f)) * 200.f;
			PaintMenuButton(P, B, bReroll ? FString::Printf(TEXT("REROLL (%d)"), Pl ? Pl->Rerolls : 0) : FString(TEXT("SKIP")), bSelected, CwType::Head);
			P.Body(bReroll ? TEXT("New cards  [R]") : TEXT("Heal 15%, +3 tips  [X]"), B.Pos.X + B.Size.X * 0.5f, B.Pos.Y + B.Size.Y + 14.f,
				CwType::Body, CwCol::Muted, 0.5f, true);
		}
	}
	PaintBuild(P, CwHud::BuildX, CwHud::BuildY, false);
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
	P.Text(TEXT("DELI COUNTER"), CX - 520.f, FPainter::CapTop(PY + 98.f, CwType::Hero), CwType::Hero, CwCol::Mustard);
	P.Body(TEXT("\"Squeak! Fresh stock. Bottle caps only.\""), CX - 520.f, FPainter::CapTop(PY + 146.f, CwType::Body), CwType::Body, CwCol::Cream);
	P.Image(IconBrush(TEXT("TipCoin")), CX + 520.f, PY + 80.f, 64.f, 64.f);
	P.Text(FString::FromInt(Pl ? Pl->Tips : 0), CX + 504.f, FPainter::CapTop(PY + 112.f, CwType::Hero), CwType::Hero, CwCol::Mustard, 1.f);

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
			PaintMenuButton(P, B, TEXT("LEAVE"), bSelected, CwType::Head);
			continue;
		}
		const int32 Idx = (int32)It.Id - (int32)ECwItem::Shop0;
		if (!Shop.IsValidIndex(Idx)) continue;
		const FCwShopItem& S = Shop[Idx];
		const bool bAfford = Pl && Pl->Tips >= S.Price;
		const float X = It.Pos.X, Y = It.Pos.Y + (1.f - In) * 300.f + (bSelected ? -6.f : 0.f), W = It.Size.X, H = It.Size.Y;
		P.Frame(X, Y, W, H, bSelected ? CwCol::Mustard : CwCol::Edge, FLinearColor(0.13f, 0.09f, 0.15f, 0.98f), bSelected ? 5.f : 4.f);
		P.Image(IconBrush(S.Icon), X + 20.f, Y + 20.f, 72.f, 72.f, bAfford ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f, 1.f));
		const float NameW = W - 108.f - 22.f;
		TArray<FString> NameLines = P.Wrap(S.Name, CwType::Head, NameW, false);
		if (NameLines.Num() > 2) NameLines = { S.Name };
		const float NamePitch = 32.f;
		for (int32 L = 0; L < NameLines.Num(); ++L)
		{
			const float NCY = Y + 56.f + (L - (NameLines.Num() - 1) * 0.5f) * NamePitch;
			P.TextFit(NameLines[L], X + 108.f, FPainter::CapTop(NCY, CwType::Head), CwType::Head, NameW, CwCol::Cream);
		}
		if (S.Bought > 0)
		{
			P.Text(FString::Printf(TEXT("×%d"), S.Bought), X + 98.f, FPainter::CapTop(Y + 86.f, CwType::Label), CwType::Label, CwCol::Lettuce, 1.f);
		}
		P.Para(S.Desc, X + 22.f, Y + 108.f, CwType::Body, W - 44.f, CwCol::Cream, 0.f, 2, 1.6f);
		const float PriceCY = Y + H - 44.f;
		P.Box(X + 18.f, Y + H - 68.f, W - 36.f, 48.f, bAfford ? FLinearColor(0.25f, 0.18f, 0.05f, 1.f) : FLinearColor(0.15f, 0.12f, 0.15f, 1.f));
		P.Image(IconBrush(TEXT("TipCoin")), X + 28.f, PriceCY - 18.f, 36.f, 36.f);
		P.Text(FString::FromInt(S.Price), X + 74.f, FPainter::CapTop(PriceCY, CwType::Head), CwType::Head, bAfford ? CwCol::Mustard : CwCol::Tomato);
		P.Text(bAfford ? TEXT("BUY") : TEXT("NEED MORE"), X + W - 34.f, FPainter::CapTop(PriceCY, CwType::Label), CwType::Label,
			bAfford ? CwCol::Cream : CwCol::Muted, 1.f);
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
	P.Text(TEXT("PAUSED"), CX, 180.f, 72.f, CwCol::Cream, 0.5f);
	TArray<FItem> Items;
	BuildItems(Items);
	const TCHAR* Labels[] = { TEXT("RESUME"), TEXT("SETTINGS"), TEXT("RESTART RUN"), TEXT("QUIT TO TITLE") };
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		PaintMenuButton(P, Items[i], Labels[i], i == Sel, CwType::Head);
	}
	// this run so far
	const float X = CX - 120.f, Y = 360.f, W = 760.f;
	P.Frame(X, Y, W, 520.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.95f), 4.f);
	P.Text(TEXT("THIS RUN"), X + 30.f, FPainter::CapTop(Y + 46.f, CwType::Head), CwType::Head, CwCol::Mustard);
	if (Pl && G->Combat)
	{
		P.TextFit(FString::Printf(TEXT("%s   •   LV %d   •   %d KILLS   •   %d LAYERS"), *Cramwich::FormatTime(G->GetRunTime()), Pl->Level,
			G->Combat->Kills, Pl->NumLayers()), X + 30.f, FPainter::CapTop(Y + 90.f, CwType::Label), CwType::Label, W - 60.f, CwCol::Cream);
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
		P.Text(TEXT("DAMAGE DEALT"), X + 30.f, FPainter::CapTop(Y + 136.f, CwType::Label), CwType::Label, CwCol::Muted);
		for (int32 i = 0; i < FMath::Min(6, Rows.Num()); ++i)
		{
			const float RY = Y + 160.f + i * 52.f;
			P.Image(IconBrush(Rows[i].Icon), X + 30.f, RY, 42.f, 42.f);
			P.Text(Rows[i].Name, X + 86.f, RY + 2.f, 18.f, CwCol::Cream);
			P.Bar(X + 86.f, RY + 33.f, 470.f, 9.f, Rows[i].Dmg / Max, CwCol::Mustard);
			P.Text(FString::FromInt(FMath::RoundToInt(Rows[i].Dmg)), X + W - 30.f, RY + 2.f, CwType::Label, CwCol::Cream, 1.f);
		}
		if (Rows.Num() == 0)
		{
			P.Body(TEXT("Nothing yet. Go get them."), X + 30.f, Y + 170.f, CwType::Body, CwCol::Muted);
		}
	}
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
	P.Text(TEXT("YOUR RECIPE"), PX + 220.f, FPainter::CapTop(PY + 46.f, CwType::Head), CwType::Head, CwCol::Mustard, 0.5f);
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
	P.Text(FString::Printf(TEXT("%d LAYERS"), N), PX + 220.f, FPainter::CapTop(PY + 528.f, CwType::Label), CwType::Label, CwCol::Cream, 0.5f);

	// numbers
	const float SX = PX + 480.f, W = 800.f;
	P.Frame(SX, PY, W, 560.f, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.96f), 4.f);
	auto Row = [&](int32 i, const FString& Label, const FString& Value, const FLinearColor& C)
	{
		const float RCY = PY + 64.f + i * 70.f;
		P.Text(Label, SX + 40.f, FPainter::CapTop(RCY, CwType::Head), CwType::Head, CwCol::Muted);
		P.Text(Value, SX + W - 40.f, FPainter::CapTop(RCY, 36.f), 36.f, C, 1.f);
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
		P.Text(TEXT("NEW BEST!"), SX + W * 0.5f, PY + 470.f, 36.f * (1.f + 0.06f * FMath::Sin(P.Now * 8.0)), CwCol::Mustard, 0.5f);
	}
	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		FItem B = Items[i];
		B.Pos.Y += (1.f - EaseOut((T - 0.6f) / 0.4f)) * 260.f;
		PaintMenuButton(P, B, B.Id == ECwItem::Again ? TEXT("TRY AGAIN") : TEXT("TITLE"), i == Sel, CwType::Head);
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
	const float CX = P.VW * 0.5f, PY = CwLay::SetY;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.55f));
	P.Frame(CX - CwLay::SetW * 0.5f, PY, CwLay::SetW, CwLay::SetH, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);
	P.Text(TEXT("SETTINGS"), CX, FPainter::CapTop(PY + 68.f, CwType::Hero), CwType::Hero, CwCol::Mustard, 0.5f);
	TArray<FItem> Items;
	BuildItems(Items);
	static const TCHAR* RetroNames[] = { TEXT("FULL RETRO"), TEXT("LITE"), TEXT("OFF") };
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		const bool bSel = i == Sel;
		if (It.Id == ECwItem::Back)
		{
			PaintMenuButton(P, It, TEXT("BACK"), bSel, CwType::Head);
			continue;
		}
		FString Label, Value;
		float Frac = -1.f;
		bool bCanDec = true, bCanInc = true;
		switch (It.Id)
		{
		case ECwItem::SetRetro: Label = TEXT("RETRO FILTER"); Value = RetroNames[FMath::Clamp(S->RetroMode, 0, 2)]; break;
		case ECwItem::SetPixels:
			Label = TEXT("PIXEL SIZE");
			Value = S->PixelLines <= 180 ? TEXT("CHUNKY") : S->PixelLines <= 225 ? TEXT("BIG") : S->PixelLines <= 270 ? TEXT("CLASSIC") : S->PixelLines <= 360 ? TEXT("FINE") : TEXT("CRISP");
			bCanDec = S->PixelLines > 180;
			bCanInc = S->PixelLines < 480;
			break;
		case ECwItem::SetSens:
			Label = TEXT("MOUSE SPEED"); Value = FString::Printf(TEXT("%.1f"), S->MouseSensitivity); Frac = (S->MouseSensitivity - 0.2f) / 2.8f;
			bCanDec = S->MouseSensitivity > 0.25f;
			bCanInc = S->MouseSensitivity < 2.95f;
			break;
		case ECwItem::SetMusic:
			Label = TEXT("MUSIC"); Value = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(S->MusicVolume * 100.f)); Frac = S->MusicVolume;
			bCanDec = Frac > 0.01f;
			bCanInc = Frac < 0.99f;
			break;
		case ECwItem::SetSfx:
			Label = TEXT("SOUND FX"); Value = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(S->SfxVolume * 100.f)); Frac = S->SfxVolume;
			bCanDec = Frac > 0.01f;
			bCanInc = Frac < 0.99f;
			break;
		case ECwItem::SetInvert: Label = TEXT("INVERT LOOK Y"); Value = S->bInvertY ? TEXT("ON") : TEXT("OFF"); break;
		default: break;
		}
		const float X = It.Pos.X, Y = It.Pos.Y, W = It.Size.X, H = It.Size.Y, CY = Y + H * 0.5f;
		if (bSel)
		{
			P.Frame(X, Y, W, H, CwCol::Mustard, FLinearColor(0.22f, 0.13f, 0.08f, 0.96f), 3.f);
		}
		else
		{
			P.Box(X, Y, W, H, FLinearColor(0.13f, 0.09f, 0.15f, 0.9f));
		}
		// label on the left; on the right a fixed control: ◀ value ▶, so nothing can run into the arrows
		const float Sz = CwType::Head;
		const float R = X + W - 28.f, L = R - 380.f;
		const float IL = L + 44.f, IR = R - 44.f;
		P.TextFit(Label, X + 28.f, FPainter::CapTop(CY, Sz), Sz, L - 24.f - (X + 28.f), bSel ? CwCol::Cream : CwCol::Soft);
		const FLinearColor On = bSel ? CwCol::Mustard : CwCol::Muted, Off = CwCol::A(CwCol::Muted, 0.3f);
		P.Text(TEXT("◀"), L, FPainter::CapTop(CY, Sz), Sz, bCanDec ? On : Off);
		P.Text(TEXT("▶"), R, FPainter::CapTop(CY, Sz), Sz, bCanInc ? On : Off, 1.f);
		if (Frac >= 0.f)
		{
			const float BarW = 150.f;
			P.Bar(IL, CY - 6.f, BarW, 12.f, Frac, CwCol::Mustard);
			P.TextFit(Value, IR, FPainter::CapTop(CY, Sz), Sz, IR - (IL + BarW + 18.f), CwCol::Cream, 1.f);
		}
		else
		{
			P.TextFit(Value, (IL + IR) * 0.5f, FPainter::CapTop(CY, Sz), Sz, IR - IL, CwCol::Cream, 0.5f);
		}
	}
}

void SCramwichScreen::PaintHowTo(FPainter& P) const
{
	const float CX = P.VW * 0.5f;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f));
	const float W = CwLay::HowW(P.VW), H = CwLay::HowH, X = CX - W * 0.5f, Y = CwLay::HowY;
	P.Frame(X, Y, W, H, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);
	P.Text(TEXT("HOW TO PLAY"), CX, FPainter::CapTop(Y + 68.f, CwType::Hero), CwType::Hero, CwCol::Mustard, 0.5f);

	// two columns: controls and the rules on the left, the fillings on the right; nothing may pass the button's top
	const float Gutter = 80.f;
	const float LX = X + 64.f, LW = (W - 128.f - Gutter) * 0.47f, RX = LX + LW + Gutter, RW = X + W - 64.f - RX;
	const float Bottom = Y + H - 124.f;
	const float Leading = 1.6f;
	auto Heading = [&](const TCHAR* T, float HX, float HCY, float HW)
	{
		P.Text(T, HX, FPainter::CapTop(HCY, CwType::Head), CwType::Head, CwCol::Sky);
		P.Box(HX, HCY + 26.f, HW, 3.f, CwCol::A(CwCol::Sky, 0.25f));
	};

	Heading(TEXT("CONTROLS"), LX, Y + 150.f, LW);
	const TCHAR* Keys[][2] = {
		{ TEXT("WASD / STICK"), TEXT("Move") },
		{ TEXT("MOUSE / STICK"), TEXT("Look around") },
		{ TEXT("SPACE"), TEXT("Jump") },
		{ TEXT("SHIFT / RMB"), TEXT("Slide dash") },
		{ TEXT("E"), TEXT("Open lunchbox / deli") },
		{ TEXT("ESC"), TEXT("Pause") },
	};
	float KeyColW = 0.f;
	for (const auto& K : Keys)
	{
		KeyColW = FMath::Max(KeyColW, P.Measure(K[0], CwType::Label).X + 24.f);
	}
	const float ActX = LX + KeyColW + 28.f;
	for (int32 i = 0; i < 6; ++i)
	{
		// each key is a little keycap; what it does sits beside it in the text face
		const float KCY = Y + 216.f + i * 46.f;
		const float KW = P.Measure(Keys[i][0], CwType::Label).X + 24.f;
		P.Box(LX, KCY - 17.f, KW, 34.f, CwCol::Edge);
		P.Box(LX + 2.f, KCY - 15.f, KW - 4.f, 28.f, FLinearColor(0.16f, 0.11f, 0.2f, 1.f));
		P.Box(LX + 2.f, KCY + 13.f, KW - 4.f, 2.f, CwCol::Ink);
		P.Text(Keys[i][0], LX + KW * 0.5f, FPainter::CapTop(KCY - 1.f, CwType::Label), CwType::Label, CwCol::Mustard, 0.5f, false);
		P.BodyFit(Keys[i][1], ActX, FPainter::CapTop(KCY, CwType::Body), CwType::Body, LX + LW - ActX, CwCol::Cream);
	}

	Heading(TEXT("THE RUN"), LX, Y + 506.f, LW);
	const TCHAR* Rules[] = {
		TEXT("Your toothpick slashes whatever gets close."),
		TEXT("Crumbs are XP. Level up and pick a card."),
		TEXT("Condiments boost your stats."),
		TEXT("Jello pads launch you up onto the climbs."),
		TEXT("One lunchbox turns up halfway to each boss."),
		TEXT("Spend bottle caps at the deli counter."),
		TEXT("The Club Sandwich comes every 3 minutes."),
	};
	const float RuleW = LW - 24.f, RuleGap = 5.f;
	auto RulesHeight = [&](float Sz)
	{
		float Sum = 0.f;
		for (const TCHAR* Rule : Rules) Sum += P.Wrap(Rule, Sz, RuleW).Num() * Sz * Leading + RuleGap;
		return Sum;
	};
	float RuleSz = CwType::Body;
	while (RuleSz > 14.f && FPainter::CapTop(Y + 562.f, RuleSz) + RulesHeight(RuleSz) > Bottom) RuleSz -= 1.f;
	float RuleY = FPainter::CapTop(Y + 562.f, RuleSz);
	for (const TCHAR* Rule : Rules)
	{
		P.Body(TEXT("•"), LX, RuleY, RuleSz, CwCol::Mustard);
		RuleY += P.Para(Rule, LX + 24.f, RuleY, RuleSz, RuleW, CwCol::Cream, 0.f, 0, Leading) + RuleGap;
	}

	Heading(TEXT("FILLINGS"), RX, Y + 150.f, RW);
	P.BodyFit(TEXT("Each filling is a weapon and a new layer."), RX, FPainter::CapTop(Y + 206.f, CwType::Body), CwType::Body, RW, CwCol::Muted);
	const TCHAR* Fill[][3] = {
		{ TEXT("Lettuce"), TEXT("LETTUCE"), TEXT("Spinning leaf blades. Hold jump to glide.") },
		{ TEXT("Tomato"), TEXT("TOMATO"), TEXT("Lobbed slices splat into sticky puddles.") },
		{ TEXT("Cheese"), TEXT("CHEESE"), TEXT("A shield that eats one hit, then recharges.") },
		{ TEXT("Pickle"), TEXT("PICKLE"), TEXT("Chips fly out and boomerang back.") },
		{ TEXT("Ham"), TEXT("HAM"), TEXT("Slam shockwaves. Big falls slam harder.") },
		{ TEXT("Butter"), TEXT("BUTTER"), TEXT("Your slide hurts, and you run faster.") },
	};
	const float Icon = 76.f, DescX = RX + Icon + 20.f, DescW = X + W - 64.f - DescX, RowGap = 16.f, FillTop = Y + 238.f;
	auto RowHeight = [&](int32 i, float Sz)
	{
		const float Text = (52.f - 0.75f * Sz) + P.Wrap(Fill[i][2], Sz, DescW).Num() * Sz * Leading;
		return FMath::Max(Icon, Text) + RowGap;
	};
	float FillSz = CwType::Body;
	auto FillHeight = [&](float Sz) { float Sum = 0.f; for (int32 i = 0; i < 6; ++i) Sum += RowHeight(i, Sz); return Sum; };
	while (FillSz > 14.f && FillTop + FillHeight(FillSz) > Bottom) FillSz -= 1.f;
	float RY = FillTop;
	for (int32 i = 0; i < 6; ++i)
	{
		P.Box(RX, RY, Icon, Icon, FLinearColor(0.16f, 0.11f, 0.2f, 1.f));
		P.Image(IconBrush(Fill[i][0]), RX + 4.f, RY + 4.f, Icon - 8.f, Icon - 8.f);
		P.Text(Fill[i][1], DescX, FPainter::CapTop(RY + 16.f, CwType::Head), CwType::Head, Cramwich::FillingInfo((EFilling)i).Color);
		P.Para(Fill[i][2], DescX, FPainter::CapTop(RY + 52.f, FillSz), FillSz, DescW, CwCol::Cream, 0.f, 0, Leading);
		RY += RowHeight(i, FillSz);
	}

	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		PaintMenuButton(P, Items[i], TEXT("GOT IT"), true, CwType::Head);
	}
}
