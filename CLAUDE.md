# Rules for this repository

R8DRUM, a drum machine for the Zoom R8, built on Andrew Turley's [zoom-r8-hardware-and-firmware](https://github.com/aturley/zoom-r8-hardware-and-firmware). How to build, deploy and stay safe on the hardware is in the `r8-firmware` skill, the general principles behind the instrument's controls and features in the `groovebox-design` skill, and the decisions taken for R8DRUM in `cbuild/drum/DESIGN.md`. This file is about what goes into git.

## Language

Everything in the repository is English: code, comments, commit messages, plans, guides. Only the web page in `web/` also speaks Chinese: its Chinese option, and the Chinese version of the player's guide.

## Commits

- Subject: `Area: what changed`, at most 72 characters. The body says why, and what was tested where: on the computer, in the simulator, on an R8.
- One topic per commit, and the tests pass at every commit.
- Changes to what the original repository shares (`cbuild/forth`, `cbuild/synth`, the simulator, the writeup) get a commit of their own where possible, so that they can be offered to it.
- Files don't quote commit hashes. Name the milestone or the decision.
- Files and commit messages say what was decided and why, in terms of the instrument. Nothing personal goes in.

## Licence

MIT. Andrew Turley's copyright line stays. Third-party code keeps its licence file beside it. Nothing of Zoom's goes in: no firmware, nothing extracted from it, no image built from it.
