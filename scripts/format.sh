#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Abdellah Nsila

# Formats our C++ code with clang-format. Third-party code is never touched.
#
#   scripts/format.sh            rewrite the files
#   scripts/format.sh --check    only report files that are not formatted
set -euo pipefail
cd "$(dirname "$0")/.."

mapfile -t files < <(git ls-files --cached --others --exclude-standard -- '*.cpp' '*.h' ':!Engine/vendor')
if [ "${1:-}" = "--check" ]; then
	clang-format --dry-run --Werror "${files[@]}"
	echo "${#files[@]} files are formatted."
else
	clang-format -i "${files[@]}"
	echo "Formatted ${#files[@]} files."
fi
