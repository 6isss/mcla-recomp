#!/usr/bin/env bash
set -euo pipefail
here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
g++ -std=c++20 -Wall -Wextra -Werror \
    "$here/host_tests/test_core.cpp" \
    "$here/app/src/main/cpp/mcla_android_core.cpp" \
    -o /tmp/mcla_android_core_test
/tmp/mcla_android_core_test
