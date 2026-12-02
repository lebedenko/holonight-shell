#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Analyze Shell translation units using native or prepared build databases."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import json
import os
from pathlib import Path
import re
import subprocess

import quality

ROOT = quality.ROOT


def invoke(command):
    try:
        quality.run(*command)
    except (OSError, subprocess.CalledProcessError) as error:
        print(f'clang-tidy failed for {command[2]} ({command[4]}): {error}', flush=True)
        return False
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--database', action='append', type=Path, default=[])
    parser.add_argument('--file', action='append', type=Path, default=[],
                        help='Limit analysis to this repository-relative source path (repeatable)')
    args = parser.parse_args()
    sources = set(quality.owned({'.cpp', '.cc', '.cxx', '.c'}))
    selected = {(ROOT / path).resolve() for path in args.file}
    if selected - sources:
        parser.error('Not an owned C/C++ source: ' + ', '.join(map(str, sorted(selected - sources))))
    if selected:
        sources = selected
    # Installed-package regressions generate independent consumer databases during CTest.
    databases = sorted(set(args.build.rglob('compile_commands.json')) | set(args.database))
    if not databases:
        raise RuntimeError(f'No compilation database in {args.build}; build with tests first')
    # Restrict header diagnostics to owned source directories, never generated
    # build headers or external /usr/include trees with similar path segments.
    header_paths = [p.relative_to(ROOT) for p in quality.owned({'.h', '.hpp', '.inc'})]
    header_roots = {re.escape(p.parts[0]) + ('/' if len(p.parts) > 1 else '$') for p in header_paths}
    header_filter = '^' + re.escape(str(ROOT)) + '/(' + '|'.join(sorted(header_roots)) + ')'
    covered = set()
    commands = []
    with ExitStack() as stack:
        for database in databases:
            files = {quality.entry_file(e, database) for e in json.loads(database.read_text())} & sources
            if not files:
                continue
            analysis = quality.analysis_database(database, stack)
            for path in sorted(files):
                config = ROOT / 'tests/.clang-tidy' if 'tests' in path.relative_to(ROOT).parts else ROOT / '.clang-tidy'
                if not config.exists():
                    config = ROOT / '.clang-tidy'
                commands.append(('clang-tidy', '--quiet', path, '-p', analysis.parent, f'--config-file={config}',
                                 f'--header-filter={header_filter}', '--warnings-as-errors=*'))
            covered |= files
        jobs = int(os.environ.get('JOBS') or subprocess.check_output(['nproc'], text=True).strip())
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            results = list(pool.map(invoke, commands))
        failures = results.count(False)
        print(f'clang-tidy: {len(results)} invocations, {failures} failed', flush=True)
        if failures:
            raise SystemExit(1)
    if selected - covered:
        raise RuntimeError('Missing compile commands for: ' + ', '.join(map(str, sorted(selected - covered))))
    if not covered:
        raise RuntimeError('No owned sources were checked by clang-tidy')


if __name__ == '__main__':
    main()
