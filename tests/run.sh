#!/bin/sh
# Host tests: the core under the sanitizers, the approved sound's fingerprint, the mutants, the page and the Help key
# drawn by the base's own painting helpers, the kept knob words, and the unit's code as its compiler makes it.
#   OPEN_FIELD=/path/to/open-field sh tests/run.sh      (run from the root of this repository; needs python3 and c++)
# This proves logic on a computer, never behaviour on an OP-1 Field.
set -e
: "${OPEN_FIELD:?set OPEN_FIELD to an open-field checkout}"
export OPEN_FIELD
python3 -B -m unittest discover -s src/tests 2>&1
