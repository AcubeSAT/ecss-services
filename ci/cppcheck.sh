#!/usr/bin/env bash

#
# Static code analysis using cppcheck
#
# Usage:
# $ ci/cppcheck.sh [jobs]
#

set -e

echo -e "\u001b[34;1mStarting cppcheck...\u001b[0m"

cd "$(dirname "$0")/.."
build=${CPPCHECK_BUILD_DIR:-}
if [[ -z "$build" ]]; then
    build=$(mktemp -d)
    trap 'rm -r "$build"' EXIT
fi

status=0
cppcheck --enable=all --addon=misra --suppressions-list=ci/suppressions.txt --force --inline-suppr --error-exitcode=1 \
    -j "${1:-10}" --cppcheck-build-dir="$build" --std=c++17 --xml --xml-version=2 \
    -I ./inc ./src -i ./src/Platform/ -i ./inc/Platform/ 2>report.xml || status=$?

python3 ci/report_cppcheck.py < report.xml || cat report.xml >&2
exit "$status"
