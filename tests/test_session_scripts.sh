#!/usr/bin/env bash
set -euo pipefail

source_dir="${1:?source directory required}"
test_root="$(mktemp -d)"
trap 'rm -rf -- "${test_root}"' EXIT
fake_bin="${test_root}/bin"
log_file="${test_root}/calls"
mkdir -p "${fake_bin}"

make_fake() {
  local name="$1"
  local body="$2"
  printf '#!/usr/bin/env bash\nset -euo pipefail\n%s\n' "${body}" >"${fake_bin}/${name}"
  chmod +x "${fake_bin}/${name}"
}

make_compositor() {
  local name="$1"
  make_fake "${name}" 'printf "compositor=%s desktop=%s session=%s type=%s menu=%s cursor=%s configdirs=%s qt=%s quick=%s style=%s hypr=%s sway=%s i3=%s sudo=%s ssh=%s prompt=%s\n" "${0##*/}" "${XDG_CURRENT_DESKTOP-}" "${XDG_SESSION_DESKTOP-}" "${XDG_SESSION_TYPE-}" "${XDG_MENU_PREFIX-}" "${XCURSOR_THEME-}" "${XDG_CONFIG_DIRS-}" "${QT_QPA_PLATFORMTHEME-}" "${QT_QUICK_CONTROLS_STYLE-}" "${QT_STYLE_OVERRIDE-}" "${HYPRLAND_INSTANCE_SIGNATURE-}" "${SWAYSOCK-}" "${I3SOCK-}" "${SUDO_ASKPASS-}" "${SSH_ASKPASS-}" "${SSH_ASKPASS_PROMPT-}" >>"${TEST_LOG}"'
}

make_compositor Hyprland
make_compositor sway
make_compositor labwc
make_fake uwsm 'printf "uwsm %s desktop=%s cursor=%s\n" "$*" "${XDG_CURRENT_DESKTOP-}" "${XCURSOR_THEME-}" >>"${TEST_LOG}"'
make_fake dbus-update-activation-environment 'printf "dbus %s\n" "$*" >>"${TEST_LOG}"'
make_fake holonight-session-state '
if [[ "$1" == probe ]]; then printf "unmanaged\n"; else
  while IFS= read -r entry; do [[ -z "$entry" ]] || printf "%s\0" "$entry"; done <<<"${FAKE_SYSTEMD_ENV-}"
fi'
make_fake systemctl '
if [[ "$*" == "--user show-environment" ]]; then
  printf "%s\n" "${FAKE_SYSTEMD_ENV-}"
elif [[ "$*" == "--user show --property=Id --value dbus.service" ]]; then
  printf "%s\n" "${FAKE_DBUS_SERVICE:-dbus.service}"
else
  printf "systemctl %s\n" "$*" >>"${TEST_LOG}"
fi'
make_fake holonight-shell 'printf "shell desktop=%s hypr=%s hyprcmd=%s sway=%s i3=%s style=%s\n" "${XDG_CURRENT_DESKTOP-}" "${HYPRLAND_INSTANCE_SIGNATURE-}" "${HYPRLAND_CMD-}" "${SWAYSOCK-}" "${I3SOCK-}" "${QT_STYLE_OVERRIDE-}" >>"${TEST_LOG}"'
make_fake sleep ':'
ln -s /usr/bin/bash "${fake_bin}/bash"

make_adapter() {
  make_fake holonight-appearance-adapter '
printf "adapter %s\n" "$*" >>"${TEST_LOG}"
case "${ADAPTER_MODE:-ok}" in
  ok) printf "%s\n" "${ADAPTER_VALUE:-CanonicalCursor}" ;;
  fail) exit 4 ;;
  empty) : ;;
  multiline) printf "one\ntwo\n" ;;
  control) printf "bad\tvalue\n" ;;
  oversized) printf "%05000d\n" 0 ;;
esac'
}

assert_line() {
  grep -Fqx "$1" "${log_file}" || { printf 'missing log line: %s\n' "$1" >&2; exit 1; }
}

assert_match() {
  grep -F "$1" "${log_file}" >/dev/null || { printf 'missing log text: %s\n' "$1" >&2; exit 1; }
}

run_session() {
  local compositor="$1"
  local mode="$2"
  shift 2
  env -i HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" HOME="${test_root}/home" \
    HOLONIGHT_PORTAL_CONFIG_DIR="${test_root}/installed/share/holonight/xdg" \
    HOLONIGHT_SESSION_MODE="${mode}" HOLONIGHT_ASKPASS_BINDIR="${test_root}/installed/bin" \
    "$@" "${source_dir}/scripts/holonight-session" "${compositor}"
}

make_adapter

for compositor in hyprland sway; do
  : >"${log_file}"
  run_session "${compositor}" direct XDG_CONFIG_HOME="${test_root}/xdg" \
    HOLONIGHT_APPEARANCE_FILE="${test_root}/override.toml" QT_QPA_PLATFORMTHEME=UserQt \
    QT_QUICK_CONTROLS_STYLE=UserQuick QT_STYLE_OVERRIDE=UserWidgets XDG_SESSION_TYPE=custom \
    XDG_SESSION_DESKTOP=UserDesktop XDG_MENU_PREFIX=user- XDG_CONFIG_DIRS=/user/xdg \
    HYPRLAND_INSTANCE_SIGNATURE=stale-hypr HYPRLAND_CMD=stale-command SWAYSOCK=stale-sway I3SOCK=stale-i3
  assert_line "adapter query --appearance ${test_root}/override.toml --field cursor-theme"
  assert_line "adapter apply --appearance ${test_root}/override.toml --json"
  apply_line="$(grep -nF 'adapter apply --appearance' "${log_file}" | head -1 | cut -d: -f1)"
  import_line="$(grep -nF 'systemctl --user import-environment' "${log_file}" | head -1 | cut -d: -f1)"
  compositor_line="$(grep -nF 'compositor=' "${log_file}" | head -1 | cut -d: -f1)"
  [[ "${import_line}" -lt "${apply_line}" && "${apply_line}" -lt "${compositor_line}" ]]
  if [[ "${compositor}" == hyprland ]]; then
    assert_match "compositor=Hyprland desktop=HoloNight-Hyprland:HoloNight:Hyprland session=UserDesktop type=custom menu=user- cursor=CanonicalCursor configdirs=${test_root}/installed/share/holonight/xdg:/user/xdg qt=UserQt quick=UserQuick style=UserWidgets hypr=stale-hypr sway= i3="
    assert_match "dbus --systemd SWAYSOCK= I3SOCK="
    assert_match "systemctl --user unset-environment SWAYSOCK I3SOCK"
  else
    assert_match "compositor=sway desktop=HoloNight-Sway:HoloNight:sway session=UserDesktop type=custom menu=user- cursor=CanonicalCursor configdirs=${test_root}/installed/share/holonight/xdg:/user/xdg qt=UserQt quick=UserQuick style=UserWidgets hypr= sway=stale-sway i3=stale-i3"
    assert_match "dbus --systemd HYPRLAND_INSTANCE_SIGNATURE= HYPRLAND_CMD="
    assert_match "systemctl --user unset-environment HYPRLAND_INSTANCE_SIGNATURE HYPRLAND_CMD"
  fi
  assert_match "sudo=${test_root}/installed/bin/holonight-sudo-askpass ssh=${test_root}/installed/bin/holonight-ssh-askpass prompt="
  assert_match "dbus --systemd WAYLAND_DISPLAY DISPLAY XDG_CURRENT_DESKTOP"
  assert_match "SUDO_ASKPASS SSH_ASKPASS"
  assert_match "systemctl --user import-environment WAYLAND_DISPLAY DISPLAY XDG_CURRENT_DESKTOP"
  if grep -F 'dbus --systemd WAYLAND_DISPLAY' "${log_file}" | grep -Fq QT_STYLE_OVERRIDE; then
    printf 'QT_STYLE_OVERRIDE must not be imported\n' >&2
    exit 1
  fi
done

: >"${log_file}"
run_session sway direct XDG_CONFIG_HOME="${test_root}/xdg"
assert_match "qt=holonight quick= style="
assert_line "dbus --systemd HYPRLAND_INSTANCE_SIGNATURE= HYPRLAND_CMD= LABWC_PID= HOLONIGHT_SESSION_RUN_DIR= HOLONIGHT_LABWC_VARIANT= HOLONIGHT_LABWC_CONFIG_DIR= HOLONIGHT_LABWC_PACKAGED_CONFIG_DIR= HOLONIGHT_LABWC_EFFECTIVE_CONFIG= QT_QUICK_CONTROLS_STYLE="
assert_line "systemctl --user unset-environment HYPRLAND_INSTANCE_SIGNATURE HYPRLAND_CMD LABWC_PID HOLONIGHT_SESSION_RUN_DIR HOLONIGHT_LABWC_VARIANT HOLONIGHT_LABWC_CONFIG_DIR HOLONIGHT_LABWC_PACKAGED_CONFIG_DIR HOLONIGHT_LABWC_EFFECTIVE_CONFIG QT_QUICK_CONTROLS_STYLE"
assert_line "adapter query --appearance ${test_root}/xdg/holonight/appearance.toml --field cursor-theme"
assert_line "adapter apply --appearance ${test_root}/xdg/holonight/appearance.toml --json"

: >"${log_file}"
run_session sway direct FAKE_DBUS_SERVICE=dbus-broker.service
assert_line "systemctl --user unset-environment HYPRLAND_INSTANCE_SIGNATURE HYPRLAND_CMD LABWC_PID HOLONIGHT_SESSION_RUN_DIR HOLONIGHT_LABWC_VARIANT HOLONIGHT_LABWC_CONFIG_DIR HOLONIGHT_LABWC_PACKAGED_CONFIG_DIR HOLONIGHT_LABWC_EFFECTIVE_CONFIG QT_QUICK_CONTROLS_STYLE"
if grep -Eq '^dbus .*QT_QUICK_CONTROLS_STYLE=' "${log_file}"; then
  printf 'The broker must inherit the unset systemd selector\n' >&2
  exit 1
fi

for mode in fail empty multiline control oversized; do
  : >"${log_file}"
  run_session hyprland direct ADAPTER_MODE="${mode}" XCURSOR_THEME=Inherited
  assert_match "compositor=Hyprland desktop=HoloNight-Hyprland:HoloNight:Hyprland session=Hyprland type=wayland menu=hyprland- cursor=Inherited"
done

: >"${log_file}"
run_session sway direct ADAPTER_MODE=fail >"${test_root}/stdout" 2>"${test_root}/stderr"
assert_match "compositor=sway"
grep -Fq 'appearance reconciliation failed; session startup will continue' "${test_root}/stderr"

mv "${fake_bin}/holonight-appearance-adapter" "${fake_bin}/adapter-away"
: >"${log_file}"
env -i HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}" TEST_LOG="${log_file}" HOME="${test_root}/home" XCURSOR_THEME=Inherited \
  HOLONIGHT_SESSION_MODE=direct /usr/bin/bash "${source_dir}/scripts/holonight-session" sway
assert_match "compositor=sway desktop=HoloNight-Sway:HoloNight:sway session=sway type=wayland menu=sway- cursor=Inherited"
mv "${fake_bin}/adapter-away" "${fake_bin}/holonight-appearance-adapter"

# Managed startup is covered by test_managed_sessions.py with isolated services.
for args in '' 'river' 'hyprland extra'; do
  read -r -a argv <<<"${args}"
  if env -i HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" \
    "${source_dir}/scripts/holonight-session" "${argv[@]}" >"${test_root}/stdout" 2>"${test_root}/stderr"; then
    printf 'invalid compositor arguments unexpectedly succeeded: %s\n' "${args}" >&2
    exit 1
  fi
done

if run_session hyprland invalid >"${test_root}/stdout" 2>"${test_root}/stderr"; then
  printf 'invalid session mode unexpectedly succeeded\n' >&2
  exit 1
fi
grep -Fq 'unknown HOLONIGHT_SESSION_MODE=invalid' "${test_root}/stderr"

mv "${fake_bin}/sway" "${fake_bin}/sway-away"
if env -i HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}" TEST_LOG="${log_file}" HOME="${test_root}/home" HOLONIGHT_SESSION_MODE=direct \
  /usr/bin/bash "${source_dir}/scripts/holonight-session" sway >"${test_root}/stdout" 2>"${test_root}/stderr"; then
  printf 'missing compositor unexpectedly succeeded\n' >&2
  exit 1
fi
grep -Fq 'sway was not found in PATH' "${test_root}/stderr"
mv "${fake_bin}/sway-away" "${fake_bin}/sway"

for desktop in 'HoloNight-Hyprland:HoloNight:Hyprland' 'HoloNight-Sway:HoloNight:sway'; do
  : >"${log_file}"
  if [[ "${desktop}" == *Hyprland ]]; then
    marker_env=$'HYPRLAND_INSTANCE_SIGNATURE=sig\nHYPRLAND_CMD=hyprctl\nSWAYSOCK=stale-sway\nI3SOCK=stale-i3'
    expected='shell desktop=HoloNight-Hyprland:HoloNight:Hyprland hypr=sig hyprcmd=hyprctl sway= i3= style='
  else
    marker_env=$'HYPRLAND_INSTANCE_SIGNATURE=stale-hypr\nHYPRLAND_CMD=stale-command\nSWAYSOCK=/run/sway.sock\nI3SOCK=/run/i3.sock'
    expected='shell desktop=HoloNight-Sway:HoloNight:sway hypr= hyprcmd= sway=/run/sway.sock i3=/run/i3.sock style='
  fi
  FAKE_SYSTEMD_ENV="WAYLAND_DISPLAY=wayland-9
XDG_CURRENT_DESKTOP=${desktop}
${marker_env}
QT_STYLE_OVERRIDE=Unsupported" env HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" \
    HOLONIGHT_SHELL_EXECUTABLE="${fake_bin}/holonight-shell" HOLONIGHT_SHELL_SYSTEMD_ENV_TIMEOUT=0 "${source_dir}/scripts/holonight-shell-systemd"
  assert_line "${expected}"
done

# A stale marker from the non-selected compositor is insufficient.
: >"${log_file}"
FAKE_SYSTEMD_ENV=$'WAYLAND_DISPLAY=wayland-9\nXDG_CURRENT_DESKTOP=HoloNight-Sway:HoloNight:sway\nHYPRLAND_INSTANCE_SIGNATURE=stale' \
  env HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" HOLONIGHT_SHELL_EXECUTABLE="${fake_bin}/holonight-shell" HOLONIGHT_SHELL_SYSTEMD_ENV_TIMEOUT=0 \
  "${source_dir}/scripts/holonight-shell-systemd" >/dev/null 2>&1 || true
if grep -Fq 'shell ' "${log_file}"; then
  printf 'wrapper accepted the wrong compositor marker\n' >&2
  exit 1
fi

# labwc direct startup preserves user configuration and clears foreign markers.
: >"${log_file}"
run_session labwc direct HYPRLAND_INSTANCE_SIGNATURE=stale SWAYSOCK=stale I3SOCK=stale
assert_match 'compositor=labwc desktop=HoloNight-Labwc:HoloNight:labwc session=labwc type=wayland menu=labwc-'
assert_match 'hypr= sway= i3='
assert_match 'systemctl --user unset-environment HYPRLAND_INSTANCE_SIGNATURE HYPRLAND_CMD SWAYSOCK I3SOCK'
assert_match 'dbus --systemd HYPRLAND_INSTANCE_SIGNATURE= HYPRLAND_CMD= SWAYSOCK= I3SOCK='
for compositor in hyprland sway; do
  : >"${log_file}"
  run_session "${compositor}" direct LABWC_PID=1234
  grep -E 'systemctl --user unset-environment .*LABWC_PID' "${log_file}"
  grep -E 'dbus --systemd .*LABWC_PID=' "${log_file}"
done
make_fake holonight-shell 'printf "labwc=%s hypr=%s sway=%s i3=%s\n" "${LABWC_PID-}" "${HYPRLAND_INSTANCE_SIGNATURE-}" "${SWAYSOCK-}" "${I3SOCK-}" >>"${TEST_LOG}"'
for marker in '' 'abc' '-42' '1234'; do
  : >"${log_file}"
  if FAKE_SYSTEMD_ENV="WAYLAND_DISPLAY=wayland-9
XDG_CURRENT_DESKTOP=HoloNight-Labwc:HoloNight:labwc
LABWC_PID=${marker}
HYPRLAND_INSTANCE_SIGNATURE=stale
SWAYSOCK=stale
I3SOCK=stale" env HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" \
    HOLONIGHT_SHELL_EXECUTABLE="${fake_bin}/holonight-shell" HOLONIGHT_SHELL_SYSTEMD_ENV_TIMEOUT=0 \
    "${source_dir}/scripts/holonight-shell-systemd" >"${test_root}/stdout" 2>"${test_root}/stderr"; then
    [[ "${marker}" == 1234 ]]
    assert_line 'labwc=1234 hypr= sway= i3='
  else
    [[ "${marker}" != 1234 ]]
    ! grep -q 'labwc=' "${log_file}"
  fi
done
# A PID without a Wayland display is not ready either.
: >"${log_file}"
if FAKE_SYSTEMD_ENV=$'XDG_CURRENT_DESKTOP=labwc\nLABWC_PID=1234' \
  env HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}:/usr/bin:/bin" TEST_LOG="${log_file}" \
  HOLONIGHT_SHELL_EXECUTABLE="${fake_bin}/holonight-shell" HOLONIGHT_SHELL_SYSTEMD_ENV_TIMEOUT=0 \
  "${source_dir}/scripts/holonight-shell-systemd" >/dev/null 2>&1; then
  echo 'wrapper accepted labwc without WAYLAND_DISPLAY' >&2
  exit 1
fi
[[ ! -s "${log_file}" ]]
mv "${fake_bin}/labwc" "${fake_bin}/labwc-away"
if env -i HOLONIGHT_SESSION_STATE_HELPER="${fake_bin}/holonight-session-state" PATH="${fake_bin}" TEST_LOG="${log_file}" HOME="${test_root}/home" HOLONIGHT_SESSION_MODE=direct \
  /usr/bin/bash "${source_dir}/scripts/holonight-session" labwc >"${test_root}/stdout" 2>"${test_root}/stderr"; then
  exit 1
fi
grep -Fq 'labwc was not found in PATH' "${test_root}/stderr"

printf 'session script tests passed\n'
