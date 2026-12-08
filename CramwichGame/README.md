# Cramwich: playable prototype (UE 5.8)

A third-person sandwich survivor in the spirit of Megabonk. You play Toast in the bottom of a fridge. Fridge food swarms you, your toothpick slashes whatever gets close, and every filling you pick becomes a weapon and a new layer on your sandwich. No AI or learning features yet: the upgrades are hand-made.

## Play

Double-click **`Play Cramwich.command`**, or run:

```bash
sh "Play Cramwich.command"
```

Add `-fullscreen` for full screen. It needs Unreal Engine 5.8 in `/Users/Shared/Epic Games/UE_5.8` and Xcode's Metal Toolchain (`xcodebuild -downloadComponent MetalToolchain`). The first launch compiles shaders and textures, so it takes a few minutes. Until it's done the title screen shows a blinking **PREPARING ASSETS** count, and materials can look flat and grey. Later launches start quickly.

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
- **Screens.** Title, how to play, settings, the run HUD, level-up cards, the shop, pause (with damage per weapon), and game over (with your sandwich recipe). The HUD shows a minimap, a boss bar, damage numbers, and markers for lunchboxes and the boss.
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
| `SCramwichScreen` | The whole interface, painted by one Slate widget |
| `CramwichPlayerController`, `CramwichHUD`, `CramwichGameInstance`, `CramwichTypes` | Input, the UI host, saves and sounds, and the shared data |
