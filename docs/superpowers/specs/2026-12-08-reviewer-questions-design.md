# Reviewer questions by rarity: design

Approved by the user on 2026-12-08 (the "build it" reply to the proposed design), with two changes they asked for: merge `bigger-fridge-map` into `main` first, and leave the API key for them to add later.

## Intent

This is the game's main feature. Students upload their own reviewer, an AI turns it into questions, and every upgrade card they pick asks one question. A right answer earns the upgrade. The card's rarity sets the question format, so rarer upgrades ask harder kinds of question.

| Rarity | Format | How the player answers |
|---|---|---|
| Common | True or false | Two buttons |
| Uncommon | Multiple choice | Four choices, A to D |
| Rare | Matching | Link 4 terms to 4 meanings |
| Epic | Enumeration | 8 boxes. The question says how many are correct ("Pick 3"). Only the exact right set counts |
| Legendary | Identification | Type the answer. No hints: no letter count, no first letter, no choices |

## Goals

- Read a real reviewer: PDF, DOCX, PPTX, TXT or MD, chosen with the normal Mac or Windows file picker.
- Generate questions with Claude in three passes, and show the player what was read so they can see it came from their file.
- Questions are saved, so lunchboxes open instantly and the questions are still there next session.
- The game stays playable with no key or no internet, using a built-in sample reviewer.

## Non-goals (for this change)

Leftovers, Hot Streak, topic stages, and Tips from answers. These are in the design notes but not asked for here.

## Anti-goals

- A question whose answer isn't in the reviewer. The check pass and the game's own checks exist to stop this.
- An identification prompt that gives away its answer. The game rejects any prompt that contains its answer.
- A crash or a dead end when the AI fails. Every failure shows a plain message and keeps the previous questions.

## Approaches considered

| Approach | Trade-off | Decision |
|---|---|---|
| Three AI passes: read, write, check | Slower (two to three minutes) and about three times the cost of one pass, but every question is checked against the reviewer | **Chosen**: the user asked for multiple passes that prove the file was read |
| One AI pass straight to questions | Fast and cheap, but nothing checks the answers | Rejected |
| Parse PDFs inside the game | Needs a C++ PDF library, and scanned PDFs would still fail | Rejected: Claude reads PDFs directly, including scanned pages |
| Native file picker | A little platform code (Cocoa on Mac, Win32 on Windows) | **Chosen** |
| Watched "drop your reviewer here" folder | No platform code, but it isn't really uploading | Rejected |
| Unreal's DesktopPlatform file dialog | Ready-made, but editor-only, so it breaks a packaged build | Rejected |

## How it works

**Reading the file.** The game sends PDFs to Claude as-is (base64 document). It pulls the text out of DOCX and PPTX itself with a small zip reader and Unreal's zlib, keeping paragraphs, table rows and slide numbers. TXT and MD files are read as text. Legacy `.doc` and `.ppt` files and files that are too large are refused with a message.

**The three passes** (Claude Opus 5.5, Messages API over HTTP, structured JSON output):

1. **Read:** list the title, subject, topics and key facts. Each fact carries a verbatim quote. For text-based files the game checks that each quote appears in the extracted text and reports how many matched.
2. **Write:** build the question pool from the reviewer and the notes: 10 true/false, 10 multiple choice, 6 matching, 6 enumeration and 8 identification. Each question has a topic, an explanation and a supporting quote. Identification questions list accepted alternate answers.
3. **Check:** a separate call checks every question against the reviewer and marks it OK or names the problem. Questions that fail are dropped.

The game then checks every question's structure itself (counts, duplicates, answer in range, no giveaway). The reviewer is a cached prefix, so passes 2 and 3 reuse it cheaply.

**Key.** The game reads `Config/CramwichAI.ini` (`ApiKey`, plus optional `Model` and `BaseUrl`). Git ignores this file, and `Config/CramwichAI.example.ini` is the committed template. If the file is missing, the game falls back to the `ANTHROPIC_API_KEY` environment variable. It never reads `ANTHROPIC_BASE_URL`.

**In the run.** Picking a card opens its question (a new `Question` state, still paused). A right answer applies the upgrade. A wrong one gives nothing. Either way the screen shows whether you were right, the correct answer and the explanation, then Continue. Reroll and Skip work as before. Questions are drawn per format: the least-used question first, avoiding the topics asked most recently.

**Title screen.** A new Reviewer button opens a panel showing:

- the current reviewer
- what it read: topics and the quote check
- question counts per format
- generation progress or any errors
- Upload Reviewer and Use Sample buttons

## Testing

- `-cramwichreviewer="<file>"` runs the whole pipeline at launch and writes a report and the question bank to `Saved/Cramwich/`.
- `-cramwichdumprequests` saves each request body, so we can confirm the reviewer is really inside it.
- A local mock server stands in for the API until the user adds their key, so the real HTTP code path is tested without one.
- The `-cramwichtest` autopilot answers questions as they come up, and `-cramwichquiztest` answers and screenshots all five formats through the real buttons and typing.

## Left to the builder

Exact screen layouts (following the Cramwich UI rules), prompt wording, retry timing, and the sample reviewer's content.

## As built (2026-12-08)

- All three passes use effort `high` so the cached reviewer is reused between them; fallback text blocks are joined; the Mac HTTP timeout is raised to 300 s.
- USE SAMPLE keeps the replaced bank as `QuestionBank.prev.json`.
- With no key, UPLOAD says so before opening the file picker.
- Identification has no on-screen keyboard yet, so it needs a physical keyboard.
- Tested end to end against a local mock of the Messages API; a live run waits for the user's key.
- **Superseded the same day: Gemini instead of Claude.** The user wanted making questions to be free for every player, so the game now calls Google's Gemini API (`gemini-3.8-flash`) with each player's own free key, pasted in the Reviewer panel (GET A FREE KEY, PASTE KEY, REMOVE KEY). The three passes, the formats and the quote check are unchanged. Where this spec says Claude, the Messages API, `ANTHROPIC_API_KEY` or effort, read Gemini, `streamGenerateContent`, `GEMINI_API_KEY` and `thinkingLevel`. See [the Gemini design](2026-12-08-gemini-free-key-design.md).
