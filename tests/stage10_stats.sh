#!/bin/bash
set -e
echo "Running Stats Test..."
OUTPUT=$(AETHER_STATS=1 ./aether examples/aether-dyn 2>&1)
if echo "$OUTPUT" | grep -q "Symbol Lookup Statistics"; then
    echo "PASS: Stats summary generated."
else
    echo "FAIL: Stats summary missing."
    exit 1
fi
