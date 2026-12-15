#!/usr/bin/env python3
"""Exercise the real integration installer with disposable prefixes and DESTDIR."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET

SOURCE = Path(__file__).resolve().parents[1]


class InstallationTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="holonight-install-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.fixture = self.root / "source"
        self.fixture.mkdir()
        for name in ("holonight-shell", "holonight-askpass", "holonight-polkit-agent"):
            (self.fixture / name).write_text('#!/bin/sh\nprintf "%s\\n" "${0##*/}"\n')
        (self.fixture / "CMakeLists.txt").write_text('''
cmake_minimum_required(VERSION 3.25)
project(InstallationFixture NONE)
set(CMAKE_INSTALL_LIBDIR lib)
include(GNUInstallDirs)
set(HOLONIGHT_INSTALL_SOURCE_DIR [=[@SOURCE@]=])
set(HOLONIGHT_POLKIT_CONFLICT_EXIT_STATUS 78)
configure_file("${HOLONIGHT_INSTALL_SOURCE_DIR}/cmake/InstallIntegration.cmake.in"
  "${PROJECT_BINARY_DIR}/InstallIntegration.cmake" @ONLY)
install(PROGRAMS holonight-shell DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(PROGRAMS holonight-askpass holonight-polkit-agent DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}")
install(SCRIPT "${PROJECT_BINARY_DIR}/InstallIntegration.cmake")
'''.replace("@SOURCE@", str(SOURCE)))
        self.build = self.root / "build"
        self.stage = self.root / "stage"

    def run_command(self, *args, **kwargs):
        result = subprocess.run(args, capture_output=True, text=True, **kwargs)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout

    def configure(self, **directories):
        self.run_command("cmake", "-S", str(self.fixture), "-B", str(self.build),
                         "-DCMAKE_INSTALL_PREFIX=/original-prefix",
                         *(f"-DCMAKE_INSTALL_{name}={value}" for name, value in directories.items()))

    def install(self, prefix, component=None):
        args = ["cmake", "--install", str(self.build), "--prefix", str(prefix)]
        if component:
            args += ["--component", component]
        self.run_command(*args, env={**os.environ, "DESTDIR": str(self.stage)})

    def staged(self, path):
        return self.stage / str(path).lstrip("/")

    def check_layout(self, prefix, bindir="bin", libexecdir="libexec", datadir="share"):
        prefix = Path(prefix)
        bindir, libexecdir, datadir = (prefix / name for name in (bindir, libexecdir, datadir))
        self.install(prefix)
        unit = self.staged(datadir / "systemd/user/holonight-polkit-agent@.service").read_text()
        self.assertIn(f'ExecStart="{libexecdir}/holonight-polkit-agent-session" %i', unit)
        self.assertIn("RestartPreventExitStatus=78", unit)
        shell_unit = self.staged(datadir / "systemd/user/holonight-shell.service").read_text()
        self.assertIn(f'ExecStart="{bindir}/holonight-shell-systemd"', shell_unit)
        self.assertNotIn("/bin/sh -lc", shell_unit)
        self.assertIn(f'Environment="QML_IMPORT_PATH={prefix}/lib/qt6/qml"', shell_unit)
        units = datadir / "systemd/user"
        timer = units / "holonight-qt-check.timer"
        timer_link = units / "graphical-session.target.wants" / timer.name
        self.assertEqual(self.staged(timer_link).readlink(), Path("../holonight-qt-check.timer"))
        self.assertIn("OnUnitActiveSec=5min", self.staged(timer).read_text())
        self.assertIn(f'ExecStart="{bindir}/holonight-qt-check" --notify',
                      self.staged(units / "holonight-qt-check.service").read_text())
        self.assertTrue(os.access(self.staged(bindir / "holonight-qt-check"), os.X_OK))
        for compositor in ("hyprland", "sway", "labwc"):
            desktop = self.staged(datadir / f"wayland-sessions/holonight-{compositor}.desktop").read_text()
            self.assertIn(f'Exec="{bindir}/holonight-session" {compositor}', desktop)
        launcher = self.staged(bindir / "holonight-session").read_text()
        defaults = self.staged(datadir / "holonight/session/holonight-session-defaults").read_text()
        self.assertIn(f'installation_datadir="{datadir}"', defaults)
        for relative in ("uwsm/env-holonight", "holonight/session/hyprland.lua",
                         "holonight/session/sway.conf", "holonight/session/labwc/rc.xml",
                         *(f"xdg-desktop-portal/holonight-{c}-portals.conf" for c in ("hyprland", "sway", "labwc"))):
            self.assertTrue(self.staged(datadir / relative).is_file())
        labwc = ET.parse(self.staged(datadir / "holonight/session/labwc/rc.xml"))
        self.assertEqual(labwc.findtext("theme/name"), "HoloNight")
        self.assertEqual(labwc.findtext("theme/icon"), "hicolor")
        self.assertIsNotNone(labwc.find("keyboard/default"))
        self.assertIsNotNone(labwc.find("mouse/default"))
        self.assertIsNone(labwc.find("keyboard/keybind[@key='W-S-Tab']"))
        self.assertIsNone(labwc.find("keyboard/keybind[@key='W-e']"))
        for helper in ("holonight-session-state", "holonight-session-config", "holonight-session-finalize", "holonight-session-doctor"):
            installed = self.staged(bindir / helper)
            self.assertTrue(os.access(installed, os.X_OK))
            if self.stage != Path("/"):
                self.assertNotIn(str(self.stage), installed.read_text())
        personal = self.root / 'personal/sway'
        personal.mkdir(parents=True, exist_ok=True)
        (personal / 'config').write_text('set $menu /usr/bin/true --toggle-launcher\nbindsym Mod4+r exec $menu\n')
        self.run_command(str(self.staged(bindir / 'holonight-session-config')), '--check', 'sway',
                         env={**os.environ, 'HOME': str(self.root / 'home'),
                              'XDG_CONFIG_HOME': str(personal.parent)})
        for directory in (bindir, libexecdir):
            module = self.staged(directory / "holonight_session_state.py")
            self.assertTrue(module.is_file())
        self.assertNotIn("Environment=PATH=", shell_unit)
        if self.stage != Path("/"):
            self.assertNotIn(str(self.stage), launcher + unit + shell_unit)
        self.assertNotIn("/original-prefix", launcher + unit + shell_unit)
        for name in ("holonight-askpass", "holonight-sudo-askpass", "holonight-ssh-askpass"):
            alias = self.staged(bindir / name)
            self.assertTrue(alias.is_symlink())
            self.assertEqual(alias.resolve(), self.staged(libexecdir / "holonight-askpass"))
            self.assertEqual(self.run_command(str(alias)).strip(), name)
        manifest = (self.build / "install_manifest.txt").read_text().splitlines()
        for entry in (bindir / "holonight-session", bindir / "holonight-sudo-askpass",
                      libexecdir / "holonight-polkit-agent-session",
                      timer_link, datadir / "systemd/user/holonight-polkit-agent@.service"):
            self.assertIn(str(entry), manifest)
        for entry in (datadir / "uwsm/env-holonight", datadir / "holonight/session/holonight-session-defaults",
                      *(datadir / f"holonight/session/{name}" for name in ("hyprland.lua", "sway.conf", "labwc/rc.xml")),
                      *(datadir / f"xdg-desktop-portal/holonight-{c}-portals.conf" for c in ("hyprland", "sway", "labwc")),
                      *(bindir / name for name in ("holonight-session-state", "holonight-session-config", "holonight-session-finalize", "holonight-session-doctor"))):
            self.assertIn(str(entry), manifest)
        if self.stage != Path("/"):
            self.assertTrue(all(not entry.startswith(str(self.stage)) for entry in manifest))
        return bindir, datadir

    def test_usr_usr_local_and_local_prefix_with_spaces(self):
        self.configure()
        for prefix in ("/usr", "/usr/local", "/home/test user/.local"):
            with self.subTest(prefix=prefix):
                self.check_layout(prefix)

    def test_custom_gnu_install_directories(self):
        directories = {"BINDIR": "tools/bin", "LIBEXECDIR": "lib64/holonight", "DATADIR": "resources"}
        self.configure(**directories)
        self.check_layout("/opt/holonight", *directories.values())

    def test_installed_defaults_initialize_and_export_data_dirs(self):
        self.configure()
        home = self.root / "home"
        home.mkdir()
        fake_bin = self.root / "fake-bin"
        fake_bin.mkdir()
        adapter = fake_bin / "holonight-appearance-adapter"
        adapter.write_text("#!/bin/sh\nprintf 'TestCursor\\n'\n")
        adapter.chmod(0o755)
        default_dirs = "/usr/local/share:/usr/share"
        for prefix in ("/usr", "/usr/local", "/home/test user/.local"):
            self.install(prefix)
            datadir = f"{prefix}/share"
            defaults = self.staged(f"{datadir}/holonight/session/holonight-session-defaults")
            for value in (None, "", "/custom/first:/custom/last",
                          f"/custom/first:{datadir}:/custom/last"):
                initial = value or default_dirs
                expected = initial if datadir in initial.split(":") else f"{datadir}:{initial}"
                for shell in ("sh", "bash"):
                    with self.subTest(prefix=prefix, value=value, shell=shell):
                        environment = {"HOME": str(home), "PATH": f"{fake_bin}:/usr/bin:/bin"}
                        if value is not None:
                            environment["XDG_DATA_DIRS"] = value
                        output = self.run_command(
                            shell, "-eu", "-c",
                            '. "$1"\nsh -eu -c \'printf "%s\\n" "$XDG_DATA_DIRS"\'\n'
                            '. "$1"\nsh -eu -c \'printf "%s\\n" "$XDG_DATA_DIRS"\'\n',
                            "defaults-test", str(defaults), env=environment)
                        self.assertEqual(output.splitlines(), [expected, expected])

    def test_absolute_gnu_install_directory(self):
        self.configure(LIBEXECDIR="/opt/holonight-helpers")
        self.check_layout("/usr", libexecdir="/opt/holonight-helpers")

    def test_reinstall_replaces_old_binary_alias_and_component_preserves_manifest(self):
        self.configure()
        self.check_layout("/usr")
        alias = self.staged("/usr/bin/holonight-sudo-askpass")
        alias.unlink()
        alias.write_text("old executable copy")
        self.check_layout("/usr")
        manifest = (self.build / "install_manifest.txt").read_bytes()
        self.install("/other-prefix", "Unspecified")
        self.assertEqual((self.build / "install_manifest.txt").read_bytes(), manifest)

    def test_installed_wrappers_use_their_own_binaries_and_portal_paths(self):
        self.configure()
        self.stage = Path("/")
        prefix = self.root / "real prefix"
        bindir, datadir = self.check_layout(prefix)
        fake_bin = self.root / "fake-bin"
        fake_bin.mkdir()
        commands = {
            "busctl": "printf '%s\\n' '{\"type\":\"as\",\"data\":[\"WAYLAND_DISPLAY=wayland-test\",\"XDG_CURRENT_DESKTOP=HoloNight:Hyprland\",\"HYPRLAND_INSTANCE_SIGNATURE=test\"]}'",
            "systemctl": "printf 'WAYLAND_DISPLAY=wayland-test\\nXDG_CURRENT_DESKTOP=HoloNight:Hyprland\\nHYPRLAND_INSTANCE_SIGNATURE=test\\n'",
            "dbus-update-activation-environment": ":",
            "holonight-appearance-adapter": "printf 'TestCursor\\n'",
            "holonight-shell": "exit 77",  # An older PATH entry must not win.
            "Hyprland": 'printf "%s\\n" "${SUDO_ASKPASS}" "${SSH_ASKPASS}" "${XDG_CONFIG_DIRS}" "${XDG_DATA_DIRS}" "${QML_IMPORT_PATH}" "${QT_PLUGIN_PATH}" "quick=${QT_QUICK_CONTROLS_STYLE-unset}"',
        }
        for name, body in commands.items():
            command = fake_bin / name
            command.write_text("#!/bin/sh\n" + body + "\n")
            command.chmod(0o755)
        environment = {"PATH": f"{fake_bin}:/usr/bin:/bin", "HOME": str(self.root),
                       "HOLONIGHT_SESSION_MODE": "direct", "HOLONIGHT_SHELL_SYSTEMD_ENV_TIMEOUT": "0"}
        output = self.run_command(str(self.staged(bindir / "holonight-shell-systemd")), env=environment)
        self.assertEqual(output.strip(), "holonight-shell")
        output = self.run_command(str(self.staged(bindir / "holonight-session")), "hyprland", env=environment)
        self.assertIn(str(self.staged(bindir / "holonight-sudo-askpass")), output)
        self.assertIn(str(self.staged(bindir / "holonight-ssh-askpass")), output)
        self.assertIn(f"{datadir}/holonight/xdg:/etc/xdg", output)
        self.assertIn(f"{datadir}:/usr/local/share:/usr/share", output)
        self.assertIn(f"{prefix}/lib/qt6/qml", output)
        self.assertIn(f"{prefix}/lib/qt6/plugins", output)
        self.assertIn("quick=unset", output.splitlines())
        override = {**environment, "QT_QUICK_CONTROLS_STYLE": "Fusion"}
        output = self.run_command(str(self.staged(bindir / "holonight-session")), "hyprland", env=override)
        self.assertIn("quick=Fusion", output.splitlines())

    @unittest.skipUnless(shutil.which("task"), "Task is not installed")
    def test_install_tasks_use_separate_production_builds_and_matching_prefixes(self):
        for task, directory, prefix in (("install:system", "build/system-install", "/usr"),
                                        ("install:local", "build/local-install", str(Path.home() / ".local"))):
            result = subprocess.run(["task", "--dry", task], cwd=SOURCE, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            commands = result.stdout + result.stderr
            self.assertIn(f'-B "{directory}"', commands)
            self.assertIn(f'-DCMAKE_INSTALL_PREFIX="{prefix}"', commands)
            self.assertIn("-DBUILD_TESTS=OFF", commands)
            self.assertIn("-DENABLE_COVERAGE=OFF", commands)
            self.assertNotIn("/tmp/holonight", commands)
            self.assertNotIn("--prefix", commands)
            self.assertIn("daemon-reload", commands)


if __name__ == "__main__":
    unittest.main()
