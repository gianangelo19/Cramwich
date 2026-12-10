// Automation tests for the question bank, answer checking, the reviewer reader and Google sign-in's pieces.
// Run: UnrealEditor-Cmd CramwichGame.uproject -nullrhi -unattended -ExecCmds="Automation RunTests Cramwich;Quit"
//   optional fixtures: -cramwichdocx="<a .docx>"  -cramwichpptx="<a .pptx>"
#include "CramwichQuiz.h"
#include "CramwichQuizAI.h"
#include "CramwichGoogle.h"
#include "CramwichGameInstance.h"
#include "CramwichReviewer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

static constexpr EAutomationTestFlags CwTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

static FCwQuestion MakeTF()
{
	FCwQuestion Q;
	Q.Format = EQuizFormat::TrueFalse;
	Q.Topic = TEXT("Stacks");
	Q.Prompt = TEXT("A stack removes the most recently added item first.");
	Q.bAnswerTrue = true;
	Q.Explanation = TEXT("Last in, first out.");
	return Q;
}

static FCwQuestion MakeMC()
{
	FCwQuestion Q;
	Q.Format = EQuizFormat::MultipleChoice;
	Q.Topic = TEXT("Queues");
	Q.Prompt = TEXT("Which item leaves a queue first?");
	Q.Choices = { TEXT("The earliest added"), TEXT("The latest added"), TEXT("The smallest"), TEXT("A random one") };
	Q.Correct = { 0 };
	return Q;
}

static FCwQuestion MakeMatch()
{
	FCwQuestion Q;
	Q.Format = EQuizFormat::Matching;
	Q.Topic = TEXT("Data structures");
	Q.Prompt = TEXT("Match each structure to how it removes items.");
	Q.Terms = { TEXT("Stack"), TEXT("Queue"), TEXT("Deque"), TEXT("Priority queue") };
	Q.Matches = { TEXT("Newest first"), TEXT("Oldest first"), TEXT("Either end"), TEXT("Highest priority first") };
	return Q;
}

static FCwQuestion MakeEnum()
{
	FCwQuestion Q;
	Q.Format = EQuizFormat::Enumeration;
	Q.Topic = TEXT("Big Data");
	Q.Prompt = TEXT("Which of these are characteristics of Big Data?");
	Q.Choices = { TEXT("Volume"), TEXT("Variety"), TEXT("Velocity"), TEXT("Vanity"), TEXT("Viscosity"), TEXT("Validity of fonts"), TEXT("Vagueness"), TEXT("Verbosity") };
	Q.Correct = { 0, 1, 2 };
	return Q;
}

static FCwQuestion MakeID()
{
	FCwQuestion Q;
	Q.Format = EQuizFormat::Identification;
	Q.Topic = TEXT("Data structures");
	Q.Prompt = TEXT("What kind of data has no inherent predefined data model, such as images and audio?");
	Q.Answer = TEXT("Unstructured");
	Q.Accepted = { TEXT("Unstructured data") };
	return Q;
}

// ------------------------------------------------------------------------------------------------ typed answers

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizTypedTest, "Cramwich.Quiz.Typed", CwTestFlags)
bool FCwQuizTypedTest::RunTest(const FString& Parameters)
{
	const FCwQuestion Q = MakeID();
	TestTrue(TEXT("exact, other case"), Cramwich::TypedAnswerMatches(Q, TEXT("UNSTRUCTURED")));
	TestTrue(TEXT("spaces and an article"), Cramwich::TypedAnswerMatches(Q, TEXT("  the unstructured ")));
	TestTrue(TEXT("one typo"), Cramwich::TypedAnswerMatches(Q, TEXT("unstructred")));
	TestTrue(TEXT("two typos in a long word"), Cramwich::TypedAnswerMatches(Q, TEXT("unstrcturd")));
	TestTrue(TEXT("accepted alternate"), Cramwich::TypedAnswerMatches(Q, TEXT("unstructured data")));
	TestTrue(TEXT("punctuation ignored"), Cramwich::TypedAnswerMatches(Q, TEXT("Unstructured.")));
	TestFalse(TEXT("a different word is not a typo"), Cramwich::TypedAnswerMatches(Q, TEXT("structured")));
	TestFalse(TEXT("semi-structured is wrong"), Cramwich::TypedAnswerMatches(Q, TEXT("semi-structured")));
	TestFalse(TEXT("empty"), Cramwich::TypedAnswerMatches(Q, TEXT("   ")));

	FCwQuestion Short = MakeID();
	Short.Answer = TEXT("ETL");
	Short.Accepted.Reset();
	Short.Prompt = TEXT("Which process transforms data before loading it into the target system?");
	TestTrue(TEXT("short answer exact"), Cramwich::TypedAnswerMatches(Short, TEXT("etl")));
	TestFalse(TEXT("short answers need an exact match"), Cramwich::TypedAnswerMatches(Short, TEXT("ELT")));

	FCwQuestion Spaced = MakeID();
	Spaced.Answer = TEXT("Analytic sandbox");
	Spaced.Accepted.Reset();
	Spaced.Prompt = TEXT("What protected workspace lets a team explore data without disrupting production systems?");
	TestTrue(TEXT("hyphen for a space"), Cramwich::TypedAnswerMatches(Spaced, TEXT("analytic-sandbox")));
	TestTrue(TEXT("run together"), Cramwich::TypedAnswerMatches(Spaced, TEXT("analyticsandbox")));
	TestEqual(TEXT("normalize"), Cramwich::NormalizeAnswer(TEXT("  The  Big—Data!  ")), FString(TEXT("big data")));
	TestEqual(TEXT("edit distance"), Cramwich::EditDistance(TEXT("kitten"), TEXT("sitting")), 3);
	return true;
}

// ------------------------------------------------------------------------------------------------ validation

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizDisplayTest, "Cramwich.Quiz.Display", CwTestFlags)
bool FCwQuizDisplayTest::RunTest(const FString& Parameters)
{
	// the pixel fonts hold plain ASCII: reviewer text has to arrive as look-alikes, never as missing glyphs
	TestEqual(TEXT("arrows"), Cramwich::ForDisplay(TEXT("Extract \u2192 Load \u2192 Transform")), FString(TEXT("Extract -> Load -> Transform")));
	TestEqual(TEXT("em dash"), Cramwich::ForDisplay(TEXT("data\u2014driven")), FString(TEXT("data - driven")));
	TestEqual(TEXT("em dash between spaces"), Cramwich::ForDisplay(TEXT("Volume \u2014 size")), FString(TEXT("Volume - size")));
	TestEqual(TEXT("en dash"), Cramwich::ForDisplay(TEXT("2010\u20132020")), FString(TEXT("2010-2020")));
	TestEqual(TEXT("curly quotes"), Cramwich::ForDisplay(TEXT("\u201Cbig\u201D isn\u2019t")), FString(TEXT("\"big\" isn't")));
	TestEqual(TEXT("ellipsis"), Cramwich::ForDisplay(TEXT("and so on\u2026")), FString(TEXT("and so on...")));
	TestEqual(TEXT("comparisons"), Cramwich::ForDisplay(TEXT("x \u2264 y \u2265 z")), FString(TEXT("x <= y >= z")));
	TestEqual(TEXT("no-break space"), Cramwich::ForDisplay(TEXT("10\u00A0GB")), FString(TEXT("10 GB")));
	TestEqual(TEXT("accents"), Cramwich::ForDisplay(TEXT("A\u00F1o caf\u00E9 \u00C9cole")), FString(TEXT("Ano cafe Ecole")));
	TestEqual(TEXT("fold sharp s and ligatures"), Cramwich::FoldAccents(TEXT("Stra\u00DFe \u00C6ther \u0153uvre")), FString(TEXT("Strasse AEther oeuvre")));
	TestEqual(TEXT("plain text unchanged"), Cramwich::ForDisplay(TEXT("Hadoop (HDFS): 3 copies, 128 MB blocks.")), FString(TEXT("Hadoop (HDFS): 3 copies, 128 MB blocks.")));
	const FString Mixed = Cramwich::ForDisplay(TEXT("\u201CVelocity\u201D \u2014 speed\u2026 \u2192 r\u00E9sum\u00E9 \u2018ok\u2019 \u00A0\u2013"));
	bool bAscii = true;
	for (const TCHAR C : Mixed) bAscii &= C >= 32 && C < 127;
	TestTrue(FString::Printf(TEXT("only ASCII left in '%s'"), *Mixed), bAscii);

	// a typed answer is checked without accents, so a player without the accent keys can still be right
	TestEqual(TEXT("normalize folds accents"), Cramwich::NormalizeAnswer(TEXT("Caf\u00E9 Ol\u00E9!")), FString(TEXT("cafe ole")));
	FCwQuestion Q;
	Q.Format = EQuizFormat::Identification;
	Q.Answer = TEXT("Pa\u00F1uelo");
	TestTrue(TEXT("typed without the tilde"), Cramwich::TypedAnswerMatches(Q, TEXT("panuelo")));
	TestTrue(TEXT("typed with the tilde"), Cramwich::TypedAnswerMatches(Q, TEXT("Pa\u00F1uelo")));
	TestFalse(TEXT("a different word"), Cramwich::TypedAnswerMatches(Q, TEXT("panadero")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizValidateTest, "Cramwich.Quiz.Validate", CwTestFlags)
bool FCwQuizValidateTest::RunTest(const FString& Parameters)
{
	FString Why;
	FCwQuestion Q;

	Q = MakeTF(); TestTrue(TEXT("good true/false"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeTF(); Q.Prompt = TEXT("  "); TestFalse(TEXT("true/false needs a statement"), Cramwich::ValidateQuestion(Q, Why));

	Q = MakeMC(); TestTrue(TEXT("good multiple choice"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMC(); Q.Choices.Pop(); TestFalse(TEXT("3 choices"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMC(); Q.Choices[2] = TEXT("the EARLIEST added "); TestFalse(TEXT("duplicate choice"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMC(); Q.Correct = { 4 }; TestFalse(TEXT("correct index out of range"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMC(); Q.Correct = { 0, 1 }; TestFalse(TEXT("two right answers"), Cramwich::ValidateQuestion(Q, Why));

	Q = MakeMatch(); TestTrue(TEXT("good matching"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMatch(); Q.Terms.Add(TEXT("Heap")); Q.Matches.Add(TEXT("Smallest first"));
	TestTrue(TEXT("five pairs trim to four"), Cramwich::ValidateQuestion(Q, Why));
	TestEqual(TEXT("trimmed terms"), Q.Terms.Num(), 4);
	TestEqual(TEXT("trimmed matches"), Q.Matches.Num(), 4);
	Q = MakeMatch(); Q.Matches.Pop(); TestFalse(TEXT("uneven pairs"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeMatch(); Q.Matches[1] = Q.Matches[0]; TestFalse(TEXT("two terms share a meaning"), Cramwich::ValidateQuestion(Q, Why));

	Q = MakeEnum(); TestTrue(TEXT("good enumeration"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeEnum(); Q.Correct = { 0 }; TestFalse(TEXT("one right box is not enumeration"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeEnum(); Q.Correct = { 0, 1, 2, 3, 4, 5, 6, 7 }; TestFalse(TEXT("every box right"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeEnum(); Q.Correct = { 0, 0, 1 }; TestFalse(TEXT("repeated index"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeEnum(); Q.Choices.SetNum(5); TestFalse(TEXT("too few boxes"), Cramwich::ValidateQuestion(Q, Why));

	Q = MakeID(); TestTrue(TEXT("good identification"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeID(); Q.Prompt = TEXT("Unstructured data has no predefined model. What is it called?");
	TestFalse(TEXT("prompt gives the answer away"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeID(); Q.Prompt = TEXT("What kind of data, like unstructured data, has no model?"); Q.Answer = TEXT("Raw");
	TestFalse(TEXT("prompt contains an accepted answer"), Cramwich::ValidateQuestion(Q, Why));
	Q = MakeID(); Q.Answer = TEXT("a very long answer that is really a whole sentence"); TestFalse(TEXT("answer too long to type"), Cramwich::ValidateQuestion(Q, Why));
	return true;
}

// ------------------------------------------------------------------------------------------------ JSON

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizRoundTripTest, "Cramwich.Quiz.RoundTrip", CwTestFlags)
bool FCwQuizRoundTripTest::RunTest(const FString& Parameters)
{
	FCwQuizBank Bank;
	Bank.Title = TEXT("Big Data Reviewer");
	Bank.Subject = TEXT("Data science");
	Bank.Summary = TEXT("Chapters 1 and 2.");
	Bank.SourceFile = TEXT("reviewer.docx");
	Bank.SourceType = TEXT("docx");
	Bank.Created = FDateTime(2026, 12, 8, 10, 30, 0);
	Bank.QuotesChecked = 40;
	Bank.QuotesFound = 38;
	Bank.Dropped = 3;
	FCwTopic T;
	T.Name = TEXT("Data structures");
	T.Facts = { TEXT("Four kinds") };
	T.Quotes = { TEXT("Structured = fixed schema") };
	Bank.Topics.Add(T);
	Bank.Questions = { MakeTF(), MakeMC(), MakeMatch(), MakeEnum(), MakeID() };
	Bank.Questions[1].TimesAsked = 2;
	Bank.Questions[4].Quote = TEXT("No inherent predefined data model.");

	FCwQuizBank Back;
	FString Err;
	TestTrue(TEXT("parses"), FCwQuizBank::FromJson(Bank.ToJson(), Back, Err));
	TestEqual(TEXT("title"), Back.Title, Bank.Title);
	TestEqual(TEXT("source"), Back.SourceFile, Bank.SourceFile);
	TestEqual(TEXT("created"), Back.Created, Bank.Created);
	TestEqual(TEXT("quotes found"), Back.QuotesFound, 38);
	TestEqual(TEXT("dropped"), Back.Dropped, 3);
	if (TestEqual(TEXT("topics"), Back.Topics.Num(), 1) && Back.Topics[0].Quotes.Num() == 1)
	{
		TestEqual(TEXT("topic quote"), Back.Topics[0].Quotes[0], FString(TEXT("Structured = fixed schema")));
	}
	TestEqual(TEXT("questions"), Back.Questions.Num(), 5);
	if (Back.Questions.Num() == 5)
	{
		TestTrue(TEXT("tf answer"), Back.Questions[0].bAnswerTrue);
		TestEqual(TEXT("mc correct"), Back.Questions[1].Correct[0], 0);
		TestEqual(TEXT("mc asked"), Back.Questions[1].TimesAsked, 2);
		TestEqual(TEXT("match pairs"), Back.Questions[2].Matches[3], FString(TEXT("Highest priority first")));
		TestEqual(TEXT("enum correct"), Back.Questions[3].Correct.Num(), 3);
		TestEqual(TEXT("id accepted"), Back.Questions[4].Accepted[0], FString(TEXT("Unstructured data")));
		TestEqual(TEXT("id quote"), Back.Questions[4].Quote, FString(TEXT("No inherent predefined data model.")));
		TestEqual(TEXT("format"), Back.Questions[4].Format, EQuizFormat::Identification);
	}

	// a bad question in the file is dropped, the rest load
	Bank.Questions[1].Choices.Pop();
	TestTrue(TEXT("parses with a bad question"), FCwQuizBank::FromJson(Bank.ToJson(), Back, Err));
	TestEqual(TEXT("bad one dropped"), Back.Questions.Num(), 4);
	TestFalse(TEXT("garbage fails"), FCwQuizBank::FromJson(TEXT("{ not json"), Back, Err));
	return true;
}

// ------------------------------------------------------------------------------------------------ drawing and answering

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizDrawTest, "Cramwich.Quiz.Draw", CwTestFlags)
bool FCwQuizDrawTest::RunTest(const FString& Parameters)
{
	FCwQuizBank Bank;
	FCwQuestion A = MakeMC(); A.Id = TEXT("a"); A.Topic = TEXT("Queues"); A.TimesAsked = 3;
	FCwQuestion B = MakeMC(); B.Id = TEXT("b"); B.Topic = TEXT("Stacks"); B.TimesAsked = 0;
	FCwQuestion C = MakeMC(); C.Id = TEXT("c"); C.Topic = TEXT("Queues"); C.TimesAsked = 0;
	Bank.Questions = { A, B, C, MakeTF() };
	FRandomStream Rng(7);
	FCwQuestion Out;
	TestTrue(TEXT("draws"), Bank.Draw(EQuizFormat::MultipleChoice, { TEXT("Stacks") }, Rng, Out));
	TestEqual(TEXT("least asked, avoiding the recent topic"), Out.Id, FString(TEXT("c")));
	TestEqual(TEXT("bumped"), Bank.Questions[2].TimesAsked, 1);
	TestTrue(TEXT("draws again"), Bank.Draw(EQuizFormat::MultipleChoice, {}, Rng, Out));
	TestEqual(TEXT("then the other unasked one"), Out.Id, FString(TEXT("b")));
	TestFalse(TEXT("none of that format"), Bank.Draw(EQuizFormat::Matching, {}, Rng, Out));
	TestEqual(TEXT("count"), Bank.Count(EQuizFormat::MultipleChoice), 3);
	TestEqual(TEXT("rarity to format"), Cramwich::FormatForRarity(ERarity::Epic), EQuizFormat::Enumeration);
	TestEqual(TEXT("legendary types"), Cramwich::FormatForRarity(ERarity::Legendary), EQuizFormat::Identification);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizAnswerTest, "Cramwich.Quiz.Answer", CwTestFlags)
bool FCwQuizAnswerTest::RunTest(const FString& Parameters)
{
	FCwQuizBank Bank;
	Bank.Questions = { MakeTF(), MakeMC(), MakeMatch(), MakeEnum(), MakeID() };
	for (int32 Seed = 1; Seed <= 25; ++Seed)
	{
		FRandomStream Rng(Seed);
		for (int32 F = 0; F < (int32)EQuizFormat::MAX; ++F)
		{
			FCwQuestion Q;
			if (!TestTrue(TEXT("draws each format"), Bank.Draw((EQuizFormat)F, {}, Rng, Q))) continue;
			const FString Name = Cramwich::FormatKey(Q.Format);
			FCwAnswer Ans;
			Ans.Reset(Q);
			TestFalse(*FString::Printf(TEXT("%s blank is incomplete"), *Name), Cramwich::IsAnswerComplete(Q, Ans));
			Cramwich::FillAnswer(Q, Ans, true);
			TestTrue(*FString::Printf(TEXT("%s right answer complete"), *Name), Cramwich::IsAnswerComplete(Q, Ans));
			TestTrue(*FString::Printf(TEXT("%s right answer correct"), *Name), Cramwich::IsAnswerCorrect(Q, Ans));
			Ans.Reset(Q);
			Cramwich::FillAnswer(Q, Ans, false);
			TestTrue(*FString::Printf(TEXT("%s wrong answer complete"), *Name), Cramwich::IsAnswerComplete(Q, Ans));
			TestFalse(*FString::Printf(TEXT("%s wrong answer marked wrong"), *Name), Cramwich::IsAnswerCorrect(Q, Ans));
			TestFalse(*FString::Printf(TEXT("%s has a correct-answer line"), *Name), Cramwich::CorrectAnswerText(Q).IsEmpty());
		}
	}
	// the shuffle keeps meaning with its term
	FRandomStream Rng(3);
	FCwQuestion M;
	Bank.Draw(EQuizFormat::Matching, {}, Rng, M);
	for (int32 t = 0; t < M.Terms.Num(); ++t)
	{
		const FString Want = MakeMatch().Matches[MakeMatch().Terms.IndexOfByKey(M.Terms[t])];
		TestEqual(TEXT("match key points at the right meaning"), M.Matches[M.MatchKey[t]], Want);
	}
	FCwQuestion E;
	Bank.Draw(EQuizFormat::Enumeration, {}, Rng, E);
	TestEqual(TEXT("pick count"), Cramwich::PickCount(E), 3);
	for (int32 i : E.Correct)
	{
		TestTrue(TEXT("shuffled enumeration keeps the right boxes"), E.Choices[i].StartsWith(TEXT("V")) && MakeEnum().Correct.Contains(MakeEnum().Choices.IndexOfByKey(E.Choices[i])));
	}
	// enumeration needs exactly N ticked
	FCwAnswer Ans;
	Ans.Reset(E);
	Ans.Picked[0] = Ans.Picked[1] = true;
	TestFalse(TEXT("two of three ticked is incomplete"), Cramwich::IsAnswerComplete(E, Ans));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwQuizSampleTest, "Cramwich.Quiz.SampleBank", CwTestFlags)
bool FCwQuizSampleTest::RunTest(const FString& Parameters)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Cramwich/Quiz/SampleBank.json");
	FString Json;
	if (!TestTrue(TEXT("sample bank exists"), FFileHelper::LoadFileToString(Json, *Path)))
	{
		return false;
	}
	FCwQuizBank Bank;
	FString Err;
	TestTrue(TEXT("sample bank parses"), FCwQuizBank::FromJson(Json, Bank, Err));
	TestEqual(TEXT("no sample question fails the checks"), Bank.Dropped, 0);
	TestTrue(TEXT("marked as the sample"), Bank.bSample);
	for (int32 F = 0; F < (int32)EQuizFormat::MAX; ++F)
	{
		TestTrue(*FString::Printf(TEXT("at least 5 %s"), *Cramwich::FormatKey((EQuizFormat)F)), Bank.Count((EQuizFormat)F) >= 5);
	}
	return true;
}

// ------------------------------------------------------------------------------------------------ reviewer files

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwReviewerXmlTest, "Cramwich.Reviewer.Xml", CwTestFlags)
bool FCwReviewerXmlTest::RunTest(const FString& Parameters)
{
	const FString Docx = TEXT(
		"<w:document><w:body>"
		"<w:p><w:pPr><w:tabs><w:tab w:val=\"left\" w:pos=\"720\"/></w:tabs></w:pPr><w:r><w:t>Big Data &amp; Analytics</w:t></w:r></w:p>"
		"<w:p><w:pPr><w:numPr><w:ilvl w:val=\"0\"/></w:numPr></w:pPr><w:r><w:t xml:space=\"preserve\">Volume </w:t></w:r><w:r><w:t>matters</w:t></w:r></w:p>"
		"<w:p><w:r><w:t>Term</w:t></w:r><w:r><w:tab/><w:t>Meaning &lt;x&gt; &#8594; &#x2192;</w:t></w:r></w:p>"
		"<w:tbl><w:tr><w:tc><w:p><w:r><w:t>ETL</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>Extract</w:t></w:r></w:p><w:p><w:r><w:t>then load</w:t></w:r></w:p></w:tc></w:tr>"
		"<w:tr><w:tc><w:p><w:r><w:t>ELT</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>Load first</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
		"<w:p><w:r><w:t>End</w:t></w:r><w:r><w:br/><w:t>line two</w:t></w:r></w:p>"
		"</w:body></w:document>");
	const FString T = Cramwich::DocxXmlToText(Docx);
	TestTrue(TEXT("entities"), T.Contains(TEXT("Big Data & Analytics")));
	TestFalse(TEXT("tab stops are not tabs"), T.StartsWith(TEXT("\t")));
	TestTrue(TEXT("list item"), T.Contains(TEXT("- Volume matters")));
	TestTrue(TEXT("tab and numeric entities"), T.Contains(TEXT("Term\tMeaning <x> → →")));
	TestTrue(TEXT("table row"), T.Contains(TEXT("ETL | Extract then load")));
	TestTrue(TEXT("second row"), T.Contains(TEXT("ELT | Load first")));
	TestTrue(TEXT("line break"), T.Contains(TEXT("End\nline two")));

	const FString Slide = TEXT("<p:sld><p:cSld><p:spTree><p:sp><p:txBody><a:p><a:r><a:t>Phase 1</a:t></a:r></a:p>"
		"<a:p><a:r><a:t>Discovery</a:t></a:r><a:br/><a:r><a:t>frames the problem</a:t></a:r></a:p></p:txBody></p:sp></p:spTree></p:cSld></p:sld>");
	const FString S = Cramwich::PptxSlideXmlToText(Slide);
	TestTrue(TEXT("slide paragraphs"), S.Contains(TEXT("Phase 1\nDiscovery\nframes the problem")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwReviewerQuotesTest, "Cramwich.Reviewer.Quotes", CwTestFlags)
bool FCwReviewerQuotesTest::RunTest(const FString& Parameters)
{
	const FString Source = TEXT("A stack supports push, pop, peek, and isEmpty, and the newest item always leaves first.\n"
		"Exam trap: A queue can hold the same item twice. In a print spooler, the oldest job is always printed next.");
	TArray<FString> Quotes = {
		TEXT("push, pop,   peek and isEmpty"),                                      // spacing and a missing comma
		TEXT("“the oldest job is always printed next”"),                              // curly quotes
		TEXT("A stack is just a sorted list"),                                       // not in the text
		TEXT("A queue can hold ... always printed next") };                           // an ellipsis
	TestEqual(TEXT("three of four found"), Cramwich::CountQuotesFound(Source, Quotes), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwReviewerFilesTest, "Cramwich.Reviewer.Files", CwTestFlags)
bool FCwReviewerFilesTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Cramwich/Test");
	FString Error;
	FCwReviewerFile File;

	const FString Short = Dir / TEXT("short.txt");
	FFileHelper::SaveStringToFile(TEXT("Just a line of text."), *Short, FFileHelper::EEncodingOptions::ForceUTF8);
	TestFalse(TEXT("too short"), Cramwich::ReadReviewer(Short, File, Error));
	TestTrue(TEXT("says almost no text"), Error.Contains(TEXT("almost no text")));

	const FString Txt = Dir / TEXT("notes.md");
	FFileHelper::SaveStringToFile(FString::ChrN(30, TEXT('x')) + TEXT(" Stacks remove the newest item first; queues remove the oldest. ") + FString::ChrN(200, TEXT('y')), *Txt, FFileHelper::EEncodingOptions::ForceUTF8);
	TestTrue(TEXT("markdown reads"), Cramwich::ReadReviewer(Txt, File, Error));
	TestEqual(TEXT("type"), File.Type, FString(TEXT("md")));
	TestTrue(TEXT("text kept"), File.Text.Contains(TEXT("queues remove the oldest")));

	const FString Doc = Dir / TEXT("old.doc");
	FFileHelper::SaveStringToFile(TEXT("binary"), *Doc);
	TestFalse(TEXT("legacy .doc refused"), Cramwich::ReadReviewer(Doc, File, Error));
	TestTrue(TEXT("says to save as docx"), Error.Contains(TEXT(".docx")));

	const FString FakePdf = Dir / TEXT("fake.pdf");
	FFileHelper::SaveStringToFile(TEXT("this is not a pdf at all"), *FakePdf);
	TestFalse(TEXT("not really a PDF"), Cramwich::ReadReviewer(FakePdf, File, Error));

	TestFalse(TEXT("missing file"), Cramwich::ReadReviewer(Dir / TEXT("nope.pdf"), File, Error));

	FString DocxPath, PptxPath;
	if (FParse::Value(FCommandLine::Get(), TEXT("cramwichdocx="), DocxPath))
	{
		TestTrue(FString::Printf(TEXT("docx fixture reads (%s)"), *Error), Cramwich::ReadReviewer(DocxPath, File, Error));
		TestEqual(TEXT("docx type"), File.Type, FString(TEXT("docx")));
		TestTrue(TEXT("docx is text"), File.Kind == EReviewerKind::Text);
		TestTrue(TEXT("docx has its words"), File.Text.Contains(TEXT("Quasi-structured")));
		TestTrue(TEXT("docx table rows"), File.Text.Contains(TEXT("ETL | Extract → Transform → Load")));
		FFileHelper::SaveStringToFile(File.Text, *(Dir / TEXT("docx_extracted.txt")), FFileHelper::EEncodingOptions::ForceUTF8);
		AddInfo(FString::Printf(TEXT("docx: %d chars, %d paragraphs"), File.Text.Len(), File.Parts));
	}
	else
	{
		AddWarning(TEXT("no -cramwichdocx= fixture given: the .docx check was skipped"));
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("cramwichpptx="), PptxPath))
	{
		TestTrue(FString::Printf(TEXT("pptx fixture reads (%s)"), *Error), Cramwich::ReadReviewer(PptxPath, File, Error));
		const int32 S1 = File.Text.Find(TEXT("Slide 1"));
		const int32 S2 = File.Text.Find(TEXT("Slide 2"));
		const int32 S10 = File.Text.Find(TEXT("Slide 10"));
		TestTrue(TEXT("slides in order"), S1 >= 0 && S2 > S1 && S10 > S2);
		TestTrue(TEXT("deflated slide text"), File.Text.Contains(TEXT("Operationalize")));
		TestEqual(TEXT("slide count"), File.Parts, 3);
	}
	else
	{
		AddWarning(TEXT("no -cramwichpptx= fixture given: the .pptx check was skipped"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwAIParseTest, "Cramwich.AI.Parse", CwTestFlags)
bool FCwAIParseTest::RunTest(const FString&)
{
	// Gemini's SSE stream: each event is a whole GenerateContentResponse. Text is split across chunks, a thought part is
	// skipped, the finish reason and the token counts come in the last chunk.
	const FString Sse = TEXT(
		"data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"text\":\"hmm {not json\",\"thought\":true}]},\"index\":0}]}\r\n\r\n"
		"data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"text\":\"{\\\"verdicts\\\":\"}]},\"index\":0}],\"usageMetadata\":{\"promptTokenCount\":5000}}\r\n\r\n"
		"data: {\"candidates\":[{\"content\":{\"role\":\"model\",\"parts\":[{\"text\":\"[]}\"}]},\"finishReason\":\"STOP\",\"index\":0}],"
		"\"usageMetadata\":{\"promptTokenCount\":5000,\"cachedContentTokenCount\":4500,\"candidatesTokenCount\":321,\"thoughtsTokenCount\":800,\"totalTokenCount\":6121},"
		"\"modelVersion\":\"gemini-3.8-flash\"}\r\n\r\n");
	const FCwQuizMaker::FReply R = FCwQuizMaker::ParseReply(Sse);
	TestEqual(TEXT("text joined across chunks, thought skipped"), R.Text, FString(TEXT("{\"verdicts\":[]}")));
	TestEqual(TEXT("finish reason"), R.FinishReason, FString(TEXT("STOP")));
	TestEqual(TEXT("prompt tokens"), R.PromptTokens, 5000);
	TestEqual(TEXT("cached tokens"), R.CachedTokens, 4500);
	TestEqual(TEXT("output tokens"), R.OutputTokens, 321);
	TestEqual(TEXT("thought tokens"), R.ThoughtTokens, 800);
	TestTrue(TEXT("complete"), R.bComplete);
	TestTrue(TEXT("no error"), R.ErrorMessage.IsEmpty() && R.ErrorStatus.IsEmpty());

	// A whole (non-streamed) reply reads the same way
	const FCwQuizMaker::FReply Whole = FCwQuizMaker::ParseReply(TEXT("{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{}\"}]},\"finishReason\":\"STOP\"}]}"));
	TestEqual(TEXT("whole reply text"), Whole.Text, FString(TEXT("{}")));
	TestTrue(TEXT("whole reply complete"), Whole.bComplete);

	// A daily quota error, in Google's usual error shape with retry and quota details
	const FCwQuizMaker::FReply Day = FCwQuizMaker::ParseReply(TEXT(
		"{\"error\":{\"code\":429,\"status\":\"RESOURCE_EXHAUSTED\",\"message\":\"You exceeded your current quota.\",\"details\":["
		"{\"@type\":\"type.googleapis.com/google.rpc.QuotaFailure\",\"violations\":[{\"quotaId\":\"GenerateRequestsPerDayPerProjectPerModel-FreeTier\"}]},"
		"{\"@type\":\"type.googleapis.com/google.rpc.RetryInfo\",\"retryDelay\":\"37s\"}]}}"));
	TestEqual(TEXT("error status"), Day.ErrorStatus, FString(TEXT("RESOURCE_EXHAUSTED")));
	TestEqual(TEXT("error message"), Day.ErrorMessage, FString(TEXT("You exceeded your current quota.")));
	TestEqual(TEXT("retry delay"), Day.RetryDelay, 37.f);
	TestTrue(TEXT("daily quota"), Day.bDaily);

	// A per-minute limit: retry, not daily
	const FCwQuizMaker::FReply Minute = FCwQuizMaker::ParseReply(TEXT(
		"[{\"error\":{\"code\":429,\"status\":\"RESOURCE_EXHAUSTED\",\"message\":\"Quota exceeded.\",\"details\":["
		"{\"@type\":\"type.googleapis.com/google.rpc.QuotaFailure\",\"violations\":[{\"quotaId\":\"GenerateRequestsPerMinutePerProjectPerModel-FreeTier\"}]}]}}]"));
	TestEqual(TEXT("array-wrapped error read"), Minute.ErrorStatus, FString(TEXT("RESOURCE_EXHAUSTED")));
	TestFalse(TEXT("per-minute is not daily"), Minute.bDaily);
	TestTrue(TEXT("no retry delay given"), Minute.RetryDelay < 0.f);

	// The newer error shape: a string code
	const FCwQuizMaker::FReply Str = FCwQuizMaker::ParseReply(TEXT("{\"error\":{\"code\":\"quota_exceeded\",\"message\":\"Daily quota exceeded.\"}}"));
	TestEqual(TEXT("string code kept as the status"), Str.ErrorStatus, FString(TEXT("quota_exceeded")));
	TestTrue(TEXT("quota_exceeded is daily"), Str.bDaily);

	// A key error and the reason it carries
	const FCwQuizMaker::FReply Key = FCwQuizMaker::ParseReply(TEXT(
		"{\"error\":{\"code\":400,\"message\":\"API key not valid. Please pass a valid API key.\",\"status\":\"INVALID_ARGUMENT\","
		"\"details\":[{\"@type\":\"type.googleapis.com/google.rpc.ErrorInfo\",\"reason\":\"API_KEY_INVALID\"}]}}"));
	TestEqual(TEXT("error reason"), Key.ErrorReason, FString(TEXT("API_KEY_INVALID")));

	// A blocked prompt
	const FCwQuizMaker::FReply Blocked = FCwQuizMaker::ParseReply(TEXT("data: {\"promptFeedback\":{\"blockReason\":\"PROHIBITED_CONTENT\"}}\r\n\r\n"));
	TestEqual(TEXT("block reason"), Blocked.BlockReason, FString(TEXT("PROHIBITED_CONTENT")));

	// Not JSON at all (a proxy's HTML page)
	const FCwQuizMaker::FReply Html = FCwQuizMaker::ParseReply(TEXT("<html><body>Bad gateway</body></html>"));
	TestTrue(TEXT("html is not complete"), !Html.bComplete && Html.Text.IsEmpty());

	// A stream cut off before its finish reason
	const FCwQuizMaker::FReply Cut = FCwQuizMaker::ParseReply(TEXT("data: {\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"a\\\":\"}]}}]}\r\n\r\n"));
	TestFalse(TEXT("cut stream not complete"), Cut.bComplete);
	TestFalse(TEXT("cut stream text is not JSON"), Cramwich::ParseJsonObject(Cut.Text).IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwAIKeyTest, "Cramwich.AI.Key", CwTestFlags)
bool FCwAIKeyTest::RunTest(const FString&)
{
	TestEqual(TEXT("mask"), FCwQuizMaker::MaskKey(TEXT("AIzaSyD-1234567890abcdefghijk3Q9")), FString(TEXT("AIza...k3Q9")));
	TestEqual(TEXT("mask a short value"), FCwQuizMaker::MaskKey(TEXT("abc")), FString(TEXT("...")));
	FString Why;
	TestFalse(TEXT("empty"), FCwQuizMaker::IsPlausibleKey(TEXT(""), Why));
	TestTrue(TEXT("empty says why"), !Why.IsEmpty());
	TestFalse(TEXT("a sentence"), FCwQuizMaker::IsPlausibleKey(TEXT("hello world, this is not a key at all"), Why));
	TestFalse(TEXT("a link"), FCwQuizMaker::IsPlausibleKey(TEXT("https://aistudio.google.com/apikey"), Why));
	TestFalse(TEXT("too short"), FCwQuizMaker::IsPlausibleKey(TEXT("AIza123456"), Why));
	TestFalse(TEXT("too long"), FCwQuizMaker::IsPlausibleKey(FString::ChrN(300, TEXT('a')), Why));
	TestTrue(TEXT("a real-looking key, with spaces and a newline around it"), FCwQuizMaker::IsPlausibleKey(TEXT("  FAKE_a1b2C3d4E5f6G7h8I9j0K1l2M3n4O5p6Q\n"), Why));
	// AI Studio's keys since May 2026 ("auth keys"): AQ. then 50 more characters, 53 in all, with a dot in them
	const FString AuthKey = TEXT("AQ.FAKE-test_key0000000000000000000000000000000000000");
	TestEqual(TEXT("auth key fixture is 53 characters"), AuthKey.Len(), 53);
	TestTrue(TEXT("an AQ. auth key"), FCwQuizMaker::IsPlausibleKey(AuthKey, Why));
	TestTrue(TEXT("an AQ. auth key copied with a newline"), FCwQuizMaker::IsPlausibleKey(AuthKey + TEXT("\n"), Why));
	TestFalse(TEXT("a sentence with dots"), FCwQuizMaker::IsPlausibleKey(TEXT("Copy the key. Then press PASTE KEY in the game."), Why));
	TestEqual(TEXT("mask an auth key"), FCwQuizMaker::MaskKey(AuthKey), FString(TEXT("AQ.F...0000")));
	TestEqual(TEXT("key page"), FCwQuizMaker::GetKeyUrl(), FString(TEXT("https://aistudio.google.com/apikey")));

	// each key has its own profile, named from a hash so the key itself is never a folder name
	const FString Id = UCramwichGameInstance::KeyProfileId(AuthKey);
	TestTrue(TEXT("key profile id is a plain folder name"), Id.StartsWith(TEXT("k-")) && Id.Len() == 18 && !Id.Contains(TEXT("FAKE")));
	TestEqual(TEXT("the same key, copied with spaces, has the same profile"), UCramwichGameInstance::KeyProfileId(TEXT(" ") + AuthKey + TEXT("\n")), Id);
	TestTrue(TEXT("another key has another profile"), UCramwichGameInstance::KeyProfileId(AuthKey.Replace(TEXT("FAKE"), TEXT("FAKF"))) != Id);

	FCwAISettings S;
	TestFalse(TEXT("nothing set: no way to call Gemini"), S.HasKey());
	S.AccessToken = TEXT("ya29.fake");
	TestTrue(TEXT("a sign-in is enough"), S.HasKey());
	TestTrue(TEXT("and it is used as a sign-in"), S.IsSignIn());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwAISettingsTest, "Cramwich.AI.Settings", CwTestFlags)
bool FCwAISettingsTest::RunTest(const FString&)
{
	// Fake keys only. The settings file gives a developer's key, the model and the address.
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Cramwich/Test/Settings");
	const FString Ini = Dir / TEXT("CramwichAI.ini");
	const FString FromIni = TEXT("FAKE-INI-KEY-1111111111111111111111111");
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("[Gemini]\nApiKey = \"%s\"\nModel=models/gemini-4-hydrogen\nBaseUrl=http://127.0.0.1:9//\n"), *FromIni), *Ini);

	const FCwAISettings A = FCwQuizMaker::LoadSettingsFrom({ Ini }, true);
	TestEqual(TEXT("the file's key"), A.ApiKey, FromIni);
	TestEqual(TEXT("file key source is its path in test settings"), A.KeySource, Ini);
	TestEqual(TEXT("model from the file, models/ dropped"), A.Model, FString(TEXT("gemini-4-hydrogen")));
	TestEqual(TEXT("address from the file, trailing slashes dropped"), A.BaseUrl, FString(TEXT("http://127.0.0.1:9")));
	TestTrue(TEXT("a settings file never sets a sign-in"), A.AccessToken.IsEmpty());

	const FCwAISettings C = FCwQuizMaker::LoadSettingsFrom({ Dir / TEXT("missing.ini") }, true);
	TestFalse(TEXT("no files: no key (and no environment in test settings)"), C.HasKey());
	TestEqual(TEXT("default model"), C.Model, FString(TEXT("gemini-3.8-flash")));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwGoogleCryptoTest, "Cramwich.Google.Crypto", CwTestFlags)
bool FCwGoogleCryptoTest::RunTest(const FString&)
{
	// FIPS 180-4 examples, and one message that pads into a second block
	TestEqual(TEXT("sha256 of nothing"), CwCrypto::Hex(CwCrypto::Sha256(FString())),
		FString(TEXT("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")));
	TestEqual(TEXT("sha256 abc"), CwCrypto::Hex(CwCrypto::Sha256(FString(TEXT("abc")))),
		FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
	TestEqual(TEXT("sha256 of 56 bytes"), CwCrypto::Hex(CwCrypto::Sha256(FString(TEXT("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")))),
		FString(TEXT("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")));
	TestEqual(TEXT("sha256 of UTF-8 text"), CwCrypto::Hex(CwCrypto::Sha256(FString(TEXT("caf\u00e9")))),
		FString(TEXT("850f7dc43910ff890f8879c0ed26fe697c93a067ad93a7d50f466a7028a9bf4e")));
	// RFC 7636, appendix B
	TestEqual(TEXT("PKCE S256"), FCwGoogle::PkceChallenge(TEXT("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk")),
		FString(TEXT("E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM")));
	const TArray<uint8> Bytes = { 0xfb, 0xff, 0x00, 0x7e };
	const FString Url = CwCrypto::Base64Url(Bytes);
	TestEqual(TEXT("base64url: - and _, no padding"), Url, FString(TEXT("-_8Afg")));
	TArray<uint8> Back;
	TestTrue(TEXT("base64url decodes without padding"), CwCrypto::Base64UrlDecode(Url, Back));
	TestTrue(TEXT("and round-trips"), Back == Bytes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwGoogleParseTest, "Cramwich.Google.Parse", CwTestFlags)
bool FCwGoogleParseTest::RunTest(const FString&)
{
	// Google's client file for a Desktop app (fake values)
	FCwGoogleClient C;
	FString Error;
	TestTrue(TEXT("desktop client"), FCwGoogle::ParseClientJson(TEXT("{\"installed\":{\"client_id\":\"123-abc.apps.googleusercontent.com\",\"project_id\":\"cramwich\",")
		TEXT("\"auth_uri\":\"https://accounts.google.com/o/oauth2/auth\",\"token_uri\":\"https://oauth2.googleapis.com/token\",\"client_secret\":\"FAKE-secret\",")
		TEXT("\"redirect_uris\":[\"http://localhost\"]}}"), C, Error));
	TestEqual(TEXT("client id"), C.ClientId, FString(TEXT("123-abc.apps.googleusercontent.com")));
	TestEqual(TEXT("client secret"), C.ClientSecret, FString(TEXT("FAKE-secret")));
	TestEqual(TEXT("auth address from the file"), C.AuthUrl, FString(TEXT("https://accounts.google.com/o/oauth2/auth")));
	TestTrue(TEXT("default scopes reach Gemini"), FCwGoogle::CanUseGemini(C.Scopes));
	FCwGoogleClient N;
	TestTrue(TEXT("client with its own scopes"), FCwGoogle::ParseClientJson(TEXT("{\"installed\":{\"client_id\":\"x\"},")
		TEXT("\"cramwich_scopes\":\" https://www.googleapis.com/auth/generative-language.retriever \"}"), N, Error));
	TestEqual(TEXT("its scopes, with openid and email always asked for"), N.Scopes,
		FString(TEXT("openid email https://www.googleapis.com/auth/generative-language.retriever")));
	FCwGoogleClient W;
	TestFalse(TEXT("a web client is refused"), FCwGoogle::ParseClientJson(TEXT("{\"web\":{\"client_id\":\"x\"}}"), W, Error));
	TestTrue(TEXT("and says so"), Error.Contains(TEXT("Desktop app")));
	TestFalse(TEXT("not JSON"), FCwGoogle::ParseClientJson(TEXT("client_id=x"), W, Error));

	// the sign-in page's address carries everything Google needs, encoded
	const FString Auth = FCwGoogle::MakeAuthUrl(C, TEXT("http://127.0.0.1:51234"), TEXT("st4te"), TEXT("ch-al_lenge"), TEXT("a@example.test"));
	TestTrue(TEXT("starts at the auth address"), Auth.StartsWith(TEXT("https://accounts.google.com/o/oauth2/auth?")));
	TestTrue(TEXT("redirect encoded"), Auth.Contains(TEXT("redirect_uri=http%3A%2F%2F127.0.0.1%3A51234")));
	TestTrue(TEXT("S256"), Auth.Contains(TEXT("code_challenge=ch-al_lenge&code_challenge_method=S256")));
	TestTrue(TEXT("offline"), Auth.Contains(TEXT("access_type=offline")));
	TestTrue(TEXT("scopes, space encoded"), Auth.Contains(TEXT("scope=openid%20email%20profile%20https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fcloud-platform")));
	TestTrue(TEXT("login hint"), Auth.Contains(TEXT("login_hint=a%40example.test")));
	TestTrue(TEXT("state"), Auth.Contains(TEXT("state=st4te")));

	// the browser coming back
	FString Path;
	TMap<FString, FString> Query;
	TestTrue(TEXT("request line"), FCwGoogle::ParseRequestLine(TEXT("GET /?state=st4te&code=4%2F0Ab-c_d&scope=email+openid HTTP/1.1"), Path, Query));
	TestEqual(TEXT("path"), Path, FString(TEXT("/")));
	TestEqual(TEXT("code decoded"), Query.FindRef(TEXT("code")), FString(TEXT("4/0Ab-c_d")));
	TestEqual(TEXT("plus is a space"), Query.FindRef(TEXT("scope")), FString(TEXT("email openid")));
	TestFalse(TEXT("only GET"), FCwGoogle::ParseRequestLine(TEXT("POST / HTTP/1.1"), Path, Query));
	TestTrue(TEXT("no query"), FCwGoogle::ParseRequestLine(TEXT("GET /favicon.ico HTTP/1.1"), Path, Query) && Path == TEXT("/favicon.ico") && Query.Num() == 0);

	// token replies, and the id token's claims
	const FString Claims = CwCrypto::Base64Url([] { FTCHARToUTF8 U(TEXT("{\"sub\":\"1234567890\",\"email\":\"a@example.test\",\"name\":\"Ana Cruz\"}")); return TArray<uint8>((const uint8*)U.Get(), U.Length()); }());
	const FString IdToken = TEXT("eyJhbGciOiJSUzI1NiJ9.") + Claims + TEXT(".c2ln");
	FCwGoogleTokens T;
	FString Err, Desc;
	TestTrue(TEXT("token reply"), FCwGoogle::ParseTokenReply(FString::Printf(TEXT("{\"access_token\":\"ya29.a\",\"expires_in\":3599,\"refresh_token\":\"1//r\",")
		TEXT("\"scope\":\"openid https://www.googleapis.com/auth/cloud-platform\",\"token_type\":\"Bearer\",\"id_token\":\"%s\"}"), *IdToken), T, Err, Desc));
	TestEqual(TEXT("refresh token"), T.RefreshToken, FString(TEXT("1//r")));
	TestTrue(TEXT("expires in about an hour"), T.ExpiresAt - FPlatformTime::Seconds() > 3500.0);
	FCwGoogleUser U;
	TestTrue(TEXT("id token"), FCwGoogle::ParseIdToken(T.IdToken, U));
	TestEqual(TEXT("sub"), U.Subject, FString(TEXT("1234567890")));
	TestEqual(TEXT("email"), U.Email, FString(TEXT("a@example.test")));
	TestEqual(TEXT("name"), U.Name, FString(TEXT("Ana Cruz")));
	TestFalse(TEXT("an error reply"), FCwGoogle::ParseTokenReply(TEXT("{\"error\":\"invalid_grant\",\"error_description\":\"Token has been expired or revoked.\"}"), T, Err, Desc));
	TestEqual(TEXT("its error"), Err, FString(TEXT("invalid_grant")));
	TestFalse(TEXT("garbage"), FCwGoogle::ParseIdToken(TEXT("not-a-token"), U));

	TestTrue(TEXT("cloud-platform reaches Gemini"), FCwGoogle::CanUseGemini(TEXT("openid https://www.googleapis.com/auth/cloud-platform email")));
	TestTrue(TEXT("so does generative-language"), FCwGoogle::CanUseGemini(TEXT("https://www.googleapis.com/auth/generative-language.retriever")));
	TestFalse(TEXT("email alone doesn't"), FCwGoogle::CanUseGemini(TEXT("openid email https://www.googleapis.com/auth/userinfo.email")));

	const FString Id = FCwGoogle::ProfileIdFor(TEXT("1234567890"));
	TestEqual(TEXT("profile id is stable"), Id, FCwGoogle::ProfileIdFor(TEXT("1234567890")));
	TestTrue(TEXT("and differs per account"), Id != FCwGoogle::ProfileIdFor(TEXT("1234567891")));
	TestTrue(TEXT("and is a plain folder name"), Id.StartsWith(TEXT("g-")) && Id.Len() == 18);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCwAIBodyTest, "Cramwich.AI.Body", CwTestFlags)
bool FCwAIBodyTest::RunTest(const FString&)
{
	FCwReviewerFile Txt;
	Txt.Name = TEXT("stacks.txt");
	Txt.Type = TEXT("txt");
	Txt.Kind = EReviewerKind::Text;
	Txt.Text = TEXT("A stack removes the newest item first. A queue removes the oldest item first.");
	const FString ReadBody = FCwQuizMaker::BuildBodyForTest(Txt, EQuizMakerStage::Reading, FString());
	const FString WriteBody = FCwQuizMaker::BuildBodyForTest(Txt, EQuizMakerStage::Writing, TEXT("{\"topics\":[]}"));
	const TSharedPtr<FJsonObject> R = Cramwich::ParseJsonObject(ReadBody);
	const TSharedPtr<FJsonObject> W = Cramwich::ParseJsonObject(WriteBody);
	if (!TestTrue(TEXT("bodies are JSON"), R.IsValid() && W.IsValid()))
	{
		return false;
	}
	const auto Part = [](const TSharedPtr<FJsonObject>& Body, int32 i) -> TSharedPtr<FJsonObject>
	{
		const TArray<TSharedPtr<FJsonValue>>* Contents = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
		if (Body->TryGetArrayField(TEXT("contents"), Contents) && Contents->Num() == 1
			&& (*Contents)[0]->AsObject()->TryGetArrayField(TEXT("parts"), Parts) && Parts->IsValidIndex(i))
		{
			return (*Parts)[i]->AsObject();
		}
		return nullptr;
	};
	const TSharedPtr<FJsonObject>* Sys = nullptr;
	TestTrue(TEXT("system instruction"), R->TryGetObjectField(TEXT("systemInstruction"), Sys) && Sys && (*Sys)->HasField(TEXT("parts")));
	const TSharedPtr<FJsonObject> Doc = Part(R, 0);
	const TSharedPtr<FJsonObject> Ask = Part(R, 1);
	TestTrue(TEXT("reviewer first, as text"), Doc.IsValid() && Doc->GetStringField(TEXT("text")).StartsWith(TEXT("<reviewer")));
	TestTrue(TEXT("the reviewer text is in it"), Doc.IsValid() && Doc->GetStringField(TEXT("text")).Contains(TEXT("A queue removes the oldest item first.")));
	TestTrue(TEXT("the ask second"), Ask.IsValid() && Ask->GetStringField(TEXT("text")).StartsWith(TEXT("Pass 1 of 3")));
	const TSharedPtr<FJsonObject> WDoc = Part(W, 0);
	TestTrue(TEXT("same reviewer part on every pass (cache prefix)"), Doc.IsValid() && WDoc.IsValid()
		&& Cramwich::JsonToString(Doc.ToSharedRef(), false) == Cramwich::JsonToString(WDoc.ToSharedRef(), false));
	const TSharedPtr<FJsonObject>* Gen = nullptr;
	if (TestTrue(TEXT("generation config"), R->TryGetObjectField(TEXT("generationConfig"), Gen) && Gen))
	{
		TestEqual(TEXT("JSON replies"), (*Gen)->GetStringField(TEXT("responseMimeType")), FString(TEXT("application/json")));
		const TSharedPtr<FJsonObject>* Schema = nullptr;
		TestTrue(TEXT("schema"), (*Gen)->TryGetObjectField(TEXT("responseJsonSchema"), Schema) && Schema && (*Schema)->GetStringField(TEXT("type")) == TEXT("object"));
		const TSharedPtr<FJsonObject>* Think = nullptr;
		TestTrue(TEXT("thinking level"), (*Gen)->TryGetObjectField(TEXT("thinkingConfig"), Think) && Think && (*Think)->GetStringField(TEXT("thinkingLevel")) == TEXT("high"));
		TestFalse(TEXT("no temperature"), (*Gen)->HasField(TEXT("temperature")));
		TestTrue(TEXT("output cap"), (*Gen)->GetNumberField(TEXT("maxOutputTokens")) > 0);
	}
	TestFalse(TEXT("no Messages API fields"), R->HasField(TEXT("messages")) || R->HasField(TEXT("model")));

	FCwReviewerFile Pdf;
	Pdf.Name = TEXT("notes.pdf");
	Pdf.Type = TEXT("pdf");
	Pdf.Kind = EReviewerKind::Pdf;
	Pdf.Pdf = { '%', 'P', 'D', 'F', '-', '1', '.', '7' };
	const TSharedPtr<FJsonObject> P = Cramwich::ParseJsonObject(FCwQuizMaker::BuildBodyForTest(Pdf, EQuizMakerStage::Reading, FString()));
	const TSharedPtr<FJsonObject> PDoc = P.IsValid() ? Part(P, 0) : nullptr;
	const TSharedPtr<FJsonObject>* Inline = nullptr;
	TestTrue(TEXT("PDF sent inline"), PDoc.IsValid() && PDoc->TryGetObjectField(TEXT("inlineData"), Inline) && Inline
		&& (*Inline)->GetStringField(TEXT("mimeType")) == TEXT("application/pdf") && !(*Inline)->GetStringField(TEXT("data")).IsEmpty());
	return true;
}

#endif
