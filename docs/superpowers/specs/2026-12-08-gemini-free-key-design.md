# Questions from a free Gemini key: design

Short design for a small change. Not built until the user approves it.

## Intent

The user wants making questions to cost nothing, so anyone who downloads Cramwich can use it. They don't want Claude, because its API is paid. Each player brings their own free Gemini API key from Google AI Studio and pastes it into the game. The user chose this over a model running on the player's computer and over a server of their own.

## Goals

- Making questions uses the Gemini API with the player's own key, on Google's free tier.
- A player with no key can get one and add it from inside the game, with no file editing: **GET A FREE KEY** opens Google AI Studio in the browser, and **PASTE KEY** reads the key from the clipboard.
- Everything else stays as built: the three passes (read, write, check), the five question formats, the quote check, the question screens, the sample reviewer, and USE SAMPLE.
- Clear messages for what free keys run into: the per-minute or daily limit used up, a key Google rejects, a region without the free tier, and a blocked reply.

## Non-goals

- No Claude path. The Claude request code goes, and Claude disappears from the game's text and the docs.
- No model on the player's computer, no server of our own, and no key shipped inside the game.

## Anti-goals

- A key that ends up in git, in a packaged build, or in a log or report.
- An upload that silently produces nothing: every failure says what happened and leaves the current questions unchanged.

## Approaches considered

1. **Each player's own free Gemini key (chosen).** Free for everyone, and each player gets their own limit. The cost is one setup step per player.
2. A model running on the player's computer (Gemma). No key, offline and private, but a download of several gigabytes, a fairly strong PC, and weaker questions.
3. A small server holding one key. No setup for players, but the user would host it, and every player would share one free limit.

## Facts from Google's docs (read 2026-12-08)

- **Free models** include `gemini-3.8-flash` (stable, "our most intelligent Flash model") and `gemini-4-hydrogen` (Gemini 4, no stability label). Pro models aren't free. Google doesn't publish the free per-minute and per-day limits; they show in each player's AI Studio, apply per Google project, and reset daily at midnight Pacific.
- **Requests** go to `POST https://generativelanguage.googleapis.com/v1beta/models/{model}:streamGenerateContent?alt=sse` (or `:generateContent`), with the key in the `x-goog-api-key` header. Google calls `generateContent` legacy (still supported) next to its newer Interactions API.
- **JSON replies** come from `generationConfig.responseMimeType: "application/json"` plus `responseJsonSchema`, with a flat schema using `properties`, `required`, `enum`, `items`, `minItems` and `maxItems`.
- **PDFs** go inline as `inline_data` (`mime_type: application/pdf`, base64 `data`); Google's limits are 50 MB and 1,000 pages.
- **Thinking** is set with `generationConfig.thinkingConfig.thinkingLevel`. Keeping it the same on all three passes keeps Google's automatic caching of the reviewer working (90% off on 3.8 Flash; free on the free tier anyway).
- **Errors** to handle: 400 (bad request or schema), 401 (key missing or invalid), 403 (project denied, or free-tier verification required), 404 (model not found), 429 (per-minute or daily limit), and 500, 503 or 504 (retry with backoff). Retry 429 and 5xx, but not 400 or 403.
- **Checking a key** costs no generation: `GET /v1beta/models` returns 200 for a key that exists.

## Things the user needs to know

- **Google's API terms aren't written for consumer games.** The Gemini API Additional Terms say the API is for developers building "for professional or business purposes, not for consumer use," that users must be 18 or older, and that apps likely to be used by under-18s aren't allowed. Each player signs up for their own key, which needs an adult Google account, and accepts those terms themselves. Fine for a hackathon demo and college students; read the terms before a wide public release.
- **The EU, UK and Switzerland** need a paid key: the terms say apps for users there may use only paid services.
- **Free-tier privacy.** Google may use what's sent on the free tier, uploaded notes included, to improve its products, and human reviewers may read it. The Reviewer panel will say this in one line before the first upload.

## The design

- **Model:** `gemini-3.8-flash` by default, because it's free and stable. `Model=` in the settings file can switch it, for example to `gemini-4-hydrogen`.
- **Key, in this order:**
  1. a key pasted in the game, saved in the player's `Saved/Cramwich/` folder (ignored by git, never packaged)
  2. `ApiKey=` in `Config/CramwichAI.ini`, for developers
  3. the `GEMINI_API_KEY` environment variable

  Never logged; the panel shows only the first 4 and last 4 characters.
- **Pasting a key** checks it with `GET /v1beta/models`, then shows "Key works" or "Google didn't accept that key". **REMOVE KEY** deletes the saved key.
- **Files:** Word, PowerPoint, .txt and .md stay extracted to text by the game and sent as text, so the quote check keeps proving the notes were read. PDFs go inline, as they went to Claude. The 20 MB PDF limit stays.
- **Passes:** the same three, with the same prompts adjusted for Gemini, the same JSON shapes trimmed to what Gemini's schema support accepts, and the same thinking level on every pass. Three requests per upload, plus retries.
- **Limits:** a 429 is retried a few times with growing waits (a per-minute limit clears quickly). If it still fails, the message says the free limit is used up for now, that daily limits reset at midnight Pacific, and that the current questions are unchanged.
- **Reviewer panel with no key** (sketch; exact layout follows the Cramwich UI rules):

  ```
  NO GEMINI KEY YET
  Making questions needs a free Gemini key from Google.
  1  GET A FREE KEY opens Google AI Studio in your browser.
  2  Create a key there and copy it.
  3  Come back and press PASTE KEY.
  Free keys: Google may use your notes to improve its products.
  [ GET A FREE KEY ]  [ PASTE KEY ]  [ USE SAMPLE ]  [ BACK ]
  ```

  With a key, the line reads `KEY AIza…k3Q9 · works`, and the buttons are UPLOAD, USE SAMPLE, REMOVE KEY and BACK.
- **Testing:** the local mock server learns Gemini's request and reply shapes, including SSE streaming, 429 then success, 429 every time, 401, 403, a safety block, `MAX_TOKENS`, and a broken reply. Then the same runs as before: unit tests, `-cramwichreviewer` on the user's docx plus a PDF and a PPTX, `-cramwichquiztest` and `-cramwichtest`. A live run waits for the user's own key.
- **Docs:** README, the example settings file, `tech-stack.md`, and an as-built note in the earlier reviewer-questions spec.

## Left to the builder

The exact prompt wording, retry timings, the button layout in the panel, the thinking level, and the streaming parser.
