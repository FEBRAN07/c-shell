#!/bin/sh
set -e

mkdir -p build

if [ "${DEBUG:-0}" = "1" ]; then
    cc -DDEBUG -g -o build/shell src/main.c
else
    cc -o build/shell src/main.c
fi

./build/shell
