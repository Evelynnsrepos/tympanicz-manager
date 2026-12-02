#!/usr/bin/env bash
# Enforces AGENTS.md rules: source files (C++, QML, JS, Python, ...) <= 660 lines (600 +10%) and a header comment on line 1.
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
done < <(git ls-files -co --exclude-standard -- '*.cpp' '*.h' '*.qml' '*.js' '*.sh' 'CMakeLists.txt' '*.cmake' '*.yml' '*.py' 'Dockerfile' | grep -v '^\.github/')
exit $fail
