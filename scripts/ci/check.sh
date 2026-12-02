#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
phase quality-helper-tests python3 scripts/test-quality.py
phase shell-tidy-tests python3 scripts/test-shell-tidy.py
phase debug-build-and-tests task test
phase clang-tidy task tidy
phase qml-lint task qml-lint
phase qmltypes task qmltypes-check
phase installed-consumer bash scripts/ci/product-checks.sh
