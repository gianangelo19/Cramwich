# Reviewer Questions by Rarity: Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Every upgrade card asks a question from the player's own reviewer. The card's rarity sets the format. Claude writes the questions in three passes from an uploaded PDF, DOCX, PPTX, TXT or MD.

**Architecture:** The game's existing C++ module (`Source/CramwichGame`) gains these pieces:
- a question bank (data, JSON, validation, answer checking)
- a reviewer reader (file kinds and a zip reader)
- a native file picker
- a Claude client that runs the read, write and check passes over the Unreal HTTP module, with SSE streaming and structured output

The game instance owns the bank and the AI client, so both survive level restarts. The game mode adds a `Question` state between picking a card and getting it. The one Slate widget paints the Reviewer panel and the five question screens.

**Tech Stack:** Unreal Engine 5.8 C++ (HTTP, Json, Slate, Core zlib through `FCompression`), the Claude Messages API (`claude-opus-5-5`, `anthropic-version: 2026-10-21`), Cocoa `NSOpenPanel` and Win32 `GetOpenFileNameW`, and UE Automation tests.

**Spec:** `docs/superpowers/specs/2026-12-08-reviewer-questions-design.md`

## Global Constraints

- Rarity to format: Common is TrueFalse, Uncommon MultipleChoice, Rare Matching, Epic Enumeration, Legendary Identification.
- Pool sizes asked of Claude: 10 true/false, 10 multiple choice, 6 matching (4 pairs each), 6 enumeration (8 options, 2 to 5 correct), 8 identification.
- Identification shows no hints. Its prompt must not contain the answer or any accepted answer (normalised).
- Key: `CramwichGame/Config/CramwichAI.ini` (`ApiKey=`, optional `Model=`, `BaseUrl=`), with `ANTHROPIC_API_KEY` as the fallback. Never read `ANTHROPIC_BASE_URL`. Git ignores the ini file.
- Files: the bank goes in `Saved/Cramwich/QuestionBank.json` and the report in `Saved/Cramwich/ReviewerReport.txt`. The built-in sample is `Content/Cramwich/Quiz/SampleBank.json` plus `SampleReviewer.txt`, staged as non-UFS.
- UI: display face (`Text`/`TextFit`) for titles, buttons and names. Text face (`Body`/`Para`) for descriptions. Button labels centred. Nothing overflows its box. No repeated key hints.

## Review Focus

1. **A typo that is really a different term**, such as typing "structured" when the answer is "unstructured". The game must reject it: typo tolerance needs matching first letters, and short answers need an exact match. Pinned in Task 1 (`Cramwich.Quiz.Typed`).
2. **A reviewer with almost no text**, such as a scanned DOCX or an empty slide deck. The game should refuse it with a clear message and never spend an API call. Pinned in Task 2 (`Cramwich.Reviewer.TooShort`).
3. **No API key, a rejected key, or no network.** The panel names the problem and the previous questions stay. Pinned in Task 3: the mock server returns 401, and the bank is unchanged.
4. **Claude returns a malformed question**, such as 3 choices, a correct index out of range, or duplicate options. Validation drops that question and keeps the rest. Pinned in Task 1 (`Cramwich.Quiz.Validate`).
5. **Focus is lost while typing**, for example after a mouse click. The next keypress must still type. Pinned in Task 4: focus is restored every frame in the `Question` state, and the self-test types an answer after a click.

---

### Task 1: Question bank, validation and answer checking

**Files:**
- Create: `Source/CramwichGame/Public/CramwichQuiz.h`, `Source/CramwichGame/Private/CramwichQuiz.cpp`
- Create: `Source/CramwichGame/Private/Tests/CramwichQuizTests.cpp`
- Create: `Content/Cramwich/Quiz/SampleReviewer.txt`, `Content/Cramwich/Quiz/SampleBank.json`
- Modify: `CramwichGame.Build.cs` (add `Json`, `HTTP`, `ApplicationCore`), `Config/DefaultGame.ini` (stage `Cramwich/Quiz`)

**Interfaces (produces):**
- `enum class EQuizFormat : uint8 { TrueFalse, MultipleChoice, Matching, Enumeration, Identification, MAX }`
- `struct FCwQuestion` with these fields:
  - `Format`, `Id`, `Topic`, `Prompt`
  - `bAnswerTrue`
  - `Choices` and `Correct` (multiple choice and enumeration)
  - `Terms`, `Matches` and runtime `MatchKey` (matching)
  - `Answer` and `Accepted` (identification)
  - `Explanation`, `Quote`, `TimesAsked`
- `struct FCwAnswer { int32 Choice; TArray<int32> MatchOf; int32 ActiveTerm; TArray<bool> Picked; FString Typed; void Reset(const FCwQuestion&); }`
- `struct FCwQuizBank`:
  - fields: `Title`, `Subject`, `Summary`, `SourceFile`, `SourceType`, `Created`, `bSample`, `TArray<FCwTopic> Topics`, `QuotesChecked`, `QuotesFound`, `Dropped`, `Questions`
  - `int32 Count(EQuizFormat) const`
  - `bool Draw(EQuizFormat, const TArray<FString>& RecentTopics, FRandomStream&, FCwQuestion& Out)` returns a shuffled display copy and bumps `TimesAsked`
  - `FString ToJson() const`
  - `static bool FromJson(const FString&, FCwQuizBank&, FString& Err)`
- In `namespace Cramwich`:
  - `EQuizFormat FormatForRarity(ERarity)` and `FString FormatName(EQuizFormat)`
  - `bool ValidateQuestion(FCwQuestion&, FString& Why)`
  - `FString NormalizeAnswer(const FString&)` and `bool TypedAnswerMatches(const FCwQuestion&, const FString&)`
  - `bool IsAnswerComplete(const FCwQuestion&, const FCwAnswer&)` and `bool IsAnswerCorrect(const FCwQuestion&, const FCwAnswer&)`

- [x] Write automation tests `Cramwich.Quiz.Typed`:
  - accepts "Unstructured", " the unstructured ", "unstructred" and an accepted alternate
  - rejects "structured" for "unstructured", "ELT" for "ETL", and "" for anything
- [x] Write automation test `Cramwich.Quiz.Validate`:
  - rejects multiple choice with 3 choices, a duplicate choice, or a correct index of 4
  - rejects enumeration with 1 correct option, or with all options correct
  - rejects identification whose prompt contains its answer
  - accepts a well-formed question of each format, trims matching to 4 pairs
- [x] Write automation tests `Cramwich.Quiz.RoundTrip`: `ToJson` then `FromJson` keeps every field. `Cramwich.Quiz.Draw`: the least-asked question comes first, recent topics are avoided, and shuffling keeps the answer correct.
- [x] Build and run `Automation RunTests Cramwich.Quiz` (command in Task 5). Expect failures, because the code is missing.
- [x] Implement `CramwichQuiz.cpp`. Typo rule: exact match after normalising; otherwise a length ≥ 5 answer allows edit distance 1, a length ≥ 10 answer allows distance 2, and the first letter must match in both cases.
- [x] Write the sample reviewer (stacks and queues) and its bank by hand, with at least 5 questions of each format. `FromJson` must load it with 0 validation drops.
- [x] Run the tests. Expect all to pass.

### Task 2: Reviewer reading, zip reader and file picker

**Files:**
- Create: `Public/CramwichReviewer.h`, `Private/CramwichReviewer.cpp`, `Private/CramwichFilePicker.cpp`
- Test: `Private/Tests/CramwichReviewerTests.cpp`, plus fixture files generated into the scratchpad

**Interfaces (produces):**
- `enum class EReviewerKind : uint8 { Pdf, Text }`
- `struct FCwReviewerFile { FString Path, Name, Type; EReviewerKind Kind; FString Text; TArray<uint8> Pdf; int32 Parts; }`
- In `namespace Cramwich`:
  - `bool ReadReviewer(const FString& Path, FCwReviewerFile& Out, FString& Error)`
  - `bool UnzipEntry(const TArray<uint8>&, const FString& Name, TArray<uint8>& Out)` and `TArray<FString> ZipEntryNames(const TArray<uint8>&)`
  - `FString DocxXmlToText(const FString&)` and `FString PptxSlideXmlToText(const FString&)`
  - `int32 CountQuotesFound(const FString& Source, const TArray<FString>& Quotes)`
  - `bool PickReviewerFile(FString& OutPath)`

- [x] Write tests:
  - `Cramwich.Reviewer.Docx` reads the user's Big Data reviewer (path given on the command line as `-cramwichfixture=`). Its text contains "Quasi-structured" and "Extract → Load → Transform", and table rows come out as `cell | cell`.
  - `Cramwich.Reviewer.TooShort`: a 20-character TXT gives an error containing "almost no text".
  - `Cramwich.Reviewer.Quotes`: 2 of 3 quotes are found, ignoring case, whitespace and curly quotes.
  - `Cramwich.Reviewer.Pptx`: on a generated 2-slide deck, the text holds "Slide 1" before "Slide 2".
- [x] Run them. Expect failures.
- [x] Implement the zip reader:
  - find the end-of-central-directory record, walk the central directory, then read the local header
  - method 0 (stored) is copied
  - method 8 (deflate) is inflated with `FCompression::UncompressMemory(NAME_Zlib, ..., COMPRESS_NoFlags, -15)`
  - DOCX: `word/document.xml`; PPTX: `ppt/slides/slideN.xml`, in N order
  - limits: PDF 20 MB, text 600,000 characters, at least 200 characters of text
- [x] Implement `PickReviewerFile`:
  - Mac: `MainThreadReturn` plus `NSOpenPanel`, filtered to pdf, docx, pptx, txt and md, after releasing mouse capture
  - Windows: `GetOpenFileNameW` with the same filters (it can't be compiled on this Mac, so mark it untested)
- [x] Run the tests. Expect them to pass. Diff the C++ DOCX text against the reference Python extraction: same words, in the same order.

### Task 3: Claude three-pass pipeline

**Files:**
- Create: `Public/CramwichQuizAI.h`, `Private/CramwichQuizAI.cpp`
- Create: `Config/CramwichAI.example.ini`; modify the root `.gitignore`
- Modify: `CramwichGameInstance.h/.cpp` (owns the bank and the maker; adds `-cramwichreviewer=` and `-cramwichquit`)
- Test harness (scratchpad): `mock_claude.py`, which records requests and returns canned SSE responses or errors

**Interfaces:**
- Consumes: Task 1 bank and validation; Task 2 `FCwReviewerFile` and `CountQuotesFound`.
- Produces:
  - `enum class EQuizMakerStage : uint8 { Idle, Reading, Writing, Checking, Done, Failed }`
  - `struct FCwQuizMakerStatus { EQuizMakerStage Stage; FString Message, Error, FileName; double StartedAt; int64 BytesReceived; }`
  - `class FCwQuizMaker`:
    - `static FCwAISettings LoadSettings()`, where `FCwAISettings { FString ApiKey, Model, BaseUrl; bool HasKey() const; }`
    - `bool Start(const FCwReviewerFile&, TFunction<void(bool, FCwQuizBank&&)>)`
    - `bool IsBusy() const`
    - `const FCwQuizMakerStatus& GetStatus() const`
  - On `UCramwichGameInstance`:
    - `FCwQuizBank& GetBank()`, `void SaveBank()`, `void UseSampleBank()`
    - `bool UploadReviewer()`, `bool StartReviewer(const FString& Path)`
    - `const FCwQuizMakerStatus& GetMakerStatus() const`, `bool HasApiKey() const`

- [x] Build each request as follows:
  - `POST {BaseUrl}/v1/messages` with these headers: `x-api-key`, `anthropic-version: 2026-10-21`, `anthropic-beta: server-side-fallback-2026-07-01`, `content-type`
  - body: `model`, `max_tokens: 64000`, `stream: true`, `fallbacks: "default"`, `output_config {effort, format {type: json_schema, schema}}`, `system`
  - one user message: the document block (`cache_control: ephemeral`), then the pass's instruction text
  - efforts: read `medium`, write `high`, check `medium`
  - `SetTimeout(900)`, `SetActivityTimeout(300)`
- [x] Parse the SSE stream: join the `text_delta` text, read `stop_reason` and `usage` from `message_delta`, and turn `error` events into readable messages. Retry twice on 429, 5xx or 529, or when the connection fails, respecting `retry-after`.
- [x] Map failures to plain messages:
  - 401: the key was rejected
  - missing key: "add your key to Config/CramwichAI.ini"
  - `refusal` and `max_tokens`: their own messages
  - JSON that won't parse: one retry of that pass
- [x] After pass 3:
  - drop questions marked not OK, and add the extra accepted answers for identification
  - re-validate, then fail if fewer than 8 questions remain
  - write the report, and save the bank only on success
- [x] Test with the mock server (`BaseUrl=http://127.0.0.1:8765`):
  - **Happy path** with canned responses written from the Big Data reviewer: the bank loads, the report lists topics, and the quote check reports a number.
  - **401:** the error is shown and the old bank is untouched.
  - **Malformed question in the write response:** it is dropped.
  - **Recorded requests:** each holds the DOCX text, cache control and the schema.

### Task 4: Question state and screens

**Files:**
- Modify: `Public/CramwichTypes.h` (add `ECramwichState::Question`)
- Modify: `Public/CramwichGameMode.h` and `Private/CramwichGameMode.cpp`:
  - add `GrantOffer`, quiz start, submit and finish
  - auto-answer in `TickTest`
  - add a `-cramwichquiztest` sequence
- Modify: `Private/SCramwichScreen.h/.cpp`:
  - add the Reviewer panel, the Question screen, focus, and `OnKeyDown`/`OnKeyChar`
- Modify: `Private/CramwichPlayerController.cpp` (routing in the `Question` state) and `Public/CramwichHUD.h/.cpp` (`EnsureFocus`)

**Interfaces:**
- On `ACramwichGameMode`:
  - `const FCwQuestion& GetQuiz() const` and `const FUpgradeOffer& GetQuizOffer() const`
  - `FCwAnswer& QuizInput()`, `bool IsQuizAnswered() const`, `bool WasQuizCorrect() const`, `float GetQuizShownTime() const`
  - `bool CanSubmitQuiz() const`, `void SubmitQuiz()`, `void FinishQuiz()`

- [x] Change `ChooseOffer`:
  - it draws a question for the offer's rarity and enters `Question`
  - if the bank has nothing to draw, it grants the offer directly
  - a right answer calls `GrantOffer` (the old apply code); a wrong one notifies "No topping this time"
  - `FinishQuiz` continues to the pending level-ups or back to `Playing`
- [x] Build the screens:
  - all formats: one layout helper shared by `BuildItems` and painting
  - matching: click a term, then a meaning; a linked term can be clicked again to relink
  - enumeration: shows "PICK N" and the count picked; CHECK works only at exactly N
  - identification: drawn text box with a caret; Enter submits
  - after submitting: the verdict, the correct answer, the explanation, and CONTINUE
- [x] Build the Reviewer panel (title screen button, between PLAY and HOW TO PLAY), showing:
  - the source file, what was read, and per-format counts
  - progress through the 3 stages with an elapsed timer, or the error
  - a key-missing line
  - UPLOAD REVIEWER, USE SAMPLE and BACK buttons
- [x] Add the `-cramwichquiztest` self-test:
  - a Reviewer panel shot
  - for each format: an unanswered shot, then a filled answer, a result shot, and continue
  - right answers for Common, Rare and Legendary; wrong for Uncommon and Epic
  - it logs `[Cramwich] quiztest <format> correct=<0|1> granted=<0|1>` and must show granted = correct

### Task 5: Build, verify, document

- [x] Build: `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" CramwichGameEditor Mac Development -Project="$PWD/CramwichGame.uproject"`. Expect `Result: Succeeded`.
- [x] Unit tests: `UnrealEditor-Cmd CramwichGame.uproject -nullrhi -unattended -ExecCmds="Automation RunTests Cramwich;Quit" -abslog=<f>`. Expect every `Cramwich.*` test to report success.
- [x] Reviewer passes:
  - run `-cramwichreviewer=<docx> -cramwichquit` against the mock at least twice, plus once with a PDF and once with a PPTX
  - each time, compare the report and the requests with the reviewer text
- [x] Game: run `-cramwichquiztest` and `-cramwichtest`, and check the screenshots against the UI rules.
- [x] Update `CramwichGame/README.md` (adding a key, uploading, test flags) and `review-system.md` (rarity sets the format; it replaces the stages).
- [ ] Once the user adds a key: run `-cramwichreviewer=<docx> -cramwichquit` live and read the report.

## As built (2026-12-08)

Where the build differs from the steps above:

- **Efforts.** All three passes run at effort `high`, not medium/high/medium. Changing effort between calls would throw away the cached reviewer, so the write and check passes would pay for it again.
- **Fallback text.** When the server-side fallback answers, its text blocks are joined before parsing.
- **Timeout.** `Config/Mac/MacEngine.ini` sets `HttpConnectionTimeout=300`, because a long pass can take minutes before the first byte.
- **The too-short check** lives in `Cramwich.Reviewer.Files`, not in a test of its own (`Cramwich.Reviewer.TooShort` does not exist). Review Focus #2 is covered there.
- **The unit test command** needs `-TestExit="Automation Test Queue Empty"` to quit, and takes optional `-cramwichdocx=` / `-cramwichpptx=` fixtures (see the README).
- **USE SAMPLE** keeps the replaced bank as `Saved/Cramwich/QuestionBank.prev.json` instead of deleting it.
- **No key.** UPLOAD checks the key before the file picker opens, and the Reviewer panel shows a NO API KEY YET state rather than an error.
- **No on-screen keyboard.** Identification needs a keyboard; on a gamepad the player can still move to CHECK, but can't type.
- **Verified with the mock server only.** The live run (last step) waits for the user's key.
- **Superseded: Gemini instead of Claude.** The provider changed the same day; see [the Gemini plan](2026-12-08-gemini-free-key.md). The Claude request code is gone.
