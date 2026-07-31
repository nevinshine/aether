#!/bin/bash
set -e
echo "Running Graphviz Test..."
AETHER_DUMP_GRAPH=deps.dot ./aether examples/aether-dyn > /dev/null
if grep -q 'examples/aether-dyn' deps.dot; then
    echo "PASS: Graph exported successfully."
else
    echo "FAIL: Graph is missing nodes."
    exit 1
fi
