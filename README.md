# Cramwich

**A sandwich survivor that quizzes you on your own notes.**

![Cramwich title screen: Toast stands in the fridge beside the menu](docs/images/title.png)

You play Toast, a slice of bread stranded at the bottom of a fridge. Pickles, soda cans and burnt toast swarm you, your toothpick slashes whatever gets close, and every filling you pick becomes a weapon and a new layer on your sandwich. Before a card is yours, you answer a question from your own reviewer. Upload your notes and Google's Gemini turns them into questions; the rarer the card, the harder the question.

It is a third-person run-based survival game in the spirit of Megabonk and Vampire Survivors, built in Unreal Engine 5.8 with art made in Blender. Current version: prototype 0.2.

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

**Your notes.** In the **REVIEWER** panel, upload a PDF, Word, PowerPoint, `.txt` or `.md` file. Gemini reads it, writes 40 questions, and checks every answer against your notes before the game uses them.

**Your own free key.** Making questions needs a Gemini API key. It's free, and each player uses their own: press **GET KEY** to open Google AI Studio, create a key, then press **PASTE KEY**. The key stays on your computer (in `Saved/`, which git ignores) and never goes into a build.

**No key yet?** The game comes with a sample reviewer on stacks and queues, so it plays straight away.

On Google's free tier, Google may use what you upload to improve its products. Leave out anything private.

## Run it

The game runs through Unreal Engine 5.8, so you need it installed (free from the [Epic Games Launcher](https://www.unrealengine.com/)). Get the code first:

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

Windows support is new and **hasn't been tested yet**. If something breaks, please [open an issue](https://github.com/gianangelo19/Cramwich/issues).

You need Unreal Engine 5.8 (it installs to `C:\Program Files\Epic Games\UE_5.8`), and Visual Studio with the **Game development with C++** workload, in the version Epic lists for Unreal Engine 5.8.

Double-click **`Play Cramwich.bat`** in the `CramwichGame` folder. The first time, it builds the code, then starts the game. If Unreal is installed somewhere else, run it from Command Prompt in that folder after pointing `UE_ROOT` at Unreal, for example `set UE_ROOT=D:\Epic Games\UE_5.8` then `"Play Cramwich.bat"`. Add `-fullscreen` after it for full screen.

After pulling code changes, rebuild from the `CramwichGame` folder:

```bat
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" CramwichGameEditor Win64 Development -Project="%CD%\CramwichGame.uproject" -WaitMutex
```

To share the game with people who don't have Unreal, open `CramwichGame.uproject` in the editor on the Windows PC and choose **Platforms > Windows > Package Project**. That makes a normal Windows game folder with an `.exe`.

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

## What's in the repository

| Path | What's in it |
|---|---|
| [`CramwichGame/`](CramwichGame) | The Unreal project: C++ source, content, config and build tools. Its [README](CramwichGame/README.md) is the full guide: every system, the question rules, the free-tier limits, tests and a code map |
| [`assets/`](assets) | Blender sources and export scripts for the characters, fillings, props and the fridge level |
| [`docs/`](docs) | Design specs and plans for the AI reviewer, and the images in this README |
| [`gameplay.md`](gameplay.md), [`review-system.md`](review-system.md), [`tech-stack.md`](tech-stack.md), [`hackathon-demo.md`](hackathon-demo.md) | The original design notes. Some ideas changed in the build, so where they differ, the game's README is current |
| [`findings.md`](findings.md), [`progress.md`](progress.md), [`task_plan.md`](task_plan.md) | Research on similar games, how the idea evolved, and the planning checklist |

## Testing

The game can play itself. Launch with `-cramwichtest` for a 40-second run, `-cramwichtour` for a tour of the map, or `-cramwichquiztest` to answer one question of each kind through the real buttons. Each saves screenshots to `CramwichGame/Saved/Screenshots/Cramwich/` and quits. The unit tests cover question grading, typed answers, reading reviewer files and Gemini's replies. The commands are in the [game's README](CramwichGame/README.md#rebuilding).

## Built with

- [Unreal Engine 5.8](https://www.unrealengine.com/): C++ gameplay, and the interface painted with Slate
- [Blender](https://www.blender.org/) for the models, fillings and the fridge level
- [Google Gemini API](https://ai.google.dev/) (`gemini-3.8-flash`, free tier) to turn notes into questions
