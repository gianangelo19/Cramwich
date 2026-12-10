#include "SCramwichScreen.h"
#include "Algo/Find.h"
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
#include "HAL/PlatformApplicationMisc.h"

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
	// the title's buttons: the three steps to a first run, then the rest a little apart
	constexpr float TitleTop = 404.f, TitlePitch = 80.f, TitleBtnH = 68.f, TitleGap = 18.f;
	// the question panel is as tall as its question needs (room for the verdict included), centred on screen
	constexpr float QuizMaxW = 1320.f, QuizMinY = 60.f, QuizMaxBottom = 1048.f;
	constexpr float QuizTextW = 880.f;      // a readable line for the explanation
	constexpr float QuizExLines = 4;        // the most lines the explanation gets
	constexpr float PrizeTile = 88.f;       // the prize picture beside CORRECT!
	constexpr float VerdictH = 44.f;        // NOT QUITE, alone on its line
	constexpr float RevW = 1400.f, RevH = 680.f;
	constexpr float RevY = (1080.f - RevH) * 0.5f;
}

// Matching: each linked pair gets its own colour (and its number), kept apart from the right/wrong greens and reds
namespace CwPair
{
	const FLinearColor Col[4] = { FLinearColor(1.f, 0.8f, 0.18f), FLinearColor(0.35f, 0.82f, 1.f), FLinearColor(1.f, 0.48f, 0.74f), FLinearColor(0.72f, 0.56f, 1.f) };
}

// Text measuring outside a paint pass: the question screen's hit boxes depend on how its prompt wraps
static FSlateFontInfo CwFont(UCramwichGameInstance* GI, float S, float Size, bool bOutline, bool bText)
{
	const int32 Outline = bOutline ? FMath::Max(1, FMath::RoundToInt(Size * S / (bText ? 14.f : 11.f))) : 0;
	return GI ? GI->Font(Size * S, Outline, bText) : FCoreStyle::GetDefaultFontStyle(bText ? "Regular" : "Bold", FMath::RoundToInt(Size * S));
}

static FVector2D CwMeasure(UCramwichGameInstance* GI, float S, const FString& T, float Size, bool bOutline, bool bText)
{
	const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	return M->Measure(T, CwFont(GI, S, Size, bOutline, bText)) / S;
}

static TArray<FString> CwWrap(UCramwichGameInstance* GI, float S, const FString& T, float Size, float MaxW, bool bText)
{
	TArray<FString> Lines, Split, Words;
	T.ParseIntoArrayWS(Split);
	// a button's name stays on one line: "PASTE KEY", "SIGN IN", "USE SAMPLE"
	for (const FString& Wd : Split)
	{
		static const TCHAR* Firsts[] = { TEXT("GET"), TEXT("PASTE"), TEXT("REMOVE"), TEXT("SIGN"), TEXT("USE"), TEXT("GEMINI") };
		static const TCHAR* Seconds[] = { TEXT("KEY"), TEXT("IN"), TEXT("OUT"), TEXT("SAMPLE") };
		const bool bJoin = Words.Num() > 0 && Algo::FindByPredicate(Firsts, [&](const TCHAR* F) { return Words.Last().Equals(F, ESearchCase::CaseSensitive); })
			&& Algo::FindByPredicate(Seconds, [&](const TCHAR* W) { return Wd.StartsWith(W, ESearchCase::CaseSensitive) && (Wd.Len() == FCString::Strlen(W) || !FChar::IsAlpha(Wd[FCString::Strlen(W)])); });
		if (bJoin)
		{
			Words.Last() += TEXT(" ") + Wd;
		}
		else
		{
			Words.Add(Wd);
		}
	}
	FString Cur;
	for (const FString& Wd : Words)
	{
		const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
		if (!Cur.IsEmpty() && CwMeasure(GI, S, Try, Size, !bText, bText).X > MaxW)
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

// True when most of the quote's words are already in the explanation, so showing both would say the same thing twice
static bool QuoteRepeats(const FString& Quote, const FString& Explanation)
{
	auto Words = [](const FString& Str)
	{
		TSet<FString> Out;
		FString Cur;
		for (const TCHAR Ch : Str.ToLower() + TEXT(" "))
		{
			if (FChar::IsAlnum(Ch))
			{
				Cur.AppendChar(Ch);
			}
			else
			{
				if (Cur.Len() >= 4) Out.Add(Cur);
				Cur.Reset();
			}
		}
		return Out;
	};
	const TSet<FString> Q = Words(Quote), E = Words(Explanation);
	if (Q.Num() == 0)
	{
		return true;
	}
	int32 Shared = 0;
	for (const FString& Wd : Q)
	{
		Shared += E.Contains(Wd) ? 1 : 0;
	}
	return Shared * 10 >= Q.Num() * 6;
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

// Reviewer buttons: what each says now, and the widest thing it can say (so a label change never moves the row)
static const TCHAR* RevLabel(ECwItem Id, const UCramwichGameInstance* I, bool bWidest = false)
{
	const bool bBusy = I && I->IsMakingQuestions();
	const bool bSigningIn = I && I->GetSignInState() == ECwSignIn::SigningIn;
	switch (Id)
	{
	case ECwItem::RevUpload: return bBusy ? TEXT("CANCEL") : TEXT("UPLOAD");
	case ECwItem::RevSample: return TEXT("USE SAMPLE");
	case ECwItem::RevSignIn: return (bSigningIn && !bWidest) ? TEXT("CANCEL") : TEXT("SIGN IN");
	case ECwItem::RevSignOut: return TEXT("SIGN OUT");
	case ECwItem::RevGetKey: return TEXT("GET KEY");
	case ECwItem::RevPasteKey: return (I && I->GetKeyState() == ECwKeyState::Checking && !bWidest) ? TEXT("CHECKING") : TEXT("PASTE KEY");
	case ECwItem::RevRemoveKey: return TEXT("REMOVE KEY");
	case ECwItem::RevPlay: return TEXT("PLAY");
	case ECwItem::Key: return TEXT("GEMINI KEY");
	case ECwItem::KeyNext: return TEXT("NEXT: REVIEWER");
	default: return TEXT("BACK");
	}
}

static const TCHAR* TitleLabel(ECwItem Id)
{
	switch (Id)
	{
	case ECwItem::Key: return TEXT("GEMINI KEY");
	case ECwItem::Reviewer: return TEXT("REVIEWER");
	case ECwItem::Play: return TEXT("PLAY");
	case ECwItem::HowTo: return TEXT("HOW TO PLAY");
	case ECwItem::Settings: return TEXT("SETTINGS");
	default: return TEXT("QUIT");
	}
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
		return CwFont(GI, S, Size, bOutline, bText);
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
		// a dark outline round dark letters fills them in; dark text (on a coloured chip) stays crisp without one
		if (bOutline && C.R * 0.3f + C.G * 0.59f + C.B * 0.11f < 0.2f) bOutline = false;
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
		if (MaxW <= 0.f || W <= MaxW)
		{
			return Size;
		}
		// pixel fonts draw at whole sizes, which can round up past the measured width: floor it, with a little to spare
		return FMath::Max(8.f, FMath::FloorToFloat(Size * MaxW / W * 0.97f * S) / S);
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
		return CwWrap(GI, S, T, Size, MaxW, bText);
	}

	/** Text-face lines for T: steps the size down to MinSize to fit MaxLines, then cuts the rest off with "...". */
	TArray<FString> FitLines(const FString& T, float Size, float MinSize, float MaxW, int32 MaxLines, float& OutSize) const
	{
		OutSize = Size;
		TArray<FString> Lines = Wrap(T, OutSize, MaxW);
		while (MaxLines > 0 && Lines.Num() > MaxLines && OutSize > MinSize)
		{
			OutSize -= 1.f;
			Lines = Wrap(T, OutSize, MaxW);
		}
		if (MaxLines > 0 && Lines.Num() > MaxLines)
		{
			Lines.SetNum(MaxLines);
			Lines.Last() += TEXT("...");
		}
		return Lines;
	}

	/** A text-face block centred on CY, at most MaxLines tall (it shrinks a little, then cuts off). */
	void ParaMid(const FString& T, float X, float CY, float Size, float MaxW, const FLinearColor& C, float AlignX, int32 MaxLines, float Leading = 1.5f)
	{
		// one slightly smaller line reads better than two
		if (Measure(T, Size, false, true).X * 0.86f <= MaxW)
		{
			BodyFit(T, X, CapTop(CY, Size), Size, MaxW, C, AlignX);
			return;
		}
		float S2 = Size;
		const TArray<FString> Lines = FitLines(T, Size, Size * 0.7f, MaxW, MaxLines, S2);
		const float LH = S2 * Leading;
		const float Top = CY - (Lines.Num() - 1) * LH * 0.5f;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			BodyFit(Lines[i], X, CapTop(Top + i * LH, S2), S2, MaxW, C, AlignX);
		}
	}

	/** A text-face block from Y down, at most MaxLines; returns the height used. */
	float ParaClip(const FString& T, float X, float Y, float Size, float MaxW, const FLinearColor& C, int32 MaxLines, float Leading = 1.65f,
		float AlignX = 0.f)
	{
		if (MaxLines <= 0 || T.IsEmpty()) return 0.f;
		float S2 = Size;
		const TArray<FString> Lines = FitLines(T, Size, Size * 0.8f, MaxW, MaxLines, S2);
		const float LH = S2 * Leading;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			BodyFit(Lines[i], X, Y + i * LH, S2, MaxW, C, AlignX);
		}
		return Lines.Num() * LH;
	}

	/** An outline Gap units outside a box, T thick. */
	void Ring(float X, float Y, float W, float H, float Gap, float T, const FLinearColor& C)
	{
		Box(X - Gap, Y - Gap, W + 2.f * Gap, T, C);
		Box(X - Gap, Y + H + Gap - T, W + 2.f * Gap, T, C);
		Box(X - Gap, Y - Gap + T, T, H + 2.f * Gap - 2.f * T, C);
		Box(X + W + Gap - T, Y - Gap + T, T, H + 2.f * Gap - 2.f * T, C);
	}

	/** Right and wrong marks, drawn rather than typed (the pixel fonts have no tick or cross). */
	void Tick(float CX, float CY, float Sz, const FLinearColor& C)
	{
		const float T = FMath::Max(3.f, Sz * 0.2f);
		Line(FVector2D(CX - Sz * 0.5f, CY), FVector2D(CX - Sz * 0.12f, CY + Sz * 0.38f), C, T);
		Line(FVector2D(CX - Sz * 0.12f, CY + Sz * 0.38f), FVector2D(CX + Sz * 0.5f, CY - Sz * 0.42f), C, T);
	}

	void Cross(float CX, float CY, float Sz, const FLinearColor& C)
	{
		const float T = FMath::Max(3.f, Sz * 0.2f), H = Sz * 0.42f;
		Line(FVector2D(CX - H, CY - H), FVector2D(CX + H, CY + H), C, T);
		Line(FVector2D(CX - H, CY + H), FVector2D(CX + H, CY - H), C, T);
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

int32 SCramwichScreen::TitleStartSel() const
{
	// the title's first three buttons are the steps in order, so the next step's index is the step itself
	const UCramwichGameInstance* I = GI();
	return I ? I->GetSetupStep() : 0;
}

const FSlateBrush* SCramwichScreen::IconBrush(const FString& Name) const
{
	return TexBrush(Cramwich::IconPath(Name), FVector2D(96, 96));
}

void SCramwichScreen::OnStateChanged()
{
	ACramwichGameMode* G = GM();
	const bool bQuestion = G && G->GetState() == ECramwichState::Question;
	// a question opens with nothing picked out, so no answer looks suggested; the title picks out the next step
	Sel = bQuestion ? INDEX_NONE : G && G->GetState() == ECramwichState::Title ? TitleStartSel() : 0;
	Panel = ECwPanel::None;
	StateChangedAt = FPlatformTime::Seconds();
	// the question screen takes the keyboard, so a typed answer reaches it; everywhere else keys go to the game
	bWantsFocus = bQuestion;
	if (FSlateApplication::IsInitialized())
	{
		if (bWantsFocus)
		{
			FSlateApplication::Get().SetKeyboardFocus(SharedThis(this), EFocusCause::SetDirectly);
		}
		else if (HasKeyboardFocus())
		{
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
		}
	}
}

bool SCramwichScreen::EnsureFocus()
{
	if (!bWantsFocus || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	if (!HasKeyboardFocus())
	{
		FSlateApplication::Get().SetKeyboardFocus(SharedThis(this), EFocusCause::SetDirectly);
	}
	return HasKeyboardFocus();
}

FVector2D SCramwichScreen::VirtualToScreen(const FVector2D& V) const
{
	return FVector2D(GetCachedGeometry().LocalToAbsolute(FVector2f(V * Scale)));
}

bool SCramwichScreen::TestItemScreenPos(ECwItem Id, FVector2D& OutScreen) const
{
	TArray<FItem> Items;
	BuildItems(Items);
	const int32 i = ItemIndex(Items, Id);
	if (i == INDEX_NONE)
	{
		return false;
	}
	OutScreen = VirtualToScreen(Items[i].Pos + Items[i].Size * 0.5);
	return true;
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
	// a row of buttons along the bottom of the Reviewer or key panel: each fits its label at full size (with
	// PaintMenuButton's arrow gutter both sides), and the row is centred
	auto AddRow = [&](const TArray<ECwItem, TInlineAllocator<6>>& Ids)
	{
		// when the buttons change (a key saved, questions made, Google ended a sign-in) the main action is picked out
		// again, so the arrow never sits on REMOVE KEY just because something else was there before
		uint32 Buttons = (uint32)Panel + 1u;
		for (const ECwItem Id : Ids) Buttons = Buttons * 31u + (uint32)Id + 1u;
		if (Buttons != RevButtons)
		{
			RevButtons = Buttons;
			Sel = 0;
		}
		UCramwichGameInstance* RI = GI();
		const float Gap = 20.f, MinW = 220.f, MaxRow = CwLay::RevW - 112.f;
		const float Gutter = 18.f + CwMeasure(RI, Scale, TEXT("▶"), CwType::Head, true, false).X + 12.f;
		TArray<float, TInlineAllocator<6>> Ws;
		float Sum = 0.f;
		for (const ECwItem Id : Ids)
		{
			Ws.Add(FMath::Max(MinW, CwMeasure(RI, Scale, RevLabel(Id, RI, true), CwType::Head, true, false).X + 2.f * Gutter));
			Sum += Ws.Last();
		}
		const float Gaps = Gap * (Ids.Num() - 1);
		const float K = Sum + Gaps > MaxRow ? (MaxRow - Gaps) / Sum : 1.f;
		const float BY = CwLay::RevY + CwLay::RevH - 44.f - CwLay::BtnH;
		float BX = CX - (Sum * K + Gaps) * 0.5f;
		for (int32 b = 0; b < Ids.Num(); ++b)
		{
			Add(Ids[b], BX, BY, Ws[b] * K, CwLay::BtnH);
			BX += Ws[b] * K + Gap;
		}
	};
	if (Panel == ECwPanel::Key)
	{
		// Step 1. No key yet: GET KEY, PASTE KEY (and SIGN IN where this copy has it). A key saved or signed in: on to
		// the Reviewer, or the way out (REMOVE KEY, SIGN OUT).
		UCramwichGameInstance* KI = GI();
		TArray<ECwItem, TInlineAllocator<6>> Ids;
		if (KI && KI->GetSignInState() == ECwSignIn::SigningIn)
		{
			Ids.Add(ECwItem::RevSignIn); // CANCEL
		}
		else if (KI && KI->CanMakeQuestions())
		{
			Ids.Add(ECwItem::KeyNext);
			if (KI->IsSignedIn()) Ids.Add(ECwItem::RevSignOut);
			else if (KI->HasPlayerKey()) Ids.Add(ECwItem::RevRemoveKey);
		}
		else
		{
			Ids.Add(ECwItem::RevGetKey);
			Ids.Add(ECwItem::RevPasteKey);
			if (KI && KI->IsSignInSetUp()) Ids.Add(ECwItem::RevSignIn);
			if (KI && KI->NeedsSignInAgain()) Ids.Add(ECwItem::RevSignOut);
		}
		Ids.Add(ECwItem::Back);
		AddRow(Ids);
		return;
	}
	if (Panel == ECwPanel::Reviewer)
	{
		// Step 2. Making questions: CANCEL. Questions ready: PLAY first, then UPLOAD for other notes. No key: the way
		// back to step 1.
		UCramwichGameInstance* RI = GI();
		TArray<ECwItem, TInlineAllocator<6>> Ids;
		if (!RI || RI->IsMakingQuestions())
		{
			Ids.Add(ECwItem::RevUpload); // CANCEL
		}
		else
		{
			if (RI->HasOwnBank()) Ids.Add(ECwItem::RevPlay);
			Ids.Add(RI->CanMakeQuestions() ? ECwItem::RevUpload : ECwItem::Key);
		}
		Ids.Add(ECwItem::Back);
		AddRow(Ids);
		return;
	}
	switch (G->GetState())
	{
	case ECramwichState::Title:
	{
		// the three steps to a first run, in order (PaintTitle numbers them), then the rest a little apart
		const ECwItem Ids[] = { ECwItem::Key, ECwItem::Reviewer, ECwItem::Play, ECwItem::HowTo, ECwItem::Settings, ECwItem::Quit };
		for (int32 i = 0; i < 6; ++i)
		{
			Add(Ids[i], CwLay::TitleX, CwLay::TitleTop + i * CwLay::TitlePitch + (i >= 3 ? CwLay::TitleGap : 0.f), 520.f, CwLay::TitleBtnH);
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
	case ECramwichState::Question:
	{
		FQuizLayout L;
		QuizLayout(L);
		if (G->IsQuizAnswered())
		{
			Out.Add(L.Continue);
		}
		else
		{
			Out.Append(L.Answers);
			// true/false and A-D answer on the click; the others are checked when the player says so
			const EQuizFormat F = G->GetQuiz().Format;
			if (F != EQuizFormat::TrueFalse && F != EQuizFormat::MultipleChoice)
			{
				Out.Add(L.Check);
			}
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
	if (Id >= ECwItem::QAns0 && Id <= ECwItem::QContinue)
	{
		ActivateQuiz(Id);
		return;
	}
	// ignore clicks in the first moment after a screen appears, so a held key doesn't pick by accident
	if (FPlatformTime::Seconds() - StateChangedAt < 0.2)
	{
		return;
	}
	auto Click = [&]() { if (I) I->PlaySfx(TEXT("SFX_Select"), 0.6f, 0.f, 0.f); };
	// a step that isn't open yet: the button shakes and the title says what comes first
	auto Locked = [&]()
	{
		LockedItem = Id;
		LockedAt = FPlatformTime::Seconds();
		if (I) I->PlaySfx(TEXT("SFX_Warning"), 0.7f, 0.f, 0.f);
	};
	switch (Id)
	{
	case ECwItem::Play:
		if (I && !I->HasOwnBank())
		{
			Locked();
			break;
		}
		G->StartRun();
		break;
	case ECwItem::Key:
		Click();
		Panel = ECwPanel::Key;
		Sel = 0;
		if (I) I->RefreshAISettings();
		break;
	case ECwItem::KeyNext:
		Click();
		Panel = ECwPanel::Reviewer;
		Sel = 0;
		break;
	case ECwItem::RevPlay:
		if (I && I->HasOwnBank() && !I->IsMakingQuestions())
		{
			Panel = ECwPanel::None;
			I->SaveSettings();
			G->StartRun();
		}
		break;
	case ECwItem::Reviewer:
		if (I && I->GetSetupStep() == 0)
		{
			Locked();
			break;
		}
		Click();
		Panel = ECwPanel::Reviewer;
		Sel = 0;
		if (I) I->RefreshAISettings(); // a developer key added while the game was open counts
		break;
	case ECwItem::RevUpload:
		if (I)
		{
			Click();
			if (I->IsMakingQuestions())
			{
				I->CancelReviewer();
			}
			else
			{
				I->UploadReviewer(); // the system picker; the game waits for it
			}
		}
		break;
	case ECwItem::RevSample:
		if (I && !I->IsMakingQuestions())
		{
			Click();
			I->UseSampleBank();
		}
		break;
	case ECwItem::RevSignIn:
		if (I && !I->IsMakingQuestions())
		{
			Click();
			if (I->GetSignInState() == ECwSignIn::SigningIn)
			{
				I->CancelSignIn();
			}
			else
			{
				I->SignIn(); // the browser opens; the panel says to finish there
			}
		}
		break;
	case ECwItem::RevSignOut:
		if (I && !I->IsMakingQuestions())
		{
			Click();
			I->SignOut();
		}
		break;
	case ECwItem::RevGetKey:
		if (I)
		{
			Click();
			I->OpenGetKeyPage(); // AI Studio opens in the browser
			// that step is done; the next thing to press here is PASTE KEY
			bKeyPageOpened = true;
			TArray<FItem> Items;
			BuildItems(Items);
			for (int32 i = 0; i < Items.Num(); ++i)
			{
				if (Items[i].Id == ECwItem::RevPasteKey) Sel = i;
			}
		}
		break;
	case ECwItem::RevPasteKey:
		if (I && I->GetKeyState() != ECwKeyState::Checking)
		{
			Click();
			I->PasteApiKey(); // checked with Google; the panel says how it went
		}
		break;
	case ECwItem::RevRemoveKey:
		if (I && !I->IsMakingQuestions())
		{
			Click();
			I->RemoveApiKey();
		}
		break;
	case ECwItem::HowTo: Click(); Panel = ECwPanel::HowTo; Sel = 0; break;
	case ECwItem::Settings: Click(); Panel = ECwPanel::Settings; Sel = 0; break;
	case ECwItem::Quit: G->QuitGame(); break;
	case ECwItem::Back:
		Click();
		Panel = ECwPanel::None;
		Sel = G->GetState() == ECramwichState::Title ? TitleStartSel() : 0;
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
	if (St == ECramwichState::Question && Panel == ECwPanel::None)
	{
		return HandleQuizKey(K);
	}

	if (Items.Num() > 0)
	{
		Sel = FMath::Clamp(Sel, 0, Items.Num() - 1);
		const bool bAdjust = Items[Sel].bAdjust;
		const bool bGrid = St == ECramwichState::LevelUp || St == ECramwichState::Shop || Panel == ECwPanel::Reviewer || Panel == ECwPanel::Key;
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

// ------------------------------------------------------------------------------------------------ the question screen

void SCramwichScreen::QuizLayout(FQuizLayout& L) const
{
	L = FQuizLayout();
	ACramwichGameMode* G = GM();
	if (!G)
	{
		return;
	}
	const FCwQuestion& Q = G->GetQuiz();
	UCramwichGameInstance* I = GI();
	auto Make = [](ECwItem Id, float X, float Y, float W, float H)
	{
		FItem It;
		It.Id = Id;
		It.Pos = FVector2D(X, Y);
		It.Size = FVector2D(W, H);
		return It;
	};
	auto Nth = [](ECwItem First, int32 N) { return (ECwItem)((int32)First + N); };
	L.W = FMath::Min(CwLay::QuizMaxW, VW - 96.f);
	L.X = (VW - L.W) * 0.5f;
	L.Y = 0.f; // laid out from 0, then moved down once the height is known
	const float IX = L.X + L.Pad, IW = L.W - 2.f * L.Pad, CX = L.X + L.W * 0.5f;

	// the question itself: 30 units, stepping down to 22 to stay within four lines
	const FString Prompt = Cramwich::ForDisplay(Q.Prompt);
	L.PromptSize = 30.f;
	L.PromptLines = CwWrap(I, Scale, Prompt, L.PromptSize, IW, true);
	while (L.PromptLines.Num() > 4 && L.PromptSize > 22.f)
	{
		L.PromptSize -= 2.f;
		L.PromptLines = CwWrap(I, Scale, Prompt, L.PromptSize, IW, true);
	}
	if (L.PromptLines.Num() > 4)
	{
		L.PromptLines.SetNum(4);
		L.PromptLines.Last() += TEXT("...");
	}
	L.PromptLH = L.PromptSize * 1.45f;
	L.PromptY = L.Y + 100.f;
	L.AnswerY = L.PromptY + L.PromptLines.Num() * L.PromptLH + 26.f;

	const float AY = L.AnswerY;
	switch (Q.Format)
	{
	case EQuizFormat::TrueFalse:
	{
		const float BW = 380.f, BH = 112.f, Gap = 48.f;
		L.Answers.Add(Make(ECwItem::QAns0, CX - BW - Gap * 0.5f, AY, BW, BH));
		L.Answers.Add(Make(ECwItem::QAns1, CX + Gap * 0.5f, AY, BW, BH));
		L.AnswerH = BH;
		break;
	}
	case EQuizFormat::MultipleChoice:
	{
		const float GapX = 24.f, GapY = 20.f, CW = (IW - GapX) * 0.5f, CH = 104.f;
		for (int32 k = 0; k < FMath::Min(4, Q.Choices.Num()); ++k)
		{
			L.Answers.Add(Make(Nth(ECwItem::QAns0, k), IX + (k % 2) * (CW + GapX), AY + (k / 2) * (CH + GapY), CW, CH));
		}
		L.AnswerH = 2.f * CH + GapY;
		break;
	}
	case EQuizFormat::Matching:
	{
		// terms on the left, their meanings (shuffled) on the right, a row of instructions above
		const int32 N = FMath::Min(4, Q.Terms.Num());
		const float TW = 420.f, Gap = 120.f, MW = IW - TW - Gap, RH = 88.f, Pitch = 100.f, Top = AY + 44.f;
		L.CountY = AY + 16.f;
		for (int32 t = 0; t < N; ++t)
		{
			L.Answers.Add(Make(Nth(ECwItem::QTerm0, t), IX, Top + t * Pitch, TW, RH));
		}
		for (int32 m = 0; m < N; ++m)
		{
			L.Answers.Add(Make(Nth(ECwItem::QMatch0, m), IX + TW + Gap, Top + m * Pitch, MW, RH));
		}
		L.AnswerH = 44.f + N * Pitch - (Pitch - RH);
		break;
	}
	case EQuizFormat::Enumeration:
	{
		const int32 N = FMath::Min(8, Q.Choices.Num());
		const float GapX = 24.f, BW = (IW - GapX) * 0.5f, BH = 86.f, Pitch = 98.f, Top = AY + 44.f;
		L.CountY = AY + 16.f;
		for (int32 k = 0; k < N; ++k)
		{
			L.Answers.Add(Make(Nth(ECwItem::QAns0, k), IX + (k % 2) * (BW + GapX), Top + (k / 2) * Pitch, BW, BH));
		}
		L.AnswerH = 44.f + ((N + 1) / 2) * Pitch - (Pitch - BH);
		break;
	}
	case EQuizFormat::Identification:
	{
		const float BW = FMath::Min(860.f, IW), BH = 92.f;
		L.Answers.Add(Make(ECwItem::QInput, CX - BW * 0.5f, AY, BW, BH));
		L.AnswerH = BH + 56.f; // room for the right answer under the box once it is checked
		break;
	}
	default:
		break;
	}
	L.ResultY = L.AnswerY + L.AnswerH + 26.f;

	// The panel is only as tall as what it shows. Before the answer it ends under the answers (or under CHECK); once
	// the answer is in it grows down to fit the verdict, the explanation and CONTINUE. Its top is placed for the
	// tallest result, so the question and answers never move when it grows.
	const bool bCheck = Q.Format != EQuizFormat::TrueFalse && Q.Format != EQuizFormat::MultipleChoice;
	const float H0 = bCheck ? L.ResultY + CwLay::BtnH + L.Pad : L.AnswerY + L.AnswerH + L.Pad;
	const float RW = FMath::Min(IW, CwLay::QuizTextW), LH = CwType::Body * 1.65f;
	L.ExLines = FMath::Min((int32)CwLay::QuizExLines, CwWrap(I, Scale, Cramwich::ForDisplay(Q.Explanation), CwType::Body, RW, true).Num());
	if (!Q.Quote.IsEmpty() && !QuoteRepeats(Q.Quote, Q.Explanation))
	{
		const int32 N = CwWrap(I, Scale, FString::Printf(TEXT("Your notes: \"%s\""), *Cramwich::ForDisplay(Q.Quote)), CwType::Body, RW, true).Num();
		L.QuoteLines = N <= 2 ? N : 0; // a long quote is left out rather than squeezed
	}
	auto ResultH = [&](float VerdictH)
	{
		const float Text = L.ExLines * LH + (L.QuoteLines > 0 ? 6.f + L.QuoteLines * LH : 0.f);
		return L.ResultY + VerdictH + 18.f + Text + 22.f + CwLay::BtnH + L.Pad;
	};
	const float MaxH = CwLay::QuizMaxBottom - CwLay::QuizMinY;
	const float HTop = FMath::Min(ResultH(CwLay::PrizeTile), MaxH);
	L.Y = FMath::Clamp((1080.f - HTop) * 0.5f, CwLay::QuizMinY, CwLay::QuizMaxBottom - HTop);
	const bool bDone = G->IsQuizAnswered();
	const float VerdictH = (bDone && G->WasQuizCorrect()) ? CwLay::PrizeTile : CwLay::VerdictH;
	L.H0 = FMath::Min(H0, CwLay::QuizMaxBottom - L.Y);
	L.H = bDone ? FMath::Min(ResultH(VerdictH), CwLay::QuizMaxBottom - L.Y) : L.H0;
	L.TextY = L.ResultY + VerdictH + 18.f;
	L.PromptY += L.Y;
	L.AnswerY += L.Y;
	L.CountY += L.Y;
	L.ResultY += L.Y;
	L.TextY += L.Y;
	for (FItem& It : L.Answers)
	{
		It.Pos.Y += L.Y;
	}
	L.Check = Make(ECwItem::QCheck, CX - CwLay::BackW * 0.5f, L.Y + L.H0 - L.Pad - CwLay::BtnH, CwLay::BackW, CwLay::BtnH);
	L.Continue = Make(ECwItem::QContinue, CX - CwLay::BackW * 0.5f, L.Y + L.H - L.Pad - CwLay::BtnH, CwLay::BackW, CwLay::BtnH);
}

int32 SCramwichScreen::ItemIndex(const TArray<FItem>& Items, ECwItem Id) const
{
	return Items.IndexOfByPredicate([Id](const FItem& It) { return It.Id == Id; });
}

int32 SCramwichScreen::SpatialStep(const TArray<FItem>& Items, int32 From, const FVector2D& Dir) const
{
	if (!Items.IsValidIndex(From))
	{
		return INDEX_NONE;
	}
	// the nearest item that way, preferring ones in line with this one
	const FVector2D C0 = Items[From].Pos + Items[From].Size * 0.5;
	int32 Best = INDEX_NONE;
	double BestScore = TNumericLimits<double>::Max();
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		if (i == From)
		{
			continue;
		}
		const FVector2D D = Items[i].Pos + Items[i].Size * 0.5 - C0;
		const double Along = D | Dir;
		if (Along <= 1.0)
		{
			continue;
		}
		const double Across = FMath::Abs(D.X * Dir.Y - D.Y * Dir.X);
		const double Score = Along + Across * 2.0;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	return Best;
}

bool SCramwichScreen::IsTyping() const
{
	ACramwichGameMode* G = GM();
	return G && G->GetState() == ECramwichState::Question && G->GetQuiz().Format == EQuizFormat::Identification && !G->IsQuizAnswered();
}

void SCramwichScreen::TypeText(const FString& Text)
{
	ACramwichGameMode* G = GM();
	if (!G || !IsTyping())
	{
		return;
	}
	FString& Typed = G->QuizInput().Typed;
	// the pixel fonts draw plain ASCII only, so accents come off (the answer check ignores them anyway)
	for (TCHAR C : Cramwich::FoldAccents(Text))
	{
		if (Typed.Len() >= 60)
		{
			break;
		}
		if (C == TEXT('\t') || C == TEXT('\n') || C == TEXT('\r'))
		{
			C = TEXT(' ');
		}
		if (C < 32 || C >= 127)
		{
			continue;
		}
		if (C == TEXT(' ') && (Typed.IsEmpty() || Typed.EndsWith(TEXT(" "))))
		{
			continue;
		}
		Typed.AppendChar(C);
	}
}

void SCramwichScreen::DeleteTyped(int32 Mode)
{
	ACramwichGameMode* G = GM();
	if (!G || !IsTyping())
	{
		return;
	}
	FString& Typed = G->QuizInput().Typed;
	if (Mode == 2)
	{
		Typed.Reset();
	}
	else if (Mode == 1)
	{
		// the last word, and the space before it
		Typed.TrimEndInline();
		int32 Cut = Typed.Len();
		while (Cut > 0 && Typed[Cut - 1] != TEXT(' '))
		{
			--Cut;
		}
		Typed = Typed.Left(Cut);
	}
	else if (!Typed.IsEmpty())
	{
		Typed = Typed.LeftChop(1);
	}
}

void SCramwichScreen::ActivateQuiz(ECwItem Id, bool bFromKey)
{
	ACramwichGameMode* G = GM();
	UCramwichGameInstance* I = GI();
	if (!G || G->GetState() != ECramwichState::Question)
	{
		return;
	}
	if (FPlatformTime::Seconds() - StateChangedAt < 0.2)
	{
		return;
	}
	auto Sfx = [&](const TCHAR* Name, float Volume) { if (I) I->PlaySfx(Name, Volume, 0.f, 0.f); };
	if (Id == ECwItem::QContinue)
	{
		G->FinishQuiz();
		return;
	}
	if (G->IsQuizAnswered())
	{
		return;
	}
	const FCwQuestion& Q = G->GetQuiz();
	FCwAnswer& A = G->QuizInput();
	auto Submit = [&]()
	{
		G->SubmitQuiz();
		if (G->IsQuizAnswered())
		{
			Sel = 0; // CONTINUE is all that is left
		}
	};
	if (Id == ECwItem::QCheck)
	{
		if (G->CanSubmitQuiz())
		{
			Submit();
		}
		return;
	}
	if (Id == ECwItem::QInput)
	{
		return; // typing reaches the box wherever the cursor is
	}
	const int32 Ans = (int32)Id - (int32)ECwItem::QAns0;
	switch (Q.Format)
	{
	case EQuizFormat::TrueFalse:
	case EQuizFormat::MultipleChoice:
		if (Id >= ECwItem::QAns0 && Id <= ECwItem::QAns7 && Ans < (Q.Format == EQuizFormat::TrueFalse ? 2 : Q.Choices.Num()))
		{
			A.Choice = Ans;
			Submit();
			if (!G->IsQuizAnswered())
			{
				A.Choice = -1; // too soon after the question appeared
			}
		}
		break;
	case EQuizFormat::Enumeration:
		if (Id >= ECwItem::QAns0 && Id <= ECwItem::QAns7 && A.Picked.IsValidIndex(Ans))
		{
			A.Picked[Ans] = !A.Picked[Ans];
			Sfx(TEXT("SFX_Select"), 0.5f);
		}
		break;
	case EQuizFormat::Matching:
	{
		// a term and a meaning, picked in either order, make a pair; a meaning belongs to one term at a time
		const int32 N = FMath::Min(A.MatchOf.Num(), Q.Matches.Num());
		bool bLinked = false;
		auto Link = [&](int32 T, int32 M)
		{
			for (int32& Other : A.MatchOf)
			{
				if (Other == M) Other = -1;
			}
			A.MatchOf[T] = M;
			A.ActiveTerm = A.ActiveMatch = -1;
			bLinked = true;
			Sfx(TEXT("SFX_Select"), 0.6f);
		};
		if (Id >= ECwItem::QTerm0 && Id <= ECwItem::QTerm3)
		{
			const int32 T = (int32)Id - (int32)ECwItem::QTerm0;
			if (T >= N) break;
			if (A.ActiveMatch >= 0)
			{
				Link(T, A.ActiveMatch);
			}
			else
			{
				A.ActiveTerm = A.ActiveTerm == T ? -1 : T;
				Sfx(TEXT("SFX_Hover"), 0.5f);
			}
		}
		else if (Id >= ECwItem::QMatch0 && Id <= ECwItem::QMatch3)
		{
			const int32 M = (int32)Id - (int32)ECwItem::QMatch0;
			if (M >= N) break;
			if (A.ActiveTerm >= 0)
			{
				Link(A.ActiveTerm, M);
			}
			else if (A.ActiveMatch == M)
			{
				A.ActiveMatch = -1;
			}
			else if (const int32 PairedTerm = A.MatchOf.Find(M); PairedTerm != INDEX_NONE)
			{
				// taking a linked meaning apart: its term waits for a new one
				A.MatchOf[PairedTerm] = -1;
				A.ActiveTerm = PairedTerm;
				Sfx(TEXT("SFX_Hover"), 0.5f);
			}
			else
			{
				A.ActiveMatch = M;
				Sfx(TEXT("SFX_Hover"), 0.5f);
			}
		}
		// with keys, the cursor moves on to the next term still on its own, then to CHECK
		if (bLinked && bFromKey)
		{
			TArray<FItem> Items;
			BuildItems(Items);
			const int32 Free = A.MatchOf.Find(-1);
			const int32 Next = ItemIndex(Items, Free != INDEX_NONE ? (ECwItem)((int32)ECwItem::QTerm0 + Free) : ECwItem::QCheck);
			if (Next != INDEX_NONE) SetSel(Next);
		}
		break;
	}
	default:
		break;
	}
}

bool SCramwichScreen::HandleQuizKey(const FKey& K)
{
	ACramwichGameMode* G = GM();
	if (!G)
	{
		return false;
	}
	FVector2D Dir = FVector2D::ZeroVector;
	if (K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up) Dir = FVector2D(0, -1);
	if (K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down) Dir = FVector2D(0, 1);
	if (K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left) Dir = FVector2D(-1, 0);
	if (K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right) Dir = FVector2D(1, 0);
	const bool bOk = K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom;
	const bool bBack = K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::P || K == EKeys::Gamepad_Special_Right;
	if (G->IsQuizAnswered())
	{
		if (bOk)
		{
			ActivateQuiz(ECwItem::QContinue, true);
		}
		return bOk || bBack || !Dir.IsZero();
	}
	TArray<FItem> Items;
	BuildItems(Items);
	if (!Dir.IsZero() && Items.Num() > 0)
	{
		if (!Items.IsValidIndex(Sel))
		{
			SetSel(0); // the first press shows the cursor
		}
		else if (const int32 Next = SpatialStep(Items, Sel, Dir); Next != INDEX_NONE)
		{
			SetSel(Next);
		}
		return true;
	}
	if (bOk)
	{
		if (Items.IsValidIndex(Sel))
		{
			ActivateQuiz(Items[Sel].Id, true);
		}
		else if (Items.Num() > 0)
		{
			SetSel(0);
		}
		return true;
	}
	if (bBack)
	{
		// there is no backing out of a question; Back only lets go of a half-made matching pair
		FCwAnswer& A = G->QuizInput();
		A.ActiveTerm = A.ActiveMatch = -1;
		return true;
	}
	return false;
}

FReply SCramwichScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	ACramwichGameMode* G = GM();
	if (!G || G->GetState() != ECramwichState::Question)
	{
		return FReply::Unhandled();
	}
	const FKey K = InKeyEvent.GetKey();
	if (IsTyping())
	{
		const FModifierKeysState& M = InKeyEvent.GetModifierKeys();
		const bool bCmd = M.IsControlDown() || M.IsCommandDown();
		if (K == EKeys::Enter)
		{
			ActivateQuiz(ECwItem::QCheck, true);
			return FReply::Handled();
		}
		if (K == EKeys::BackSpace)
		{
			DeleteTyped(bCmd ? 2 : (M.IsAltDown() ? 1 : 0));
			return FReply::Handled();
		}
		if (K == EKeys::V && bCmd)
		{
			FString Clip;
			FPlatformApplicationMisc::ClipboardPaste(Clip);
			TypeText(Clip);
			return FReply::Handled();
		}
		if (K == EKeys::Up || K == EKeys::Down || K == EKeys::Tab || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_DPad_Down)
		{
			TArray<FItem> Items;
			BuildItems(Items);
			const bool bOnCheck = Items.IsValidIndex(Sel) && Items[Sel].Id == ECwItem::QCheck;
			const bool bToCheck = K == EKeys::Down || K == EKeys::Gamepad_DPad_Down || (K == EKeys::Tab && !bOnCheck);
			if (const int32 Next = ItemIndex(Items, bToCheck ? ECwItem::QCheck : ECwItem::QInput); Next != INDEX_NONE)
			{
				SetSel(Next);
			}
			return FReply::Handled();
		}
		if (K == EKeys::Gamepad_FaceButton_Bottom)
		{
			TArray<FItem> Items;
			BuildItems(Items);
			if (Items.IsValidIndex(Sel))
			{
				ActivateQuiz(Items[Sel].Id, true);
			}
			return FReply::Handled();
		}
		if (K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::Gamepad_Special_Right || K == EKeys::Left ||
			K == EKeys::Right || K == EKeys::Delete || K == EKeys::Home || K == EKeys::End)
		{
			return FReply::Handled();
		}
		// letters, digits, space and punctuation come through OnKeyChar
		return FReply::Unhandled();
	}
	return HandleKey(K) ? FReply::Handled() : FReply::Unhandled();
}

FReply SCramwichScreen::OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent)
{
	if (!IsTyping())
	{
		return FReply::Unhandled();
	}
	const FModifierKeysState& M = InCharacterEvent.GetModifierKeys();
	const TCHAR C = InCharacterEvent.GetCharacter();
	if (!M.IsControlDown() && !M.IsCommandDown() && C >= 32 && C != 127)
	{
		TypeText(FString::Chr(C));
	}
	return FReply::Handled();
}

FNavigationReply SCramwichScreen::OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent)
{
	if (!bWantsFocus)
	{
		return SLeafWidget::OnNavigation(MyGeometry, InNavigationEvent);
	}
	// focus never leaves the question; a stick push moves its cursor like the d-pad
	switch (InNavigationEvent.GetNavigationType())
	{
	case EUINavigation::Up: HandleQuizKey(EKeys::Gamepad_DPad_Up); break;
	case EUINavigation::Down: HandleQuizKey(EKeys::Gamepad_DPad_Down); break;
	case EUINavigation::Left: HandleQuizKey(EKeys::Gamepad_DPad_Left); break;
	case EUINavigation::Right: HandleQuizKey(EKeys::Gamepad_DPad_Right); break;
	default: break;
	}
	return FNavigationReply::Stop();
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
	case ECramwichState::Question:
		PaintHUD(P);
		PaintQuestion(P);
		break;
	case ECramwichState::GameOver:
		PaintGameOver(P);
		break;
	}
	if (Panel == ECwPanel::Settings) PaintSettings(P);
	if (Panel == ECwPanel::HowTo) PaintHowTo(P);
	if (Panel == ECwPanel::Reviewer) PaintReviewer(P);
	if (Panel == ECwPanel::Key) PaintKey(P);
	return P.Layer;
}

void SCramwichScreen::PaintMenuButton(FPainter& P, const FItem& It, const FString& Label, bool bSel, float FontSize, bool bLocked) const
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
		P.Frame(X, Y + Bob, W, H, bLocked ? CwCol::A(CwCol::Mustard, 0.55f) : CwCol::Mustard, FLinearColor(0.22f, 0.13f, 0.08f, 0.96f), 4.f);
		const float Nudge = 3.f * (0.5f + 0.5f * FMath::Sin(P.Now * 10.0));
		P.Text(TEXT("▶"), X + Pad + Nudge, FPainter::CapTop(CY, FontSize), FontSize, CwCol::Mustard);
	}
	else
	{
		P.Frame(X, Y, W, H, CwCol::Edge, bLocked ? FLinearColor(0.07f, 0.05f, 0.09f, 0.92f) : CwCol::Panel, 4.f);
	}
	P.TextFit(Label, X + W * 0.5f, FPainter::CapTop(CY, FontSize), FontSize, W - 2.f * Gutter, bLocked ? CwCol::Muted : bSel ? CwCol::Cream : CwCol::Soft, 0.5f);
	if (bLocked)
	{
		// a small padlock in the right-hand gutter
		const float LW = FMath::Max(16.f, FontSize * 0.62f), T = FMath::Max(3.f, FMath::RoundToFloat(LW * 0.17f));
		const float LX = X + W - Pad - LW, LY = CY - LW * 0.5f;
		const float BodyH = LW * 0.6f, BodyY = LY + LW - BodyH;
		const FLinearColor LC = CwCol::Muted;
		P.Box(LX + LW * 0.18f, LY, LW * 0.64f, T, LC);
		P.Box(LX + LW * 0.18f, LY, T, BodyY - LY, LC);
		P.Box(LX + LW * 0.82f - T, LY, T, BodyY - LY, LC);
		P.Box(LX, BodyY, LW, BodyH, LC);
		P.Box(LX + LW * 0.5f - T * 0.5f, BodyY + BodyH * 0.28f, T, BodyH * 0.44f, CwCol::Ink);
	}
}

void SCramwichScreen::PaintStepBadge(FPainter& P, float CX, float CY, float Size, int32 Num, int32 Look) const
{
	const float X = CX - Size * 0.5f, Y = CY - Size * 0.5f;
	if (Look == 0)
	{
		// done: green, with a tick
		P.Box(X + 6.f, Y + 6.f, Size, Size, CwCol::Shadow);
		P.Box(X, Y, Size, Size, CwCol::Ink);
		P.Box(X + 3.f, Y + 3.f, Size - 6.f, Size - 6.f, CwCol::Lettuce);
		const float T = FMath::Max(4.f, Size * 0.13f);
		const FVector2D A(CX - Size * 0.27f, CY + Size * 0.01f), B(CX - Size * 0.07f, CY + Size * 0.21f), C(CX + Size * 0.28f, CY - Size * 0.2f);
		P.Line(A, B, CwCol::Ink, T);
		P.Line(B - FVector2D(T * 0.35f, -T * 0.35f), C, CwCol::Ink, T);
	}
	else if (Look == 1)
	{
		// the step to do now
		const float Pulse = 0.7f + 0.3f * FMath::Sin(P.Now * 5.0);
		P.Frame(X, Y, Size, Size, CwCol::A(CwCol::Mustard, Pulse), FLinearColor(0.22f, 0.13f, 0.08f, 0.96f), 4.f);
		P.Text(FString::FromInt(Num), CX, FPainter::CapTop(CY, CwType::Label), CwType::Label, CwCol::Mustard, 0.5f, false);
	}
	else
	{
		P.Frame(X, Y, Size, Size, CwCol::Edge, CwCol::Panel, 4.f);
		P.Text(FString::FromInt(Num), CX, FPainter::CapTop(CY, CwType::Label), CwType::Label, CwCol::Muted, 0.5f, false);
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
		P.Body(TEXT("A sandwich survivor  ·  Fridge edition"), CwLay::TitleX + 4.f, 92.f + LH + 14.f, CwType::Lede,
			CwCol::A(CwCol::Cream, FMath::Clamp(T * 2.f - 0.4f, 0.f, 1.f)), 0.f, true);

		// Three numbered steps to a first run: the key, the Reviewer, then PLAY. A step that isn't open yet is locked;
		// when one is done the next is picked out.
		UCramwichGameInstance* TI = GI();
		const int32 Step = TI ? TI->GetSetupStep() : 2;
		if (Step != TitleStep)
		{
			TitleStep = Step;
			Sel = Step;
		}
		TArray<FItem> Items;
		BuildItems(Items);
		const double SinceLock = P.Now - LockedAt;
		const float BadgeS = 44.f, BadgeDX = 42.f;
		for (int32 i = 0; i + 1 < 3 && i + 1 < Items.Num(); ++i)
		{
			// the rail between two step numbers: green once the first of them is done
			const float D = EaseOut((T - 0.3f - i * 0.07f) / 0.35f);
			const float BX = Items[i].Pos.X - (1.f - D) * 600.f - BadgeDX;
			const float Y0 = Items[i].Pos.Y + Items[i].Size.Y * 0.5f, Y1 = Items[i + 1].Pos.Y + Items[i + 1].Size.Y * 0.5f;
			P.Box(BX - 3.f, Y0, 6.f, Y1 - Y0, i < Step ? CwCol::Lettuce : CwCol::Edge);
		}
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			FItem It = Items[i];
			const float D = EaseOut((T - 0.3f - i * 0.07f) / 0.35f);
			It.Pos.X -= (1.f - D) * 600.f;
			const bool bLocked = (It.Id == ECwItem::Reviewer && Step == 0) || (It.Id == ECwItem::Play && Step < 2);
			if (It.Id == LockedItem && SinceLock < 0.45)
			{
				It.Pos.X += FMath::Sin(SinceLock * 55.0) * 10.f * (1.f - SinceLock / 0.45);
			}
			if (i < 3)
			{
				PaintStepBadge(P, It.Pos.X - BadgeDX, It.Pos.Y + It.Size.Y * 0.5f, BadgeS, i + 1, i < Step ? 0 : i == Step ? 1 : 2);
			}
			PaintMenuButton(P, It, TitleLabel(It.Id), i == Sel, CwType::Menu, bLocked);
		}
		// what the questions come from: the player's reviewer, the sample, or one being made right now
		if (UCramwichGameInstance* I = GI())
		{
			const float SCY = CwLay::TitleTop + 5.f * CwLay::TitlePitch + CwLay::TitleGap + CwLay::TitleBtnH + 30.f;
			const float SA = FMath::Clamp((T - 0.75f) * 3.f, 0.f, 1.f);
			FString Line;
			FLinearColor C = CwCol::Cream;
			if (LockedItem != ECwItem::None && SinceLock < 3.0)
			{
				// a locked step was pressed: what has to come first
				Line = Step == 0 ? TEXT("Add your Gemini key first: step 1.") : TEXT("Upload your notes first: step 2.");
				C = CwCol::Tomato;
			}
			else if (I->IsMakingQuestions())
			{
				Line = FString::Printf(TEXT("Making questions from %s..."), *Cramwich::ForDisplay(I->GetMakerStatus().FileName));
				C = CwCol::A(CwCol::Mustard, 0.75f + 0.25f * FMath::Sin(P.Now * 4.0));
			}
			else if (Step == 0)
			{
				Line = TEXT("Start here: get your free Gemini key.");
				C = CwCol::Mustard;
			}
			else if (Step == 1)
			{
				Line = TEXT("Next: upload your notes in the Reviewer.");
				C = CwCol::Mustard;
			}
			else
			{
				Line = FString::Printf(TEXT("Studying: %s"), *Cramwich::ForDisplay(I->GetBank().Title));
			}
			P.BodyFit(Line, CwLay::TitleX + 4.f, FPainter::CapTop(SCY, CwType::Body), CwType::Body, 760.f, CwCol::A(C, SA), 0.f, true);
			// whose questions and best runs these are
			if (!I->GetAccountEmail().IsEmpty() || I->HasPlayerKey())
			{
				const FString Who = I->HasPlayerKey() ? TEXT("Your Gemini key ") + I->GetMaskedKey()
					: I->IsSignedIn() ? TEXT("Signed in as ") + I->GetAccountEmail()
					: I->GetAccountEmail() + TEXT("  ·  sign in again in the Reviewer");
				P.BodyFit(Who, CwLay::TitleX + 4.f, FPainter::CapTop(SCY + 34.f, CwType::Body), CwType::Body, 760.f, CwCol::A(CwCol::Muted, SA), 0.f, true);
			}
		}
	}
	const float FootCY = 1045.f;
	if (UCramwichGameInstance* I = GI())
	{
		if (UCramwichRecords* S = I->GetRecords(); S && S->Runs > 0)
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
			P.Box(X + 12.f, Y + 12.f, W - 24.f, 46.f, CwCol::A(RC, 0.9f));
			P.Text(Cramwich::RarityName(O.Rarity), MX, FPainter::CapTop(Y + 35.f, CwType::Head), CwType::Head, CwCol::Cream, 0.5f);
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
		if (UCramwichRecords* S = I->GetRecords())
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
		TEXT("Answer the card's question to keep it. Rarer cards ask harder ones."),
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

// ---------------------------------------------------------------- the question after a card

/** Text colour inside a quiz box of this look. */
static FLinearColor QuizText(int32 Look)
{
	return Look == 6 ? CwCol::A(CwCol::Muted, 0.85f) : CwCol::Cream;
}

void SCramwichScreen::PaintQuizBox(FPainter& P, const FItem& It, int32 Look, bool bFocus) const
{
	const float X = It.Pos.X, Y = It.Pos.Y, W = It.Size.X, H = It.Size.Y;
	FLinearColor Border = CwCol::Edge;
	FLinearColor Fill(0.13f, 0.09f, 0.16f, 0.96f);
	switch (Look)
	{
	case 1: Border = CwCol::Mustard; Fill = FLinearColor(0.22f, 0.13f, 0.08f, 0.96f); break;
	case 2: Border = CwCol::Sky; Fill = FLinearColor(0.07f, 0.15f, 0.21f, 0.96f); break;
	case 3: Border = CwCol::Lettuce; Fill = FLinearColor(0.1f, 0.21f, 0.08f, 0.96f); break;
	case 4: Border = CwCol::Tomato; Fill = FLinearColor(0.25f, 0.07f, 0.06f, 0.96f); break;
	case 5: Border = CwCol::Lettuce; Fill = CwCol::Panel; break;
	case 6: Border = CwCol::A(CwCol::Edge, 0.6f); Fill = FLinearColor(0.09f, 0.06f, 0.11f, 0.9f); break;
	default: break;
	}
	P.Frame(X, Y, W, H, Border, Fill, (Look == 0 || Look == 6) ? 3.f : 4.f);
	if (bFocus)
	{
		// the keyboard / gamepad cursor: a bright ring outside the box, apart from what is picked (the box itself)
		P.Ring(X, Y, W, H, 7.f, 4.f, CwCol::A(CwCol::Cream, 0.75f + 0.25f * FMath::Sin(P.Now * 6.0)));
	}
}

void SCramwichScreen::PaintQuestion(FPainter& P) const
{
	ACramwichGameMode* G = GM();
	const FCwQuestion& Q = G->GetQuiz();
	const FCwAnswer& A = G->GetQuizInput();
	const FUpgradeOffer& O = G->GetQuizOffer();
	const bool bDone = G->IsQuizAnswered();
	const bool bRight = G->WasQuizCorrect();
	const float T = G->RealTime() - G->GetQuizShownTime();
	const float TA = bDone ? G->RealTime() - G->GetQuizAnsweredTime() : 0.f;
	const FLinearColor RC = Cramwich::RarityColor(O.Rarity);

	FQuizLayout L;
	QuizLayout(L);
	TArray<FItem> Items;
	BuildItems(Items);
	const ECwItem FocusId = Items.IsValidIndex(Sel) ? Items[Sel].Id : ECwItem::None;
	// it all slides up into place; the hit boxes are where it lands, and clicks wait until it has
	const float DY = (1.f - EaseOut(T / 0.25f)) * 90.f;
	auto Sh = [DY](FItem It) { It.Pos.Y += DY; return It; };
	// it grows to fit the result once the answer is in (the answers above it stay put)
	const float Grow = bDone ? EaseOut(TA / 0.22f) : 0.f;
	const float X = L.X, Y = L.Y + DY, W = L.W, H = FMath::Lerp(L.H0, L.H, Grow), IW = W - 2.f * L.Pad, CX = X + W * 0.5f;
	auto Mid = [](const FItem& It) { return It.Pos.Y + It.Size.Y * 0.5f; };
	auto Mark = [&](const FItem& It, bool bOk)
	{
		const float MX = It.Pos.X + It.Size.X - 32.f, MY = Mid(It);
		if (bOk) P.Tick(MX, MY, 22.f, CwCol::Lettuce);
		else P.Cross(MX, MY, 22.f, CwCol::Tomato);
	};

	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.74f * EaseOut(T / 0.2f)));
	P.Frame(X, Y, W, H, RC, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);

	// band, in the card's rarity colour: the kind of question on the left, what a right answer wins on the right.
	// Then the question, which is what to read first.
	const float BandY = Y + 18.f, BandH = 48.f, BandCY = BandY + BandH * 0.5f;
	P.Box(X + 18.f, BandY, W - 36.f, BandH, CwCol::A(RC, 0.9f));
	P.TextFit(Cramwich::FormatName(Q.Format), X + 36.f, FPainter::CapTop(BandCY, CwType::Head), CwType::Head, W * 0.45f, CwCol::Cream);
	const float IconS = 36.f, IconX = X + W - 36.f - IconS;
	P.Image(IconBrush(Cramwich::OfferIcon(O)), IconX, BandCY - IconS * 0.5f, IconS, IconS);
	P.TextFit(TEXT("WIN  ") + Cramwich::OfferName(O), IconX - 12.f, FPainter::CapTop(BandCY, CwType::Head), CwType::Head, W * 0.4f, CwCol::Cream, 1.f);

	for (int32 i = 0; i < L.PromptLines.Num(); ++i)
	{
		P.BodyFit(L.PromptLines[i], CX, L.PromptY + DY + i * L.PromptLH, L.PromptSize, IW, CwCol::Cream, 0.5f);
	}

	switch (Q.Format)
	{
	case EQuizFormat::TrueFalse:
	{
		const int32 RightK = Q.bAnswerTrue ? 0 : 1;
		for (const FItem& It0 : L.Answers)
		{
			const FItem It = Sh(It0);
			const int32 k = (int32)It.Id - (int32)ECwItem::QAns0;
			int32 Look = A.Choice == k ? 1 : 0;
			if (bDone) Look = k == RightK ? 3 : (k == A.Choice ? 4 : 6);
			PaintQuizBox(P, It, Look, !bDone && It.Id == FocusId);
			P.Text(k == 0 ? TEXT("TRUE") : TEXT("FALSE"), It.Pos.X + It.Size.X * 0.5f, FPainter::CapTop(Mid(It), CwType::Menu), CwType::Menu,
				QuizText(Look), 0.5f);
			if (Look == 3 || Look == 4) Mark(It, Look == 3);
		}
		break;
	}
	case EQuizFormat::MultipleChoice:
	{
		const int32 RightK = Q.Correct.Num() > 0 ? Q.Correct[0] : -1;
		for (const FItem& It0 : L.Answers)
		{
			const FItem It = Sh(It0);
			const int32 k = (int32)It.Id - (int32)ECwItem::QAns0;
			if (!Q.Choices.IsValidIndex(k)) continue;
			int32 Look = A.Choice == k ? 1 : 0;
			if (bDone) Look = k == RightK ? 3 : (k == A.Choice ? 4 : 6);
			const bool bFocus = !bDone && It.Id == FocusId;
			PaintQuizBox(P, It, Look, bFocus);
			// letter badge, then the choice (shrinking a little, up to three lines)
			const float Bd = 52.f, BX = It.Pos.X + 18.f, BCY = Mid(It);
			const bool bLit = Look == 1 || Look == 3 || Look == 4 || bFocus;
			const FLinearColor BadgeC = Look == 3 ? CwCol::Lettuce : Look == 4 ? CwCol::Tomato : bLit ? CwCol::Mustard
				: Look == 6 ? CwCol::A(CwCol::Edge, 0.6f) : CwCol::Edge;
			P.Box(BX, BCY - Bd * 0.5f, Bd, Bd, BadgeC);
			P.Text(FString::Chr(TEXT('A') + k), BX + Bd * 0.5f, FPainter::CapTop(BCY, CwType::Head), CwType::Head,
				bLit ? CwCol::Ink : QuizText(Look), 0.5f, false);
			const float TX = BX + Bd + 20.f, TW = It.Pos.X + It.Size.X - 60.f - TX;
			P.ParaMid(Cramwich::ForDisplay(Q.Choices[k]), TX, BCY, 24.f, TW, QuizText(Look), 0.f, 3);
			if (Look == 3 || Look == 4) Mark(It, Look == 3);
		}
		break;
	}
	case EQuizFormat::Matching:
	{
		const int32 N = FMath::Min(L.Answers.Num() / 2, FMath::Min(Q.Terms.Num(), Q.Matches.Num()));
		auto TermIt = [&](int32 t) { return Sh(L.Answers[t]); };
		auto MeanIt = [&](int32 m) { return Sh(L.Answers[N + m]); };
		auto Key = [&](int32 t) { return Q.MatchKey.IsValidIndex(t) ? Q.MatchKey[t] : -1; };
		auto Linked = [&](int32 t) { return A.MatchOf.IsValidIndex(t) ? A.MatchOf[t] : -1; };
		FString Row = TEXT("Pick a term, then the meaning that goes with it.");
		if (bDone)
		{
			int32 Ok = 0;
			for (int32 t = 0; t < N; ++t) Ok += Linked(t) == Key(t) ? 1 : 0;
			Row = FString::Printf(TEXT("%d of %d pairs right"), Ok, N);
		}
		P.BodyFit(Row, CX, FPainter::CapTop(L.CountY + DY, CwType::Body), CwType::Body, IW, CwCol::Muted, 0.5f);
		// the links go under the boxes: each pair in its own colour, then right (green) and wrong (red) once checked
		auto From = [&](int32 t) { const FItem It = TermIt(t); return FVector2D(It.Pos.X + It.Size.X, Mid(It)); };
		auto To = [&](int32 m) { const FItem It = MeanIt(m); return FVector2D(It.Pos.X, Mid(It)); };
		for (int32 t = 0; t < N; ++t)
		{
			const int32 m = Linked(t), k = Key(t);
			if (bDone)
			{
				if (m >= 0 && m < N && m != k) P.Line(From(t), To(m), CwCol::A(CwCol::Tomato, 0.55f), 4.f);
				if (k >= 0 && k < N) P.Line(From(t), To(k), CwCol::Lettuce, 5.f);
			}
			else if (m >= 0 && m < N)
			{
				P.Line(From(t), To(m), CwPair::Col[t], 5.f);
			}
		}
		const float Bd = 44.f;
		for (int32 t = 0; t < N; ++t)
		{
			const FItem It = TermIt(t);
			int32 Look = A.ActiveTerm == t ? 2 : 0;
			if (bDone) Look = Linked(t) == Key(t) ? 3 : 4;
			PaintQuizBox(P, It, Look, !bDone && It.Id == FocusId);
			const float BX = It.Pos.X + 18.f, BCY = Mid(It);
			P.Box(BX, BCY - Bd * 0.5f, Bd, Bd, CwPair::Col[t]);
			P.Text(FString::FromInt(t + 1), BX + Bd * 0.5f, FPainter::CapTop(BCY, CwType::Head), CwType::Head, CwCol::Ink, 0.5f, false);
			const float TX = BX + Bd + 16.f;
			P.ParaMid(Cramwich::ForDisplay(Q.Terms[t]), TX, BCY, 22.f, It.Pos.X + It.Size.X - 56.f - TX, CwCol::Cream, 0.f, 2);
			if (bDone) Mark(It, Look == 3);
		}
		for (int32 m = 0; m < N; ++m)
		{
			const FItem It = MeanIt(m);
			const int32 PairedTerm = A.MatchOf.Find(m);
			int32 Look = A.ActiveMatch == m ? 2 : 0;
			if (bDone) Look = (PairedTerm != INDEX_NONE && Key(PairedTerm) == m) ? 3 : 4;
			PaintQuizBox(P, It, Look, !bDone && It.Id == FocusId);
			// the slot shows which term this meaning is paired with
			const float BX = It.Pos.X + 18.f, BCY = Mid(It);
			if (PairedTerm != INDEX_NONE && PairedTerm < 4)
			{
				P.Box(BX, BCY - Bd * 0.5f, Bd, Bd, CwPair::Col[PairedTerm]);
				P.Text(FString::FromInt(PairedTerm + 1), BX + Bd * 0.5f, FPainter::CapTop(BCY, CwType::Head), CwType::Head, CwCol::Ink, 0.5f, false);
			}
			else
			{
				P.Box(BX, BCY - Bd * 0.5f, Bd, Bd, Look == 2 ? CwCol::Sky : CwCol::Edge);
				P.Box(BX + 4.f, BCY - Bd * 0.5f + 4.f, Bd - 8.f, Bd - 8.f, FLinearColor(0.06f, 0.04f, 0.08f, 1.f));
			}
			const float TX = BX + Bd + 16.f;
			P.ParaMid(Cramwich::ForDisplay(Q.Matches[m]), TX, BCY, 20.f, It.Pos.X + It.Size.X - 24.f - TX, CwCol::Cream, 0.f, 2, 1.45f);
		}
		break;
	}
	case EQuizFormat::Enumeration:
	{
		const int32 Need = Cramwich::PickCount(Q);
		int32 Have = 0;
		for (const bool b : A.Picked) Have += b ? 1 : 0;
		// PICK N, and how many are ticked so far
		const FString PickT = FString::Printf(TEXT("PICK %d"), Need);
		const FString CountT = FString::Printf(TEXT("%d / %d"), Have, Need);
		const FLinearColor CC = bDone ? CwCol::Muted : Have < Need ? CwCol::Mustard : Have == Need ? CwCol::Lettuce : CwCol::Tomato;
		const float PW = P.Measure(PickT, CwType::Head).X, CW = P.Measure(CountT, CwType::Head).X, Gap = 36.f;
		const float GX = CX - (PW + Gap + CW) * 0.5f, RowCY = L.CountY + DY;
		P.Text(PickT, GX, FPainter::CapTop(RowCY, CwType::Head), CwType::Head, CwCol::Cream);
		P.Text(CountT, GX + PW + Gap, FPainter::CapTop(RowCY, CwType::Head), CwType::Head, CC);
		for (const FItem& It0 : L.Answers)
		{
			const FItem It = Sh(It0);
			const int32 k = (int32)It.Id - (int32)ECwItem::QAns0;
			if (!Q.Choices.IsValidIndex(k)) continue;
			const bool bPick = A.Picked.IsValidIndex(k) && A.Picked[k];
			const bool bKey = Q.Correct.Contains(k);
			int32 Look = bPick ? 1 : 0;
			if (bDone) Look = bPick ? (bKey ? 3 : 4) : (bKey ? 5 : 6);
			PaintQuizBox(P, It, Look, !bDone && It.Id == FocusId);
			// a tick box: filled when picked; once checked, a cross for a wrong pick and a faint tick for a missed one
			const float Bx = 34.f, BX = It.Pos.X + 20.f, BCY = Mid(It);
			const FLinearColor Ring = Look == 1 ? CwCol::Mustard : (Look == 3 || Look == 5) ? CwCol::Lettuce : Look == 4 ? CwCol::Tomato
				: Look == 6 ? CwCol::A(CwCol::Edge, 0.6f) : CwCol::Soft;
			P.Box(BX, BCY - Bx * 0.5f, Bx, Bx, Ring);
			P.Box(BX + 4.f, BCY - Bx * 0.5f + 4.f, Bx - 8.f, Bx - 8.f, bPick ? Ring : FLinearColor(0.06f, 0.04f, 0.08f, 1.f));
			if (Look == 4) P.Cross(BX + Bx * 0.5f, BCY, 16.f, CwCol::Ink);
			else if (bPick) P.Tick(BX + Bx * 0.5f, BCY, 18.f, CwCol::Ink);
			else if (Look == 5) P.Tick(BX + Bx * 0.5f, BCY, 18.f, CwCol::A(CwCol::Lettuce, 0.8f));
			const float TX = BX + Bx + 20.f;
			P.ParaMid(Cramwich::ForDisplay(Q.Choices[k]), TX, BCY, 20.f, It.Pos.X + It.Size.X - 24.f - TX, QuizText(Look), 0.f, 2, 1.45f);
		}
		break;
	}
	case EQuizFormat::Identification:
	{
		if (L.Answers.Num() == 0) break;
		// only the box and a caret: no hints of any kind
		const FItem It = Sh(L.Answers[0]);
		const int32 Look = bDone ? (bRight ? 3 : 4) : 2;
		PaintQuizBox(P, It, Look, false);
		const float Sz = 30.f, TX = It.Pos.X + 28.f, MaxW = It.Size.X - 56.f - (bDone ? 44.f : 12.f), BCY = Mid(It);
		FString Shown = A.Typed;
		if (P.Measure(Shown, Sz, false, true).X > MaxW)
		{
			// a long answer shows its end, where the typing is
			while (!Shown.IsEmpty() && P.Measure(TEXT("...") + Shown, Sz, false, true).X > MaxW) Shown = Shown.RightChop(1);
			Shown = TEXT("...") + Shown;
		}
		P.Body(Shown, TX, FPainter::CapTop(BCY, Sz), Sz, CwCol::Cream);
		if (!bDone && FMath::Fmod(P.Now, 1.0) < 0.6)
		{
			const float CaretX = TX + (Shown.IsEmpty() ? 0.f : P.Measure(Shown, Sz, false, true).X + 4.f);
			P.Box(CaretX, BCY - Sz * 0.6f, 4.f, Sz * 1.2f, CwCol::Sky);
		}
		if (bDone)
		{
			Mark(It, bRight);
			// the answer as written, whenever what was typed differs from it
			if (Cramwich::NormalizeAnswer(A.Typed) != Cramwich::NormalizeAnswer(Q.Answer))
			{
				const FString Ans = Cramwich::ForDisplay(Q.Answer);
				const float ACY = It.Pos.Y + It.Size.Y + 32.f;
				const float LW = P.Measure(TEXT("ANSWER"), CwType::Label).X, G2 = 18.f;
				const float AW = FMath::Min(P.Measure(Ans, 24.f, false, true).X, IW - LW - G2);
				const float AX0 = CX - (LW + G2 + AW) * 0.5f;
				P.Text(TEXT("ANSWER"), AX0, FPainter::CapTop(ACY, CwType::Label), CwType::Label, CwCol::Muted);
				P.BodyFit(Ans, AX0 + LW + G2, FPainter::CapTop(ACY, 24.f), 24.f, IW - LW - G2, CwCol::Lettuce);
			}
		}
		break;
	}
	default:
		break;
	}

	if (!bDone)
	{
		if (Q.Format != EQuizFormat::TrueFalse && Q.Format != EQuizFormat::MultipleChoice)
		{
			const FItem It = Sh(L.Check);
			if (G->CanSubmitQuiz())
			{
				PaintMenuButton(P, It, TEXT("CHECK"), It.Id == FocusId, CwType::Head);
			}
			else
			{
				// not every answer is in yet
				P.Frame(It.Pos.X, It.Pos.Y, It.Size.X, It.Size.Y, CwCol::A(CwCol::Edge, 0.6f), FLinearColor(0.09f, 0.06f, 0.11f, 0.85f), 4.f);
				if (It.Id == FocusId)
				{
					P.Ring(It.Pos.X, It.Pos.Y, It.Size.X, It.Size.Y, 7.f, 4.f, CwCol::A(CwCol::Cream, 0.5f));
				}
				P.Text(TEXT("CHECK"), It.Pos.X + It.Size.X * 0.5f, FPainter::CapTop(Mid(It), CwType::Head), CwType::Head,
					CwCol::A(CwCol::Muted, 0.6f), 0.5f);
			}
		}
		return;
	}

	// Checked. Right: the prize pops up beside CORRECT! and what it won. Wrong: NOT QUITE. Then why (and the line of
	// notes it came from, when that says something new), then CONTINUE where CHECK was.
	const float RA = EaseOut((TA - 0.06f) / 0.25f);
	const float RW = FMath::Min(IW, CwLay::QuizTextW);
	const float RY = L.ResultY + DY, Bottom = Sh(L.Continue).Pos.Y - 12.f;
	const float VS = 36.f * (0.9f + 0.1f * EaseBack(TA / 0.3f));
	if (bRight)
	{
		const FString Lv = O.CurrentLevel == 0 ? FString(TEXT("NEW!")) : FString::Printf(TEXT("LV %d"), O.CurrentLevel + 1);
		const FString Prize = FString::Printf(TEXT("+ %s  %s"), *Cramwich::OfferName(O), *Lv);
		const float Tile = CwLay::PrizeTile, TileGap = 26.f;
		const float GW = Tile + TileGap + FMath::Max(P.Measure(TEXT("CORRECT!"), 36.f).X, P.Measure(Prize, CwType::Head).X);
		const float GX = CX - GW * 0.5f, TCX = GX + Tile * 0.5f, TCY = RY + Tile * 0.5f;
		// a burst of crumbs, once, from behind the prize
		const float Burst = FMath::Clamp(TA / 0.6f, 0.f, 1.f);
		if (Burst < 1.f)
		{
			for (int32 k = 0; k < 10; ++k)
			{
				const float Ang = FMath::DegreesToRadians(18.f + 36.f * k);
				const float Dist = Tile * 0.4f + 78.f * EaseOut(Burst);
				const float Sz = 4.f + 9.f * (1.f - Burst);
				P.Box(TCX + FMath::Cos(Ang) * Dist - Sz * 0.5f, TCY + FMath::Sin(Ang) * Dist - Sz * 0.5f, Sz, Sz,
					CwCol::A(k % 2 ? RC : CwCol::Mustard, 1.f - Burst));
			}
		}
		// the prize itself, on a plate in the card's colour, popping in
		const float TS = Tile * FMath::Max(0.f, EaseBack(TA / 0.35f));
		if (TS > 24.f)
		{
			P.Frame(TCX - TS * 0.5f, TCY - TS * 0.5f, TS, TS, RC, FLinearColor(0.17f, 0.12f, 0.21f, 1.f), 4.f);
			P.Image(IconBrush(Cramwich::OfferIcon(O)), TCX - TS * 0.38f, TCY - TS * 0.38f, TS * 0.76f, TS * 0.76f);
		}
		const float TX = GX + Tile + TileGap;
		P.Text(TEXT("CORRECT!"), TX, FPainter::CapTop(TCY - 19.f, VS), VS, CwCol::A(CwCol::Lettuce, RA));
		P.Text(Prize, TX, FPainter::CapTop(TCY + 26.f, CwType::Head), CwType::Head, CwCol::A(CwCol::Mustard, RA));
	}
	else
	{
		P.Text(TEXT("NOT QUITE"), CX, FPainter::CapTop(RY + CwLay::VerdictH * 0.5f, VS), VS, CwCol::A(CwCol::Tomato, RA), 0.5f);
	}
	const float LH = CwType::Body * 1.65f;
	float EY = L.TextY + DY;
	EY += P.ParaClip(Cramwich::ForDisplay(Q.Explanation), CX, EY, CwType::Body, RW, CwCol::A(CwCol::Cream, RA),
		FMath::Min(L.ExLines, FMath::FloorToInt((Bottom - EY) / LH)), 1.65f, 0.5f);
	if (L.QuoteLines > 0)
	{
		const float QY = EY + 6.f;
		if (FMath::FloorToInt((Bottom - QY) / LH) >= L.QuoteLines)
		{
			P.ParaClip(FString::Printf(TEXT("Your notes: \"%s\""), *Cramwich::ForDisplay(Q.Quote)), CX, QY, CwType::Body, RW, CwCol::A(CwCol::Muted, RA),
				L.QuoteLines, 1.65f, 0.5f);
		}
	}
	// CONTINUE rides the panel's bottom edge as it grows, and lights up once it will work
	FItem Cont = Sh(L.Continue);
	Cont.Pos.Y = Y + H - L.Pad - CwLay::BtnH;
	PaintMenuButton(P, Cont, TEXT("CONTINUE"), TA >= 0.35f, CwType::Head);
}

// ---------------------------------------------------------------- reviewer

void SCramwichScreen::PaintKey(FPainter& P) const
{
	// Step 1 of the title's three: a free Gemini key (or a Google sign-in, where this copy has it). Before: what to do,
	// in three numbered steps. After: that it worked, so plainly nobody has to wonder, and the way on to the Reviewer.
	UCramwichGameInstance* I = GI();
	if (!I)
	{
		return;
	}
	const ECwSignIn SI = I->GetSignInState();
	const ECwKeyState KS = I->GetKeyState();
	const float CX = P.VW * 0.5f, W = CwLay::RevW, H = CwLay::RevH, X = CX - W * 0.5f, Y = CwLay::RevY;
	const float IW = W - 112.f, TW = FMath::Min(IW, 1000.f);
	const bool bReady = SI != ECwSignIn::SigningIn && I->CanMakeQuestions();
	const double Since = I->GetKeySavedAt() > 0.0 ? P.Now - I->GetKeySavedAt() : 99.0;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f));
	// the frame flashes green for a moment when a key has just been saved
	const float Flash = bReady ? FMath::Clamp(1.f - (float)Since / 1.2f, 0.f, 1.f) : 0.f;
	P.Frame(X, Y, W, H, FMath::Lerp(CwCol::Crust, CwCol::Lettuce, Flash), FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);
	P.Text(TEXT("STEP 1 OF 3"), X + 40.f, FPainter::CapTop(Y + 44.f, CwType::Label), CwType::Label, bReady ? CwCol::Lettuce : CwCol::Mustard);
	P.Text(TEXT("GEMINI KEY"), CX, FPainter::CapTop(Y + 64.f, CwType::Hero), CwType::Hero, CwCol::Mustard, 0.5f);
	P.BodyFit(TEXT("Gemini turns your notes into questions. A key is free, and it stays on this computer."), CX,
		FPainter::CapTop(Y + 126.f, CwType::Body), CwType::Body, IW, CwCol::Soft, 0.5f);

	FString Head, Body;
	FLinearColor HeadC = CwCol::Mustard;
	float HeadY = Y + 418.f;
	if (bReady)
	{
		// a big tick that pops in, with a ring spreading from it, when the key has just been saved
		const float TickY = Y + 268.f;
		const float Pop = Since < 0.6 ? EaseBack(FMath::Min(1.f, (float)Since / 0.4f)) : 1.f;
		if (Since < 0.6)
		{
			// stays clear of the heading under it
			const float R = 128.f + (float)Since * 120.f, A = 0.8f * (1.f - (float)Since / 0.6f);
			const FLinearColor RC = CwCol::A(CwCol::Lettuce, A);
			P.Box(CX - R * 0.5f, TickY - R * 0.5f, R, 5.f, RC);
			P.Box(CX - R * 0.5f, TickY + R * 0.5f - 5.f, R, 5.f, RC);
			P.Box(CX - R * 0.5f, TickY - R * 0.5f, 5.f, R, RC);
			P.Box(CX + R * 0.5f - 5.f, TickY - R * 0.5f, 5.f, R, RC);
		}
		PaintStepBadge(P, CX, TickY, FMath::Max(8.f, 128.f * Pop), 1, 0);
		HeadC = CwCol::Lettuce;
		HeadY = Y + 386.f;
		if (I->IsSignedIn())
		{
			Head = TEXT("SIGNED IN");
			Body = TEXT("Questions are made with ") + (I->GetAccountEmail().IsEmpty() ? FString(TEXT("your Google account")) : I->GetAccountEmail()) + TEXT(".");
		}
		else if (I->HasPlayerKey() && KS == ECwKeyState::Unverified)
		{
			Head = TEXT("KEY SAVED");
			HeadC = CwCol::Mustard;
			Body = I->GetKeyMessage();
		}
		else if (I->HasPlayerKey() && KS == ECwKeyState::Works)
		{
			Head = TEXT("KEY SAVED");
			Body = TEXT("Google accepted your key ") + I->GetMaskedKey() + TEXT(". Step 1 is done.");
		}
		else if (I->HasPlayerKey())
		{
			Head = TEXT("YOUR KEY IS READY");
			Body = TEXT("Your key ") + I->GetMaskedKey() + TEXT(" is saved on this computer.");
		}
		else
		{
			Head = TEXT("DEVELOPER KEY");
			Body = TEXT("Using the Gemini key from ") + I->GetDevKeySource() + TEXT(".");
		}
	}
	else
	{
		// three numbered steps: the one to do now is picked out (the game can't see the copying, so after GET KEY the
		// last two are both "now")
		static const TCHAR* Rows[] = {
			TEXT("Press GET KEY to open Google AI Studio."),
			TEXT("Sign in with Google, create a key, and copy it."),
			TEXT("Come back here and press PASTE KEY.") };
		// the block is as wide as its longest line, and centred
		float TextW = 0.f;
		for (const TCHAR* R : Rows)
		{
			TextW = FMath::Max(TextW, P.Measure(R, CwType::Body, false, true).X);
		}
		const float RowW = FMath::Min(TextW + 64.f, IW), RX = CX - RowW * 0.5f;
		for (int32 r = 0; r < 3; ++r)
		{
			const float RY = Y + 212.f + r * 62.f;
			const int32 Look = bKeyPageOpened ? (r == 0 ? 0 : 1) : (r == 0 ? 1 : 2);
			PaintStepBadge(P, RX + 22.f, RY, 44.f, r + 1, Look);
			P.BodyFit(Rows[r], RX + 64.f, FPainter::CapTop(RY, CwType::Body), CwType::Body, RowW - 64.f, Look == 2 ? CwCol::Soft : CwCol::Cream, 0.f);
		}
		if (SI == ECwSignIn::SigningIn)
		{
			Head = TEXT("CONTINUE IN YOUR BROWSER");
			HeadC = CwCol::Sky;
			Body = TEXT("Choose your Google account on the page that just opened, then come back here.");
		}
		else if (KS == ECwKeyState::Checking)
		{
			Head = TEXT("CHECKING YOUR KEY...");
			HeadC = CwCol::A(CwCol::Mustard, 0.7f + 0.3f * FMath::Sin(P.Now * 6.0));
		}
		else if (KS == ECwKeyState::Rejected)
		{
			Head = TEXT("THAT KEY DIDN'T WORK");
			HeadC = CwCol::Tomato;
			Body = I->GetKeyMessage();
		}
		else if (!I->GetSignInError().IsEmpty())
		{
			Head = TEXT("SIGN-IN DIDN'T WORK");
			HeadC = CwCol::Tomato;
			Body = I->GetSignInError();
		}
		else if (I->NeedsSignInAgain())
		{
			Head = TEXT("SIGN IN AGAIN");
			Body = TEXT("Google ended your sign-in. Sign in again, or use a key instead.");
		}
		else if (I->IsSignInSetUp())
		{
			Body = TEXT("Or press SIGN IN to use your Google account instead of a key.");
		}
	}
	if (!Head.IsEmpty())
	{
		P.Text(Head, CX, FPainter::CapTop(HeadY, bReady ? 34.f : CwType::Head), bReady ? 34.f : CwType::Head, HeadC, 0.5f);
	}
	if (!Body.IsEmpty())
	{
		const float BodyY = Head.IsEmpty() ? HeadY - 12.f : HeadY + (bReady ? 36.f : 30.f);
		P.ParaClip(Cramwich::ForDisplay(Body), CX, BodyY, CwType::Body, TW, Head.IsEmpty() ? CwCol::Soft : CwCol::Cream, 2, 1.65f, 0.5f);
	}

	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		PaintMenuButton(P, Items[i], RevLabel(Items[i].Id, I), i == Sel, CwType::Head);
	}
}

void SCramwichScreen::PaintReviewer(FPainter& P) const
{
	// One centred column, read top to bottom: what this is, which card asks what, what you are studying, then the one
	// thing to do now (and the buttons that do it).
	UCramwichGameInstance* I = GI();
	if (!I)
	{
		return;
	}
	const FCwQuizBank& B = I->GetBank();
	const bool bBusy = I->IsMakingQuestions();
	const FCwQuizMakerStatus& St = I->GetMakerStatus();
	const ECwSignIn SI = I->GetSignInState();
	const float CX = P.VW * 0.5f, W = CwLay::RevW, H = CwLay::RevH, X = CX - W * 0.5f, Y = CwLay::RevY;
	const float IX = X + 56.f, IW = W - 112.f, TW = FMath::Min(IW, 1000.f);
	const float BtnTop = Y + H - 44.f - CwLay::BtnH;
	P.Box(0, 0, P.VW, 1080.f, FLinearColor(0.02f, 0.01f, 0.04f, 0.6f));
	P.Frame(X, Y, W, H, CwCol::Crust, FLinearColor(0.08f, 0.055f, 0.1f, 0.97f), 6.f);

	const bool bOwn = I->HasOwnBank();
	P.Text(TEXT("STEP 2 OF 3"), X + 40.f, FPainter::CapTop(Y + 44.f, CwType::Label), CwType::Label, bOwn ? CwCol::Lettuce : CwCol::Mustard);
	P.Text(TEXT("REVIEWER"), CX, FPainter::CapTop(Y + 64.f, CwType::Hero), CwType::Hero, CwCol::Mustard, 0.5f);
	P.BodyFit(TEXT("Every card you pick asks a question from your notes. Rarer cards ask harder kinds."), CX,
		FPainter::CapTop(Y + 126.f, CwType::Body), CwType::Body, IW, CwCol::Soft, 0.5f);

	// one column per card rarity: its name in its colour, then the kind of question it asks
	static const TCHAR* Formats[] = { TEXT("True or false"), TEXT("A, B, C or D"), TEXT("Matching"), TEXT("Enumeration"), TEXT("Identification") };
	const float ColY = Y + 164.f, ColH = 86.f, ColGap = 16.f, ColW = (IW - 4.f * ColGap) / 5.f;
	for (int32 r = 0; r < 5; ++r)
	{
		const float CXr = IX + r * (ColW + ColGap), MX = CXr + ColW * 0.5f;
		const FLinearColor RCr = Cramwich::RarityColor((ERarity)r);
		const bool bNone = bOwn && B.Count((EQuizFormat)r) == 0;
		P.Box(CXr, ColY, ColW, ColH, FLinearColor(0.12f, 0.085f, 0.14f, 0.9f));
		P.Box(CXr, ColY, ColW, 4.f, RCr);
		P.TextFit(Cramwich::RarityName((ERarity)r), MX, FPainter::CapTop(ColY + 31.f, CwType::Label), CwType::Label, ColW - 16.f, RCr, 0.5f);
		P.BodyFit(bNone ? FString(Formats[r]) + TEXT(" (none)") : FString(Formats[r]), MX, FPainter::CapTop(ColY + 62.f, CwType::Body), CwType::Body,
			ColW - 16.f, (!bOwn || bNone) ? CwCol::Muted : CwCol::Cream, 0.5f);
	}

	// what the questions come from now
	const float BankY = Y + 308.f;
	if (!bOwn)
	{
		// the sample the self-tests play with doesn't count: a run needs the player's own notes
		P.Text(TEXT("NO NOTES YET"), CX, FPainter::CapTop(BankY, 30.f), 30.f, CwCol::Mustard, 0.5f);
	}
	else
	{
		const FString Title = Cramwich::ForDisplay(B.Title).ToUpper();
		P.TextFit(Title.IsEmpty() ? FString(TEXT("YOUR REVIEWER")) : Title, CX, FPainter::CapTop(BankY, 30.f), 30.f, IW, CwCol::Cream, 0.5f);
		TArray<FString> Bits;
		if (!B.bSample && !B.SourceFile.IsEmpty()) Bits.Add(Cramwich::ForDisplay(B.SourceFile));
		Bits.Add(FString::Printf(TEXT("%d questions"), B.Questions.Num()));
		// how sure the game is that Gemini read this very file; under 90% turns the line mustard
		FLinearColor MetaC = CwCol::Muted;
		if (!B.bSample && B.QuotesChecked > 0)
		{
			Bits.Add(FString::Printf(TEXT("%d of %d quotes found in your file"), B.QuotesFound, B.QuotesChecked));
			if (B.QuotesFound * 10 < B.QuotesChecked * 9) MetaC = CwCol::Mustard;
		}
		P.BodyFit(FString::Join(Bits, TEXT("  ·  ")), CX, FPainter::CapTop(BankY + 40.f, CwType::Body), CwType::Body, IW, MetaC, 0.5f);
	}

	// the one thing to read now: making questions, why the last try failed, that it worked, or what to do next. A
	// message sits a little higher than the progress bar, so three lines of it still leave a clear gap above the
	// account line.
	const float SY = Y + (bBusy ? 412.f : 404.f);
	if (bBusy)
	{
		static const TCHAR* Steps[] = { TEXT("READ"), TEXT("WRITE"), TEXT("CHECK") };
		const int32 Cur = St.Stage == EQuizMakerStage::Reading ? 0 : St.Stage == EQuizMakerStage::Writing ? 1 : 2;
		const FString Clock = Cramwich::FormatTime((float)(P.Now - St.StartedAt));
		const float PW = 140.f, PGap = 12.f, ClockGap = 28.f, ClockW = P.Measure(TEXT("00:00"), CwType::Head).X;
		const float GX = CX - (3.f * PW + 2.f * PGap + ClockGap + ClockW) * 0.5f;
		for (int32 s = 0; s < 3; ++s)
		{
			const float PX = GX + s * (PW + PGap);
			const bool bNow = s == Cur;
			const FLinearColor C = s < Cur ? CwCol::Lettuce : bNow ? CwCol::Mustard : CwCol::Edge;
			P.Box(PX, SY - 20.f, PW, 40.f, CwCol::A(C, bNow ? 0.7f + 0.3f * FMath::Sin(P.Now * 5.0) : 0.95f));
			P.Text(Steps[s], PX + PW * 0.5f, FPainter::CapTop(SY, CwType::Label), CwType::Label, s <= Cur ? CwCol::Ink : CwCol::Soft, 0.5f, false);
		}
		P.Text(Clock, GX + 3.f * PW + 2.f * PGap + ClockGap, FPainter::CapTop(SY, CwType::Head), CwType::Head, CwCol::Cream);
		FString Msg = Cramwich::ForDisplay(St.Message);
		if (St.BytesReceived > 0)
		{
			Msg += FString::Printf(TEXT("  ·  %lld KB"), St.BytesReceived / 1024);
		}
		P.ParaClip(Msg, CX, SY + 36.f, CwType::Body, TW, CwCol::Cream, 2, 1.65f, 0.5f);
	}
	else
	{
		FString Head, Body;
		FLinearColor HeadC = CwCol::Sky;
		if (!I->CanMakeQuestions())
		{
			// the key (or sign-in) is step 1: the button here goes back to it
			Head = TEXT("ADD YOUR KEY FIRST");
			HeadC = CwCol::Mustard;
			Body = bOwn ? TEXT("Your questions are still here. New notes need your Gemini key again.")
				: TEXT("Gemini needs your key to turn notes into questions.");
		}
		else if (!I->GetReviewerError().IsEmpty())
		{
			Head = TEXT("THAT DIDN'T WORK");
			HeadC = CwCol::Tomato;
			Body = I->GetReviewerError() + (bOwn ? TEXT(" Your questions are unchanged.") : TEXT(""));
		}
		else if (bOwn)
		{
			// just made (the line above names the file and counts them), or made before
			Head = TEXT("YOUR QUESTIONS ARE READY");
			HeadC = CwCol::Lettuce;
			if (I->GetReviewerNotice().IsEmpty())
			{
				Body = TEXT("Uploading other notes replaces these questions.");
			}
		}
		else
		{
			Head = TEXT("UPLOAD YOUR NOTES");
			Body = TEXT("PDF, Word, PowerPoint, .txt or .md. Google may use what you upload to improve Gemini, so leave out anything private.");
		}
		P.Text(Head, CX, FPainter::CapTop(SY, CwType::Head), CwType::Head, HeadC, 0.5f);
		P.ParaClip(Cramwich::ForDisplay(Body), CX, SY + 30.f, CwType::Body, TW, CwCol::Cream, 3, 1.65f, 0.5f);
	}

	// whose questions these are, one quiet line over the buttons
	if (!bBusy && SI != ECwSignIn::SigningIn)
	{
		FString Who;
		if (I->IsSignedIn())
		{
			Who = TEXT("Signed in as ") + (I->GetAccountEmail().IsEmpty() ? FString(TEXT("your Google account")) : I->GetAccountEmail());
		}
		else if (I->HasPlayerKey())
		{
			Who = TEXT("Your Gemini key ") + I->GetMaskedKey();
		}
		else if (I->NeedsSignInAgain() && !I->GetAccountEmail().IsEmpty())
		{
			Who = TEXT("Questions and best runs of ") + I->GetAccountEmail();
		}
		else if (!I->GetDevKeySource().IsEmpty())
		{
			Who = TEXT("Developer Gemini key from ") + I->GetDevKeySource();
		}
		if (!Who.IsEmpty())
		{
			P.BodyFit(Who, CX, FPainter::CapTop(BtnTop - 30.f, CwType::Body), CwType::Body, IW, CwCol::Muted, 0.5f);
		}
	}

	TArray<FItem> Items;
	BuildItems(Items);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		PaintMenuButton(P, It, RevLabel(It.Id, I), i == Sel, CwType::Head);
	}
}
