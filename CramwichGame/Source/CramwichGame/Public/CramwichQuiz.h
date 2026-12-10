// The question bank: questions written from the player's reviewer, one format per card rarity, plus the rules for
// checking an answer. Common cards ask true or false, Uncommon A–D, Rare matching, Epic enumeration (pick the right
// boxes) and Legendary identification (type the answer, no hints).
#pragma once

#include "CoreMinimal.h"
#include "CramwichTypes.h"

class FJsonObject;

enum class EQuizFormat : uint8
{
	TrueFalse,
	MultipleChoice,
	Matching,
	Enumeration,
	Identification,
	MAX
};

struct FCwQuestion
{
	EQuizFormat Format = EQuizFormat::TrueFalse;
	FString Id;
	FString Topic;
	/** The statement (true or false) or the question. */
	FString Prompt;

	/** True or false: whether the statement is true. */
	bool bAnswerTrue = false;

	/** Multiple choice: 4 choices. Enumeration: the boxes (8). */
	TArray<FString> Choices;
	/** Multiple choice: the one right index. Enumeration: every right index. */
	TArray<int32> Correct;

	/** Matching: Matches[i] belongs to Terms[i] as written; a drawn copy shuffles Matches and fills MatchKey. */
	TArray<FString> Terms;
	TArray<FString> Matches;
	/** Drawn copies only: MatchKey[t] is the index in Matches of the meaning that belongs to Terms[t]. */
	TArray<int32> MatchKey;

	/** Identification: the answer and other wordings that also count. */
	FString Answer;
	TArray<FString> Accepted;

	FString Explanation;
	/** The passage from the reviewer that supports the answer. */
	FString Quote;

	int32 TimesAsked = 0;
};

/** What the player has entered so far for the question on screen. */
struct FCwAnswer
{
	/** True or false: 0 true, 1 false. Multiple choice: the picked choice. -1 = nothing yet. */
	int32 Choice = -1;
	/** Matching: for each term, the index of the meaning linked to it (-1 = not linked). */
	TArray<int32> MatchOf;
	/** Matching: the term waiting for a meaning, or the meaning waiting for a term (-1 = none). */
	int32 ActiveTerm = -1;
	int32 ActiveMatch = -1;
	/** Enumeration: which boxes are ticked. */
	TArray<bool> Picked;
	/** Identification: what has been typed. */
	FString Typed;

	void Reset(const FCwQuestion& Q);
};

struct FCwTopic
{
	FString Name;
	TArray<FString> Facts;
	TArray<FString> Quotes;
};

struct FCwQuizBank
{
	/** What the AI called the reviewer, its subject and a one-line summary. */
	FString Title;
	FString Subject;
	FString Summary;
	/** The uploaded file's name and kind (pdf, docx, pptx, txt, md). */
	FString SourceFile;
	FString SourceType;
	FDateTime Created;
	bool bSample = false;
	/** What the read pass found. */
	TArray<FCwTopic> Topics;
	/** Quotes from the read pass that were found word for word in the file (-1 when it can't be checked, e.g. a PDF). */
	int32 QuotesChecked = -1;
	int32 QuotesFound = -1;
	/** Questions the check pass or the game's own checks threw out. */
	int32 Dropped = 0;
	TArray<FCwQuestion> Questions;

	int32 Count(EQuizFormat F) const;
	bool IsEmpty() const { return Questions.Num() == 0; }

	/**
	 * Picks a question of this format: the least asked first, avoiding topics in RecentTopics, ties broken at random.
	 * Out is a copy with its choices shuffled. Bumps the original's TimesAsked. False if the bank has none of that format.
	 */
	bool Draw(EQuizFormat F, const TArray<FString>& RecentTopics, FRandomStream& Rng, FCwQuestion& Out);

	FString ToJson() const;
	/** Questions that fail ValidateQuestion are dropped (and counted in Dropped). */
	static bool FromJson(const FString& Json, FCwQuizBank& Out, FString& Error);
};

namespace Cramwich
{
	EQuizFormat FormatForRarity(ERarity R);
	/** "TRUE OR FALSE", "MULTIPLE CHOICE", "MATCHING", "ENUMERATION", "IDENTIFICATION" */
	FString FormatName(EQuizFormat F);
	/** "true_false", "multiple_choice", "matching", "enumeration", "identification" (JSON and logs). */
	FString FormatKey(EQuizFormat F);
	EQuizFormat FormatFromKey(const FString& Key);

	/** Checks a question is complete and fair; trims it into shape where it safely can. Why says what is wrong. */
	bool ValidateQuestion(FCwQuestion& Q, FString& Why);

	/**
	 * Text as the game's pixel fonts can draw it: they hold plain ASCII only, so dashes, curly quotes, arrows and
	 * ellipses become plain look-alikes and accented letters lose their accents (é to e).
	 */
	FString ForDisplay(const FString& S);
	/** Accented Latin letters to plain ones (ñ to n, É to E); everything else unchanged. */
	FString FoldAccents(const FString& S);

	/** Lower case, accents folded, punctuation to spaces, single spaces, no leading "the"/"a"/"an". */
	FString NormalizeAnswer(const FString& S);
	int32 EditDistance(const FString& A, const FString& B);
	/** Forgiving about case, spacing, punctuation and small typos; never about a different word. */
	bool TypedAnswerMatches(const FCwQuestion& Q, const FString& Typed);

	/** Has the player entered a full answer (CHECK is allowed)? */
	bool IsAnswerComplete(const FCwQuestion& Q, const FCwAnswer& A);
	bool IsAnswerCorrect(const FCwQuestion& Q, const FCwAnswer& A);
	/** How many boxes an enumeration question wants. */
	int32 PickCount(const FCwQuestion& Q);
	/** The right answer as one line of text, for the result screen. */
	FString CorrectAnswerText(const FCwQuestion& Q);

	/** Fills A with the right (or a wrong) answer: used by the self-test. */
	void FillAnswer(const FCwQuestion& Q, FCwAnswer& A, bool bCorrect);

	/** One question as JSON, in the same shape the AI writes it (plus "id", "format" and "times_asked"). */
	TSharedRef<FJsonObject> QuestionToJson(const FCwQuestion& Q);
	bool QuestionFromJson(const TSharedPtr<FJsonObject>& O, EQuizFormat F, FCwQuestion& Q);
	FString JsonToString(const TSharedRef<FJsonObject>& O, bool bPretty);
	TSharedPtr<FJsonObject> ParseJsonObject(const FString& Json);
}
