# Tech stack

**Decided:** Cramwich will be built in **Unreal Engine 5**, with 3D models made in **Blender**. Unreal can't export games that run in a web browser (Epic removed its HTML5 export), so the game ships as a **Windows desktop build** and the team demos it on its own laptop.

## The pieces

| Part | Tool | Notes |
|---|---|---|
| Game engine | Unreal Engine 5 | Handles the 3D fridge arena, movement and jumping, camera, physics, enemy swarms, and the menus and question screens |
| Game logic | Blueprints (visual scripting), with C++ only where needed | Most of the game can be built in Blueprints: the toothpick auto-attack, crumbs, filling cards, questions, Hot Streak, Tips, and the Deli Counter. Use C++ only for things Blueprints can't do well, such as opening a file picker (below) |
| 3D models | Blender, exported to Unreal as FBX | Bread slices, fillings, food enemies, lunchboxes, and fridge shelves. Make each filling its own model so layers can stack between the slices |
| Interface | Unreal UMG (widget editor) | Filling cards, A–D buttons, the typed-answer box, crumb meter, toaster icon, tip jar, and the end screen |
| AI questions | An AI provider's API, called from Unreal through web requests | Turns the uploaded notes into questions with topic, difficulty, choices, answer, explanation, and source passage. Ask the AI to reply in JSON so the game can read it. The provider is still open |
| Saving between runs | Unreal SaveGame | Stores Leftovers and topic stages on the player's computer. No server or database needed |

## The AI key

The team chose to put the AI provider's key inside the game build, since it's only for this hackathon. That is fine for a demo on the team's own laptop. Three precautions:

- Set a low **spending limit** on the AI account so a leaked key can't run up a bill.
- Don't put the key in a public GitHub repository. Keep it in a config file the repository ignores.
- **Delete the key** after the hackathon. If the game is ever shared publicly, move the AI call to a small server function first.

## Uploading notes

Unreal has no built-in "open file" window for a packaged game. In order of effort:

1. **Paste text** into a large text box in the game. This needs no extra code and is the safest choice for the demo.
2. **Open a .txt file** using a small C++ function or a plugin from the Unreal Marketplace (Fab).
3. **Open a PDF.** Reading PDFs inside Unreal is hard. Some AI providers accept a PDF directly, so the game could send the file as-is and let the AI read it.

## Prepare questions before the run

[review-system.md](review-system.md) already proposes generating questions before the run starts. In Unreal this means one loading step after the upload ("Prepping your fridge…"). The AI returns the whole question pool, the game stores it, and lunchboxes open instantly with no waiting during play. It also means the demo still works on a slow venue Wi-Fi once the pool has loaded. As a backup, keep one pre-made question pool from the team's own reviewer saved in the project.

## Still open

- Which AI provider and model
- Which Unreal Engine 5 version the whole team installs (everyone must use the same one)
- Whether uploads are pasted text only, or files too
- How the team shares the project: Git with Git LFS for large files, or Unreal's built-in source control options
