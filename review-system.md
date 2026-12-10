# AI questions and Leftovers

## From reviewer to filling card

The student uploads their own notes (PDF, Word, PowerPoint, .txt or .md). Google's Gemini turns them into questions in three passes, using the player's own free key: it reads the notes and maps the topics, each with a quote copied from them; it writes 40 questions; and a separate call checks every answer against the notes and drops the ones that fail. The questions are made before the run, so picking a card feels immediate. A filling can test different subjects on different runs: cheese can ask about queues for a CS student and forces for a statics student.

Each question keeps its topic, format, correct answer, short explanation and the passage from the notes that supports it. Typed questions also keep a list of accepted answers. Short notes may support fewer distinct questions.

## Rarity sets how you answer

Inspired by Quizlet Learn, which moves a student from multiple choice to written answers as they get better at a term. Picking the right answer from a few is *recognition*. Typing it from memory is *recall*, which is harder and does more for learning. In Cramwich the card's rarity sets where on that ladder its question sits, so a rarer card asks for more:

| Rarity | Format | What the player does |
|---|---|---|
| Common | True or false | Judges one statement |
| Uncommon | Multiple choice | Picks one of A–D |
| Rare | Matching | Links four terms to their meanings |
| Epic | Enumeration | Ticks every box that answers the question; the number to pick is shown |
| Legendary | Identification | Types the answer, with no choices and no hints |

This replaces the earlier plan of tracking each topic through stages (New, Familiar, Recalled, Mastered) to decide when to switch from picking to typing. Rarity is already what the player reads as "how good is this card", so tying the format to it keeps one rule instead of two.

- **Typing is forgiving about spelling, not about meaning.** Letter case, accents, punctuation and the listed alternatives (*LIFO stack* for *stack*) all pass. One typo passes in a word of 5 or more letters, two from 10, but the first letter must match, so *structured* never passes for *unstructured*. A different concept never passes. When the typed answer differs from the stored one, the game shows the stored answer.
- **A miss spends the card.** The player sees the explanation and the passage it came from, and keeps the run and the fillings already earned.
- **The arena is paused** while a question is open, so a longer question costs nothing in combat.

On the sandwich, a filling earned with a typed answer could get a small visual mark, such as a toasted edge on that layer. Then a spectator can see which layers came from recall instead of recognition.

## A worked Epic question

Suppose the player's notes explain that a stack removes its most recently added item first, while a queue removes its earliest added item first and adds new items at the back. The player picks an Epic filling, so the question is an enumeration:

> Which of these describe a queue? **Pick 3.**
>
> ☐ Removes the earliest added item first  
> ☐ Removes the most recently added item first  
> ☐ Adds new items at the back  
> ☐ Only the top item can be removed  
> ☐ First in, first out  
> ☐ Last in, first out  

**Answer:** the first, third and fifth. A counter shows how many boxes are ticked against how many to pick, and CHECK marks each wrong pick and each missed box. On a correct answer, show the filling slipping between the bread and let the player try it immediately.

## The Leftovers box

Not built yet. An optional review mechanic turns mistakes into food the fridge saves for later. A missed concept drops into a container marked *Leftovers*. After some other encounters, it can return as a differently worded question attached to a different filling. A correct answer earns the filling currently on offer. It also clears that leftover in this proposed version. A leftover comes back in the format of whichever card it is attached to. A correct Leftovers answer keeps the Hot Streak going like any other correct answer.

For example, a statics reviewer might ask whether forces at different heights must be noncoplanar. Height alone is insufficient. The player must consider whether the lines of action lie in a common plane. Later, the game can ask about two parallel lines of action at different heights. They share a plane. This second question tests the same idea from a different angle.

## Keeping repeated runs worth playing

- Give unseen concepts room, delay another attempt at a missed concept, and bring back familiar ones occasionally. When a short reviewer has been covered, vary the application using material it actually supports.
- Consider keeping the Leftovers box across runs while starting each new sandwich with two bare slices. A possible end screen reads *Survived 8:42 · Reviewed 6 concepts · 2 mastered · Best streak 5 · 2 leftovers in the fridge*. It also lists each topic with how often it was answered right and in which formats, so the student can see what they now know from memory. A *Reheat & Retry* button queues the leftover topics for a fresh run.
- An early pacing idea was to ask the first question quickly, then allow roughly 60–90 seconds of active play between question encounters, with an optional *More review* setting. Under the current rule, tune crumb progression or chest placement to create breathing room. Every filling offered as an upgrade still requires its question.

As built: Gemini (`gemini-3.8-flash`, on each player's free key) makes the questions; uploads can be PDF, Word, PowerPoint, .txt or .md; each upload makes 40 questions (fewer after the check); questions are drawn least-asked first, holding back the last three topics; typed answers are matched as described above. Cross-run storage can use Unreal's local SaveGame (see [Tech stack](tech-stack.md)).
