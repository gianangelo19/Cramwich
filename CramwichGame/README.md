# Cramwich: playable prototype (UE 5.8)

A third-person sandwich survivor in the spirit of Megabonk. You play Toast in the bottom of a fridge. Fridge food swarms you, your toothpick slashes whatever gets close, and every filling you pick becomes a weapon and a new layer on your sandwich. It is also a study game: before a card is yours you answer a question from your own notes. Upload a reviewer and Google's Gemini turns it into questions, using your own free key, and the card's rarity sets how the question is asked.

## Play

Double-click **`Play Cramwich.command`**, or run:

```bash
sh "Play Cramwich.command"
```

Add `-fullscreen` for full screen. It needs Unreal Engine 5.8 in `/Users/Shared/Epic Games/UE_5.8` and Xcode's Metal Toolchain (`xcodebuild -downloadComponent MetalToolchain`). Build the code once after cloning (the command is under [Rebuilding](#rebuilding)): compiled files aren't kept in git.

**On Windows** (not tested yet), double-click **`Play Cramwich.bat`**. It needs Unreal Engine 5.8 in `C:\Program Files\Epic Games\UE_5.8` (or set `UE_ROOT` to where it is) and Visual Studio with the "Game development with C++" workload. The first time, it builds the code before starting the game. The rebuild command on Windows is `"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex`. The self-test flags below work the same way: add them after `Play Cramwich.bat`.

The first launch compiles shaders and textures, so it takes a few minutes. Until it's done the title screen shows a blinking **PREPARING ASSETS** count, and materials can look flat and grey. Later launches start quickly.

| Control | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | WASD / arrows | Left stick |
| Look | Mouse | Right stick |
| Jump (hold to glide with Lettuce) | Space | A |
| Slide dash | Shift / right mouse | B / LT |
| Open a lunchbox, shop at the Deli | E | X |
| Pause | Esc / P | Menu |
| Pick a card | 1 2 3, or click | D-pad + A |
| Reroll / skip a card | R / X | Y / X |
| Answer a question | Arrows / WASD, then Enter or Space, or click | D-pad + A |
| Type an identification answer | Type, then Enter (Cmd/Ctrl+V pastes) | Needs a keyboard |

## Questions from your reviewer

Picking a card, from a level-up or a lunchbox, opens a question first. The arena stays paused while you answer. Get it right and the card is yours; get it wrong and the card is spent (**NO TOPPING THIS TIME**). Either way you see the explanation and the line from your reviewer it came from.

| Card rarity | Question | How you answer |
|---|---|---|
| Common | True or false | Pick TRUE or FALSE |
| Uncommon | Multiple choice | Pick one of A, B, C, D |
| Rare | Matching | Link each term to its meaning, then CHECK |
| Epic | Enumeration | Tick every box that answers the question (the count is shown), then CHECK |
| Legendary | Identification | Type the answer. No choices and no hints |

Typed answers ignore case, accents and punctuation, accept the alternatives the question lists, and forgive one typo in a word of 5 or more letters (two from 10). The first letter has to match, so *structured* never passes for *unstructured*. Questions come least-asked first, and the last three topics are held back. If there is no question of a card's format, the card is granted without one.

**Out of the box** the game uses a small sample reviewer on stacks and queues (`Content/Cramwich/Quiz/`), so it plays without a key.

**Getting a free Gemini key.** Making questions needs a Gemini API key. It's free, and each player uses their own:

1. On the title screen choose **REVIEWER**, then **GET KEY**. Google AI Studio opens in your browser (https://aistudio.google.com/apikey).
2. Sign in with a Google account, create a key there, and copy the whole key. Keys made since May 2026 start with `AQ.` and are 53 characters long; older ones start with `AIza`. The key list may show a shortened key, which won't work: use the key's own copy button.
3. Back in the game, press **PASTE KEY**. The game checks the key with Google (a quick check that makes no questions) and saves it only if Google accepts it. If Google can't be reached, it saves the key as not checked yet. The panel then shows the key's first and last 4 characters, such as `Gemini key AQ.A...k3Q9 · works`.

**REMOVE KEY** deletes the saved key. A pasted key is kept in `Saved/Cramwich/GeminiKey.ini` on your computer; it is never logged, and the game only ever shows its first and last 4 characters. Developers can instead put `ApiKey=` in `Config/CramwichAI.ini` (copy `Config/CramwichAI.example.ini`) or set the `GEMINI_API_KEY` environment variable. A pasted key wins over both. `CramwichAI.ini` and `Saved/` are in `.gitignore`, and neither is packaged.

**About Google's free tier.**

- **Limits.** Free keys get a limited number of requests a minute and a day; your own limits show in AI Studio. One upload makes three requests, plus retries. If the per-minute limit is hit the game waits and tries again, up to 3 times. If the daily limit is used up it says so: the limit resets at midnight Pacific time.
- **Privacy.** On the free tier Google may use what you send, uploaded notes included, to improve its products, and people at Google may read it. Don't upload anything private.
- **Where it works.** In the EU, the UK and Switzerland, Google's terms allow only paid keys.
- **Google's terms.** The Gemini API terms are written for developers, not consumer apps, and require users to be 18 or older. Each player accepts them when they make their own key. Read them before a wide public release.
- **Model.** `gemini-3.8-flash` by default (free and stable). `Model=` in `Config/CramwichAI.ini` can switch it, for example to `gemini-4-hydrogen`.

**Uploading a reviewer.** On the title screen choose **REVIEWER**, then **UPLOAD**, and pick a PDF, Word (`.docx`), PowerPoint (`.pptx`), `.txt` or `.md` file (PDFs up to 20 MB). Gemini goes over it in three passes:

1. **Read.** Maps the topics and key facts, each with a quote copied from the reviewer. For Word, PowerPoint and text files the game checks every quote against the file, so you can see it really read your notes. A PDF goes to Gemini as it is, so its quotes can't be checked.
2. **Write.** 40 questions: 10 true/false, 10 multiple choice, 6 matching, 6 enumeration and 8 identification.
3. **Check.** A separate call checks every answer against the reviewer. Questions that fail are dropped.

It takes a few minutes. The panel shows the pass it is on, and the title screen shows **Making questions from ...**. You can start a run meanwhile; the new questions take over when they're ready. **CANCEL** stops it. If anything fails, your current questions stay as they were. **USE SAMPLE** goes back to the sample reviewer and keeps your last bank as `QuestionBank.prev.json`.

| File (in `Saved/Cramwich/`) | What's in it |
|---|---|
| `QuestionBank.json` | The questions in use, and how often each has been asked |
| `ReviewerReport.txt` | An account of the last upload: what each pass returned, which quotes matched, and which questions were dropped and why |

Identification needs a keyboard: there is no on-screen keyboard for gamepads yet.

## What's in the run

- **Weapons and fillings.** The toothpick is always on. It is a melee weapon: Toast swings it at whatever comes within about 2.3 m. Levels add a back-swing, then more reach and damage, then a third swing, and at level 5 every swing spins all the way round. Milk adds a swing too, and Mustard adds reach. There are six fillings, each with 5 levels, and you can carry up to 4 per sandwich:

  | Filling | What it does |
  |---|---|
  | Lettuce | Orbiting leaf blades, plus a glide |
  | Tomato | Lobbed splats that leave sticky puddles |
  | Cheese | A shield that absorbs one hit and recharges |
  | Pickle | Chips that fly out and boomerang back |
  | Ham | Slam shockwaves, stronger after a big fall |
  | Butter | Your slide deals damage, and you run faster |

  Each filling level stacks another mesh between the slices. The stack is built at runtime from the `stack_base` bone and each filling's `Top` socket.
- **Condiments.** 14 passive stat cards: damage, attack speed, area, speed, HP, regen, armor, XP, crit, pickup range, extra jumps, luck, extra projectiles and projectile speed. Every card has one of five rarities, from Common to Legendary. A level-up card is Common about 80% of the time, Uncommon 15%, Rare 4%, Epic 0.9% and Legendary 0.1%. Lucky Caps and a long run raise those odds, by up to 1.75x at 15 minutes.
- **Enemies.** Gherkins, Pickles, Soda Cans, and Burnt Toast that throws toothpicks from range. Elites spawn about every 45 s. A "Pickle Party" swarm comes every 75 s. **The Club** boss arrives at 3:00, 6:00 and so on, and alternates between charges and toothpick rings.
- **The fridge.**
  - A 120 m x 92 m floor with a glacier, a bluff, snowbanks, frost hills and climbable landmarks (cake, lasagna, tupperware, mushrooms).
  - No lunchboxes when a run starts. One turns up halfway through each 3-minute stage (1:30, 4:30, 7:30 and so on) at a random flat spot, sometimes up on one of the climbs, with a gold beacon over it. Opening one offers three cards; one is always Rare or better, and the other two roll slightly better odds than a level-up. Only one is out at a time: if you haven't opened the last one, no new one comes.
  - 5 jello pads that launch you up onto the climbs.
  - Slippery milk, yolk, fizz and juice puddles, a slippery glacier top, and a slow jam puddle.
  - The **Deli Counter**, which sells healing, damage, a bigger tip jar, a magnet, rerolls and mystery lunchboxes (three cards, one Rare or better) for bottle-cap tips.
- **Screens.** Title, the Reviewer panel, how to play, settings, the run HUD, level-up cards, the question screen, the shop, pause (with damage per weapon), and game over (with your sandwich recipe). The HUD shows a minimap, a boss bar, damage numbers, and markers for lunchboxes and the boss.
- **Saves.** Best runs and settings are kept between sessions.
- **Retro filter.** A post-process material, `M_PP_Retro`:
  - chunky pixels and depth outlines
  - coloured outlines for the player, enemies, pickups and elites
  - x-ray for the player when something is in front of it
  - posterised colour with ordered dithering, scanlines, vignette and slight chromatic split

  Settings has three modes: Full, Lite and Off. You can also choose the pixel size.

## Rebuilding

| What | Command |
|---|---|
| Code | `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" CramwichGameEditor Mac Development -Project="$PWD/CramwichGame.uproject"` |
| Content from the Blender exports | `sh Tools/build_content.sh` (one stage: `CRAMWICH_STAGES=level sh Tools/build_content.sh`) |
| Pixel fonts | `python3 Tools/make_pixel_font.py SourceArt/Fonts/CrumbPixel.ttf` (display face: titles, headings, buttons) and `python3 Tools/make_pixel_font.py --text SourceArt/Fonts/CrumbPixelText.ttf` (text face: descriptions). Copy both to `Content/Cramwich/Fonts/` |
| Self-test | Launch with `-cramwichtest`. It plays itself for about 40 s, saves screenshots to `Saved/Screenshots/Cramwich/`, logs FPS and quits |
| Map tour | Launch with `-cramwichtour`. It stops at 12 landmarks with no enemies, saves a `tour_*` screenshot at each and quits |
| Question test | Launch with `-cramwichquiztest`. It answers one question of each format through the real buttons and typing (some right, some wrong), saves `q*` screenshots, logs whether each card was granted and quits |
| Unit tests | `"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/CramwichGame.uproject" -nullrhi -unattended -ExecCmds="Automation RunTests Cramwich;Quit" -TestExit="Automation Test Queue Empty"`. Covers question loading and grading, typed answers, reading reviewer files, the quote check, reading Gemini's replies and errors, the request body and the key settings. Add `-cramwichdocx=<file>` and `-cramwichpptx=<file>` to test a real Word and PowerPoint file too |
| Reviewer without the UI | `-cramwichreviewer="/path/to/notes.pdf"` makes questions from that file at start-up; add `-cramwichquit` to quit when it's done. `-cramwichdumprequests` saves each pass's request and reply to `Saved/Cramwich/Debug/` (the key is never in them). Development builds also take `-cramwichaiini=<path>`, which reads the settings from that file only (a pasted key is then kept beside it). With it, `-cramwichquiztest` also tries the key buttons (a bad key, a good one, then REMOVE KEY); that part needs `BaseUrl=` in the file pointing at a mock of the Gemini API, which isn't in the repo |

The Blender side lives in `../assets` (characters, fillings, props, icons and the fridge level). It exports FBX and PNG files to `SourceArt/`, and `Tools/ue_import.py` imports them headlessly.

## Code map (`Source/CramwichGame`)

| File | Role |
|---|---|
| `CramwichGameMode` | Run flow, spawning and waves, bosses, cards, shop, jello pads, zones, music, the retro filter, the `-cramwichtest` autopilot and the `-cramwichtour` map tour |
| `CramwichCharacter` | Toast: movement, slide, glide, the toothpick slash and the six filling weapons, and the runtime filling stack |
| `CramwichEnemy` | Lightweight enemies with their own movement, so a couple hundred can run at once |
| `CramwichCombat` | Every toothpick swing, projectile, pickup, particle, puddle and damage number, drawn with instanced meshes |
| `CramwichAnimInstance` | Native animation (no AnimBP), which raises the lid and face bones by the stack height |
| `CramwichLunchbox` | The chest actor |
| `SCramwichScreen` | The whole interface, painted by one Slate widget, including the question screen and the Reviewer panel |
| `CramwichQuiz` | Questions and the bank: the five formats, JSON loading, drawing a question, grading and typed-answer matching |
| `CramwichQuizAI` | The three Gemini passes (read, write, check) over the Gemini API, streamed, with retries and the report; the key settings, the key check and the error messages |
| `CramwichReviewer` | Reads an uploaded reviewer: text out of DOCX, PPTX, TXT and MD, PDFs sent as they are, and the quote check |
| `CramwichFilePicker` | The native open-file dialog (macOS and Windows) |
| `CramwichPlayerController`, `CramwichHUD`, `CramwichGameInstance`, `CramwichTypes` | Input, the UI host, saves and sounds, and the shared data |
