#!/usr/bin/env python3
"""Exercise the installed-provider shortcut helper without invoking user services."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

HELPER = Path(sys.argv.pop(1)).resolve()
WRAPPER = Path(__file__).resolve().parents[1] / "scripts/holonight-session-config"


class Shortcuts(unittest.TestCase):
    def setUp(self):
        home = tempfile.TemporaryDirectory(prefix="holonight shortcut ")
        self.addCleanup(home.cleanup)
        self.root = Path(home.name)
        self.env = dict(HOME=home.name, PATH=f"{HELPER.parent}:/usr/bin:/bin",
                        XDG_RUNTIME_DIR=home.name, XDG_DATA_HOME=home.name,
                        XDG_CONFIG_HOME=home.name, DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent")
        if os.environ.get("LD_LIBRARY_PATH"):
            self.env["LD_LIBRARY_PATH"] = os.environ["LD_LIBRARY_PATH"]
        self.profile = self.root / "holonight/shortcuts.toml"
        self.profile.parent.mkdir()
        self.result = self.root / "output"
        self.program = self.root / "program"
        self.program.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > "$HOME/output"\n')
        self.program.chmod(0o755)
        self.action = dict(id="custom.test", keys=["Super+z", "Super+x"], name="Test",
                           argv=[str(self.program), "two words", "", "$(touch unexpected)", ";", "'"])

    def save(self, enabled=True, approved=()):
        fields = ", ".join(f"{key}={json.dumps(value)}" for key, value in self.action.items())
        self.profile.write_text(f"version=1\nenabled={json.dumps(enabled)}\napproved={json.dumps(approved)}\nactions=[{{{fields}}}]\n")

    def run_helper(self, *args, expected=0):
        result = subprocess.run([HELPER, *args], env=self.env, capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, expected, result.stderr)
        return result.stdout

    def check_output(self, expected):
        for _ in range(100):
            if self.result.is_file() and self.result.read_text() == expected:
                return
            time.sleep(.02)
        self.fail("Shortcut did not deliver expected arguments")

    def test_terminal_queries_each_time_and_only_falls_back_before_submission(self):
        self.profile.write_text("invalid")
        self.env.update(PATH=str(self.root), TERMINAL=str(self.program))
        mime = self.root / "xdg-mime"
        mime.write_text('#!/bin/sh\n[ "$*" = "query default application/x-terminal-emulator" ] && echo "$DEFAULT"\n')
        mime.chmod(0o755)
        apps = self.root / "applications"
        apps.mkdir()
        for name in ("one", "two"):
            entry = apps / f"{name}.desktop"
            entry.write_text(f'[Desktop Entry]\nType=Application\nName=Test\nExec="{self.program}" "{name} argument" %U\n')
            self.env["DEFAULT"] = entry.name
            self.run_helper("terminal")
            self.check_output(f"{name} argument\n")
            self.result.unlink()

        entry.write_text('[Desktop Entry]\nType=Application\nName=Test\nExec=missing-terminal\n')
        self.run_helper("terminal")
        self.check_output("\n")
        self.result.unlink()
        entry.write_text(f'[Desktop Entry]\nType=Application\nName=Test\nExec="{self.program}"\nPath=/nonexistent\n')
        self.run_helper("terminal", expected=1)
        self.assertFalse(self.result.exists())
        entry.unlink()
        self.env["TERMINAL"] = "missing"
        self.run_helper("terminal", expected=1)
        self.env.pop("DEFAULT")
        (self.root / "lab-sensible-terminal").symlink_to(self.program)
        self.run_helper("terminal")
        self.check_output("\n")

    @unittest.skipUnless(shutil.which("Hyprland"), "requires Hyprland Lua configuration verification")
    def test_marked_terminal_default(self):
        native = self.root / "hypr/hyprland.lua"
        native.parent.mkdir()
        native.write_text('hl.bind("SUPER + Return", hl.dsp.exec_cmd("native"), '
                          '{description = "HoloNight default: app.terminal"})\n')
        for keys, enabled, expected in [(None, True, "default"), ([], True, "disabled"),
                                        (["Super+t"], True, "moved"), ([], False, "native"),
                                        ([], None, "native")]:
            if keys is not None:
                self.action = dict(id="app.terminal", keys=keys)
            self.save(enabled)
            wrapper = Path(subprocess.check_output([WRAPPER, "hyprland"], env=self.env, text=True).strip())
            wrapper.write_text("""
local bindOriginal, handles = hl.bind, {}
hl.bind = function(...)
    local h = bindOriginal(...)
    handles[#handles+1] = h
    return h
end
""" + wrapper.read_text() + f"""
local expected = "{expected}"
assert((not handles[1]:is_enabled()) == (expected ~= "native"))
local count = 0
for _, h in ipairs(handles) do
    if h:is_enabled() and h.description and h.description:find("HoloNight managed: app.terminal", 1, true) then
        count = count + 1
        assert((expected == "default" and h.key:lower() == "return") or (expected == "moved" and h.keycode == 28))
    end
end
assert(count == ((expected == "default" or expected == "moved") and 1 or 0))
""")
            subprocess.run(["Hyprland", "--verify-config", "-c", wrapper], env=self.env, check=True, timeout=10)

    def test_dispatch_preserves_arguments_and_rejects_inactive_actions(self):
        self.save(False)
        self.run_helper("dispatch", "custom.test", expected=1)
        self.save()
        self.run_helper("dispatch", "custom.test;true", expected=1)
        self.run_helper("apply", "sway", expected=2)
        self.assertFalse(self.result.exists())
        self.run_helper("dispatch", "custom.test")
        self.check_output("".join(arg + "\n" for arg in self.action["argv"][1:]))
        self.result.unlink()
        self.action["keys"] = []
        self.save()
        self.run_helper("dispatch", "custom.test", expected=1)
        self.assertFalse(self.result.exists())

    def test_desktop_discovery_and_removal(self):
        entry = self.root / "applications/hn-shortcut-fixture.desktop"
        entry.parent.mkdir()
        entry.write_text(f'[Desktop Entry]\nType=Application\nName=Fixture\nExec="{self.program}" "two words"\n')
        self.action = dict(id="app.fixture", keys=["Super+x"], desktop=entry.name)
        self.save()
        self.assertIn(dict(id=entry.name, name="Fixture"), json.loads(self.run_helper("applications")))
        self.assertFalse(self.result.exists())
        self.run_helper("dispatch", "app.fixture")
        self.check_output("two words\n")
        entry.unlink()
        self.run_helper("dispatch", "app.fixture", expected=1)

    def test_labwc_apply_requires_managed_xml_and_reload_capability(self):
        self.save()
        self.env.update(PATH=f"{self.root}:{self.env['PATH']}", HOLONIGHT_SESSION_RUN_DIR=str(self.root))
        (self.root / "finalized").touch()
        adapter = self.root / "holonight-appearance-adapter"
        adapter.write_text("#!/bin/sh\nexit 1\n")
        adapter.chmod(0o755)
        self.run_helper("apply", "labwc", expected=2)
        self.env["HOLONIGHT_LABWC_EFFECTIVE_CONFIG"] = str(self.root / "rc.xml")
        self.run_helper("apply", "labwc", expected=1)
        adapter.write_text("""#!/bin/sh
if [ "$1" = capabilities ]; then
    echo '{"capabilities":["labwc-shortcuts"]}'
elif [ "$1" = labwc-render ] && [ "$2" = --appearance ] &&
     [ "$3" = "$HOME/holonight/appearance.toml" ] && [ "$4" = --json ] &&
     [ "$5" = --require-reload ]; then
    echo '{"success":true}'
else
    exit 1
fi
""")
        for session in ("labwc", "desktop"):
            self.run_helper("apply", session)
        self.assertFalse(self.result.exists())

    def press(self, code):
        # wlrctl's flat synthetic keymap maps ASCII n to XKB code n.
        subprocess.run(["wlrctl", "keyboard", "type", chr(code), "modifiers", "SUPER"],
                       env=self.env, check=True, timeout=5)
        self.check_output("".join(arg + "\n" for arg in self.action["argv"][1:]))
        self.result.unlink()

    def start_compositor(self, args, **environment):
        process = subprocess.Popen(args, env={**self.env, **environment})

        def stop():
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=5)

        self.addCleanup(stop)
        return process

    def exercise_session(self, session, *, resume=False, leave_enabled=False):
        # Keep every socket, activation target and application in this temporary session.
        sway = session == "sway"
        native = self.root / ("sway/config" if sway else "hypr/hyprland.lua")
        native.parent.mkdir(exist_ok=True)
        original = ("bindsym Mod4+q workspace number 8\n" if sway else
                    'hl.bind("SUPER + Q", hl.dsp.focus({ workspace = 8 }))\n')
        native.write_text(original)
        if not resume:
            self.action["keys"] = ["Super+a", "Super+s"]
            self.save()
        wrapper, compositor = self.start_session(session)
        if resume:
            self.press(40)  # D persisted from the previous compositor
        else:
            self.press(38)  # A
            self.press(39)  # S
        self.action["keys"] = ["Super+f" if resume else "Super+d"]
        self.save()
        self.run_helper("apply", session)
        self.press(41 if resume else 40)  # F or D
        if leave_enabled:
            compositor.terminate()
            compositor.wait(timeout=5)
            return
        self.save(False)
        self.run_helper("apply", session)
        self.assertEqual(wrapper.with_name("shortcuts.conf" if sway else "shortcuts.lua").read_text(), "")
        self.assertEqual(native.read_text(), original)

    def start_session(self, session):
        sway = session == "sway"
        wrapper = Path(subprocess.check_output([WRAPPER, session], env=self.env, text=True).strip())
        finalize = self.root / "holonight-session-finalize"
        finalize.write_text('#!/bin/sh\nprintenv WAYLAND_DISPLAY ' +
                            ('SWAYSOCK' if sway else 'HYPRLAND_INSTANCE_SIGNATURE') +
                            ' > "$HOLONIGHT_SESSION_RUN_DIR/finalized"\n')
        finalize.chmod(0o755)
        self.env.update(PATH=f"{self.root}:{self.env['PATH']}", HOLONIGHT_SESSION_RUN_DIR=str(wrapper.parent),
                        XDG_CURRENT_DESKTOP=("HoloNight-Sway:HoloNight:sway" if sway else
                                             "HoloNight-Hyprland:HoloNight:Hyprland"))
        if sway:
            self.env.update(WLR_BACKENDS="headless", WLR_RENDERER="pixman")
            compositor = self.start_compositor(["sway", "--unsupported-gpu", "--config", wrapper])
        else:
            self.env.update(HYPRLAND_NO_SD_NOTIFY="1", HYPRLAND_NO_SD_VARS="1", HYPRLAND_NO_SD_TARGET="1",
                            AQ_DRM_DEVICES="/dev/null", GSETTINGS_BACKEND="memory")
            compositor = self.start_compositor(["Hyprland", "--config", wrapper])
        ready = wrapper.with_name("finalized")
        for _ in range(200):
            if ready.is_file() and len(ready.read_text().splitlines()) == 2:
                break
            self.assertIsNone(compositor.poll())
            time.sleep(.05)
        display, ipc = ready.read_text().splitlines()
        self.assertTrue((Path(self.env["XDG_RUNTIME_DIR"]) / display).is_socket())
        self.env["WAYLAND_DISPLAY"] = display
        self.env["SWAYSOCK" if sway else "HYPRLAND_INSTANCE_SIGNATURE"] = ipc
        return wrapper, compositor

    def test_legacy_hyprland_wrapper_defers_live_changes(self):
        native = self.root / "hypr/hyprland.lua"
        native.parent.mkdir()
        native.write_text("-- native")
        wrapper = Path(subprocess.check_output([WRAPPER, "hyprland"], env=self.env, text=True).strip())
        fragment = wrapper.with_name("shortcuts.lua")
        self.assertEqual(fragment.read_text(), "")
        self.env["HOLONIGHT_SESSION_RUN_DIR"] = str(wrapper.parent)
        wrapper.with_name("finalized").touch()
        wrapper.write_text('require("hyprland")\ndofile("shortcuts.lua")\n')
        self.save()
        self.run_helper("apply", "hyprland", expected=2)
        self.assertEqual(fragment.read_text(), "")

    @unittest.skipUnless(shutil.which("Hyprland"), "requires Hyprland Lua configuration verification")
    def test_hyprland_handle_lifetime_and_unsafe_approval(self):
        native = self.root / "hypr"
        native.mkdir()
        (native / "hyprland.lua").write_text('require("keys")\n')
        (native / "keys.lua").write_text("""
local function noop() end
hl.config({input = {kb_options = "caps:escape,grp:win_space_toggle"}})
hl.bind("SUPER + A", noop):remove()
hl.bind("SUPER + B", noop):set_enabled(false)
hl.bind("SUPER + C", noop, { release = true })
hl.bind("SUPER + D", noop, { locked = true })
hl.bind("SUPER + E", noop, { device = { list = {"keyboard"} } })
hl.define_submap("resize", function() hl.bind("SUPER + F", noop) end)
hl.bind("SUPER + G", noop)
hl.bind("SUPER + code:42", noop)
hl.bind("SUPER + code:43", noop)
hl.bind("SUPER + i", noop)
""")
        keys = ["Super+" + key for key in [*"abcdefghi", "space"]]
        self.action["keys"] = keys
        self.save(approved=keys)
        wrapper = Path(subprocess.check_output([WRAPPER, "hyprland"], env=self.env, text=True).strip())
        # Observe actual compositor handles, including the ones removed by the wrapper.
        wrapper.write_text("""
local handles, original = {}, hl.bind
hl.bind = function(...)
    local h = original(...)
    handles[#handles + 1] = h
    return h
end
local observer = hl.bind
""" + wrapper.read_text() + """
assert(hl.bind == observer)
local expected = { [38]="", [56]="", [43]=" [code]", [31]=" [symbol]" }
for _, h in ipairs(handles) do
    if h:is_enabled() and h.description and h.description:find("HoloNight managed:", 1, true) then
        assert(expected[h.keycode] and h.description == "HoloNight managed: custom.test" .. expected[h.keycode], h.description .. h.keycode)
        expected[h.keycode] = nil
    end
end
assert(not next(expected), "missing managed key " .. tostring(next(expected)))
assert(not handles[9]:is_enabled() and not handles[10]:is_enabled())
for i = 3, 8 do assert(handles[i]:is_enabled()) end
""")
        subprocess.run(["Hyprland", "--verify-config", "-c", wrapper], env=self.env, check=True, timeout=10)

    @unittest.skipUnless(os.getenv("HOLONIGHT_SHORTCUT_HYPRLAND_SMOKE") == "1", "requires isolated Hyprland")
    def test_hyprland_imported_conflicts(self):
        self.start_hyprland_host()
        native = self.root / "hypr"
        (native / "nested").mkdir(parents=True)
        (native / "hyprland.lua").write_text('require("keys")\n')
        (native / "keys.lua").write_text('require("nested.workspaces")\n' + """
local mod = "SUPER"
for _, key in ipairs({"V", "r", "E", "f", "Q"}) do
    hl.bind(mod .. " + " .. key, hl.dsp.exec_cmd("echo " .. key .. " >> $HOME/native"), {description = "personal"})
end
""")
        (native / "nested/workspaces.lua").write_text("""
for i = 1, 3 do
    for _, mod in ipairs({"SUPER", "SHIFT + SUPER"}) do
        hl.bind(mod .. " + " .. i, hl.dsp.exec_cmd("echo " .. i .. " >> $HOME/native"), {description = "personal"})
    end
end
""")
        overlaps = {"v": 55, "r": 27, "e": 26, "f": 41, "q": 24, "2": 11, "Shift+2": 11}
        positions = {**overlaps, "F2": 68, "F9": 75}
        self.action["keys"] = ["Super+" + key for key in positions]
        self.save()
        host = self.env.copy()
        wrapper, compositor = self.start_session("hyprland")

        def check(approved):
            binds = json.loads(subprocess.check_output(["hyprctl", "-j", "binds"], env=self.env))
            for key, code in positions.items():
                found = [b["description"] for b in binds if b["modmask"] == (65 if "Shift" in key else 64)
                         and (b["keycode"] == code or b["key"].lower() == key.split("+")[-1].lower())]
                expected = "personal"
                if key not in overlaps:
                    expected = "HoloNight managed: custom.test"
                if key == "v" and approved:
                    expected = "HoloNight managed: custom.test [symbol]"
                self.assertEqual(found, [expected], key)
            self.assertFalse(any(json.loads(subprocess.check_output(["hyprctl", "-j", "configerrors"], env=self.env))))

        check(False)
        log = self.root / "native"
        expected = []
        for key, code in overlaps.items():
            expected.append(key.split("+")[-1])
            modifiers = "SUPER,SHIFT" if "Shift" in key else "SUPER"
            subprocess.run(["wlrctl", "keyboard", "type", chr(code), "modifiers", modifiers],
                           env=self.env, check=True, timeout=5)
            for _ in range(100):
                if log.exists() and len(log.read_text().splitlines()) >= len(expected):
                    break
                time.sleep(.02)
            self.assertTrue(log.exists(), code)
            self.assertEqual(log.read_text().lower().splitlines(), expected)
        self.assertFalse(self.result.exists())
        self.press(68)
        self.press(75)
        for approved in (False, True, True):
            self.save(approved=["Super+v"] if approved else [])
            self.run_helper("apply", "hyprland")
            check(approved)
            if approved:
                self.press(55)
        compositor.terminate()
        compositor.wait(timeout=5)
        self.env = host
        wrapper, _ = self.start_session("hyprland")
        check(True)
        self.press(55)
        self.assertEqual(log.read_text().lower().splitlines(), expected)
        self.save()
        self.run_helper("apply", "hyprland")
        check(False)
        self.assertEqual(wrapper.with_name("shortcuts.lua").read_text(),
                         self.run_helper("render", "hyprland", str(native / "hyprland.lua")))

    @unittest.skipUnless(os.getenv("HOLONIGHT_SHORTCUT_SWAY_SMOKE") == "1",
                         "requires isolated Sway, swaymsg and wlrctl")
    def test_sway_activates_both_alternatives_and_reloads(self):
        self.exercise_session("sway")

    @unittest.skipUnless(os.getenv("HOLONIGHT_SHORTCUT_HYPRLAND_SMOKE") == "1",
                         "requires a render node, isolated labwc, Hyprland and wlrctl")
    def test_hyprland_activates_both_alternatives_and_reloads(self):
        self.start_hyprland_host()
        self.exercise_session("hyprland")

    @unittest.skipUnless(os.getenv("HOLONIGHT_SHORTCUT_HYPRLAND_SMOKE") == "1" and
                         os.getenv("HOLONIGHT_SHORTCUT_SWAY_SMOKE") == "1", "requires both compositor smokes")
    def test_hyprland_resumes_sway_profile(self):
        original = self.env.copy()
        self.exercise_session("sway", leave_enabled=True)
        self.env = original
        self.start_hyprland_host()
        self.exercise_session("hyprland", resume=True)

    def start_hyprland_host(self):
        # Keep the runtime path short enough for Hyprland's Unix sockets.
        runtime = tempfile.TemporaryDirectory(prefix="h", dir="/tmp")
        self.addCleanup(runtime.cleanup)
        self.env.update(XDG_RUNTIME_DIR=runtime.name, GSETTINGS_BACKEND="memory")
        host = self.start_compositor(["labwc", "-C", self.root], WLR_BACKENDS="headless", WLR_RENDERER="gles2",
                                     WLR_RENDER_DRM_DEVICE=os.getenv("WLR_RENDER_DRM_DEVICE", "/dev/dri/renderD128"))
        for _ in range(200):
            socket = next((p for p in Path(runtime.name).glob("wayland-*") if p.is_socket()), None)
            if socket:
                break
            self.assertIsNone(host.poll())
            time.sleep(.05)
        self.assertIsNotNone(socket)
        self.env["WAYLAND_DISPLAY"] = socket.name

    def test_wrappers_keep_personal_files_and_compose_after_native(self):
        for session, relative, suffix, include in [
                ("hyprland", "hypr/hyprland.lua", "lua", 'require("hyprland")'),
                ("sway", "sway/config", "conf", "include ")]:
            native = self.root / relative
            native.parent.mkdir()
            original = "-- native\n" if session == "hyprland" else "# native\n"
            native.write_text(original)
            self.save()
            wrapper = Path(subprocess.check_output([WRAPPER, session], env=self.env, text=True).strip())
            fragment = wrapper.with_name("shortcuts." + suffix)
            self.assertLess(wrapper.read_text().index(include), wrapper.read_text().index(fragment.name))
            self.assertEqual(wrapper.with_name("shortcuts.native").read_text(), str(native))
            self.assertEqual(fragment.read_text().count("holonight-shortcut dispatch custom.test"), 2)
            self.assertNotIn(str(self.program), fragment.read_text())
            self.assertFalse(self.result.exists())
            self.assertEqual(native.read_text(), original)
            if session == "hyprland" and shutil.which("Hyprland"):
                subprocess.run(["Hyprland", "--verify-config", "-c", wrapper], env=self.env, check=True, timeout=10)
            self.profile.write_text("invalid")
            wrapper = Path(subprocess.check_output([WRAPPER, session], env=self.env, text=True).strip())
            self.assertEqual(wrapper.with_name(fragment.name).read_text(), "")


if __name__ == "__main__":
    unittest.main()
