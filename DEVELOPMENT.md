# Development

Before changing shell surfaces and authentication, read the umbrella theme usage rules
([coordinated checkout](../docs/design/theme-usage.md) · [standalone](https://github.com/lebedenko/holonight/blob/main/docs/design/theme-usage.md)).

`task build` and `task test` call CMake and CTest directly. Install dependencies first;
CMake reports missing packages and never downloads them. Use `cmake --preset dev
-DCMAKE_PREFIX_PATH=/path/to/prefix` for an additional installed provider prefix.
The development preset enables tests; `release` stages optimized builds.
clangd uses `build/dev/compile_commands.json`.

Native tests support installed providers in `/usr` or an explicit development
prefix. They require system Python 3 (`/usr/bin` or `/bin`), Bubblewrap, D-Bus and
Sway. CTest uses system Python independently of the interpreter selected for build
tools, including in existing CMake caches. Tests use disposable HOME/XDG directories,
a private D-Bus without host activation, and hidden host sockets. Installed providers
remain readable; sibling repositories and prefixes remain read-only, while the shell
and an explicitly supplied external build directory remain writable.

The launch test stages the resolved Holonight QML tree and the linked HoloNight
Config library. It uses `readelf` to follow direct and transitive requirements for
`libholonight_appearance_runtime.so` and `libholonight_gtk_icon_cache.so` in the
library directory containing the selected `qt6/qml/Holonight` tree, even when the
cached QML path and development prefix differ. Missing required libraries fail
staging before launch. SONAME aliases and relative links survive relocation.
The test installs the shell into this stage and moves it. Native installed
launches mask the original and system fallback providers in a separate namespace;
build launches retain their configured providers. The fresh acceptance container
uses its existing isolation and does not require nested Bubblewrap. Logs remain in
`build/dev/uqc-launch-logs/`. For an external build, use
`/usr/bin/python3 scripts/run-isolated-test.py --hide-host --build-dir /path/to/build
ctest --test-dir /path/to/build --output-on-failure`.

## Quality checks

| When | Command | Coverage |
| --- | --- | --- |
| While editing | `task test -- -R PATTERN`, individual checks, or `task check:clang-tidy` | Affected native tests or pinned analysis of selected sources |
| Shell pull requests and release tags | `task check:quick` | Pinned C/C++ formatting, QML import policy, architecture boundaries and REUSE licensing |
| Local nightly | `task check:nightly` | Full `task check`, including pinned provider builds, Debug build, serial CTest, clang-tidy, QML checks and the installed package consumer |
| Release and integration milestones | `task check:integration -- --reuse` | Full nightly checks, Release staging and staged portal checks |

`task format` uses the same pinned formatter. The launcher requires Python 3, Git,
tar and Docker. Builds and clang-tidy use the container's CPU count by default.
Set `JOBS=4` to limit them. Native builds use Ninja defaults and accept
`CMAKE_BUILD_PARALLEL_LEVEL=4`.

Every launcher run writes `report.json` under ignored `build/acceptance/` with
the revision, dirty state, image, applicable provider revisions, phase timings
and outcome. The adjacent `acceptance.log` records diagnostics and tool versions.
Provider sources are cached under `build/sources/`.

To replay clang-tidy using a passing pinned check, nightly or integration run:

```bash
task check:clang-tidy -- --prepared build/acceptance/nightly-EXAMPLE \
  --file apps/shell/main.cpp
```

Omit `--file` to analyze all covered sources or repeat it for multiple files.
The launcher checks the image, provider pins and compilation database fingerprints,
takes a fresh source snapshot and mounts the prepared build and prefixes read-only.
Prepare a fresh build after changing CMake inputs, translation-unit paths or files
used to generate headers. The reused build supplies the original compile flags
and generated files.

### Nightly timer example

Use an isolated Shell checkout dedicated to the timer. Update its revision
between runs. Replace the example checkout path and set `JOBS` to suit the host.
Place these units under `~/.config/systemd/user/` when scheduling the check.

```ini
# holonight-shell-nightly.service
[Unit]
Description=HoloNight Shell nightly checks

[Service]
Type=oneshot
WorkingDirectory=%h/checkouts/holonight-shell-nightly
Environment=JOBS=8
ExecStart=/usr/bin/flock --nonblock %t/holonight-shell-nightly.lock /usr/bin/python3 scripts/ci/container.py nightly
```

```ini
# holonight-shell-nightly.timer
[Unit]
Description=Run HoloNight Shell checks nightly

[Timer]
OnCalendar=*-*-* 03:00:00
Persistent=true

[Install]
WantedBy=timers.target
```

An operator can activate it with `systemctl --user daemon-reload` and
`systemctl --user enable --now holonight-shell-nightly.timer`.

### Release preparation

Run pinned integration on the exact clean candidate for releases and changes to
packaging, runtime, or shared dependency contracts. `--reuse` accepts a passing
local report with the same clean revision, image and provider pins. The release
helper runs this check after committing the version bump and before creating the
tag. The tag workflow runs the lightweight pinned checks before publishing the
source archive. See [Releasing](RELEASING.md).

Standalone checks automatically acquire the exact sources in `scripts/ci/providers.json`.
For simultaneous provider/consumer development, explicitly run
`task check -- --siblings /path/to/umbrella`. This uses current sibling files, including
edits. Final umbrella integration uses its gitlinks; never substitute sibling mode for it.
Provider sources are built with ordinary CMake into a disposable prefix. QMarkdown is
an independently installed package in the shared image and is not owned by our installer.

Routine fixes need tests and a commit explanation. Substantial designs use one SDD;
cross-project work uses one umbrella contract note. Keep execution logs out of Git.
