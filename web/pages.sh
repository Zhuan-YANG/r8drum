#!/bin/sh
# The local branch site: what GitHub Pages publishes. It holds the folder that web/dist.sh makes, under web/ (the only place where the
# repository may hold Chinese), and a workflow that publishes that folder whenever the branch is pushed. This makes a new commit on site,
# in a worktree of its own that it removes again; it pushes nothing. Build first: web/build.sh, with R8SYS=... for the Install page's patch.
#
# Once, on GitHub, before the first push of site: Settings > Pages > Source: GitHub Actions; Settings > Environments > github-pages >
# Deployment branches: add site (by default only the default branch may publish).
# Usage: web/pages.sh [--no-card]
set -e
cd "$(dirname "$0")"
./dist.sh "$@"
SITE=$(pwd)/out/site FROM=$(git rev-parse --abbrev-ref HEAD) T=$(mktemp -d)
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
git commit -q -m "Site: the web page as built on $(date +%Y-%m-%d) from branch $FROM" -m "Made by web/pages.sh. Nothing is pushed by it."
echo "site: $(git log -1 --format='%h %s') ($(git ls-files | wc -l | tr -d ' ') files)"
