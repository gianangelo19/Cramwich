# Cramwich: playable prototype (UE 5.8)

A third-person sandwich survivor in the spirit of Megabonk. You play Toast in the bottom of a fridge. Fridge food swarms you, your toothpick slashes whatever gets close, and every filling you pick becomes a weapon and a new layer on your sandwich. It is also a study game: before a card is yours you answer a question from your own notes. Upload a reviewer and Google's Gemini turns it into questions, using your own free key, and the card's rarity sets how the question is asked.

## Play

Double-click **`Play Cramwich.command`**, or run:

```bash
sh "Play Cramwich.command"
```

Add `-fullscreen` for full screen. It needs Unreal Engine 5.8 in `/Users/Shared/Epic Games/UE_5.8` and Xcode's Metal Toolchain (`xcodebuild -downloadComponent MetalToolchain`). Build the code once after cloning (the command is under [Rebuilding](#rebuilding)): compiled files aren't kept in git.

**On Windows**, players can download a ready-made build from the [latest release](https://github.com/gianangelo19/Cramwich/releases/latest) and run `CramwichGame.exe` (steps in the [main README](../README.md#on-windows)). To run it from the code, double-click **`Play Cramwich.bat`**. It needs Unreal Engine 5.8 or 5.9 (it finds the Epic Games Launcher's install; otherwise set `UE_ROOT` to where it is) and Visual Studio 2022 with the "Game development with C++" workload. It builds the code each time before starting the game: a few minutes the first time, seconds after that. The rebuild command on Windows is `"<Unreal folder>\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex`, and the unit tests run with `"<Unreal folder>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\CramwichGame.uproject" -nullrhi -unattended -ExecCmds="Automation RunTests Cramwich;Quit" -TestExit="Automation Test Queue Empty"`. The self-test flags below work the same way: add them after `Play Cramwich.bat`.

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

**The way in is three numbered steps** on the title screen, each unlocking the next: **GEMINI KEY**, then **REVIEWER**, then **PLAY**. **PLAY** stays locked until your own notes have been turned into questions; pressing a locked step shakes it and says what comes first. The sample reviewer on stacks and queues (`Content/Cramwich/Quiz/`) is only for the self-tests.

**Getting a free Gemini key.** Making questions needs Gemini. The way that always works is a free Gemini API key of your own:

1. On the title screen choose **GEMINI KEY**, then **GET KEY**. Google AI Studio opens in your browser (https://aistudio.google.com/apikey).
2. Sign in with a Google account, create a key there, and copy the whole key. Keys made since May 2026 start with `AQ.` and are 53 characters long; older ones start with `AIza`. The key list may show a shortened key, which won't work: use the key's own copy button.
3. Back in the game, press **PASTE KEY**. The game checks the key with Google (a quick check that makes no questions) and keeps it only if Google accepts it. If Google can't be reached, it keeps the key as not checked yet. The panel then shows **KEY SAVED** with a big tick and the key's first and last 4 characters, such as `AQ.A...k3Q9`, and **NEXT: REVIEWER** takes you to step 2.

**REMOVE KEY** forgets the key and returns to the guest profile. The key is kept in its profile's `Account.ini` on your computer; it is never logged, and the game only ever shows its first and last 4 characters.

**Signing in with Google** is the other way, for a copy of the game built with a Google Cloud project and its OAuth client file in `Content/Cramwich/Auth/GoogleClient.json` (the steps are in the [main README](../README.md#set-up-google-sign-in)). Without that file there is no **SIGN IN** button, and keys work as above. With it:

1. On the **GEMINI KEY** panel, press **SIGN IN**. Google's sign-in page opens in your browser.
2. Choose your account and allow what Cramwich asks for. The page then says you're signed in, and you can close it.
3. Back in the game the panel shows **SIGNED IN** with your email, and **NEXT: REVIEWER** takes you to step 2.

**CANCEL** stops a sign-in that is still waiting on the browser (it also gives up by itself after 5 minutes). The game never sees your password: Google's page takes it, and the game gets a token for your account, checked with PKCE and a one-time code on a port only this computer can reach. An hour-long access token is renewed by itself before an upload when it is nearly spent. If Google ends the sign-in (after 7 days while the Cloud project is in Testing, or when you remove Cramwich from your Google account), the **GEMINI KEY** panel says so and **SIGN IN** starts again; your questions and runs stay, and so does **PLAY**. **SIGN OUT** revokes the token with Google and returns to the guest profile.

**Profiles.** Each key and each Google account gets its own profile: its questions, the report of its last upload, and its best runs. A new key or account starts with no questions and no records; pasting an earlier key again, or signing back in to an earlier account, brings its profile back. Players with neither use the guest profile. Settings (volume, the retro filter, controls) belong to the computer and stay the same for every profile. A profile's folder name comes from a hash of the key or of the Google account's ID, never the key or the email. Its `Account.ini` keeps the key, or the account's email, name and refresh token: those are the secrets the game keeps, so don't share a `Saved` folder.

**Developers** can test without pasting a key: put `ApiKey=` in `Config/CramwichAI.ini` (copy `Config/CramwichAI.example.ini`) or set the `GEMINI_API_KEY` environment variable. That key is used only on the guest profile; a pasted key or a sign-in always wins. `CramwichAI.ini` and `Saved/` are in `.gitignore`, and neither is packaged.

**About Google's free tier.**

- **Limits.** Free keys get a limited number of requests a minute and a day; your own limits show in AI Studio. Signed-in players share the Cloud project's free limits instead, shown in the Google Cloud console under the Generative Language API's quotas. One upload makes three requests, plus retries. If the per-minute limit is hit the game waits and tries again, up to 3 times. If the daily limit is used up it says so: the limit resets at midnight Pacific time.
- **Privacy.** On the free tier Google may use what you send, uploaded notes included, to improve its products, and people at Google may read it. Don't upload anything private.
- **Where it works.** Google's terms allow only the paid tier in the EU, the UK and Switzerland, so players there need a paid key, or the project on a paid plan.
- **Google's terms.** The Gemini API terms require users to be 18 or older. Each player accepts them when they make their own key; whoever owns the Cloud project accepts them for signed-in players. Read them before a wide public release.
- **Model.** `gemini-3.8-flash` by default (free and stable). `Model=` in `Config/CramwichAI.ini` can switch it, for example to `gemini-4-hydrogen`.

**Uploading a reviewer.** On the title screen choose **REVIEWER** (step 2), then **UPLOAD**, and pick a PDF, Word (`.docx`), PowerPoint (`.pptx`), `.txt` or `.md` file (PDFs up to 20 MB). Gemini goes over it in three passes:

1. **Read.** Maps the topics and key facts, each with a quote copied from the reviewer. For Word, PowerPoint and text files the game checks every quote against the file, so you can see it really read your notes. A PDF goes to Gemini as it is, so its quotes can't be checked.
2. **Write.** 40 questions: 10 true/false, 10 multiple choice, 6 matching, 6 enumeration and 8 identification.
3. **Check.** A separate call checks every answer against the reviewer. Questions that fail are dropped.

It takes a few minutes. The panel shows the pass it is on, and the title screen shows **Making questions from ...**. When they're ready the Reviewer says **YOUR QUESTIONS ARE READY** and offers **PLAY**. Uploading other notes later replaces the questions; you can play the old ones meanwhile, and the new ones take over when they're ready. **CANCEL** stops it. If anything fails, your current questions stay as they were.

| File (in `Saved/Cramwich/Profiles/<profile>/`) | What's in it |
|---|---|
| `Records.sav` | Best time, kills, level and recipe, and the number of runs |
| `QuestionBank.json` | The questions in use, and how often each has been asked |
| `ReviewerReport.txt` | An account of the last upload: what each pass returned, which quotes matched, and which questions were dropped and why |
| `QuestionBank.prev.json` | A saved bank the game couldn't read, set aside |
| `Account.ini` | A key profile's Gemini key, or a signed-in profile's email, name and refresh token |

`Saved/Cramwich/Profiles/Current.ini` names the profile in use. A packaged build keeps `Saved` in the player's own folders instead: on a Mac in `~/Library/Containers/io.github.gianangelo19.cramwich/Data/Library/Application Support/Epic/CramwichGame/Saved/` (the app runs in the App Sandbox, allowed only the network and the files the player picks; see `Build/Mac/Resources/Cramwich.entitlements`), and on Windows in `%LOCALAPPDATA%\CramwichGame\Saved\`.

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
- **Saves.** Settings are kept for the computer, and best runs for each profile.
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
| Unit tests | `"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/CramwichGame.uproject" -nullrhi -unattended -ExecCmds="Automation RunTests Cramwich;Quit" -TestExit="Automation Test Queue Empty"`. Covers question loading and grading, typed answers, reading reviewer files, the quote check, reading Gemini's replies and errors, the request body, the developer-key settings, and the sign-in's pieces: SHA-256 and PKCE against their published test values, the client file, the sign-in address, the browser's return, token replies and the ID token Add `-cramwichdocx=<file>` and `-cramwichpptx=<file>` to test a real Word and PowerPoint file too |
| Reviewer without the UI | `-cramwichreviewer="/path/to/notes.pdf"` makes questions from that file at start-up; add `-cramwichquit` to quit when it's done. `-cramwichdumprequests` saves each pass's request and reply to `Saved/Cramwich/Debug/` (no key or token is in them). Development builds also take `-cramwichaiini=<path>`, which reads the Gemini and Google sign-in settings from that file only |
| Account test | Start the stand-in Google server, `python3 Tools/mock_google.py 47615 Content/Cramwich/Quiz/SampleBank.json Saved/mock_google.log`, then launch with `-cramwichaccounttest -cramwichaiini="$PWD/Tools/mock_google.ini"`. It signs in to made-up accounts in turn and checks each keeps its own questions and runs, that an access token about to run out is renewed, and that a sign-in cancelled in the browser and one Google ended are told apart. Then it walks a new player's three steps: the title with **PLAY** locked (and pressed, to check it stays shut), text that isn't a key, a key the stand-in refuses, a key it accepts, an upload, and the title ready to play; then a second key, to check each key keeps its own profile. It saves `a*` and `k*` screenshots, logs each step and quits. The self-tests keep their profiles in `Saved/Cramwich/Test/`, away from yours |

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
| `CramwichQuizAI` | The three Gemini passes (read, write, check) over the Gemini API, streamed, with retries and the report; the settings (sign-in token, pasted key or developer key), the key check and the error messages |
| `CramwichGoogle` | Google sign-in: the OAuth client file, PKCE (with its own SHA-256), the one-time listener on 127.0.0.1 the browser comes back to, token exchange, renewal and revoking, and reading the ID token |
| `CramwichReviewer` | Reads an uploaded reviewer: text out of DOCX, PPTX, TXT and MD, PDFs sent as they are, and the quote check |
| `CramwichFilePicker` | The native open-file dialog (macOS and Windows), and the Dock icon when run through the editor |
| `CramwichGameInstance` | Profiles (one per key or Google account), pasting keys and signing in, settings and records, the question bank, and sounds |
| `CramwichPlayerController`, `CramwichHUD`, `CramwichTypes` | Input, the UI host, and the shared data |
