# Gameplay and fillings

## Starting a run

The player begins as two slices of bread wielding a toothpick. The goal is to survive for as long as possible and build a different sandwich each time. *Megabonk* and *Vampire Survivors* are the player's references for movement under pressure, swarms, and repeatable runs. Auto-attacking with the toothpick is the current working idea so the player can concentrate on positioning.

The setting is a bounded fridge arena. The preferred 3D direction gives jumping a purpose: bounce off gelatin, land on an egg carton, and cross to a milk carton with a lunchbox on top. Shelves can give the player a view of a reward and a risky route to reach it. Rolling meatballs, angry eggs, and packs of cocktail sausages fit the tone. The fridge takes studying very seriously.

## How to earn a filling

1. Defeat enemies and collect XP crumbs until the meter fills, or reach a chest. A lunchbox is the proposed chest design.
2. Reveal three filling cards. Each has a gameplay effect, a rarity, and its own question drawn from the uploaded notes. The proposed card face shows the topic and challenge type before the player commits.
3. Choose one filling. Pause the arena while the player answers its question. A new topic asks an A–D question. A topic the player already knows may ask them to type the answer instead (see [From picking to recalling](review-system.md#from-picking-to-recalling)).
4. **Correct:** add the filling to the sandwich, show its layer between the slices, and activate its effect for the run. Drop Tips into the tip jar and heat up the Hot Streak (both below).
5. **Incorrect:** grant no filling and close the opportunity. The player continues from the same spot with the build they had. They must earn enough crumbs again or find another chest to make another choice. A brief explanation can appear before combat resumes. The Hot Streak cools back to zero.
6. Let waves keep coming. Survival time and the recipe the player assembled give the next run two reasons to feel different.

## Rarity and difficulty

These are proposed ways to implement the chosen rarity rule. A common filling should still be a good pick when it solves the immediate problem.

| Rarity | What the reviewer question asks | Example of the task |
|---|---|---|
| Common | Recall one idea | Identify the rule that defines a stack |
| Uncommon | Follow one step | Predict the first item removed from a queue |
| Rare | Apply an idea in a new situation | Choose a structure for processing requests in arrival order |
| Epic | Trace or connect several steps | Work out what leaves a queue after two items move into it from a stack |

A crumb reward could guarantee a Common option. A lunchbox in a hard-to-reach spot could guarantee a Rare-or-better offer. In both cases, the player still has to earn the selected filling.

## Hot Streak (inspired by Kahoot!)

Kahoot! rewards players for answering correctly several times in a row and for answering quickly. Cramwich borrows both ideas. They reward knowing the material and add nothing for guessing.

**Streak.** Every correct upgrade answer in a row heats a toaster icon next to the crumb meter.

| Streak | What the player sees | Proposed effect |
|---|---|---|
| 1–2 correct | The bread's edges start to warm | None yet. This is the build-up. |
| 3 correct | **Toasted.** The bread turns golden-brown and gives off a little steam | Toothpick damage +25% |
| 5 correct | **Extra Crispy.** Crumbs spark when the toothpick hits | +25% damage, and defeated enemies drop extra crumbs |

A wrong answer cools the toaster back to zero, so a miss costs the filling *and* the streak. Leftover questions count toward the streak, which gives the player a reason to fix past mistakes.

**Quick answer bonus.** A correct answer given early in the answer window earns extra Tips. A slow correct answer still earns the filling and the normal Tips. Two rules keep this from rewarding guessing:

- The answer buttons unlock after a short reading delay, about 1.5 seconds, so nobody can click before reading.
- The speed bonus is paid only in Tips, never in fillings or rarity. Knowing the answer always matters more than answering fast.

The numbers above are starting points for playtesting.

## Tips and the Deli Counter (inspired by Gimkit)

In Gimkit, correct answers earn money that students spend on upgrades, including ones that increase how much each correct answer pays. Cramwich adds a second currency to do the same thing.

- **Crumbs** still come from enemies and still fill the meter that opens filling cards.
- **Tips** come *only* from correct answers. The base amount grows with rarity (proposed: Common 1, Uncommon 2, Rare 3, Epic 5), plus the quick answer bonus. Because only correct answers pay Tips, everything in the shop is bought with knowledge.

A **Deli Counter** opens on a shelf every few minutes, or after a set number of waves. A rat in a paper hat runs it. Players spend Tips there between waves.

| Item | What it does | Why it is safe for the learning rule |
|---|---|---|
| Reroll | Replaces the next set of three filling cards | You still have to answer the new card's question |
| Bigger Tip Jar | Correct answers pay +1 Tip for the rest of the run (Gimkit's "money per question" upgrade) | Pays off only if you keep answering correctly |
| Streak Saver | The next miss doesn't reset the Hot Streak. You still lose the filling. | Softens the streak penalty without giving away a filling |
| Fresh Bread | Restores some health | A survival item, unrelated to questions |
| Sharpened Toothpick | A small permanent attack boost for this run | A minor stat, so fillings remain the main way to grow |

**Rule that does not change:** the Deli Counter never sells fillings. Every layer on the sandwich still comes from a correct answer to that filling's question.

## Filling ideas to playtest

| Filling | What the player would see and do |
|---|---|
| Cheese | A slice stretches between the bread and absorbs the next hit. Useful immediately when surrounded. |
| Lettuce | Leaf edges stick out like wings. Jump from a high shelf and hold a glide to reach another platform. |
| Butter | A visible layer lets the sandwich slide forward on landing. The earlier working name was *Butter Soles*. |
| Pickle | A slice flies out and curves back like a boomerang. A missed topic could later return on this card. |

These are candidates. The player should be able to assemble an odd personal recipe. A good demo filling changes something a spectator can recognize on the next attack, jump, or collision.
