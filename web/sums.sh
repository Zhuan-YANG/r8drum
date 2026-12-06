#!/bin/sh
# The SHA-256 sums that name what the Install page puts on an R8's card: one for each program it offers (DRUM.BIN, APP.BIN, the launcher's
# patch) and one for FACTORY as a whole. The build is reproducible, so these say which build a card holds: note them when a build is
# tried on an R8, and web/pages.sh makes the site only with exactly these.
#
# FACTORY's sum is that of the lines `shasum -a 256` prints for the project and each of its samples, by their place on the card, sorted.
# Given a card, the same lines are made from the files on it (Finder's ._ files left out); the R8 rewrites FACTORY.R8D when it is saved.
#
# Usage: web/sums.sh [folder]   where the page's files are: web/ (default, what web/serve.py serves), web/out/site (what web/dist.sh
#                               made), or a card's root
set -e
R=${1:-$(dirname "$0")}
sum() { shasum -a 256 | cut -c1-64; }
lines() { LC_ALL=C sort | while IFS= read -r p; do echo "$(bytes "$p" | sum)  $p"; done; }
if [ -d "$R/R8DRUM" ]; then                     # a card
  bytes() { cat "$R/$1"; }
  for f in R8APPS/DRUM.BIN APP.BIN; do [ -f "$R/$f" ] && echo "$(basename $f)=$(bytes "$f" | sum)"; done
  [ -f "$R/R8DRUM/PROJECTS/FACTORY.R8D" ] && echo "FACTORY=$({ echo R8DRUM/PROJECTS/FACTORY.R8D; (cd "$R" && find R8DRUM/SAMPLES/FACTORY -type f ! -name '._*'); } | lines | sum)"
else
  bytes() { if [ "$1" = R8DRUM/PROJECTS/FACTORY.R8D ]; then gunzip -c "$R/out/factory/FACTORY.R8D.gz"; else cat "$R/out/factory/card/$1"; fi; }
  for f in DRUM.BIN APP.BIN launcher.json; do [ -f "$R/out/files/$f" ] && echo "$f=$(sum < "$R/out/files/$f")"; done
  [ -f "$R/out/factory/card.txt" ] && echo "FACTORY=$({ echo R8DRUM/PROJECTS/FACTORY.R8D; cat "$R/out/factory/card.txt"; } | lines | sum)"
fi
true
