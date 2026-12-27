#!/usr/bin/env bash

#
# Static analysis with a summary of the passed and failed checks
#
# Usage:
# $ ci/check.sh <build-directory>
#

jobs=$(getconf _NPROCESSORS_ONLN)
status=0
summary="\n\033[0;34mCheck summary\033[0m"

check() {
    local name=$1 report=$2
    shift 2
    if "$@"; then
        summary+="\n\033[0;32mPassed\033[0m $name"
    else
        summary+="\n\033[0;31mFailed\033[0m $name, see $report"
        status=1
    fi
}

check cppcheck report.xml ci/cppcheck.sh "$jobs"
check clang-tidy clang-tidy-output.log ci/clang-tidy.sh "$1" "$jobs"

echo -e "$summary"
exit "$status"
