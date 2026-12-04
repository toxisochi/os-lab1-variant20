#!/bin/sh
set -e
cd "$(dirname "$0")"

g++ -Wall -Wextra -fPIC -shared library1.cpp -o libimpl1.so
g++ -Wall -Wextra -fPIC -shared library2.cpp -o libimpl2.so
g++ -Wall -Wextra program1.cpp -L. -limpl1 -Wl,-rpath,'$ORIGIN' -o program1
g++ -Wall -Wextra program1.cpp -L. -limpl2 -Wl,-rpath,'$ORIGIN' -o program1_alt
g++ -Wall -Wextra program2.cpp -o program2 -ldl
