<p align="center"><img src="docs/images/logo.png" width="200" alt="The Cramwich logo"></p>

# Cramwich

**A sandwich survivor that quizzes you on your own notes.**

![Cramwich title screen: Toast stands in the fridge beside the menu](docs/images/title.png)

You play Toast, a slice of bread stranded at the bottom of a fridge. Pickles, soda cans and burnt toast swarm you, your toothpick slashes whatever gets close, and every filling you pick becomes a weapon and a new layer on your sandwich. Before a card is yours, you answer a question from your own reviewer. Upload your notes and Google's Gemini turns them into questions; the rarer the card, the harder the question.

It is a third-person run-based survival game in the spirit of Megabonk and Vampire Survivors, built in Unreal Engine 5.8 with art made in Blender. It runs on Mac and Windows. Current version: prototype 0.2.

| | |
|---|---|
| ![A run: Toast with a stacked sandwich, pickles closing in, and a lunchbox beacon](docs/images/run.png) | ![The Club boss charging across the fridge](docs/images/boss.png) |
| ![Level-up: three upgrade cards to pick from](docs/images/level-up.png) | ![A matching question answered correctly, with the prize shown](docs/images/question.png) |

## How a run goes

- **Survive.** Enemies come in waves for as long as you last. The toothpick is always on and swings at anything within reach.
- **Build your sandwich.** Level up from XP crumbs and pick one of three cards. Fillings (lettuce, tomato, cheese, pickle, ham, butter) are weapons, and each level stacks another layer between the slices. Condiments are stat boosts.
- **Find the lunchbox.** One turns up halfway through each 3-minute stage, under a gold beacon. It offers three cards, one of them Rare or better.
- **Beat the boss.** **The Club** arrives at 3:00, 6:00 and so on.
- **Spend your tips** at the Deli Counter on healing, rerolls and mystery lunchboxes.

## Study as you play

Picking a card opens a question first, and the fight waits while you answer. Get it right and the card is yours. Get it wrong and the card is spent. Either way you see the explanation and the line from your notes it came from.

| Card rarity | Question |
|---|---|
| Common | True or false |
| Uncommon | Multiple choice |
| Rare | Matching |
| Epic | Enumeration: tick every right answer |
| Legendary | Identification: type the answer, with no choices |

**Three steps to your first run.** The title screen numbers them, and each one unlocks the next:

1. **GEMINI KEY.** Press **GET KEY** to open Google AI Studio, create a free key and copy it, then press **PASTE KEY**. The game checks the key with Google, shows **KEY SAVED** with a big tick, and keeps the key on your computer; it never goes into a build. Each player uses their own, once.
2. **REVIEWER.** Upload a PDF, Word, PowerPoint, `.txt` or `.md` file. Gemini reads it, writes 40 questions, and checks every answer against your notes before the game uses them.
3. **PLAY.** Opens once your questions are ready, right there in the Reviewer or on the title screen.

A locked step shakes and says what comes first. Next time the game opens where you left off, with **PLAY** picked out.

**Each key is a profile.** A key keeps its own questions and best runs: a new key starts fresh, and pasting an earlier key again brings its questions and records back. **REMOVE KEY** returns to the guest profile and leaves that key's questions and runs where they are.

**Sign in with Google, if it's set up.** A copy of the game built with a Google Cloud project ([Set up Google sign-in](#set-up-google-sign-in)) also shows **SIGN IN**: players choose their Google account in the browser and don't copy a key at all. Each account is a profile too.

On Google's free tier, Google may use what you upload to improve its products. Leave out anything private.

## Run it

On Windows you can [download the game](#on-windows) and play it without installing anything else. Running it from the code needs Unreal Engine 5.8 (free from the [Epic Games Launcher](https://www.unrealengine.com/)). Get the code first:

```bash
git clone https://github.com/gianangelo19/Cramwich.git
```

Compiled files aren't kept in the repository, so the code is built once after cloning, and again after pulling code changes. The first launch also compiles shaders, which takes a few minutes; the title screen shows **PREPARING ASSETS** until it's done.

### On a Mac

You need Unreal Engine 5.8 in `/Users/Shared/Epic Games/UE_5.8`, and Xcode with its Metal Toolchain (`xcodebuild -downloadComponent MetalToolchain`).

```bash
cd Cramwich/CramwichGame
```

Build:

```bash
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" CramwichGameEditor Mac Development -Project="$PWD/CramwichGame.uproject" -WaitMutex
```

Play: double-click `Play Cramwich.command`, or run:

```bash
sh "Play Cramwich.command"
```

Add `-fullscreen` for full screen.

### On Windows

**Download and play.** You don't need Unreal Engine or Visual Studio for this.

1. Download **`Cramwich-Windows.zip`** from the [latest release](https://github.com/gianangelo19/Cramwich/releases/latest).
2. Right-click the zip, choose **Extract All**, and extract it anywhere, such as your Desktop. The game won't start from inside the zip.
3. Open the `Cramwich` folder and double-click **`CramwichGame.exe`**.
4. The game isn't signed, so the first time, Windows may say it protected your PC. Click **More info**, then **Run anyway**.

The download uses your own Gemini key: it has no **SIGN IN** button, so on the **GEMINI KEY** step use **GET KEY** and **PASTE KEY** (see [Study as you play](#study-as-you-play)). It needs 64-bit Windows 10 or 11 and a graphics card with DirectX 12. Your profiles, questions and best runs are kept in `%LOCALAPPDATA%\CramwichGame\Saved\`, not in the game folder, so you can replace the folder with a newer version without losing them.

**Run it from the code.** You need:

- Unreal Engine 5.8 or 5.9 from the Epic Games Launcher. The Windows build is tested with 5.9.
- Visual Studio 2022 with the **Game development with C++** workload. The free Community edition works.

Double-click **`Play Cramwich.bat`** in the `CramwichGame` folder. It finds Unreal where the Epic Games Launcher installed it, builds the code, and starts the game. The build takes a few minutes the first time and a few seconds after that, so code you pull is always built. If it can't find Unreal, run it from Command Prompt in that folder after pointing `UE_ROOT` at Unreal, for example `set UE_ROOT=D:\Epic Games\UE_5.8` then `"Play Cramwich.bat"`. Add `-fullscreen` after it for full screen.

To build without starting the game, run this from the `CramwichGame` folder, with the path changed to your Unreal folder:

```bat
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex
```

To make the download yourself, see the next section.

### Make a standalone app

A packaged build runs without Unreal, and its players paste their own keys. For **SIGN IN** as well, set up Google sign-in (below) before packaging. Packaging takes a while the first time, because Unreal compiles the game and prepares every asset. Run it from the `CramwichGame` folder:

- **Mac:** `sh Tools/package_mac.sh` makes `Packaged/Mac/Cramwich.app`. The app isn't notarized, so on another Mac, macOS blocks it the first time: open **System Settings > Privacy & Security** and click **Open Anyway**.
- **Windows:** double-click `Tools\package_windows.bat` (it needs Visual Studio, as above). It makes `Packaged\Windows\` with `CramwichGame.exe` inside, and `Packaged\Cramwich-Windows.zip` to share. Like the Mac script, it stops if a material didn't compile, since the game would look wrong. Its log is `Saved\Logs\package_windows.log`.

### Controls

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Move | WASD or arrows | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Slide dash | Shift or right mouse | B or LT |
| Open a lunchbox, shop | E | X |
| Pick a card | 1, 2, 3 or click | D-pad, then A |
| Answer a question | Arrows, then Enter, or click | D-pad, then A |
| Pause | Esc or P | Menu |

## Set up Google sign-in

This is optional: keys work without it. Sign-in runs on a Google Cloud project of yours. Whoever builds the game sets it up once; every signed-in player's questions are then made on that project's free Gemini tier, so they share its limits and nobody pays. Without it the Reviewer offers **GET KEY** and **PASTE KEY** only.

1. In the [Google Cloud console](https://console.cloud.google.com/), create a project, then [enable the Generative Language API](https://console.cloud.google.com/flows/enableapi?apiid=generativelanguage.googleapis.com) on it.
2. Go to **Menu > Google Auth platform > Overview** and start the setup: name the app (Cramwich), give a support email, choose **External** under **Audience**, accept the User Data Policy, and click **Create**.
3. Choose who can sign in, on the **Audience** page:
   - **Testing**, the default: only the Google accounts you add under **Test users** (up to 100). Google ends these sign-ins after 7 days, and players press **SIGN IN** again.
   - **Publish app**: anyone with a Google account. Until Google verifies the app, its sign-in page warns that it hasn't verified Cramwich (players continue past it), and at most 100 accounts can sign in.
4. Go to **Clients > Create client**, choose **Desktop app**, name it, click **Create**, and download the JSON.
5. Save it as `CramwichGame/Content/Cramwich/Auth/GoogleClient.json`.

git ignores that file, so it stays out of the public repository, but packaged builds include it: that is how a build knows your project. Google doesn't treat a desktop app's client secret as secret, since anyone can read it out of the app.

The game asks for the `cloud-platform` and `generative-language.retriever` scopes, as Google's [OAuth guide for the Gemini API](https://ai.google.dev/gemini-api/docs/oauth) does. To try a narrower set, add `"cramwich_scopes": "..."` next to `"installed"` in the JSON; `openid` and `email` are always asked for too.

## What's in the repository

| Path | What's in it |
|---|---|
| [`CramwichGame/`](CramwichGame) | The Unreal project: C++ source, content, config and build tools. Its [README](CramwichGame/README.md) is the full guide: every system, the question rules, the free-tier limits, tests and a code map |
| [`assets/`](assets) | Blender sources and export scripts for the characters, fillings, props and the fridge level |
| [`docs/`](docs) | Design specs and plans for the AI reviewer, and the images in this README |
| [`gameplay.md`](gameplay.md), [`review-system.md`](review-system.md), [`tech-stack.md`](tech-stack.md), [`hackathon-demo.md`](hackathon-demo.md) | The original design notes. Some ideas changed in the build, so where they differ, the game's README is current |
| [`findings.md`](findings.md), [`progress.md`](progress.md), [`task_plan.md`](task_plan.md) | Research on similar games, how the idea evolved, and the planning checklist |

## Testing

The game can play itself. Launch with `-cramwichtest` for a 40-second run, `-cramwichtour` for a tour of the map, `-cramwichquiztest` to answer one question of each kind through the real buttons, or `-cramwichaccounttest` to walk a new player's three steps with made-up keys and accounts on a stand-in Google server and check each keeps its own questions and runs. Each saves screenshots to `CramwichGame/Saved/Screenshots/Cramwich/` and quits. The unit tests cover question grading, typed answers, reading reviewer files, Gemini's replies, recognising keys and the pieces of the sign-in. The commands are in the [game's README](CramwichGame/README.md#rebuilding).

## Built with

- [Unreal Engine 5.8](https://www.unrealengine.com/): C++ gameplay, and the interface painted with Slate
- [Blender](https://www.blender.org/) for the models, fillings and the fridge level
- [Google Gemini API](https://ai.google.dev/) (`gemini-3.8-flash`, free tier) to turn notes into questions, with each player's own key or through Google sign-in (OAuth with PKCE)
