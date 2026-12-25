#!/bin/sh
# Compiles one program that uses Stage.h: build.sh SOURCE.cpp PROGRAM [more flags]. The flags let gcc work on 16 points at once.
here=$(cd "$(dirname "$0")" && pwd)
# With its whole path the program finds the repository from everywhere.
source=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
program=$2
shift 2
exec g++ -std=c++20 -O3 -march=native -mprefer-vector-width=512 -fno-math-errno -fno-trapping-math -Wall -Wextra -Wshadow \
	-I "$here/../../Source/Peak/Core" -I "$here" "$source" -o "$program" -pthread "$@"
