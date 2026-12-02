#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Regressions for Shell's clang-tidy invocation collection and selection."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from threading import Barrier
import unittest
from unittest.mock import patch

import quality
import shell_tidy


class ShellTidyTests(unittest.TestCase):
    def test_nested_workers_and_failure_cleanup(self):
        for fail in (False, True):
            with self.subTest(fail=fail), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                source = root / 'source.cpp'
                source.touch()
                build = root / 'build'
                databases = [build / 'compile_commands.json', build / 'consumer/compile_commands.json']
                originals = []
                for db in databases:
                    db.parent.mkdir(parents=True, exist_ok=True)
                    db.write_text(json.dumps([{'directory': str(root), 'file': source.name,
                                               'arguments': ['g++', '-mno-direct-extern-access', source.name]}]))
                    originals.append(db.read_bytes())
                seen = []
                barrier = Barrier(2)

                def worker(*args):
                    db = Path(args[args.index('-p') + 1]) / 'compile_commands.json'
                    self.assertTrue(db.exists())
                    seen.append(db)
                    barrier.wait(timeout=10)
                    if fail:
                        raise subprocess.CalledProcessError(7, args)

                with patch.object(shell_tidy, 'ROOT', root), patch.object(quality, 'owned', return_value=[source]), \
                     patch.object(quality, 'run', side_effect=worker), patch.dict(os.environ, JOBS='2'), \
                     patch.object(sys, 'argv', ['shell_tidy.py', '--build', str(build)]):
                    if fail:
                        with self.assertRaises(SystemExit):
                            shell_tidy.main()
                    else:
                        shell_tidy.main()
                self.assertEqual(len(set(seen)), 2)
                self.assertTrue(all(not db.exists() for db in seen))
                self.assertEqual([db.read_bytes() for db in databases], originals)


    def test_selection_across_build_and_explicit_consumer_database(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            sources = [root / name for name in ('shell.cpp', 'consumer.cpp', 'unselected.cpp')]
            build = root / 'dev'
            consumer = root / 'consumer/compile_commands.json'
            for database, paths in ((build / 'compile_commands.json', sources[::2]),
                                    (consumer, sources[1:])):
                database.parent.mkdir()
                database.write_text(json.dumps([
                    {'directory': str(root), 'file': str(path), 'arguments': ['clang++', str(path)]}
                    for path in paths
                ]))
            argv = ['shell_tidy.py', '--build', str(build), '--database', str(consumer),
                    '--file', 'consumer.cpp', '--file', 'shell.cpp']
            with patch.object(shell_tidy, 'ROOT', root), patch.object(quality, 'owned', return_value=sources), \
                 patch.object(quality, 'run') as invoke, patch.dict(os.environ, JOBS='1'), \
                 patch.object(sys, 'argv', argv):
                shell_tidy.main()
            self.assertEqual({call.args[2] for call in invoke.call_args_list}, set(sources[:2]))


if __name__ == '__main__':
    unittest.main()
