#!/bin/sh
# Builds and runs the core tests with address and undefined-behaviour sanitizers.
set -e
cd "$(dirname "$0")/.."
g++ -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Iinclude tests/test_core.cpp -o /tmp/bc_test_san
/tmp/bc_test_san
g++ -std=c++17 -Wall -Wextra tests/test_updater_link.cpp -o /tmp/bc_test_link
/tmp/bc_test_link
