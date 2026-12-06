#!/bin/sh
# The local branch site: what GitHub Pages publishes. It holds the folder that web/dist.sh makes, under web/ (the only place where the
# repository may hold Chinese), and a workflow that publishes that folder whenever the branch is pushed. This makes a new commit on site,
# in a worktree of its own that it removes again; it pushes nothing. Build first: web/build.sh, with R8SYS=... for the Install page's patch.
#
# A release is what was tried on an R8. So the site is made only from a commit with nothing changed beside it, and only when what its
# Install page offers has exactly the SHA-256 sums given here: those that web/sums.sh printed, and the Install page showed, for the build
# that was tried. One for each file that goes out (DRUM.BIN, APP.BIN and launcher.json, unless --no-card leaves them out) and one for
# FACTORY. The sums go into the site's commit.
#
# Once, on GitHub, before the first push of site: Settings > Pages > Source: GitHub Actions; Settings > Environments > github-pages >
# Deployment branches: add site (by default only the default branch may publish).
# Usage: web/pages.sh [--no-card] DRUM.BIN=<sha256> APP.BIN=<sha256> launcher.json=<sha256> FACTORY=<sha256>
set -e
cd "$(dirname "$0")"
CARD= WANT=
for a; do case $a in --no-card) CARD=$a ;; *=*) WANT="$WANT$a
" ;; *) echo "usage: web/pages.sh [--no-card] DRUM.BIN=<sha256> APP.BIN=<sha256> launcher.json=<sha256> FACTORY=<sha256>" >&2; exit 2 ;; esac; done
if [ -n "$(git status --porcelain)" ]; then git status --short >&2; echo "pages: not made: the site comes from a commit, and these differ from it" >&2; exit 1; fi
./dist.sh $CARD
HAVE=$(./sums.sh out/site) BAD=
echo "the site offers:"
for l in $HAVE; do n=${l%%=*}; w=$(printf '%s' "$WANT" | awk -F= -v n="$n" '$1 == n { print $2 }')
  if [ "$l" = "$n=$w" ]; then echo "  same as given  $l"; else echo "  NOT AS GIVEN   $l${w:+   (given: $w)}"; BAD=1; fi; done
for l in $WANT; do n=${l%%=*}; [ -n "$(echo "$HAVE" | awk -F= -v n="$n" '$1 == n')" ] || { echo "  NOT IN THE SITE $l"; BAD=1; }; done
if [ -n "$BAD" ]; then echo "pages: not made: the site must offer exactly what was tried on an R8 (web/sums.sh prints what it offers now)" >&2; exit 1; fi
SITE=$(pwd)/out/site FROM=$(git rev-parse --abbrev-ref HEAD) SRC=$(git rev-parse --short HEAD) T=$(mktemp -d)
W=$T/site
if git show-ref --verify --quiet refs/heads/site; then git worktree add -q "$W" site; else git worktree add -q --orphan -b site "$W"; fi
trap 'git worktree remove --force "$W"; rmdir "$T"' EXIT
rm -rf "$W/web" "$W/.github"; mkdir -p "$W/web" "$W/.github/workflows"
cp -R "$SITE"/. "$W/web/"
cat > "$W/.github/workflows/pages.yml" <<'EOF'
# Publishes web/ of this branch on GitHub Pages. Made by web/pages.sh on branch web, like the rest of this branch.
name: pages
on:
  push:
    branches: [site]
  workflow_dispatch:
permissions:
  contents: read
  pages: write
  id-token: write
concurrency:
  group: pages
  cancel-in-progress: false
jobs:
  publish:
    runs-on: ubuntu-latest
    environment:
      name: github-pages
      url: ${{ steps.deployment.outputs.page_url }}
    steps:
      - uses: actions/checkout@v4
      - uses: actions/configure-pages@v5
      - uses: actions/upload-pages-artifact@v3
        with:
          path: web
      - id: deployment
        uses: actions/deploy-pages@v4
EOF
cat > "$W/README.md" <<'EOF'
# R8DRUM in a browser, as published

This branch is what GitHub Pages serves: `web/` is the folder that `web/dist.sh` makes from branch `web`, and
`.github/workflows/pages.yml` publishes it whenever the branch is pushed. It is made by `web/pages.sh`; nothing here is edited by hand.
The sources, how to build them and what the page does are on branch `web`. `web/LICENSES.txt` has the licences of everything in it.
EOF
cd "$W"
git add -- web .github README.md
if git diff --cached --quiet; then echo "site: nothing has changed"; exit 0; fi
git commit -q -m "Site: the web page as built on $(date +%Y-%m-%d) from branch $FROM" -m "Made by web/pages.sh from $SRC. Nothing is pushed by it." -m "What its Install page offers, as tried on an R8 (SHA-256):
$HAVE"
echo "site: $(git log -1 --format='%h %s') ($(git ls-files | wc -l | tr -d ' ') files)"
