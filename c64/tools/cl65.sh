#!/bin/sh
# cl65.sh - cl65 that fails on a linker (ld65) or assembler (ca65)
# warning, which the build would otherwise pass by: e.g. '"jmp (abs)"
# across page border' is a crash on the 6502 (its JMP ($xxFF) bug).
# cc65's own warnings pass as before.  Usage: as cl65.
out=$(cl65 "$@" 2>&1)
st=$?
[ -n "$out" ] && printf '%s\n' "$out"
[ $st -ne 0 ] && exit $st
if printf '%s\n' "$out" | grep -E "^ld65: Warning|\.s\([0-9]+\): Warning" >/dev/null; then
    echo "cl65.sh: assembler or linker warning: failing the build" >&2
    rm -f "$(printf '%s\n' "$@" | sed -n '/^-o$/{n;p}')"
    exit 1
fi
