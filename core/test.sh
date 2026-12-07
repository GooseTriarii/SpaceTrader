#!/bin/sh
set -e
apt-get update -qq >/dev/null && apt-get install -y -qq g++ >/dev/null 2>&1
mkdir -p /tmp/o && cd /tmp/o
g++ -std=c++11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I/src /src/st_data.cpp /src/st_core.cpp /src/st_travel.cpp /src/test_core.cpp -o t 2>&1 | head -80
./t 2>&1 | cut -c1-900 | head -400
