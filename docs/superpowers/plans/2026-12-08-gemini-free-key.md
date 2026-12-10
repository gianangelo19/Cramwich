# Free Gemini key Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make questions with each player's own free Gemini API key instead of Claude, with the key added from inside the game.

**Architecture:** `FCwQuizMaker` keeps its three passes and its handlers (`HandleRead`, `HandleWrite`, `HandleCheck`), which are provider-neutral. What changes:
- the settings and key sources
- `BuildBody`, `ParseReply` and `SendPass`
- the error mapping in `OnHttpDone`

A small key check (`GET /v1beta/models`) runs when a key is pasted. The Reviewer panel gains GET A FREE KEY, PASTE KEY and REMOVE KEY.

**Tech Stack:** UE 5.8 C++, the HTTP module, Slate (SCramwichScreen), and a Python mock server (scratchpad) for tests.

**Spec:** `docs/superpowers/specs/2026-12-08-gemini-free-key-design.md`

## Global Constraints

- Default model `gemini-3.8-flash`; base URL `https://generativelanguage.googleapis.com`; key page `https://aistudio.google.com/apikey`.
- Requests: `POST {BaseUrl}/v1beta/models/{Model}:streamGenerateContent?alt=sse`, with the key in the `x-goog-api-key` header and never in the URL.
- Key sources, first found wins:
  1. the saved pasted key (`Saved/Cramwich/GeminiKey.ini`)
  2. `Config/CramwichAI.ini`, or `CramwichAI.ini` beside the project
  3. the `GEMINI_API_KEY` environment variable

  With `-cramwichaiini=<file>` (non-shipping), only that file is used and the pasted key lives beside it.
- The key is never logged, dumped or reported in full: always use `MaskKey`, which gives the first 4 characters, `...`, then the last 4.
- The game never reads a base URL from the environment.
- All on-screen text goes through `Cramwich::ForDisplay` (the fonts are ASCII-only). The UI follows the Cramwich UI rules: the display face for headings and buttons, the text face for descriptions, nothing overflowing.
- Nothing from the user's reviewer goes into tracked files.

## Review Focus

1. **A 429 when a pass starts.** Retry up to 3 times, waiting for the hinted delay or 20/40/60 s, and show the wait in the panel. A daily-quota 429 fails at once with the reset time.
2. **A model override that rejects `thinkingConfig`,** such as an older model. Retry the same pass once without it. Test with the mock mode `nothinking`.
3. **Pasting something that isn't a key** (an empty clipboard, a sentence, a URL). Refuse it without a network call, with a clear message. Test in `Cramwich.AI.Key`.
4. **A key Google rejects when pasted.** Don't save it; say so. Test with the mock's `bad-key` value in the quiz test.
5. **An error body with an unexpected shape** (string or number `code`, a JSON array, HTML from a proxy). Report the HTTP status and never crash. Test in `Cramwich.AI.Parse`.

---

### Task 1: Gemini requests and replies

**Files:**
- Modify: `Source/CramwichGame/Public/CramwichQuizAI.h`, `Source/CramwichGame/Private/CramwichQuizAI.cpp`
- Test: `Source/CramwichGame/Private/Tests/CramwichQuizTests.cpp` (rewrite `Cramwich.AI.Parse`, add `Cramwich.AI.Key` and `Cramwich.AI.Body`)

**Interfaces (produced):**
- `FCwAISettings { ApiKey; Model = "gemini-3.8-flash"; BaseUrl = "https://generativelanguage.googleapis.com"; KeySource; HasKey() }`
- `static FString FCwQuizMaker::SavedKeyPath()`, `static bool SaveKey(const FString& Key)`, `static void RemoveSavedKey()`
- `static FString MaskKey(const FString&)`, `static bool IsPlausibleKey(const FString&, FString& OutWhy)`, `static FString GetKeyUrl()`, `static FString NoKeyMessage()`
- `enum class ECwKeyCheck : uint8 { Works, Rejected, Unreachable }`; `static void CheckKey(const FCwAISettings& S, TFunction<void(ECwKeyCheck, const FString& Message)> OnDone)`
- `FReply { Text, FinishReason, BlockReason, HttpCode, ErrorStatus, ErrorMessage, RetryDelay = -1, bDaily, PromptTokens, CachedTokens, OutputTokens, ThoughtTokens, bComplete }`
- `static FReply ParseReply(const FString& Body)`, `static FString BuildBodyForTest(const FCwReviewerFile&, EQuizMakerStage, const FString& NotesJson)`

- [ ] Write the tests:
  - **`Cramwich.AI.Parse`:**
    - an SSE stream of 3 chunks (`data: {...}\r\n\r\n`), with text split across chunks, `finishReason` `STOP` in the last chunk, and `usageMetadata` (`promptTokenCount` 5000, `cachedContentTokenCount` 4500, `candidatesTokenCount` 321, `thoughtsTokenCount` 800) → text joined, values read, `bComplete`
    - a part with `"thought": true` is skipped
    - an error object `{"error":{"code":429,"status":"RESOURCE_EXHAUSTED","message":"...","details":[{"@type":"type.googleapis.com/google.rpc.RetryInfo","retryDelay":"37s"},{"@type":"type.googleapis.com/google.rpc.QuotaFailure","violations":[{"quotaId":"GenerateRequestsPerDayPerProjectPerModel-FreeTier"}]}]}}` → `RetryDelay` 37 and `bDaily`
    - an array-wrapped error, and a string `code` (`"quota_exceeded"`) → `bDaily`
    - `promptFeedback.blockReason` `PROHIBITED_CONTENT` → `BlockReason`
    - a cut stream (no `finishReason`) → not complete
  - **`Cramwich.AI.Key`:**
    - `MaskKey("AIzaSyD-1234567890abcdefghijk3Q9")` == `"AIza...k3Q9"`
    - `IsPlausibleKey` rejects `""`, `"hello world"`, `"https://aistudio.google.com/apikey"`, a 10-character string and a 300-character string, and accepts a 39-character `AIza...` key (surrounding spaces and newlines trimmed)
  - **`Cramwich.AI.Body`:**
    - for a text reviewer: `systemInstruction.parts[0].text` is set; `contents[0].parts[0].text` starts with `<reviewer`; `contents[0].parts[1].text` starts with `Pass 1 of 3`; `generationConfig.responseMimeType` == `application/json`; `responseJsonSchema.type` == `object`; `thinkingConfig.thinkingLevel` == `high`; no `temperature`
    - for a PDF reviewer: `contents[0].parts[0].inlineData.mimeType` == `application/pdf`
    - the first part is byte-identical between the read and write passes, so the cache prefix holds
- [ ] Run them and see them fail (build errors count).
- [ ] Implement:
  - settings and key sources as in Global Constraints
  - `BuildBody`: system instruction, reviewer part first, ask second; `maxOutputTokens` 65536; `thinkingLevel` "high" unless `bNoThinking`
  - `ParseReply`
  - `SendPass`: URL, header and the same timeouts
  - `CheckKey`: `GET {BaseUrl}/v1beta/models?pageSize=1`
    - 200 → Works
    - 400, 401 or 403 → Rejected, with the message
    - no connection → Unreachable
  - **`OnHttpDone` mapping:**

    | Reply | What the game does | Message, if it fails |
    |---|---|---|
    | 400 mentioning thinking | Drop `thinkingConfig` and retry | |
    | Key rejected (400 with "API key" or `API_KEY_INVALID`, or 401) | Fail | Google didn't accept your Gemini key |
    | 403, generic | Fail | Project denied, with the message clipped |
    | 403 mentioning verification | Fail | Verify in AI Studio |
    | Location not supported (`FAILED_PRECONDITION` and "location", or "not supported in your country") | Fail | Gemini's free tier isn't available here; the EU and UK need a paid key |
    | 404 | Fail | Unknown model, check `Model=` |
    | 413 | Fail | Too big |
    | 429, daily | Fail | Daily free limit used; resets at midnight Pacific |
    | 429, other | Retry up to 3 times | Free per-minute limit, wait a minute |
    | 500, 503 or 504 | Retry up to 2 times | Gemini is busy |
    | `BlockReason` set | Fail | Gemini blocked this reviewer |
    | `finishReason` `SAFETY`, `PROHIBITED_CONTENT`, `BLOCKLIST` or `SPII` | Fail | Safety filters |
    | `finishReason` `RECITATION` | Retry once | |
    | `finishReason` `MAX_TOKENS` | Fail | Too long |

  - every "Claude" in the code and report text becomes "Gemini"
- [ ] Build and run the unit tests: every `Cramwich.*` test reports `Result={Success}`.

### Task 2: Key in the game, Reviewer panel

**Files:**
- Modify: `CramwichGameInstance.h/.cpp`, `SCramwichScreen.h/.cpp`, `CramwichGameMode.cpp` (quiz test), `CramwichHUD.h/.cpp` if a test hook is needed

**Interfaces:**
- Consumes: Task 1's key functions.
- Produces on `UCramwichGameInstance`:
  - `OpenGetKeyPage()`, `PasteApiKey()`, `PasteApiKeyText(const FString&)`, `RemoveApiKey()`
  - `ECwKeyState GetKeyState() const`, where `enum class ECwKeyState : uint8 { None, Checking, Works, Unverified, Rejected }`
  - `const FString& GetKeyMessage() const`, `FString GetMaskedKey() const`
- `ECwItem` gains `RevGetKey`, `RevPasteKey`, `RevRemoveKey`, right after `RevSample`.

- [ ] Implement:
  - **Paste:** read the clipboard, then `PasteApiKeyText`, which runs `IsPlausibleKey`, then `CheckKey`. Works → save the key. Unreachable → save it as Unverified. Rejected → don't save it.
  - **Remove:** delete the saved key and refresh the settings.
- [ ] Panel: `RevW` 1240 and `RevH` 880.
  - **Buttons:**
    - no key: GET A FREE KEY, PASTE KEY, USE SAMPLE, BACK
    - with a key: UPLOAD (CANCEL while busy), USE SAMPLE, REMOVE KEY, BACK
  - **Status states:**
    - CHECKING YOUR KEY
    - THAT KEY DIDN'T WORK (Tomato)
    - NO GEMINI KEY YET (steps 1 to 3)
    - plus the existing failed, ready and upload states, with "Claude" changed to "Gemini"
  - **The key line above the formats line:**
    - `KEY AIza...k3Q9  ·  works / not checked (offline) / from Config/CramwichAI.ini`
    - with no key, the free-tier privacy line: "On free keys, Google may use what you upload to improve its products."
- [ ] Quiz test:
  - **With no key:**
    1. Shot `q0a_nokey`.
    2. Log whether GET A FREE KEY and PASTE KEY are on screen (`TestItemScreenPos`). Don't click GET A FREE KEY, which opens a browser.
  - **When `-cramwichaiini` points at the mock:**
    1. `PasteApiKeyText("bad-key-...")`, then shot `q0b_badkey`, which expects Rejected.
    2. `PasteApiKeyText(<a fake 39-character key>)`, then shot `q0_reviewer`, which expects Works.
    3. Log each state.
- [ ] Build, run `-cramwichquiztest` (with and without the mock settings) and look at the shots.

### Task 3: Gemini mock and pipeline runs

**Files:**
- Create: scratchpad `mock/mock_gemini.py`, copying the canned answers from `mock_claude.py`; `mock/mock_gemini.ini` and `mock/mock_gemini_nokey.ini`. All of these are scratchpad, not repo.

- [ ] The mock checks each request:
  - the path and model, the `x-goog-api-key` header, and no `key=` in the URL
  - `systemInstruction`, the reviewer part first, `responseMimeType`, and `responseJsonSchema` using only supported keywords
  - the same `thinkingLevel` on all passes; no `temperature`, `topP`, `topK` or `candidateCount`
- [ ] It streams SSE chunks with `usageMetadata`, and serves `GET /v1beta/models` (`bad-key...` → 400 `API_KEY_INVALID`).
- [ ] Modes: `happy`, `malformed`, `rate_once`, `daily`, `auth`, `denied`, `location`, `blocked`, `recitation_once`, `maxtokens`, `truncated_once`, `unavailable_once`, `nothinking`, `wrongdoc`.
- [ ] Run `-cramwichreviewer=<file> -cramwichquit -cramwichdumprequests -cramwichaiini=<mock ini>` on the docx (`happy`, then each failure mode), a PDF (`happy`) and a PPTX (`happy`). Check:
  - the report says Gemini and the model
  - the right message for each failure
  - the request dumps hold no key
  - `cachedContentTokenCount` shows up on passes 2 and 3

### Task 4: Docs

- [ ] README:
  - the key section: GET A FREE KEY, PASTE KEY, the Config file, `GEMINI_API_KEY`
  - free-tier notes: limits, privacy, the EU/UK paid rule, Google's 18+ terms
  - Gemini in the intro, the pass list, the code map and the test rows
- [ ] `Config/CramwichAI.example.ini`: Gemini key, model and URL.
- [ ] `tech-stack.md`: the provider is decided.
- [ ] `review-system.md`: Gemini instead of Claude.
- [ ] As-built note in the reviewer-questions spec.
- [ ] Save a memory: the AI is Gemini with each player's free key, and never Claude.

## As built (2026-12-08)

Where the build differs from the steps above:

- **Reply fields.** `FReply` carries `ErrorCode` (the body's number) and `ErrorReason` (`error.details[].reason`, such as `API_KEY_INVALID`); the HTTP status comes from the response itself.
- **Settings are testable.** `LoadSettings` calls `LoadSettingsFrom(SavedKeyFile, IniPaths, bTestSettings)`, covered by `Cramwich.AI.Settings`. That test caught the pasted key reading back as garbage (a pointer into a temporary map).
- **Quiz test.** The key steps run on the title screen at the start, beginning by removing any pasted key: a paste that isn't a key, `bad-key-...` (shot `q0a_key_rejected`), a fake good key (shot `q0b_key_works`), then a click on REMOVE KEY. The rest of the test shifts 4.5 s. The plan's `q0a_nokey` shot is `q0_reviewer` in a run without the mock.
- **A failed paste with a key already set** (from the settings file) also shows THAT KEY DIDN'T WORK, adding that the old key is still in use. Starting an upload clears the message.
- **Verified with the mock server only.** A live run waits for the user's own free key.

