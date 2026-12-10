#include "CramwichQuiz.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Lengths that keep every question inside its box on screen. The AI is asked for less than this.
namespace CwQuizLimit
{
	constexpr int32 Prompt = 320;
	constexpr int32 Choice = 140;   // a multiple-choice answer
	constexpr int32 Box = 80;       // an enumeration box
	constexpr int32 Term = 60;      // the left side of a matching pair
	constexpr int32 Match = 150;    // the right side
	constexpr int32 AnswerWords = 6;
	constexpr int32 AnswerChars = 60;
}

// ------------------------------------------------------------------------------------------------ answer state

void FCwAnswer::Reset(const FCwQuestion& Q)
{
	Choice = -1;
	MatchOf.Init(-1, Q.Format == EQuizFormat::Matching ? Q.Terms.Num() : 0);
	ActiveTerm = -1;
	ActiveMatch = -1;
	Picked.Init(false, Q.Format == EQuizFormat::Enumeration ? Q.Choices.Num() : 0);
	Typed.Reset();
}

// ------------------------------------------------------------------------------------------------ formats

namespace Cramwich
{
	EQuizFormat FormatForRarity(ERarity R)
	{
		switch (R)
		{
		case ERarity::Common: return EQuizFormat::TrueFalse;
		case ERarity::Uncommon: return EQuizFormat::MultipleChoice;
		case ERarity::Rare: return EQuizFormat::Matching;
		case ERarity::Epic: return EQuizFormat::Enumeration;
		default: return EQuizFormat::Identification;
		}
	}

	FString FormatName(EQuizFormat F)
	{
		static const TCHAR* Names[] = { TEXT("TRUE OR FALSE"), TEXT("MULTIPLE CHOICE"), TEXT("MATCHING"), TEXT("ENUMERATION"), TEXT("IDENTIFICATION") };
		return Names[FMath::Clamp((int32)F, 0, 4)];
	}

	FString FormatKey(EQuizFormat F)
	{
		static const TCHAR* Keys[] = { TEXT("true_false"), TEXT("multiple_choice"), TEXT("matching"), TEXT("enumeration"), TEXT("identification") };
		return Keys[FMath::Clamp((int32)F, 0, 4)];
	}

	EQuizFormat FormatFromKey(const FString& Key)
	{
		for (int32 F = 0; F < (int32)EQuizFormat::MAX; ++F)
		{
			if (Key == FormatKey((EQuizFormat)F)) return (EQuizFormat)F;
		}
		return EQuizFormat::MAX;
	}

	// -------------------------------------------------------------------------------------------- normalising

	FString FoldAccents(const FString& S)
	{
		// Latin-1 Supplement and Latin Extended-A letters that Filipino, Spanish, French, German and Portuguese
		// reviewers use, mapped to the plain letter
		static const TMap<TCHAR, const TCHAR*> Map = []
		{
			TMap<TCHAR, const TCHAR*> M;
			const auto Add = [&M](const TCHAR* From, const TCHAR* To) { for (const TCHAR* F = From; *F; ++F) M.Add(*F, To); };
			Add(TEXT("ÀÁÂÃÄÅĀĂĄ"), TEXT("A")); Add(TEXT("àáâãäåāăą"), TEXT("a"));
			Add(TEXT("ÇĆĈĊČ"), TEXT("C")); Add(TEXT("çćĉċč"), TEXT("c"));
			Add(TEXT("ĎĐ"), TEXT("D")); Add(TEXT("ďđ"), TEXT("d"));
			Add(TEXT("ÈÉÊËĒĔĖĘĚ"), TEXT("E")); Add(TEXT("èéêëēĕėęě"), TEXT("e"));
			Add(TEXT("ĜĞĠĢ"), TEXT("G")); Add(TEXT("ĝğġģ"), TEXT("g"));
			Add(TEXT("ÌÍÎÏĨĪĬĮİ"), TEXT("I")); Add(TEXT("ìíîïĩīĭįı"), TEXT("i"));
			Add(TEXT("ĹĻĽĿŁ"), TEXT("L")); Add(TEXT("ĺļľŀł"), TEXT("l"));
			Add(TEXT("ÑŃŅŇ"), TEXT("N")); Add(TEXT("ñńņň"), TEXT("n"));
			Add(TEXT("ÒÓÔÕÖØŌŎŐ"), TEXT("O")); Add(TEXT("òóôõöøōŏő"), TEXT("o"));
			Add(TEXT("ŔŖŘ"), TEXT("R")); Add(TEXT("ŕŗř"), TEXT("r"));
			Add(TEXT("ŚŜŞŠ"), TEXT("S")); Add(TEXT("śŝşš"), TEXT("s"));
			Add(TEXT("ŢŤ"), TEXT("T")); Add(TEXT("ţť"), TEXT("t"));
			Add(TEXT("ÙÚÛÜŨŪŬŮŰŲ"), TEXT("U")); Add(TEXT("ùúûüũūŭůűų"), TEXT("u"));
			Add(TEXT("ÝŸ"), TEXT("Y")); Add(TEXT("ýÿ"), TEXT("y"));
			Add(TEXT("ŹŻŽ"), TEXT("Z")); Add(TEXT("źżž"), TEXT("z"));
			Add(TEXT("ß"), TEXT("ss")); Add(TEXT("Æ"), TEXT("AE")); Add(TEXT("æ"), TEXT("ae")); Add(TEXT("Œ"), TEXT("OE")); Add(TEXT("œ"), TEXT("oe"));
			return M;
		}();
		FString Out;
		Out.Reserve(S.Len());
		for (TCHAR C : S)
		{
			if (C < 0xC0)
			{
				Out.AppendChar(C);
			}
			else if (const TCHAR* const* To = Map.Find(C))
			{
				Out += *To;
			}
			else
			{
				Out.AppendChar(C);
			}
		}
		return Out;
	}

	FString ForDisplay(const FString& S)
	{
		FString Out;
		Out.Reserve(S.Len() + 8);
		for (TCHAR C : FoldAccents(S))
		{
			switch (C)
			{
			case 0x2014: case 0x2015: Out += TEXT(" - "); break;                    // em dash, horizontal bar
			case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2212: Out.AppendChar(TEXT('-')); break;
			case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033: case 0x00AB: case 0x00BB: Out.AppendChar(TEXT('"')); break;
			case 0x2018: case 0x2019: case 0x201A: case 0x201B: case 0x2032: Out.AppendChar(TEXT('\'')); break;
			case 0x2192: case 0x21D2: case 0x27F6: case 0x2794: case 0x279C: Out += TEXT("->"); break;
			case 0x2190: case 0x21D0: case 0x27F5: Out += TEXT("<-"); break;
			case 0x2194: case 0x21D4: Out += TEXT("<->"); break;
			case 0x2026: Out += TEXT("..."); break;
			case 0x2264: Out += TEXT("<="); break;
			case 0x2265: Out += TEXT(">="); break;
			case 0x2260: Out += TEXT("!="); break;
			case 0x2248: Out += TEXT("~"); break;
			case 0x00A0: case 0x2002: case 0x2003: case 0x2009: case 0x202F: Out.AppendChar(TEXT(' ')); break;
			case 0x25AA: case 0x25E6: case 0x2023: case 0x2043: Out.AppendChar(TEXT('-')); break;
			case 0x00B2: Out.AppendChar(TEXT('2')); break;
			case 0x00B3: Out.AppendChar(TEXT('3')); break;
			default: Out.AppendChar(C); break;
			}
		}
		// " - " next to spaces that were already there
		while (Out.Contains(TEXT("  ")))
		{
			Out.ReplaceInline(TEXT("  "), TEXT(" "));
		}
		return Out;
	}

	FString NormalizeAnswer(const FString& S)
	{
		FString Out;
		Out.Reserve(S.Len());
		bool bSpace = true;
		for (TCHAR C : FoldAccents(S).ToLower())
		{
			if (FChar::IsAlnum(C))
			{
				Out.AppendChar(C);
				bSpace = false;
			}
			else if (!bSpace)
			{
				Out.AppendChar(TEXT(' '));
				bSpace = true;
			}
		}
		Out.TrimEndInline();
		for (const TCHAR* Article : { TEXT("the "), TEXT("an "), TEXT("a ") })
		{
			if (Out.StartsWith(Article, ESearchCase::CaseSensitive) && Out.Len() > FCString::Strlen(Article))
			{
				Out.RightChopInline(FCString::Strlen(Article));
				break;
			}
		}
		return Out;
	}

	int32 EditDistance(const FString& A, const FString& B)
	{
		const int32 N = A.Len(), M = B.Len();
		TArray<int32> Prev, Cur;
		Prev.SetNumUninitialized(M + 1);
		Cur.SetNumUninitialized(M + 1);
		for (int32 j = 0; j <= M; ++j) Prev[j] = j;
		for (int32 i = 1; i <= N; ++i)
		{
			Cur[0] = i;
			for (int32 j = 1; j <= M; ++j)
			{
				const int32 Sub = Prev[j - 1] + (A[i - 1] == B[j - 1] ? 0 : 1);
				Cur[j] = FMath::Min3(Prev[j] + 1, Cur[j - 1] + 1, Sub);
			}
			Swap(Prev, Cur);
		}
		return Prev[M];
	}

	static FString NoSpaces(const FString& S)
	{
		return S.Replace(TEXT(" "), TEXT(""));
	}

	/** True if the normalised phrase appears in the normalised text as whole words. */
	static bool ContainsPhrase(const FString& NormText, const FString& NormPhrase)
	{
		return !NormPhrase.IsEmpty() && (TEXT(" ") + NormText + TEXT(" ")).Contains(TEXT(" ") + NormPhrase + TEXT(" "), ESearchCase::CaseSensitive);
	}

	bool TypedAnswerMatches(const FCwQuestion& Q, const FString& Typed)
	{
		const FString T = NormalizeAnswer(Typed);
		if (T.IsEmpty())
		{
			return false;
		}
		const FString T2 = NoSpaces(T);
		TArray<FString> Candidates = Q.Accepted;
		Candidates.Insert(Q.Answer, 0);
		for (const FString& C : Candidates)
		{
			const FString N = NormalizeAnswer(C);
			if (N.IsEmpty()) continue;
			const FString N2 = NoSpaces(N);
			if (T == N || T2 == N2)
			{
				return true;
			}
			// small typos in a longer word; the first letter has to match, so "structured" never passes for "unstructured"
			const int32 Allowed = N2.Len() >= 10 ? 2 : (N2.Len() >= 5 ? 1 : 0);
			if (Allowed > 0 && T2.Len() > 0 && T2[0] == N2[0] && EditDistance(T2, N2) <= Allowed)
			{
				return true;
			}
		}
		return false;
	}

	// -------------------------------------------------------------------------------------------- validation

	static bool CleanList(TArray<FString>& List, int32 MaxLen, const TCHAR* What, FString& Why)
	{
		TSet<FString> Seen;
		for (FString& S : List)
		{
			S.TrimStartAndEndInline();
			if (S.IsEmpty())
			{
				Why = FString::Printf(TEXT("an empty %s"), What);
				return false;
			}
			if (S.Len() > MaxLen)
			{
				Why = FString::Printf(TEXT("a %s longer than %d characters"), What, MaxLen);
				return false;
			}
			const FString Key = NormalizeAnswer(S);
			if (Seen.Contains(Key))
			{
				Why = FString::Printf(TEXT("two %ss say the same thing (\"%s\")"), What, *S);
				return false;
			}
			Seen.Add(Key);
		}
		return true;
	}

	bool ValidateQuestion(FCwQuestion& Q, FString& Why)
	{
		Q.Prompt.TrimStartAndEndInline();
		Q.Topic.TrimStartAndEndInline();
		Q.Explanation.TrimStartAndEndInline();
		Q.Quote.TrimStartAndEndInline();
		if (Q.Topic.IsEmpty())
		{
			Q.Topic = TEXT("General");
		}
		if (Q.Prompt.IsEmpty())
		{
			Why = TEXT("no question text");
			return false;
		}
		if (Q.Prompt.Len() > CwQuizLimit::Prompt)
		{
			Why = FString::Printf(TEXT("question longer than %d characters"), CwQuizLimit::Prompt);
			return false;
		}
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse:
			return true;

		case EQuizFormat::MultipleChoice:
			if (Q.Choices.Num() != 4)
			{
				Why = FString::Printf(TEXT("%d choices instead of 4"), Q.Choices.Num());
				return false;
			}
			if (!CleanList(Q.Choices, CwQuizLimit::Choice, TEXT("choice"), Why)) return false;
			if (Q.Correct.Num() != 1 || !Q.Choices.IsValidIndex(Q.Correct[0]))
			{
				Why = TEXT("needs exactly one right choice between 0 and 3");
				return false;
			}
			return true;

		case EQuizFormat::Matching:
			if (Q.Terms.Num() != Q.Matches.Num())
			{
				Why = TEXT("terms and meanings don't pair up");
				return false;
			}
			if (Q.Terms.Num() < 4)
			{
				Why = FString::Printf(TEXT("%d pairs instead of 4"), Q.Terms.Num());
				return false;
			}
			Q.Terms.SetNum(4);
			Q.Matches.SetNum(4);
			Q.MatchKey.Reset();
			if (!CleanList(Q.Terms, CwQuizLimit::Term, TEXT("term"), Why)) return false;
			if (!CleanList(Q.Matches, CwQuizLimit::Match, TEXT("meaning"), Why)) return false;
			return true;

		case EQuizFormat::Enumeration:
		{
			if (Q.Choices.Num() < 6 || Q.Choices.Num() > 8)
			{
				Why = FString::Printf(TEXT("%d boxes instead of 6 to 8"), Q.Choices.Num());
				return false;
			}
			if (!CleanList(Q.Choices, CwQuizLimit::Box, TEXT("box"), Why)) return false;
			TSet<int32> Seen;
			for (int32 i : Q.Correct)
			{
				if (!Q.Choices.IsValidIndex(i) || Seen.Contains(i))
				{
					Why = TEXT("a right box that doesn't exist or is listed twice");
					return false;
				}
				Seen.Add(i);
			}
			const int32 MaxRight = FMath::Min(5, Q.Choices.Num() - 2);
			if (Q.Correct.Num() < 2 || Q.Correct.Num() > MaxRight)
			{
				Why = FString::Printf(TEXT("%d right boxes instead of 2 to %d"), Q.Correct.Num(), MaxRight);
				return false;
			}
			Q.Correct.Sort();
			return true;
		}

		case EQuizFormat::Identification:
		{
			Q.Answer.TrimStartAndEndInline();
			const FString NA = NormalizeAnswer(Q.Answer);
			if (NA.IsEmpty())
			{
				Why = TEXT("no answer");
				return false;
			}
			TArray<FString> Words;
			NA.ParseIntoArray(Words, TEXT(" "));
			if (Words.Num() > CwQuizLimit::AnswerWords || Q.Answer.Len() > CwQuizLimit::AnswerChars)
			{
				Why = TEXT("answer too long to type");
				return false;
			}
			// alternates: trimmed, no blanks, nothing that is just the answer again
			TArray<FString> Alts;
			for (FString A : Q.Accepted)
			{
				A.TrimStartAndEndInline();
				const FString N = NormalizeAnswer(A);
				if (!N.IsEmpty() && N != NA && !Alts.ContainsByPredicate([&](const FString& X) { return NormalizeAnswer(X) == N; }))
				{
					Alts.Add(A);
				}
			}
			Q.Accepted = Alts;
			// no hints: the question may not contain its own answer
			const FString NP = NormalizeAnswer(Q.Prompt);
			if (ContainsPhrase(NP, NA))
			{
				Why = TEXT("the question contains its own answer");
				return false;
			}
			for (const FString& A : Q.Accepted)
			{
				if (ContainsPhrase(NP, NormalizeAnswer(A)))
				{
					Why = FString::Printf(TEXT("the question contains an accepted answer (\"%s\")"), *A);
					return false;
				}
			}
			return true;
		}

		default:
			Why = TEXT("unknown format");
			return false;
		}
	}

	// -------------------------------------------------------------------------------------------- answering

	int32 PickCount(const FCwQuestion& Q)
	{
		return Q.Format == EQuizFormat::Enumeration ? Q.Correct.Num() : 0;
	}

	static int32 KeyFor(const FCwQuestion& Q, int32 Term)
	{
		return Q.MatchKey.IsValidIndex(Term) ? Q.MatchKey[Term] : Term;
	}

	bool IsAnswerComplete(const FCwQuestion& Q, const FCwAnswer& A)
	{
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse: return A.Choice == 0 || A.Choice == 1;
		case EQuizFormat::MultipleChoice: return Q.Choices.IsValidIndex(A.Choice);
		case EQuizFormat::Matching:
			if (A.MatchOf.Num() != Q.Terms.Num()) return false;
			for (int32 M : A.MatchOf) if (!Q.Matches.IsValidIndex(M)) return false;
			return true;
		case EQuizFormat::Enumeration:
		{
			int32 N = 0;
			for (bool b : A.Picked) N += b ? 1 : 0;
			return A.Picked.Num() == Q.Choices.Num() && N == PickCount(Q);
		}
		case EQuizFormat::Identification: return !NormalizeAnswer(A.Typed).IsEmpty();
		default: return false;
		}
	}

	bool IsAnswerCorrect(const FCwQuestion& Q, const FCwAnswer& A)
	{
		if (!IsAnswerComplete(Q, A))
		{
			return false;
		}
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse: return (A.Choice == 0) == Q.bAnswerTrue;
		case EQuizFormat::MultipleChoice: return Q.Correct.Num() == 1 && A.Choice == Q.Correct[0];
		case EQuizFormat::Matching:
			for (int32 t = 0; t < Q.Terms.Num(); ++t)
			{
				if (A.MatchOf[t] != KeyFor(Q, t)) return false;
			}
			return true;
		case EQuizFormat::Enumeration:
			for (int32 i = 0; i < Q.Choices.Num(); ++i)
			{
				if (A.Picked[i] != Q.Correct.Contains(i)) return false;
			}
			return true;
		case EQuizFormat::Identification: return TypedAnswerMatches(Q, A.Typed);
		default: return false;
		}
	}

	FString CorrectAnswerText(const FCwQuestion& Q)
	{
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse: return Q.bAnswerTrue ? TEXT("True") : TEXT("False");
		case EQuizFormat::MultipleChoice:
			return Q.Correct.Num() == 1 && Q.Choices.IsValidIndex(Q.Correct[0])
				? FString::Printf(TEXT("%c. %s"), TEXT('A') + Q.Correct[0], *Q.Choices[Q.Correct[0]]) : FString();
		case EQuizFormat::Matching:
		{
			TArray<FString> Parts;
			for (int32 t = 0; t < Q.Terms.Num(); ++t)
			{
				const int32 K = KeyFor(Q, t);
				if (Q.Matches.IsValidIndex(K)) Parts.Add(Q.Terms[t] + TEXT(" → ") + Q.Matches[K]);
			}
			return FString::Join(Parts, TEXT("  ·  "));
		}
		case EQuizFormat::Enumeration:
		{
			TArray<FString> Parts;
			for (int32 i : Q.Correct) if (Q.Choices.IsValidIndex(i)) Parts.Add(Q.Choices[i]);
			return FString::Join(Parts, TEXT(", "));
		}
		case EQuizFormat::Identification: return Q.Answer;
		default: return FString();
		}
	}

	void FillAnswer(const FCwQuestion& Q, FCwAnswer& A, bool bCorrect)
	{
		A.Reset(Q);
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse:
			A.Choice = (Q.bAnswerTrue == bCorrect) ? 0 : 1;
			break;
		case EQuizFormat::MultipleChoice:
			if (Q.Correct.Num() == 1 && Q.Choices.Num() > 1)
			{
				A.Choice = bCorrect ? Q.Correct[0] : (Q.Correct[0] + 1) % Q.Choices.Num();
			}
			break;
		case EQuizFormat::Matching:
			for (int32 t = 0; t < Q.Terms.Num(); ++t) A.MatchOf[t] = KeyFor(Q, t);
			if (!bCorrect && A.MatchOf.Num() >= 2) Swap(A.MatchOf[0], A.MatchOf[1]);
			break;
		case EQuizFormat::Enumeration:
		{
			for (int32 i : Q.Correct) if (A.Picked.IsValidIndex(i)) A.Picked[i] = true;
			if (!bCorrect && Q.Correct.Num() > 0)
			{
				A.Picked[Q.Correct[0]] = false;
				for (int32 i = 0; i < A.Picked.Num(); ++i)
				{
					if (!Q.Correct.Contains(i)) { A.Picked[i] = true; break; }
				}
			}
			break;
		}
		case EQuizFormat::Identification:
			A.Typed = bCorrect ? Q.Answer : TEXT("not the answer");
			break;
		default:
			break;
		}
	}

	// -------------------------------------------------------------------------------------------- JSON

	static TArray<TSharedPtr<FJsonValue>> StringArray(const TArray<FString>& In)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		for (const FString& S : In) Out.Add(MakeShared<FJsonValueString>(S));
		return Out;
	}

	static TArray<FString> ReadStrings(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (O->TryGetArrayField(Field, Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				FString S;
				if (V.IsValid() && V->TryGetString(S)) Out.Add(S);
			}
		}
		return Out;
	}

	static FString ReadString(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		FString S;
		O->TryGetStringField(Field, S);
		return S;
	}

	TSharedRef<FJsonObject> QuestionToJson(const FCwQuestion& Q)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("id"), Q.Id);
		O->SetStringField(TEXT("format"), FormatKey(Q.Format));
		O->SetStringField(TEXT("topic"), Q.Topic);
		switch (Q.Format)
		{
		case EQuizFormat::TrueFalse:
			O->SetStringField(TEXT("statement"), Q.Prompt);
			O->SetBoolField(TEXT("is_true"), Q.bAnswerTrue);
			break;
		case EQuizFormat::MultipleChoice:
			O->SetStringField(TEXT("question"), Q.Prompt);
			O->SetArrayField(TEXT("choices"), StringArray(Q.Choices));
			O->SetNumberField(TEXT("correct_index"), Q.Correct.Num() > 0 ? Q.Correct[0] : -1);
			break;
		case EQuizFormat::Matching:
		{
			O->SetStringField(TEXT("instruction"), Q.Prompt);
			TArray<TSharedPtr<FJsonValue>> Pairs;
			for (int32 i = 0; i < FMath::Min(Q.Terms.Num(), Q.Matches.Num()); ++i)
			{
				TSharedRef<FJsonObject> P = MakeShared<FJsonObject>();
				P->SetStringField(TEXT("term"), Q.Terms[i]);
				P->SetStringField(TEXT("match"), Q.Matches[KeyFor(Q, i)]);
				Pairs.Add(MakeShared<FJsonValueObject>(P));
			}
			O->SetArrayField(TEXT("pairs"), Pairs);
			break;
		}
		case EQuizFormat::Enumeration:
		{
			O->SetStringField(TEXT("question"), Q.Prompt);
			TArray<TSharedPtr<FJsonValue>> Opts;
			for (int32 i = 0; i < Q.Choices.Num(); ++i)
			{
				TSharedRef<FJsonObject> P = MakeShared<FJsonObject>();
				P->SetStringField(TEXT("text"), Q.Choices[i]);
				P->SetBoolField(TEXT("is_correct"), Q.Correct.Contains(i));
				Opts.Add(MakeShared<FJsonValueObject>(P));
			}
			O->SetArrayField(TEXT("options"), Opts);
			break;
		}
		case EQuizFormat::Identification:
			O->SetStringField(TEXT("question"), Q.Prompt);
			O->SetStringField(TEXT("answer"), Q.Answer);
			O->SetArrayField(TEXT("accepted_answers"), StringArray(Q.Accepted));
			break;
		default:
			break;
		}
		O->SetStringField(TEXT("explanation"), Q.Explanation);
		O->SetStringField(TEXT("quote"), Q.Quote);
		if (Q.TimesAsked > 0)
		{
			O->SetNumberField(TEXT("times_asked"), Q.TimesAsked);
		}
		return O;
	}

	bool QuestionFromJson(const TSharedPtr<FJsonObject>& O, EQuizFormat F, FCwQuestion& Q)
	{
		if (!O.IsValid() || F == EQuizFormat::MAX)
		{
			return false;
		}
		Q = FCwQuestion();
		Q.Format = F;
		Q.Id = ReadString(O, TEXT("id"));
		Q.Topic = ReadString(O, TEXT("topic"));
		Q.Explanation = ReadString(O, TEXT("explanation"));
		Q.Quote = ReadString(O, TEXT("quote"));
		O->TryGetNumberField(TEXT("times_asked"), Q.TimesAsked);
		switch (F)
		{
		case EQuizFormat::TrueFalse:
			Q.Prompt = ReadString(O, TEXT("statement"));
			return O->TryGetBoolField(TEXT("is_true"), Q.bAnswerTrue);
		case EQuizFormat::MultipleChoice:
		{
			Q.Prompt = ReadString(O, TEXT("question"));
			Q.Choices = ReadStrings(O, TEXT("choices"));
			int32 C = -1;
			if (!O->TryGetNumberField(TEXT("correct_index"), C)) return false;
			Q.Correct = { C };
			return true;
		}
		case EQuizFormat::Matching:
		{
			Q.Prompt = ReadString(O, TEXT("instruction"));
			const TArray<TSharedPtr<FJsonValue>>* Pairs = nullptr;
			if (!O->TryGetArrayField(TEXT("pairs"), Pairs)) return false;
			for (const TSharedPtr<FJsonValue>& V : *Pairs)
			{
				const TSharedPtr<FJsonObject>* P = nullptr;
				if (V.IsValid() && V->TryGetObject(P) && P)
				{
					Q.Terms.Add(ReadString(*P, TEXT("term")));
					Q.Matches.Add(ReadString(*P, TEXT("match")));
				}
			}
			return true;
		}
		case EQuizFormat::Enumeration:
		{
			Q.Prompt = ReadString(O, TEXT("question"));
			const TArray<TSharedPtr<FJsonValue>>* Opts = nullptr;
			if (!O->TryGetArrayField(TEXT("options"), Opts)) return false;
			for (const TSharedPtr<FJsonValue>& V : *Opts)
			{
				const TSharedPtr<FJsonObject>* P = nullptr;
				if (V.IsValid() && V->TryGetObject(P) && P)
				{
					bool bRight = false;
					(*P)->TryGetBoolField(TEXT("is_correct"), bRight);
					if (bRight) Q.Correct.Add(Q.Choices.Num());
					Q.Choices.Add(ReadString(*P, TEXT("text")));
				}
			}
			return true;
		}
		case EQuizFormat::Identification:
			Q.Prompt = ReadString(O, TEXT("question"));
			Q.Answer = ReadString(O, TEXT("answer"));
			Q.Accepted = ReadStrings(O, TEXT("accepted_answers"));
			return true;
		default:
			return false;
		}
	}

	FString JsonToString(const TSharedRef<FJsonObject>& O, bool bPretty)
	{
		FString Out;
		if (bPretty)
		{
			TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> W = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
			FJsonSerializer::Serialize(O, W);
		}
		else
		{
			TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
			FJsonSerializer::Serialize(O, W);
		}
		return Out;
	}

	TSharedPtr<FJsonObject> ParseJsonObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> O;
		TSharedRef<TJsonReader<TCHAR>> R = TJsonReaderFactory<TCHAR>::Create(Json);
		if (!FJsonSerializer::Deserialize(R, O) || !O.IsValid())
		{
			return nullptr;
		}
		return O;
	}
}

// ------------------------------------------------------------------------------------------------ the bank

int32 FCwQuizBank::Count(EQuizFormat F) const
{
	int32 N = 0;
	for (const FCwQuestion& Q : Questions) N += Q.Format == F ? 1 : 0;
	return N;
}

template <typename T>
static void ShuffleIndices(TArray<T>& Order, FRandomStream& Rng)
{
	for (int32 i = Order.Num() - 1; i > 0; --i)
	{
		Order.Swap(i, Rng.RandRange(0, i));
	}
}

bool FCwQuizBank::Draw(EQuizFormat F, const TArray<FString>& RecentTopics, FRandomStream& Rng, FCwQuestion& Out)
{
	int32 Best = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Questions.Num(); ++i)
	{
		const FCwQuestion& Q = Questions[i];
		if (Q.Format != F) continue;
		// one more ask outweighs a recent topic, so an unasked question on a recent topic still beats an asked one
		const float Score = Q.TimesAsked * 10.f + (RecentTopics.Contains(Q.Topic) ? 5.f : 0.f) + Rng.FRand();
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}
	Questions[Best].TimesAsked++;
	Out = Questions[Best];

	// shuffle what's on screen so the right answer isn't always in the same place
	if (Out.Format == EQuizFormat::MultipleChoice || Out.Format == EQuizFormat::Enumeration)
	{
		TArray<int32> Order;
		for (int32 i = 0; i < Out.Choices.Num(); ++i) Order.Add(i);
		ShuffleIndices(Order, Rng);
		TArray<FString> Choices;
		TArray<int32> Correct;
		for (int32 NewIdx = 0; NewIdx < Order.Num(); ++NewIdx)
		{
			Choices.Add(Out.Choices[Order[NewIdx]]);
			if (Out.Correct.Contains(Order[NewIdx])) Correct.Add(NewIdx);
		}
		Out.Choices = Choices;
		Out.Correct = Correct;
	}
	else if (Out.Format == EQuizFormat::Matching)
	{
		TArray<int32> TermOrder, MatchOrder;
		for (int32 i = 0; i < Out.Terms.Num(); ++i) { TermOrder.Add(i); MatchOrder.Add(i); }
		ShuffleIndices(TermOrder, Rng);
		ShuffleIndices(MatchOrder, Rng);
		TArray<FString> Terms, Matches;
		for (int32 i = 0; i < TermOrder.Num(); ++i)
		{
			Terms.Add(Out.Terms[TermOrder[i]]);
			Matches.Add(Out.Matches[MatchOrder[i]]);
		}
		Out.MatchKey.Init(-1, Terms.Num());
		for (int32 t = 0; t < TermOrder.Num(); ++t)
		{
			Out.MatchKey[t] = MatchOrder.IndexOfByKey(TermOrder[t]);
		}
		Out.Terms = Terms;
		Out.Matches = Matches;
	}
	return true;
}

FString FCwQuizBank::ToJson() const
{
	TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("version"), 1);
	O->SetBoolField(TEXT("sample"), bSample);
	O->SetStringField(TEXT("title"), Title);
	O->SetStringField(TEXT("subject"), Subject);
	O->SetStringField(TEXT("summary"), Summary);
	O->SetStringField(TEXT("source_file"), SourceFile);
	O->SetStringField(TEXT("source_type"), SourceType);
	O->SetStringField(TEXT("created"), Created.ToIso8601());
	O->SetNumberField(TEXT("quotes_checked"), QuotesChecked);
	O->SetNumberField(TEXT("quotes_found"), QuotesFound);
	O->SetNumberField(TEXT("dropped"), Dropped);
	TArray<TSharedPtr<FJsonValue>> TopicArr;
	for (const FCwTopic& T : Topics)
	{
		TSharedRef<FJsonObject> TO = MakeShared<FJsonObject>();
		TO->SetStringField(TEXT("name"), T.Name);
		TO->SetArrayField(TEXT("facts"), Cramwich::StringArray(T.Facts));
		TO->SetArrayField(TEXT("quotes"), Cramwich::StringArray(T.Quotes));
		TopicArr.Add(MakeShared<FJsonValueObject>(TO));
	}
	O->SetArrayField(TEXT("topics"), TopicArr);
	TArray<TSharedPtr<FJsonValue>> QArr;
	for (const FCwQuestion& Q : Questions)
	{
		QArr.Add(MakeShared<FJsonValueObject>(Cramwich::QuestionToJson(Q)));
	}
	O->SetArrayField(TEXT("questions"), QArr);
	return Cramwich::JsonToString(O, true);
}

bool FCwQuizBank::FromJson(const FString& Json, FCwQuizBank& Out, FString& Error)
{
	const TSharedPtr<FJsonObject> O = Cramwich::ParseJsonObject(Json);
	if (!O.IsValid())
	{
		Error = TEXT("the question file isn't valid JSON");
		return false;
	}
	FCwQuizBank B;
	O->TryGetBoolField(TEXT("sample"), B.bSample);
	B.Title = Cramwich::ReadString(O, TEXT("title"));
	B.Subject = Cramwich::ReadString(O, TEXT("subject"));
	B.Summary = Cramwich::ReadString(O, TEXT("summary"));
	B.SourceFile = Cramwich::ReadString(O, TEXT("source_file"));
	B.SourceType = Cramwich::ReadString(O, TEXT("source_type"));
	FDateTime::ParseIso8601(*Cramwich::ReadString(O, TEXT("created")), B.Created);
	O->TryGetNumberField(TEXT("quotes_checked"), B.QuotesChecked);
	O->TryGetNumberField(TEXT("quotes_found"), B.QuotesFound);
	O->TryGetNumberField(TEXT("dropped"), B.Dropped);
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (O->TryGetArrayField(TEXT("topics"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject>* TO = nullptr;
			if (V.IsValid() && V->TryGetObject(TO) && TO)
			{
				FCwTopic T;
				T.Name = Cramwich::ReadString(*TO, TEXT("name"));
				T.Facts = Cramwich::ReadStrings(*TO, TEXT("facts"));
				T.Quotes = Cramwich::ReadStrings(*TO, TEXT("quotes"));
				B.Topics.Add(T);
			}
		}
	}
	if (!O->TryGetArrayField(TEXT("questions"), Arr))
	{
		Error = TEXT("the question file has no questions");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& V : *Arr)
	{
		const TSharedPtr<FJsonObject>* QO = nullptr;
		FCwQuestion Q;
		FString Why;
		if (V.IsValid() && V->TryGetObject(QO) && QO
			&& Cramwich::QuestionFromJson(*QO, Cramwich::FormatFromKey(Cramwich::ReadString(*QO, TEXT("format"))), Q)
			&& Cramwich::ValidateQuestion(Q, Why))
		{
			if (Q.Id.IsEmpty())
			{
				Q.Id = FString::Printf(TEXT("q%d"), B.Questions.Num() + 1);
			}
			B.Questions.Add(Q);
		}
		else
		{
			B.Dropped++;
			UE_LOG(LogTemp, Warning, TEXT("[Cramwich] question dropped while loading: %s"), Why.IsEmpty() ? TEXT("unreadable") : *Why);
		}
	}
	Out = MoveTemp(B);
	return true;
}
