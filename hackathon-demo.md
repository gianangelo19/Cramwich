# Hackathon demo

## Proposed playable slice

One compact fridge arena, two starting bread slices, one auto-firing toothpick, a crumb meter, one reachable lunchbox, and three visible filling choices can demonstrate the loop. Pick one shelf route where jumping matters. Use one short uploaded reviewer whose answers the team can check in advance. The demo runs as a Windows build of the Unreal project on the team's own laptop. A second enemy wave makes it clear that the run continues after an upgrade or a miss.

The learning-game features each fit in with little extra building: a toaster icon for the Hot Streak, a Tips counter, one Deli Counter visit with two or three items, and one typed question on a topic the demo has already covered. Script the demo order so a typed question is guaranteed to appear.

The earlier three-room boss encounter can live on as a set piece. Endless survival stays the intended game. A short presentation can end while the run is still going.

## A run to show the judges

| Moment | What the judges see |
|---|---|
| Upload | Show two or three lines from the team's reviewer. Later, the audience can recognize the concept on the card. |
| First encounter | Two bread slices dodge food enemies and fire a toothpick. Collect crumbs or jump onto the egg carton to reach a lunchbox. |
| Make the bet | Read the effect, rarity, and topic on three cards. Choose the filling that would help with the shelf ahead. Answer quickly and correctly. Tips land in the jar and the toaster starts warming. |
| Demonstrate a miss | Pick a wrong answer deliberately. Show the explanation, close the lunchbox, cool the toaster to zero, and keep moving with the same sandwich. |
| Earn the next chance | Reach another upgrade. If Leftovers is included, ask a fresh question about the missed concept. Answer correctly and reveal the new layer. |
| Type it | The topic from the first correct answer comes back. This time the player **types** the answer instead of picking it. Point out to the judges that the game moved from recognizing to recalling. |
| Get toasted | A third correct answer in a row toasts the bread golden-brown, and the toothpick visibly hits harder. |
| Deli Counter | Spend Tips on a Reroll or a Bigger Tip Jar. Make it clear that the shop sells no fillings. |
| Show the payoff | Use the new effect on camera. A lettuce glide to the next shelf makes the change readable even from the back of the room. If time allows, end on the topic-stage screen. |

**Pitch line:** “You start as two slices of bread with a toothpick. How well you know your notes determines what kind of sandwich you survive as.”

**If a judge asks how it helps people learn:** “Every upgrade is a retrieval check from your own notes. Topics you know move from multiple choice to typing the answer from memory. Streaks and Tips reward getting things right, never guessing, and mistakes come back as Leftovers until you fix them.”

## Decisions for the next design session

1. Which 3D camera makes the toothpick, the layers, and the next landing spot easiest to read on a laptop screen?
2. Which three fillings should appear in the first lunchbox? What would make someone deliberately choose the Common one?
3. How often should a student face a question, and how quickly can they earn a new chance after a miss?
4. Can repeat fillings stack indefinitely? How should a tall sandwich look and move late in an endless run?
5. Which AI model will the team use for the demo, and will uploads be pasted text or files ([Tech stack](tech-stack.md#uploading-notes))? How will the game handle notes too short for three distinct difficulty-appropriate questions?
6. Is persistent Leftovers tracking part of the demo or a later feature?
7. Should the Kahoot!-style quick answer bonus stay? It adds excitement, but even with the reading delay it can push players to rush. One option is to show the streak only and leave out the speed bonus.
8. How are typed answers checked? Simple fuzzy matching against an accepted-answer list the AI writes ahead of time, or an AI call when the answer is entered? The first is faster and safer for a live demo.
9. How often does the Deli Counter open, and what do items cost in Tips? Does it pause the waves or stand on a shelf the player has to reach?

The scope above is a proposal for discussion. Development has not started.
