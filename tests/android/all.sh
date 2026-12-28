#!/usr/bin/env bash
# Runs every test in this folder on a connected Android device or emulator, all of them even if one fails.
# Usage: all.sh APK (a debug build; the installed app and its data are replaced, so not on a phone in use).
set -uo pipefail
here=$(dirname "$0")
failed=""
for test in update run life https; do
    echo "=== $test.sh"
    "$here/$test.sh" "$1" || failed+=" $test.sh"
done
if [ -n "$failed" ]; then echo "FAILED:$failed"; exit 1; fi
echo "All passed."
