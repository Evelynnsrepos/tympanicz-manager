#!/usr/bin/env bash
# Enforces AGENTS.md rules: source files (C++, QML, JS, Java, Python, ...) <= 660 lines (600 +10%) and a header comment on line 1,
# plus the UI laws that a grep can check (docs/ui/LAWS.md) and the version in the package manifests.
set -euo pipefail
cd "$(dirname "$0")/.."
fail=0
while IFS= read -r f; do
  lines=$(wc -l < "$f")
  if [ "$lines" -gt 660 ]; then echo "TOO LONG ($lines lines): $f"; fail=1
  elif [ "$lines" -gt 600 ]; then echo "warning, split soon ($lines lines): $f"; fi
  first=$(head -n 1 "$f")
  case "$first" in
    //*|\#*|/\**) ;;
    *) echo "MISSING HEADER: $f"; fail=1 ;;
  esac
done < <(git ls-files -co --exclude-standard -- '*.cpp' '*.h' '*.qml' '*.js' '*.java' '*.sh' 'CMakeLists.txt' '*.cmake' '*.yml' '*.py' 'Dockerfile' | grep -v '^\.github/')
# Law M1: every QML duration goes through Theme.ms() / Motion (no bare numbers).
if grep -rnE "duration: *[0-9]" qml; then echo "BARE DURATION in QML (use Motion.durShort/durMedium/durLong or Motion.ms())"; fail=1; fi
# Law V4: only themed T* controls in pages and shells; stock controls live in qml/components/.
if grep -rnE "(^|[^A-Za-z])(ComboBox|CheckBox|Slider|Switch) *\{" qml --include=*.qml | grep -v "^qml/components/"; then
  echo "STOCK CONTROL outside qml/components (use TComboBox, TCheckBox, Level, TSwitch)"; fail=1
fi
# The Homebrew cask and Scoop manifest carry the app version: they must match CMakeLists.txt.
version=$(sed -n 's/^project(tympanicz VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
# A manifest pinned to an older release (its download is missing in the newest one) keeps that release's version.
for f in Casks/tympanicz.rb bucket/tympanicz.json; do
  pinned=$(sed -n 's|.*releases/download/v\([0-9.]*\)/.*|\1|p' "$f")
  if [ -n "$pinned" ] && grep -qE "version\"?:? \"$pinned\"" "$f"; then echo "warning, stays on $pinned: $f"; continue; fi
  if ! grep -qE "version\"?:? \"$version\"" "$f"; then echo "VERSION is not $version: $f"; fail=1; fi
done
exit $fail
