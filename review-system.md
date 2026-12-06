# AI questions and Leftovers

## From reviewer to filling card

The student uploads their own notes. The AI uses that material to generate multiple-choice questions. Each of the three upgrade offers gets its own question at the filling's difficulty. A filling can test different subjects on different runs: cheese can ask about queues for a CS student and forces for a statics student.

A proposed approach is to prepare questions before the run so opening a lunchbox feels immediate. For each question, retain the topic, difficulty, four choices, correct choice, short explanation, and supporting passage. For questions that can be typed, also keep a list of accepted answers (see below). Offer a harder question only when the notes support the reasoning it requires. Short notes may support fewer distinct questions.

## From picking to recalling

Inspired by Quizlet Learn, which moves a student from multiple choice to written answers as they get better at a term. Picking the right answer from four is *recognition*. Typing it from memory is *recall*, which is harder and does more for learning. Cramwich tracks each topic from the uploaded notes through these stages:

| Stage | How the topic got there | How its next question is asked |
|---|---|---|
| New | Not seen yet | A–D |
| Familiar | Answered correctly once as A–D | **Type it.** A short answer, such as a term, name, value, or one-word result |
| Recalled | Answered correctly once by typing | Typed again, but only after other topics have come up first |
| Mastered | Typed correctly on two separate encounters (Quizlet also requires two correct written answers) | Comes back rarely, as an occasional check |

- **Rarity and stage are separate.** Rarity sets *how hard the thinking is* (recall, follow one step, apply, trace). Stage sets *how you answer* (pick or type). A Familiar topic on a Common card might ask: *"What data structure removes the most recently added item first?"* and the player types **stack**.
- **Not everything can be typed.** Some Rare or Epic questions need four choices to stay fair, such as picking between scenarios. Those stay A–D at every stage. The AI marks each question as typeable or not when it writes it.
- **Typing is forgiving about spelling, not about meaning.** Accept small typos, letter case, and listed synonyms (*LIFO stack* for *stack*). Never accept a different concept. If the match is unclear, show what the player typed next to the correct answer and let them mark it *"I meant that"*. This follows Quizlet's override for close answers.
- **A typed miss moves the topic back one stage.** It goes into Leftovers and returns as A–D, so the player rebuilds confidence before typing it again.
- **The pause is a little longer.** Typing takes more time than clicking. The arena is already paused during questions, so this costs nothing in combat. The 1.5-second reading delay from the Hot Streak applies here too.

On the sandwich, a filling earned with a typed answer could get a small visual mark, such as a toasted edge on that layer. Then a spectator can see which layers came from recall instead of recognition.

## A worked Epic question

Suppose the player's notes explain that a stack removes its most recently added item first, while a queue removes its earliest added item first. The player picks an Epic filling labeled **Stacks and queues · Trace a sequence**.

> A stack contains A, B, and C, with C on top and B directly beneath it. You pop two items and add each to an empty queue as you go. Which item leaves the queue first?
>
> A. A  
> B. B  
> C. C  
> D. The queue is empty

**Answer C.** The first pop puts C into the queue. The second puts B behind C. Removing the front item returns C.

On a correct answer, show the filling slipping between the bread and let the player try it immediately. On a miss, show the explanation and spend the opportunity. Keep the run and the fillings already earned.

## The Leftovers box

An optional review mechanic turns mistakes into food the fridge saves for later. A missed concept drops into a container marked *Leftovers*. After some other encounters, it can return as a differently worded question attached to a different filling. A correct answer earns the filling currently on offer. It also clears that leftover in this proposed version. A leftover always comes back as A–D, even if the player missed it while typing (see the stages above). A correct Leftovers answer keeps the Hot Streak going like any other correct answer.

For example, a statics reviewer might ask whether forces at different heights must be noncoplanar. Height alone is insufficient. The player must consider whether the lines of action lie in a common plane. Later, the game can ask about two parallel lines of action at different heights. They share a plane. This second question tests the same idea from a different angle.

## Keeping repeated runs worth playing

- Give unseen concepts room, delay another attempt at a missed concept, and bring back familiar ones occasionally. When a short reviewer has been covered, vary the application using material it actually supports.
- Consider keeping the Leftovers box across runs while starting each new sandwich with two bare slices. A possible end screen reads *Survived 8:42 · Reviewed 6 concepts · 2 mastered · Best streak 5 · 2 leftovers in the fridge*. It also lists each topic with its stage (New, Familiar, Recalled, Mastered), so the student can see what they now know from memory. A *Reheat & Retry* button queues the leftover topics for a fresh run. If topic stages carry across runs, a returning student starts typing answers right away for topics they already know.
- An early pacing idea was to ask the first question quickly, then allow roughly 60–90 seconds of active play between question encounters, with an optional *More review* setting. Under the current rule, tune crumb progression or chest placement to create breathing room. Every filling offered as an upgrade still requires its question.

The AI provider, accepted upload formats, question pool size, and how typed answers are matched are open decisions. Cross-run storage can use Unreal's local SaveGame (see [Tech stack](tech-stack.md)).
