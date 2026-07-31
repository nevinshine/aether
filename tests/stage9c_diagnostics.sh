#!/bin/bash
source ./common.sh

echo "[Test] Stage 9C: Diagnostics"

# Run a simple test with AETHER_DEBUG=all
AETHER_DEBUG=all ../aether ../tools/aether-readelf 2> debug_output.txt > /dev/null

if grep -q "AETHER_LOAD" debug_output.txt && \
   grep -q "AETHER_RELOC" debug_output.txt && \
   grep -q "\[000000\]" debug_output.txt; then
    echo "  -> PASS"
    rm debug_output.txt
    exit 0
else
    echo "FAIL: Expected debug output not found"
    cat debug_output.txt
    rm debug_output.txt
    exit 1
fi
