# Level 1: The Fridge

The arena the sandwich plays in: the bottom shelf of a fridge, at the scale of a slice of bread. Low-poly with small pixel textures, built in Blender 5.3 from a Python script, the same way as the characters.

**Start with [`Fridge_Level_Preview.pdf`](Fridge_Level_Preview.pdf).** It has the top-down map, the routes and spawns, a page for each zone, and the Unreal import steps.

![hero](previews/00_hero.png)

| | |
|---|---|
| Floor | 120 m x 92 m (the first version was 72 m x 56 m), with the glass shelf (ceiling) 26 m up |
| Elevation | A 2.8 m ice glacier, a 2.2 m broccoli bluff, 5 snowbanks and 14 frost hills, plus climbable cake, lasagna, tupperware and mushroom landmarks |
| Props | 141 meshes, about 77,000 triangles |
| Textures | 114 pixel textures (16-128 px), nearest filtering |
| Gameplay | 6 lunchboxes (the game hides them at the start of a run and brings one out halfway through each stage, at a random spot; the level's spots are perches it sometimes reuses), 5 jello bounce pads, 12 enemy spawn points, slow and slippery zones |

## Files

| File | What it's for |
|---|---|
| `SM_FridgeLevel.fbx` | **Import this into Unreal.** Every prop as its own mesh, plus the gameplay markers as empties. Textures are embedded |
| `Fridge.blend` | Blender source. Opens looking into the fridge, with the glass shelf hidden |
| `FridgeLevel.glb` | The same level as glTF, for a quick look in any 3D viewer |
| `markers.json` | Player start, spawns, lunchboxes, bounce pads, hazard zones and the Deli rat, in Blender meters and Unreal centimeters |
| `stats.json` | Triangle and object counts |
| `textures/` | The pixel textures |
| `previews/` | The renders used in the PDF (with the characters placed in for scale). `before_72x56_topdown.png` is the first, smaller map, kept for the PDF's before/after page |

## Zones

1. **Spill Plaza**: open middle and player start, with a slippery milk puddle
2. **Crisper Drawer**: glass-lid rooftop at 6 m. Get up by the cheese-wedge ramp, the cracker stairs or the red jello pad. Lunchbox 01 is on top
3. **Milk Carton Climb**: butter (1.1 m), eggs (1.8 m), cheddar (2.8 m), then the milk carton (4.2 m). Lunchbox 02 is on the carton
4. **Jam Jar Tunnel**: a jar on its side you can run through, with a sticky floor. Lunchbox 04 is inside
5. **Leftovers Corner**: a pizza slice leaning on a takeout box makes a ramp
6. **Door Bin Balcony**: a 52 m ledge on the door, reached from the orange jello pad. Lunchbox 03 is in it
7. **Deli Counter**: the rat's shop
8. **Pickle Jar**: spawner for the pickle runners
9. **Soda Six-Pack**: spawner for the soda can brutes
10. **Broccoli Bluff**: a 2.2 m frost mesa with ice cliffs and broccoli trees on top, two ramps up, a wave spawn on top
11. **The Glacier**: a 2.8 m ice mesa with a slippery top, frozen peas and ice shards, two ramps up
12. **Cake Hill**: two cake tiers (2.65 m and 4.55 m), a wafer ramp and a macaron step, or the purple jello pad. Lunchbox 05 is on top
13. **Lasagna Dish**: a noodle ramp up to a 2.3 m plateau of lasagna portions
14. **Tupperware Terraces**: a celery ramp, then three stacked lids (1.7, 3.3, 4.9 m), or the blue jello pad. Lunchbox 06 is on top
15. **Fallen Juice Bottle**: a 10 m bottle on its side and a slippery juice spill
16. **Mushroom Steps**: five mushroom caps from 0.9 m to 3.3 m to hop up
17. **Snowbanks**: frost ridges south of the plaza, with passes between them

## Importing into Unreal Engine 5

1. Make a folder such as `/Game/Levels/Fridge`, open an empty level, then **File > Import Into Level** and pick `SM_FridgeLevel.fbx`. Unreal creates one Static Mesh per prop and places them all.
2. Leave **Import Uniform Scale** at 1.0. The FBX is already in centimeters.
3. **Collision:** select all the imported meshes, right-click and choose **Asset Actions > Bulk Edit via Property Matrix**, then set **Collision Complexity** to **Use Complex Collision As Simple**. The ramps, the jar tunnel and the frost drifts then collide exactly as they look.
4. **Keep the pixel look:** set the imported textures' **Filter** to **Nearest**.
5. **See-through parts:** glass, the crisper drawer, the door bin, ice, jello, brine and juice import as opaque. Set those materials' **Blend Mode** to **Translucent**, or **Masked** for a cheaper look.
6. **Lighting:** a cool Directional Light, a Sky Light, a Rect Light at `SM_FridgeLamp`, and a light blue Exponential Height Fog.
7. The empties (`PLAYER_START`, `SPAWN_*`, `LUNCHBOX_*`, `BOUNCE_*`, `ZONE_*`, `NPC_DeliRat`) import as actors in the right places for Blueprints to find. `markers.json` has the same points. Its Unreal coordinates assume the usual FBX conversion (Y flipped), so check one against an imported empty.

## Rebuilding

Everything comes from the scripts in `../_build/`:

```bash
sh assets/levels/_build/build_level.sh
```

| Script | Does |
|---|---|
| `fridge_level.py` | Builds the level, textures and markers, then saves the `.blend` and exports the `.fbx`/`.glb` |
| `render_previews.py` | Loads the level, drops in the characters and renders `previews/` (pass shot names after `--` to render only some) |
| `make_pdf.py` | Assembles the PDF (needs `reportlab` and `Pillow`) |

Rebuilding overwrites `Fridge.blend`. If you edit the level by hand in Blender, save a copy under another name first.
