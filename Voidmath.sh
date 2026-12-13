#!/bin/bash
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/Voidmath"
cd "$DIR" || exit 1
chmod +x ./Voidmath
./Voidmath > voidmath.log 2>&1
