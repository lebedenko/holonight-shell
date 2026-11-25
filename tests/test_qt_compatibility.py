#!/usr/bin/env python3
"""Test Qt upgrade diagnostics without Qt or a desktop session."""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
CHECK = ROOT / 'scripts/holonight-qt-check.in'
DIAGNOSTICS = runpy.run_path(str(CHECK))['diagnostics']
NOTIFY = DIAGNOSTICS.__globals__['notify_once']


class QtCompatibilityTest(unittest.TestCase):
    def test_build_and_process_versions(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            core = root / 'libQt6Core.so.6.12.1'
            core.touch()
            soname = root / 'libQt6Core.so.6'
            soname.symlink_to(core)
            metadata = root / 'holonight-shell.qt-build'
            metadata.write_text(f'6.12.1\n{soname}\n')
            process = root / '123'
            process.mkdir()
            maps = process / 'maps'
            stat = core.stat()
            device = f'{os.major(stat.st_dev):x}:{os.minor(stat.st_dev):x}'
            with patch.dict(DIAGNOSTICS.__globals__, command=lambda *args: '123'):
                maps.write_text(f'123-456 r-xp 0 {device} {stat.st_ino} {core}\n')
                self.assertEqual(DIAGNOSTICS(root, root), [])
                maps.write_text(f'123-456 r-xp 0 {device} {stat.st_ino + 1} {core} (deleted)\n')
                self.assertIn('Restart holonight-shell.service', DIAGNOSTICS(root, root)[0])
                metadata.write_text(f'6.12.0\n{soname}\n')
                warnings = DIAGNOSTICS(root, root)
                self.assertEqual(len(warnings), 1)
                self.assertIn('Rebuild and reinstall holonight-shell', warnings[0])

    def test_startup_failure_logs_without_notifications(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            script = root / 'holonight-qt-check'
            data = root / 'holonight/qt-build'
            data.mkdir(parents=True)
            core = root / 'libQt6Core.so.6.12.1'
            core.touch()
            (data / 'holonight-shell.qt-build').write_text(f'6.12.0\n{core}\n')
            script.write_text(CHECK.read_text().replace('@CMAKE_INSTALL_FULL_DATADIR@', str(root)))
            script.chmod(0o755)
            launcher = root / 'holonight-shell-systemd'
            shutil.copy2(ROOT / 'scripts' / launcher.name, launcher)
            state = root / 'state'
            state.write_text("#!/bin/sh\nprintf '%s\\0' WAYLAND_DISPLAY=wayland-test "
                             "XDG_CURRENT_DESKTOP=labwc LABWC_PID=123\n")
            state.chmod(0o755)
            executable = root / 'holonight-shell'
            executable.write_text("#!/bin/sh\necho 'Shell failed to load a Qt plugin' >&2\nexit 42\n")
            executable.chmod(0o755)
            result = subprocess.run([launcher], capture_output=True, text=True, timeout=10, env={
                **os.environ, 'PATH': f'{Path(sys.executable).parent}:/usr/bin:/bin',
                'XDG_RUNTIME_DIR': str(root), 'DBUS_SESSION_BUS_ADDRESS': f'unix:path={root}/unavailable',
                'HOLONIGHT_SESSION_STATE_HELPER': str(state)})
            self.assertEqual(result.returncode, 42)
            self.assertIn('Rebuild and reinstall holonight-shell', result.stdout)
            self.assertIn('Shell failed to load a Qt plugin', result.stderr)
            self.assertEqual((root / 'holonight-qt-check.json').read_text(), '[]')

    def test_notification_retries_and_deduplicates(self):
        calls = []
        available = False

        def command(*args):
            self.assertIn('--auto-start=no', args)
            if not available:
                return None
            calls.append(args)
            return 'u 1'

        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, XDG_RUNTIME_DIR=directory):
            with patch.dict(DIAGNOSTICS.__globals__, command=command):
                NOTIFY(['first'])
                self.assertEqual(calls, [])
                available = True
                NOTIFY(['first'])
                NOTIFY(['first'])
                self.assertEqual(len(calls), 1)
                NOTIFY([])
                NOTIFY(['first'])
                self.assertEqual(len(calls), 2)


if __name__ == '__main__':
    unittest.main()
