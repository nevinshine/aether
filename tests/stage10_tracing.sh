#!/bin/bash
set -e
echo "Running Tracing Test..."
AETHER_TRACE=trace.json ./aether examples/aether-dyn > /dev/null
if grep -q '"name": "Executable Load"' trace.json; then
    echo "PASS: Valid trace generated."
else
    echo "FAIL: Trace is invalid or missing events."
    exit 1
fi
