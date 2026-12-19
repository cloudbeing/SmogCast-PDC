#!/usr/bin/env bash
# Build the Phase 1 PDFs. Needs python3, pandoc and LibreOffice.
#   bash docs/build_pdfs.sh        (from anywhere)
# docs/src/0*.md      -> repository root (deliverables)
# docs/src/Viva*.md   -> docs/
# Contribution_Log.md -> Contribution_Log.pdf (repository root)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; root="$(dirname "$here")"
mkdir -p "$here/build"
build() {  # $1 = markdown file, $2 = output folder
  local base; base="$(basename "${1%.md}")"
  python3 "$here/prep_md.py" "$1" "$here/build/$base.md"
  (cd "$here/src" && pandoc "$here/build/$base.md" --columns=60 -o "$here/build/$base.docx" --resource-path=.:..)
  soffice --headless --convert-to pdf --outdir "$2" "$here/build/$base.docx" >/dev/null 2>&1
  echo "built $2/$base.pdf"
}
for f in "$here"/src/0*.md; do build "$f" "$root"; done
for f in "$here"/src/Viva*.md; do build "$f" "$here"; done
build "$root/Contribution_Log.md" "$root"
