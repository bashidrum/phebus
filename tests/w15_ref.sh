#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# tests/w15_ref/v102.fun8: a project as PHEBUS 1.0.2 saves it (its power-on sounds, 16-step patterns, a few steps, a send),
# made by 1.0.2's own code: builds tests/w15_test.c with -DW15_REF against the firmware of commit REF (default 1f2e1eb,
# 1.0.2), not the tree. tests/w15_test.c then loads it with the tree's code and checks it comes back unchanged.
#   sh tests/w15_ref.sh [REF]
set -e
cd "$(dirname "$0")/.."
REF=${1:-1f2e1eb}
D=$(mktemp -d)
git archive "$REF" firmware tests tools assets | tar -x -C "$D"
(cd "$D" && python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()" >/dev/null)
cp tests/w15_test.c "$D/tests/"
mkdir -p tests/w15_ref
cc -O1 -w -DW15_REF -I"$D/build/gen" -I"$D/firmware/src" -I"$D/firmware/hal" -I"$D/tests" -o "$D/w15_ref" "$D/tests/w15_test.c" \
    build/host/libplx.a -lstdc++ -lm
"$D/w15_ref" tests/w15_ref
rm -rf "$D"
