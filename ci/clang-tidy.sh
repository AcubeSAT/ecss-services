#!/usr/bin/env bash

#
# Code style checks using clang-tidy
#
# Usage:
# $ ci/clang-tidy.sh <build-directory> [jobs]
#

set -eo pipefail

jobs=${2:-1}
if [[ -z "$1" || ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: $0 <build-directory> [jobs]"
    exit 1
fi

echo -e "\033[0;34mRunning clang-tidy...\033[0m"

# Keep each file's diagnostics together for the HTML report, including failures.
reports=$(mktemp -d)
trap 'rm -r "$reports"' EXIT
status=0
# shellcheck disable=SC2016 # xargs supplies the arguments to the inner shell.
find "$PWD/src" "$PWD/inc" -type f ! -path "*/Platform/*" \
    \( -name '*.cpp' -o -name '*.hpp' -o -name '*.c' -o -name '*.h' \) -print0 |
    xargs -0 -n 1 -P "$jobs" sh -c '
        clang-tidy -p "$1" --config-file=ci/.clang-tidy --use-color "$3" > "$(mktemp "$2/report.XXXXXX")"
    ' clang-tidy "$1" "$reports" || status=$?
cat "$reports"/* | tee clang-tidy-output.log
exit "$status"
