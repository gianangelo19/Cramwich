# Characters

Low-poly, retro characters with pixel textures, built in Blender 5.3 from Python scripts. Each one is rigged and animated, ready for Unreal Engine 5.

![lineup](lineup.png)

| Folder | Character | Role | Height | Triangles |
|---|---|---|---|---|
| `toast/` | Toast | **The player.** Starts empty, and fillings stack between its slices during a run (see below) | 0.85 m empty | 1,280 |
| `fillings/` | 6 fillings | Separate models that stack inside Toast: Lettuce, Tomato, Cheese, Pickle, Ham, Butter | 2–5.5 cm each | 96–220 each |
| `club_sandwich/` | Club Sandwich | A pre-built loaded sandwich with its own look (angry brows). Not needed for the player. Could be a rival enemy, a menu prop or trailer art | 1.45 m | 1,624 |
| `pickle/` | Pickle | Fast, angry runner enemy | 1.0 m | 1,226 |
| `soda_can/` | Soda Can | Big, slow brute enemy with huge fists | 2.0 m | 1,260 |

## What's in each folder

| File | What it's for |
|---|---|
| `SK_<Name>.fbx` | **Import this into Unreal.** One skinned mesh, one skeleton and all 5 animations, with textures embedded |
| `SK_<Name>.glb` | The same character as glTF, for Godot, three.js, or a quick look in any 3D viewer |
| `<Name>.blend` | The Blender source file. Open it to see or tweak the model, rig and animations |
| `textures/` | The small pixel textures (8–96 px) used by the materials |
| `preview.png` | Still render of the character |
| `anim_sheet.png` | One row of frames per animation: Idle, Run, Attack, Hit, Death |
| `animations.mp4` | Video of all 5 animations in order, with the clip name in the bottom-left corner |

## Checking the animations

**Without Blender:** open `animations.mp4` in any folder. It plays Idle and Run twice, then Attack, Hit and Death, with the clip name written in the corner.

**In Blender:** open `<Name>.blend` and press **Space**. The file opens with textures showing and every clip already laid out on the timeline in that order. Each clip's name is marked at the bottom of the screen, and Space plays them all on a loop.

- To watch one clip, click just after its marker in the timeline to jump there, then press Space.
- To slow down or study a pose, drag the playhead across the timeline by hand.
- To edit a clip in Blender, use **Dope Sheet → Action Editor**. Edits made there won't survive a rebuild, though, because the scripts recreate the files.

## Building the sandwich (fillings)

The player starts every run as an empty Toast. Each filling the player earns is its own model, added in the game and stacked between the slices **in the order the player earned them**. Toast grows taller as the stack grows.

![stack progression](fillings/stack_progression.png)

`fillings/loaded_animations.mp4` shows a fully loaded Toast playing every animation, with the fillings following along.

| Filling | File | Thickness | Look | Gameplay idea (from gameplay.md) |
|---|---|---|---|---|
| Lettuce | `fillings/lettuce/SM_Filling_Lettuce.fbx` | 4.0 cm | Frilly leaf, flares out at the sides like wings | Glide |
| Tomato | `fillings/tomato/SM_Filling_Tomato.fbx` | 5.5 cm | Three round slices | Not decided yet |
| Cheese | `fillings/cheese/SM_Filling_Cheese.fbx` | 2.5 cm | Square slice, corners droop over the bread | Absorbs the next hit |
| Pickle | `fillings/pickle/SM_Filling_Pickle.fbx` | 3.5 cm | Five pickle chips | Boomerang slice. `SM_Projectile_PickleChip.fbx` is a single chip to throw |
| Ham | `fillings/ham/SM_Filling_Ham.fbx` | 3.0 cm | Pink slice with a floppy, wavy edge | Not decided yet |
| Butter | `fillings/butter/SM_Filling_Butter.fbx` | 2.2 cm | Shiny layer with drips down the front | Slide on landing |

### How the stacking works

- **Fillings are Static Meshes**, not characters. Each has its origin at its bottom center and a socket named **`Top`** on its upper surface.
- **Toast's skeleton has three extra bones** for the stack. The animations never move them, so the game is free to:

| Bone | What the game does with it |
|---|---|
| `stack_base` | The first filling attaches here, on top of the bottom slice |
| `lid_lift` | Raise by the total stack height, so the top slice sits on the fillings |
| `face_lift` | Raise by half the stack height, so the eyes stay centered between the slices |

The fillings attach to bones, so they follow every animation, including the Death roll. The Death animation rolls the sandwich onto its side, so it lies on the ground correctly at any stack height.

### Building the sandwich in Unreal

Import each filling FBX as a **Static Mesh**. The `Top` socket comes in automatically. In the player's Character Blueprint, add two variables: `Fillings` (an array of Static Mesh Component references) and `StackHeight` (a float). Then make an **AddFilling** function that takes a Static Mesh:

1. **Add Static Mesh Component**, set its mesh to the filling, and set **Collision Enabled** to **No Collision**.
2. **Attach Component To Component**, with all three rules set to **Snap to Target**:
   - If `Fillings` is empty, attach it to the character's **Mesh** with Socket Name **`stack_base`**.
   - Otherwise, attach it to the **last item in `Fillings`** with Socket Name **`Top`**.
3. Add the new component to `Fillings`.
4. Add its thickness to `StackHeight`: call **Get Socket Transform** on the new component (Socket Name `Top`, Transform Space **Component**) and add the **Z** of its location.

In the player's **Animation Blueprint**:

1. In **Event Blueprint Update Animation**, read `StackHeight` from the player Blueprint.
2. In the **AnimGraph**, after the state machine, add two **Transform (Modify) Bone** nodes:
   - Bone **`lid_lift`**: Translation Mode **Add to Existing**, Translation Space **Bone Space**, Translation (0, 0, `StackHeight`).
   - Bone **`face_lift`**: the same, with (0, 0, `StackHeight` × 0.5).

   Unreal adds the Local/Component space conversion nodes for you when you connect them.

To make each new filling land with a little bounce, interpolate `StackHeight` toward the new value instead of jumping straight to it.

**Tested in Blender only so far:** `_build/stack_preview.py` assembles the sandwich with these exact rules. All three stack bones export with zero rotation, which is what should make the steps above work as written. If something looks off in Unreal:
- **Fillings appear turned:** set the attachment's Rotation Rule to **Keep World**.
- **The top slice moves sideways instead of up:** put `StackHeight` in the Y field instead of Z.

## The rig ("the thing that makes the characters move")

Each character has a **skeleton** (an armature) inside the mesh. The bones move and the mesh follows, which is how Unreal plays animations. Every character uses the same bone names, so Blueprint logic can be shared:

```
root
└─ body                     (whole body)
   ├─ stack_base            (Toast/Club only: fillings attach here)
   ├─ lid_lift → lid        (Toast/Club only: top slice; the game raises lid_lift, clips animate lid)
   ├─ face_lift → eye_L / eye_R   (eyes, scaled for blinking; Pickle/Can parent the eyes to the body)
   ├─ arm_upper_L → arm_lower_L → hand_L   (+ "prop" on Toast/Club = the toothpick)
   ├─ arm_upper_R → arm_lower_R → hand_R
   ├─ leg_upper_L → leg_lower_L → foot_L
   └─ leg_upper_R → leg_lower_R → foot_R
```

Pickle has an extra `chest` bone so it can bend in the middle. Soda Can has a `tab` bone for its pull tab.

The parts are rigid, PS1-style, except the elbows and knees, which bend smoothly. There is no ragdoll yet. Unreal can generate one later from this skeleton with a Physics Asset (see below).

## Animations

All animations play **in place**: the character does not move forward, and the game moves it. This is what Unreal's Character movement expects.

| Clip | Toast / Club | Pickle | Soda Can |
|---|---|---|---|
| `Idle` (loops) | Breathing bob, top slice bounces, blinks | Boxer bounce | Heavy breathing, pull tab wobbles |
| `Run` (loops) | Scurry, holding the toothpick | Fast sprint | Heavy stomp |
| `Attack` | Overhead toothpick chop | Lunging right hook | Double-fist ground slam |
| `Hit` | Recoils, top slice pops open | Recoils | Recoils, tab flicks |
| `Death` | Hops and rolls onto its side, legs kick (works at any stack height) | Falls on its back, legs twitch | Falls face-first |

Frame rate is 24 fps.

## Importing into Unreal Engine 5

1. Drag `SK_<Name>.fbx` into the Content Browser.
2. In the import dialog, check **Skeletal Mesh** and **Import Animations**. Leave **Import Uniform Scale** at 1.0, because the sizes already come out right in centimeters.
3. Unreal creates the mesh, the skeleton, materials, textures, and one Animation Sequence per clip, named like `SK_Toast_Anim_Run`.
4. **Keep the pixel look:** select the imported textures, right-click and choose **Asset Actions → Bulk Edit via Property Matrix**, then set **Filter** to **Nearest**. Without this, Unreal blurs them.
5. In a Character Blueprint, rotate the mesh **-90° on Z (yaw)** so it faces the capsule's forward direction.
6. **Optional, for a ragdoll:** right-click the skeletal mesh and choose **Create → Physics Asset**, then call **Set Simulate Physics** on the mesh when an enemy dies.

To hide Toast's toothpick (for example, to swap weapons), use **Hide Bone by Name** on `prop`. To attach a different weapon instead, add a socket to `hand_L`.

## Changing or rebuilding the characters

Everything is generated by the scripts in `_build/`. Edit a script (colors, sizes, animation timings), then rebuild every character:

```bash
sh assets/characters/_build/build_all.sh
```

| Script | Builds |
|---|---|
| `common.py` | Shared helpers for textures, shapes, rigging, animation, export and rendering |
| `sandwich.py` | Toast (`-- toast`) and Club Sandwich (`-- club`) |
| `fillings.py` | The 6 fillings and the pickle-chip projectile, plus `fillings/fillings.json` (names and thicknesses) |
| `stack_preview.py` | Assembles Toast with fillings like the game will, and renders `stack_progression.png` and `loaded_animations.mp4` |
| `pickle_enemy.py`, `soda_can.py` | The two enemies |
| `lineup.py` | `lineup.png` |
| `verify.py` | Re-imports every export and prints bones, triangles and clips, to check nothing broke |

Rebuilding overwrites the `.blend` files. If you edit a character by hand in Blender, save a copy under another name first.
