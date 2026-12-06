# Design history

## How the idea evolved

| Stage | What was discussed | Where it stands |
|---|---|---|
| Gamified review | A 2D web roguelike reads uploaded reviewers and uses AI to turn them into questions. The player wanted a funny theme. | Personal notes, browser play, and humor are central. 3D is the newer preference. |
| Midnight fridge | During a 2 a.m. study break, the fridge becomes a dungeon. A sandwich with a toothpick faces food enemies and Chef Leftovers. | Fridge humor and the toothpick carried forward. A final boss is optional. |
| Endless survival | The player pointed to Megabonk and Vampire Survivors as references for repeated runs with movement, swarms, XP, and build choices. | Endless survival replaced the original room-by-room campaign as the core structure. |
| Questions at upgrade time | An early version granted a base upgrade even on a miss and gave a correct-answer bonus, such as an extra projectile for one wave. | Superseded. The player chose to make a correct answer necessary to earn the selected upgrade. |
| Commit to one of three cards | Crumbs or a chest open three choices. Each carries its own question. Rarer upgrades offer stronger or more unusual effects and harder questions. | Current rule. A miss spends the opportunity and preserves the existing build. |
| Movement in 3D | A bounded arena could use jumps, elevated shelves, gelatin bounce pads, and egg cartons as platforms. | Preferred direction to test. Final perspective is open. |
| Build the sandwich | Start with two bread slices and a toothpick. Every earned upgrade becomes a filling. The player decides which sandwich emerges. | Latest character and progression direction. |
| Tech stack | Web options (Three.js, Godot, Unity web export) were compared. The team chose Unreal Engine with Blender instead. Unreal has no web export, so the platform moved from browser to a Windows desktop build. The team accepted keeping the AI key inside the build for the hackathon only. | Decided. See [Tech stack](tech-stack.md). |
| Borrowing from learning games | Popular learning games were reviewed for features to adapt: Duolingo, Anki, Kahoot!, Gimkit, Quizlet Learn, Prodigy, Khan Academy, DragonBox, and Brilliant. The player chose features from three of them: Kahoot! answer streaks and speed bonus as the **Hot Streak**, Gimkit's earn-and-spend shop as **Tips and the Deli Counter**, and Quizlet Learn's move from multiple choice to written answers as **topic stages with typed recall**. | Added as proposals in [gameplay](gameplay.md) and [review system](review-system.md). Numbers and the speed bonus are still open. |

## Ideas available for reuse

- **Chef Leftovers.** The boss once opened a container holding an earlier missed question. A correct answer cracked a frying-pan shield. A recurring wave encounter could reuse that joke.
- **Fridge Inspection.** The fridge light comes on during a question. A correct answer gets a *Fresh* stamp. A miss gets *“Back in the container.”*
- **Earlier upgrade sketches.** Spare Toothpick added a projectile, Triple Toothpick fired a volley, Butter Soles enabled a landing slide, Double-Decker gave a second jump, Pickle Boomerang returned to the player, and Club Sandwich fired toothpicks that became wall platforms. The movement and attack ideas can inspire fillings. Their names and effects are proposals.
- **Earlier theme pitches.** In *The Printer Is the Dungeon*, a printer eats the reviewer and the boss complains about low cyan on a black-and-white job. In *Goblin Study Group*, the player corrects overconfident goblins. In *Thesis Defense Against the Dark Arts*, a pigeon exam panel demands sources. Cramwich was the theme selected.
- **Learning-game features not chosen yet.** *Freshness* (from Duolingo's fading skills): topics go Fresh, then Stale, then Moldy when not reviewed, and stale topics show up more often. *Mastery on the layers* (from Khan Academy's mastery levels): a golden slice for a mastered topic, a wilted one for a shaky topic. *Easy / Had to think* rating (from Anki) after a correct answer to space out reviews. *Boss question* (from Prodigy): Chef Leftovers stays shielded until the player answers a question that combines two topics. *"Which line supports this?"* follow-up (from Brilliant) on Epic cards. Freshness and mastery on the layers fit with the topic stages and would be natural next additions.
- **Earlier pitch.** “Cramwich turns your reviewer into a roguelike where every question you miss comes back as leftovers.” This version emphasizes revisiting mistakes. The current pitch emphasizes building the sandwich.
