#!/bin/sh
set -eu

if [ "$(uname -s)" != Linux ]; then
    echo "ERROR: Build and run this preload library inside Linux." >&2
    exit 1
fi

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUTPUT=${1:-/tmp/meminsight-tools}
mkdir -p "$OUTPUT"
OUTPUT=$(CDPATH= cd -- "$OUTPUT" && pwd)

cc -std=c11 -Wall -Wextra -Werror -shared -fPIC \
    "$SCRIPT_DIR/standalone.c" -o "$OUTPUT/libmeminsight_standalone.so"
echo "Built $OUTPUT/libmeminsight_standalone.so"
