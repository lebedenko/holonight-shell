#!/usr/bin/env python3
"""Exercise the GlobalShortcuts portal on a disposable nested Hyprland."""
import argparse
from contextlib import ExitStack, contextmanager
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from gi.repository import Gio, GLib

PORTAL = 'org.freedesktop.portal.Desktop'
DESKTOP = '/org/freedesktop/portal/desktop'
SHORTCUTS = 'org.freedesktop.portal.GlobalShortcuts'
APP_ID = 'io.github.holonight.ShortcutSmoke'
ACTION = 'smoke-action'
TIMEOUT = 10


def wait_for(description, poll):
    deadline = time.monotonic() + TIMEOUT
    while time.monotonic() < deadline:
        result = poll()
        if result:
            return result
        time.sleep(0.05)
    raise RuntimeError(f'Timed out waiting for {description}')


@contextmanager
def process(root, executable, *args, env=None):
    log = root / (Path(executable).name + '.log')
    with log.open('w') as stream:
        child = subprocess.Popen([executable, *args], env=env, stdout=stream, stderr=subprocess.STDOUT)
    try:
        yield child
    except BaseException:
        print(f'--- {log.name} ---\n{log.read_text(errors="replace")[-8000:]}', flush=True)
        raise
    finally:
        if child.poll() is None:
            child.terminate()
            try:
                child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait(timeout=3)


def hyprctl(*args):
    result = subprocess.run(['hyprctl', *args], capture_output=True, text=True, timeout=3)
    if result.returncode:
        raise RuntimeError(f'hyprctl {args[0]} failed: {(result.stdout + result.stderr).strip()}')
    return result.stdout.strip()


def exercise_portal(bus):
    context = GLib.MainContext.default()
    signals = []

    def receive(_bus, _sender, path, interface, member, parameters):
        signals.append((path, interface, member, parameters.unpack()))

    def call(interface, method, signature=None, values=(), path=DESKTOP):
        parameters = GLib.Variant(signature, values) if signature else None
        return bus.call_sync(PORTAL, path, interface, method, parameters, None,
                             Gio.DBusCallFlags.NO_AUTO_START, TIMEOUT * 1000, None).unpack()

    def take_signal(path, interface, member):
        while context.pending():
            context.iteration(False)
        for index, event in enumerate(signals):
            if event[:3] == (path, interface, member):
                return (signals.pop(index)[3],)
        return None

    def request(method, signature, *values, **options):
        options['handle_token'] = GLib.Variant('s', 'smoke_' + method)
        (handle,) = call(SHORTCUTS, method, signature, (*values, options))
        ((code, results),) = wait_for(method + ' response',
                                      lambda: take_signal(handle, 'org.freedesktop.portal.Request', 'Response'))
        if code:
            raise RuntimeError(f'{method} failed with response {code}: {results}')
        return results

    # Subscribe before the first request to capture responses emitted before the
    # synchronous method call returns its request handle.
    subscription = bus.signal_subscribe(PORTAL, None, None, None, None, Gio.DBusSignalFlags.NONE, receive)
    try:
        call('org.freedesktop.host.portal.Registry', 'Register', '(sa{sv})', (APP_ID, {}))
        session = request('CreateSession', '(a{sv})',
                          session_handle_token=GLib.Variant('s', 'shortcut_smoke'))['session_handle']
        try:
            shortcuts = [(ACTION, {'description': GLib.Variant('s', 'HoloNight smoke action')})]
            for result in (request('BindShortcuts', '(oa(sa{sv})sa{sv})', session, shortcuts, ''),
                           request('ListShortcuts', '(oa{sv})', session)):
                if [shortcut_id for shortcut_id, _ in result['shortcuts']] != [ACTION]:
                    raise RuntimeError(f'Unexpected portal shortcuts: {result}')
            key = f'{APP_ID}:{ACTION}'
            wait_for(key, lambda: key in hyprctl('globalshortcuts'))
            for pressed, signal in (('true', 'Activated'), ('false', 'Deactivated')):
                reply = hyprctl('dispatch', f'hl.dsp.global("{key}", {pressed})')
                if reply != 'ok':
                    raise RuntimeError(f'Global dispatcher returned {reply!r}')
                (event,) = wait_for(signal, lambda: take_signal(DESKTOP, SHORTCUTS, signal))
                if event[:2] != (session, ACTION):
                    raise RuntimeError(f'{signal} received for unexpected shortcut: {event}')
        finally:
            call('org.freedesktop.portal.Session', 'Close', path=session)
        wait_for('shortcut removal', lambda: key not in hyprctl('globalshortcuts'))
    finally:
        bus.signal_unsubscribe(subscription)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('staged_preferences', type=Path)
    parser.add_argument('parent_socket', type=Path)
    parser.add_argument('--portal-libexec', type=Path, default=Path('/usr/lib'))
    args = parser.parse_args()
    root = Path(os.environ['HOME'])
    runtime = Path(os.environ['XDG_RUNTIME_DIR'])
    if not (root / 'bus.conf').is_file() or runtime.parent != root:
        parser.error('run through scripts/run-isolated-test.py')
    if not args.parent_socket.is_absolute() or not args.parent_socket.is_socket():
        parser.error('parent_socket must be an absolute path to a Wayland socket')

    os.environ.update(XDG_CURRENT_DESKTOP='HoloNight-Hyprland:HoloNight:Hyprland',
                      XDG_DATA_DIRS='/usr/local/share:/usr/share')
    preferences = Path(os.environ['XDG_CONFIG_HOME']) / 'xdg-desktop-portal'
    preferences.mkdir()
    shutil.copyfile(args.staged_preferences, preferences / 'holonight-hyprland-portals.conf')
    applications = Path(os.environ['XDG_DATA_HOME']) / 'applications'
    applications.mkdir()
    (applications / f'{APP_ID}.desktop').write_text(
        '[Desktop Entry]\nType=Application\nName=HoloNight shortcut smoke\nExec=/usr/bin/true\n')
    config = root / 'hyprland.lua'
    config.write_text('hl.monitor({ output = "", mode = "1280x720", position = "auto", scale = 1 })\n'
                      'hl.config({ misc = { disable_xdg_env_checks = true }, xwayland = { enabled = false }, debug = { enable_stdout_logs = true } })\n')
    bus = Gio.bus_get_sync(Gio.BusType.SESSION)

    def name_has_owner(name):
        return bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus',
                             'NameHasOwner', GLib.Variant('(s)', (name,)), None,
                             Gio.DBusCallFlags.NO_AUTO_START, 1000, None).unpack()[0]

    with ExitStack() as stack:
        # Leave room for Hyprland's instance signature in the Unix socket path.
        runtime = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix='hn-', dir='/tmp')))
        os.environ['XDG_RUNTIME_DIR'] = str(runtime)
        compositor = stack.enter_context(process(root, 'Hyprland', '--config', str(config),
                                                 env={**os.environ, 'WAYLAND_DISPLAY': str(args.parent_socket)}))

        def compositor_socket():
            if compositor.poll() is not None:
                raise RuntimeError(f'Nested Hyprland exited with status {compositor.returncode}')
            return next(iter(runtime.glob('hypr/*/.socket.sock')), None)

        ipc = wait_for('nested Hyprland IPC socket', compositor_socket)
        os.environ['HYPRLAND_INSTANCE_SIGNATURE'] = ipc.parent.name
        wayland = wait_for('nested Wayland display',
                          lambda: next((path for path in runtime.glob('wayland-*') if path.is_socket()), None))
        os.environ['WAYLAND_DISPLAY'] = wayland.name
        for executable, name in (
                ('xdg-desktop-portal-hyprland', 'org.freedesktop.impl.portal.desktop.hyprland'),
                ('xdg-desktop-portal', PORTAL)):
            stack.enter_context(process(root, str(args.portal_libexec / executable)))
            wait_for(name, lambda: name_has_owner(name))
        exercise_portal(bus)
    print('Hyprland GlobalShortcuts smoke passed (bind, list, press, release, close)')


if __name__ == '__main__':
    main()
