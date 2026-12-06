---
name: groovebox-design
description: Design decisions for grooveboxes, drum machines, samplers and sequencers - what each key, fader, knob, wheel, pad, light and screen does, which features belong in and which don't, in what order to build them, and how it feels to perform on. Use it whenever somebody reacts to or changes how such an instrument is played, even in one short remark ("this is awkward", "can delay time go on the wheel?", "is that key free?", "add euclid too"), in any language, and before writing or changing any interface, page, gesture, pattern, mute, song, lock, effect, sampling or saving behaviour of R8DRUM (cbuild/drum) or a similar instrument, its SPEC.md, its player's guide or its LCD screens. Also for reviewing such a spec, planning its milestones and designing one from nothing. Building, deploying and hardware safety on the R8 belong to the r8-firmware skill.
---

# Designing a groovebox

A groovebox is judged with the hands, while music is running, by somebody who cannot stop to think. No machine does everything: each good one leaves out things that others have. So most of this work is choosing, and the most useful thing you can give is **one recommendation with its reason and its cost**, soon enough to be tried.

Read first, if the instrument has them:

- **Its design record**, `DESIGN.md` beside its spec (R8DRUM's is `cbuild/drum/DESIGN.md`): its controls as a budget, its design goals, what was decided and why.
- **Its spec and its interface code**, before claiming that a key is free or a function is missing.

When you say how another machine does something, name the manual and the page you read it on; if you have not read it, look it up or say that you don't know. Invented facts about other machines are the easiest mistake here and the hardest for the reader to notice.

## A remark or an idea during development

The most frequent case. Keep it short: the player wants to go on playing.

1. **Find the job behind the words.** People name a solution ("put it on FUNC + fader") or a feeling ("too much"). What were they trying to do with the music at that moment? If they have built a workaround, that *is* the job.
2. **Is it there already?** "How do I…" about something that exists is a question of finding it: a light, a word on the screen, the guide. Don't add a second way.
3. **Check the gesture** on the real panel: is it free in the code; can two hands do it while the other thing they need is held; does the key matrix survive it; what does a slip do; what happens on *release*.
4. **Look at two or three machines** that solved the same job, preferably with controls like these.
5. **Recommend one thing:** what to press, what it replaces or costs, how to hear that it works. Mention an alternative only if a reasonable player might prefer it, and say which way you lean.
6. **After they agree**, change the spec, the player's guide and the code in one go, and log the decision (below). Don't log an idea as a decision.

If what they propose is better than what you would have said, say so and do it. If it collides with something, name the collision first, then the nearest thing that doesn't.

## Is it in, and when

Answer five questions, shortly, before any yes:

| | |
| --- | --- |
| Is it what this machine is *for*? | Compare with the one paragraph that says what it is |
| How often would it be used *while performing*? | Every minute, once a set, or once a month in setup |
| Can it be done with what is there, and what could only the new thing do? | A lock, a copied pattern, polymetre. Emulation that is merely tedious in setup is fine. Something it cannot reach (a whole track in triplets) counts for the feature |
| What does it take away? | Controls, processor, memory, testing, and one more thing to remember |
| Does waiting cost something? | File formats and data structures are hard to change later, pages and gestures easy |

Then one of three answers: **now**; **later, but reserve its place in the data now**; **no, and what would change that**. For a list of wishes, rank it and draw the line. "All of them" is not an answer even when each is reasonable, because together they push out the next playable build. If the order has already been decided, the list has to argue against that order, not ignore it.

When you ask somebody to choose, put one feature into each option. Two in one ("speed per track + retrig") gives an answer about neither.

## Reviewing a spec before it is built

Reading for completeness finds little. Play it on paper instead, key by key, and write down where you get stuck:

- From an empty pattern to eight bars with a fill, on the panel as it is.
- Into a break and out of it, on the beat, with both hands.
- Choose another sound for one step. Make one hat late. Make a roll. Change the same thing on all tracks.
- Play in a part a little sloppily, then tidy it up.
- Touch every key that sits beside a frequently used one by accident, in front of people.
- Ruin a pattern for fun and get it back. Pull the plug.
- Come back after a month without the guide. Play it for the first time with soft hands, then with hard ones.
- Listen at every output: line out, headphones, with the monitor knob at both ends. Is each sound, effect and click where the player expects it?

Then go through the parameters one by one, which the scenarios don't do: is it a quantity or a choice, and is it on that kind of control; is it half of another one (coarse and fine, a level in two places); what does brushing its neighbour do?

Hold the result against the principles below. Report about ten findings, worst first, each with the moment it hurts, the fix and what the fix costs. Put smaller ones into one table. Say what you would *not* add, and which findings change the data format, because those cannot wait.

## Principles

Each came from something that happened; the numbers in brackets are the decisions in R8DRUM's design record where it did. They are reasons to weigh, not laws; when one doesn't fit, say why.

1. **Make it playable early.** A list of features made before playing is a guess. Two of the things left out of R8DRUM's first scope were back as soon as it could be played [D3, D4, D9]. Put the first playable build before completeness.
2. **Match the control to the kind of value.** Something continuous goes on a fader or knob. Choices go on something with detents or on keys, so that one click is one choice: a list of samples on a control with end stops is a lottery [D8]. Two controls for one musical thing (coarse and fine) become one.
3. **One hold, one meaning.** Holding a thing and moving any control changes that thing only. The same three keys copy, clear and paste everything [D5, D48]. A new function should fall out of a rule the player knows; if it needs its own rule, look again.
4. **Two hands, and one of them is holding something.** Work out which fingers are left. On cheap key matrices also compute ghost keys [D5]. Think about the release: fingers don't let go at the same moment [D12].
5. **Guard what the audience would hear.** Changing the pattern or stopping needs a second key or waits for the bar [D15]. Where a question would ruin a performance gesture, make it reversible instead of asking.
6. **If it invites breaking, it must be easy to restore,** by the player alone, quickly, without a computer [D14]. "My work is safe" and "I can go back to where it was good" are two needs; serve both [D20, D21]. An edit that destroys data while tidying it (quantize) should work on playback, or come with a way back.
7. **A workaround is the strongest request there is.** Somebody wanted it enough to fight the machine for it [D9].
8. **Every addition displaces something.** Say what. Taking out a duplicate is worth as much as adding a feature, since it frees a gesture [D13].
9. **A feature includes how to hear it and how to perform it.** Give it an audible default or a place in the demo, and a sentence in the guide that begins with the music, not with the parameter [D11, D17]. "I can't hear it" may mean the range, the demo, the missing overview or a real bug: check all four.
10. **No hidden state.** Whatever can make the machine silent or a control do something else shows as a light or a word without opening a page. Absolute controls show where they really stand.
11. **Good before many.** One delay that sits in the beat beats five types. Few choices, each of them good, make a machine quick to play.
12. **Chance is a layer over the pattern, not an edit of it.** One control to turn while playing, and at zero the beat is back exactly as it was, so nobody has to dare. Some tracks must be able to stay out of it. A result gets into the pattern only when the player takes it [D26].

## Designing one from nothing

1. **One paragraph**: who plays it, where, what it is better at than a computer, what it is deliberately not.
2. **The panel as a budget**: every control with its kind, count, resolution, lights, and its limits, *measured* if the hardware exists. Pads and keys never behave as assumed [D5, D6].
3. **Five to seven gesture rules**, before any page. Walk the review scenarios with only these.
4. **Pages**, filled from the rules. If a page needs an exception, a rule is wrong.
5. **The data model**, larger than version 1: what a step, a track and a pattern can hold, with a version number in the file.
6. **Milestones**, each ending in something to play, the first as soon as a beat comes out. Saving comes before the first evening somebody would regret losing.
7. **A design record**, `DESIGN.md` beside the spec, started with the paragraph, the budget and the rules.

## Keeping the design record

**When a decision is made**, or something built has been played and judged, add or update a line in the decision table of the instrument's design record. The record lives with the instrument, in its own folder, not in this skill. A line gives the date, the design problem, the decision, the reason and what was rejected, and the status. Write it in terms of the instrument. A choice may be the reason for a design ("chosen over X, because Y"), but the record holds nothing personal: not who said it, not their words, taste or feelings, not how or when the work was done. Change the status when it has been played. Remove from "Open" what is settled. A wish that was turned down goes into "not done" with what would change the answer.

**Principles** change only when whoever owns the design agrees, each change with its evidence. A single case stays in the instrument's record. It becomes a principle with a second case, support from other machines or from players' experience, or a decision that it holds generally. A principle that turned out wrong is rewritten or removed, not given an exception.
