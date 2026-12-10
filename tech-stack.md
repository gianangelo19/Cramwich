# Tech stack

**Decided:** Cramwich will be built in **Unreal Engine 5**, with 3D models made in **Blender**. Unreal can't export games that run in a web browser (Epic removed its HTML5 export), so the game ships as a **Windows desktop build** and the team demos it on its own laptop.

## The pieces

| Part | Tool | Notes |
|---|---|---|
| Game engine | Unreal Engine 5 | Handles the 3D fridge arena, movement and jumping, camera, physics, enemy swarms, and the menus and question screens |
| Game logic | Blueprints (visual scripting), with C++ only where needed | Most of the game can be built in Blueprints: the toothpick auto-attack, crumbs, filling cards, questions, Hot Streak, Tips, and the Deli Counter. Use C++ only for things Blueprints can't do well, such as opening a file picker (below) |
| 3D models | Blender, exported to Unreal as FBX | Bread slices, fillings, food enemies, lunchboxes, and fridge shelves. Make each filling its own model so layers can stack between the slices |
| Interface | Unreal UMG (widget editor) | Filling cards, A–D buttons, the typed-answer box, crumb meter, toaster icon, tip jar, and the end screen |
| AI questions | Google's Gemini API (`gemini-3.8-flash`, free tier), called from Unreal through web requests | Turns the uploaded notes into questions with topic, choices, answer, explanation, and source quote, as JSON the game reads. **Decided:** players sign in with Google, and Gemini runs on the game's own Cloud project's free tier, so making questions costs nothing |
| Saving between runs | Unreal SaveGame | Stores Leftovers and topic stages on the player's computer. No server or database needed |

## Reaching Gemini

**Decided (2026-12-10, revised the same day):** each player pastes their own free Gemini key, and Google sign-in is an extra for copies built with a Cloud project. **GET KEY** in the Reviewer opens Google AI Studio; **PASTE KEY** checks the key with Google and keeps it. Each key gets its own profile of questions and best runs, so a new key starts fresh and an earlier key brings its profile back. This works with no setup, which is why it stays the default.

When `Content/Cramwich/Auth/GoogleClient.json` (a Desktop app OAuth client of a Google Cloud project, git-ignored, included in packaged builds) is present, the Reviewer also offers **SIGN IN**: Google's sign-in page opens in the browser (OAuth for desktop apps, with PKCE and a one-time listener on 127.0.0.1), and Gemini calls carry the player's access token on the project's free tier. Each Google account gets its own profile too. Developers can still use `Config/CramwichAI.ini` or the `GEMINI_API_KEY` environment variable on the guest profile; both stay out of git and out of packaged builds.

Sign-in alone was tried first that day and dropped as the only way in: without the Cloud project a copy of the game couldn't make questions at all.

Things to know:

- **Limits** belong to each key in AI Studio; signed-in players share the project's. They reset daily at midnight Pacific. One upload makes three requests.
- **Unverified app:** until Google verifies it, the sign-in page warns that the app isn't verified, and at most 100 accounts can sign in. While the project is in Testing, only listed test users can sign in, and their sign-ins end after 7 days.
- **Privacy:** Google may use what free-tier users send, uploaded notes included, to improve its products, and people may read it. The game says so in the Reviewer panel.
- **Region:** Google's terms allow only the paid tier for apps used in the EU, the UK and Switzerland.
- **Terms:** each player accepts the Gemini API terms when making a key (the project owner, for signed-in players); they require users to be 18 or older. Fine for the hackathon demo and college students; read them before a wide public release.

Claude's API was considered first and dropped because it's paid.

## Uploading notes

Unreal has no built-in "open file" window for a packaged game. In order of effort:

1. **Paste text** into a large text box in the game. This needs no extra code and is the safest choice for the demo.
2. **Open a .txt file** using a small C++ function or a plugin from the Unreal Marketplace (Fab).
3. **Open a PDF.** Reading PDFs inside Unreal is hard. Gemini accepts a PDF directly, so the game sends the file as it is and lets the AI read it.

## Prepare questions before the run

[review-system.md](review-system.md) already proposes generating questions before the run starts. In Unreal this means one loading step after the upload ("Prepping your fridge…"). The AI returns the whole question pool, the game stores it, and lunchboxes open instantly with no waiting during play. It also means the demo still works on a slow venue Wi-Fi once the pool has loaded. As a backup, keep one pre-made question pool from the team's own reviewer saved in the project.

## Still open

- Which Unreal Engine 5 version the whole team installs (everyone must use the same one)
- Whether uploads are pasted text only, or files too
- How the team shares the project: Git with Git LFS for large files, or Unreal's built-in source control options
