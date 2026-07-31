#!/bin/bash

# Configuration
AETHER_BIN="../aether"
CFLAGS="-Wall -Wextra -g -I../include"

build_executable() {
    local src=$1
    local out=$2
    local extra_flags=$3
    gcc $CFLAGS -nostdlib -pie -fPIE -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all $extra_flags -o $out $src
}

build_shared() {
    local src=$1
    local out=$2
    local extra_flags=$3
    gcc $CFLAGS -nostdlib -shared -fPIC -Wl,-soname,$(basename $out) -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all $extra_flags -o $out $src
}

run_aether() {
    local target=$1
    $AETHER_BIN $target > .test_stdout 2> .test_stderr
    return $?
}

expect_exit() {
    local expected=$1
    local actual=$2
    if [ "$expected" -ne "$actual" ]; then
        echo "FAIL: Expected exit code $expected, got $actual"
        cat .test_stdout
        cat .test_stderr
        exit 1
    fi
}
