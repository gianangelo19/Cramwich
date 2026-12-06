# Level 1: The Fridge

The arena the sandwich plays in: the bottom shelf of a fridge, at the scale of a slice of bread. Low-poly with small pixel textures, built in Blender 5.3 from a Python script, the same way as the characters.

**Start with [`Fridge_Level_Preview.pdf`](Fridge_Level_Preview.pdf).** It has the top-down map, the routes and spawns, a page for each zone, and the Unreal import steps.

![hero](previews/00_hero.png)

| | |
|---|---|
| Floor | 72 m x 56 m, with the glass shelf (ceiling) 22 m up |
| Props | 84 meshes, about 30,000 triangles |
| Textures | 80 pixel textures (16-128 px), nearest filtering |
| Gameplay | 4 lunchboxes, 3 jello bounce pads, 7 enemy spawn points, slow and slippery zones |

## Files

| File | What it's for |
|---|---|
| `SM_FridgeLevel.fbx` | **Import this into Unreal.** Every prop as its own mesh, plus the gameplay markers as empties. Textures are embedded |
| `Fridge.blend` | Blender source. Opens looking into the fridge, with the glass shelf hidden |
| `FridgeLevel.glb` | The same level as glTF, for a quick look in any 3D viewer |
| `markers.json` | Player start, spawns, lunchboxes, bounce pads, hazard zones and the Deli rat, in Blender meters and Unreal centimeters |
| `stats.json` | Triangle and object counts |
| `textures/` | The pixel textures |
| `previews/` | The renders used in the PDF (with the characters placed in for scale) |

## Zones

1. **Spill Plaza**: open middle and player start, with a slippery milk puddle
2. **Crisper Drawer**: glass-lid rooftop at 6 m. Get up by the cheese-wedge ramp, the cracker stairs or the red jello pad. Lunchbox 01 is on top
3. **Milk Carton Climb**: butter (1.1 m), eggs (1.8 m), cheddar (2.8 m), then the milk carton (4.2 m). Lunchbox 02 is on the carton
4. **Jam Jar Tunnel**: a jar on its side you can run through, with a sticky floor. Lunchbox 04 is inside
5. **Leftovers Corner**: a pizza slice leaning on a takeout box makes a ramp
6. **Door Bin Balcony**: a 40 m ledge on the door, reached from the orange jello pad. Lunchbox 03 is in it
7. **Deli Counter**: the rat's shop
8. **Pickle Jar**: spawner for the pickle runners
9. **Soda Six-Pack**: spawner for the soda can brutes
10. **Broccoli Grove**: broccoli trees in the frost drifts
11. **Ice Field**: half-buried ice cubes and frozen peas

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
