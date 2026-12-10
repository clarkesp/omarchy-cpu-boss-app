# CPU Boss: guide for developers and AI agents

Read this before changing anything. It says what CPU Boss is, how the pieces
fit, where every file lives (in the repo and on the installed system), and how
to test **without hurting the machine or the desktop you are running on**.

- Repo: `~/Desktop/omarchy/omarchy-cpu-boss-app` (the widget's own repo for Omarchy's plugin directory sits beside it: `~/Desktop/omarchy/omarchy-cpu-boss-plugin`)
- GitHub: https://github.com/clarkesp/omarchy-cpu-boss-app
- Version: 1.1.0 (`VERSION` in `cpu-boss.pro`, `version` in
  `plugin/cpu-boss-panel/manifest.json`, `pkgver` in both PKGBUILDs: keep all four equal)
- Authors: clarkesp (developer), Claude (co-author)
- Machine history, troubleshooting log and fan findings:
  [docs/cpu-and-fan-notes.md](docs/cpu-and-fan-notes.md). Add to it when you learn something new.

## 1. What it is

The dev machine is a GMKtec M3 mini PC (Intel Core i5-12450H) running Omarchy
(Arch Linux + Hyprland). Out of the box it lets the CPU jump to ~100 °C as soon
as one core gets busy, then throttles hard. CPU Boss gives the user three
**modes** from an icon in the Omarchy top bar. Each mode is an Omarchy power
profile, and the faster two come with a **temperature guard**:

| Mode | Profile | Guard |
|---|---|---|
| quiet | power-saver | off |
| normal | balanced | under `normalTemp` (80 °C) |
| max | performance | under `maxTemp` (90 °C) |

The service follows the active profile, whoever set it, so normal and max
can never run unguarded. The guard can only make the CPU **slower or
cooler** than its factory limits, never faster or hotter. Quiet means factory
limits. Every boot starts in quiet (see "Why quiet at every boot" below).

## 2. How it fits together

```text
 Omarchy top bar (Quickshell)                 user session, no root
 ┌──────────────────────────────────┐
 │ chip icon + "52°"  ← click        │  plugin/cpu-boss-panel/Panel.qml
 │  └ drop-down panel: readings,     │    reads /run/cpu-boss/status.json every 1-2 s
 │    [Power-saver][Balanced][Perf.] │    runs `cpu-boss mode <m> --json`
 │    [Open CPU Boss] ───────────────┼──► `cpu-boss popup`
 └──────────────────────────────────┘        │ asks Hyprland for a float+centre rule
                                             ▼
 CPU Boss window (Qt Quick)  src/Main.qml + src/backend.cpp
   floating 480x720 in the middle of the screen, same controls

 `cpu-boss mode normal` ──► powerprofilesctl set balanced  (user, no root)
                                      │  power-profiles-daemon
                                      ▼  ActiveProfile on the system bus
 cpu-boss daemon  (systemd: cpu-boss.service, root)  src/daemon.cpp
   every 0.5 s: read profile → mode; read temperature → controller step → write limits
   status only: JSON over /run/cpu-boss/socket (nothing is set over it)
   writes /run/cpu-boss/status.json every 1 s
                     │  the ONLY part that writes hardware
                     ▼
 /sys/class/powercap/intel-rapl*:0/constraint_{0,1}_power_limit_uw  (PL1/PL2, µW)
 /sys/devices/system/cpu/cpufreq/policy*/scaling_max_freq           (kHz)
 /sys/class/thermal/thermal_zone*/temp  (type x86_pkg_temp, m°C)    read only
```

One binary, `cpu-boss`, plays every role:

| Command | Role |
|---|---|
| `cpu-boss` / `cpu-boss open` | the window (QGuiApplication) |
| `cpu-boss popup` | the window as a centred floating pop-up; focuses it if already open |
| `cpu-boss status [--json]` | print mode, readings, guard |
| `cpu-boss mode quiet\|normal\|max` | switch the power profile for this session, wait for the service to follow |
| `cpu-boss bar install` / `uninstall` | put the bar icon on / take it off |
| `cpu-boss daemon [--sysfs --socket --status --state]` | the root service |

### The control loop (src/controller.cpp)

Every 0.5 s the daemon reads the profile (`Daemon::followProfile`, D-Bus
`org.freedesktop.UPower.PowerProfiles` `ActiveProfile`, 200 ms timeout). A
change of mode restarts the controller at the factory ceiling. No answer
counts as "unknown", guarded like normal. Then, unless in quiet, it reads the
package temperature and moves the power cap:

- at or over the limit: cap down 1 W
- 3 °C or more over: cap down 3 W
- 4 °C or more under: cap up 0.5 W
- never above the factory limit, never below 5 W

The fan is **read, never driven**. `Hardware::fanSpeed()` takes the fastest
hwmon `fan*_input` or ACPI `fan_speed_rpm`; status has `fanSpeed` (RPM, or
`null` when the machine reports none, as on the M3, whose embedded controller
runs the fan). Don't add fan control: on this hardware it would mean writing EC
registers, which can leave the fan off.

The same number is written to PL1 (long term) and PL2 (short term), on every
package zone, so bursts are capped too. Without RAPL (AMD) it moves the speed
cap instead.

### Worked example

The user clicks **Balanced** in the panel (mode `normal`):

1. The panel runs `cpu-boss mode normal --json`.
2. The CLI runs `powerprofilesctl set balanced` and
   `omarchy-shell -q battery refreshPowerProfile` (so Omarchy's own bar
   updates), then polls the service's status until `mode` is `normal`.
3. On its next tick the daemon reads `balanced`, switches to normal, and
   starts the guard at the factory ceiling (45 W on this machine).
4. A compile starts and the package reaches 83 °C, 3 over the 80 limit. Each
   tick takes 3 W off: 42, 39, 36 W… until it drops under 83, then 1 W per
   tick until it is under 80. The same number goes to PL1 and PL2, each
   capped at its own factory value.
5. The temperature falls to 76 °C (4 under), and the cap climbs back 0.5 W
   per tick toward 45 W.
6. The bar chip shows the live temperature throughout, in the alert colour
   while it is over 80, and the panel says "Cooling to 80 °C".
7. The user clicks **Power-saver**, or `systemctl stop cpu-boss` runs, or the package
   is removed. The daemon writes back the factory values recorded on first
   run, `/var/lib/cpu-boss/factory.json`: `{"powerLong":35,"powerShort":45,"speedMax":4400}`.

### Why quiet at every boot

Omarchy's `omarchy-powerprofiles-set` saves the profile in
`~/.local/state/omarchy/powerprofiles/ac`, and `omarchy-powerprofiles-init`
puts it back at every login. `cpu-boss mode` calls `powerprofilesctl`
directly so it does **not** save, and the saved profile stays power-saver:
every boot starts quiet. If the user picks a profile in Omarchy's own menu,
that one is saved and restored at boot; the guard still follows it. Don't
"fix" `cpu-boss mode` to use Omarchy's command.

## 3. Where everything lives

### Repo

| Path | What |
|---|---|
| `cpu-boss.pro` | qmake project (Qt 6, C++20), version |
| `src/main.cpp` | picks CLI or GUI |
| `src/cli.{h,cpp}` | every command, `mode`, `bar install`, `popup` |
| `src/daemon.{h,cpp}` | root service: socket, status file, factory restore, signals |
| `src/controller.{h,cpp}` | the step controller above |
| `src/hardware.{h,cpp}` | all sysfs reads and writes; takes a root path so tests use a fake `/sys` |
| `src/settings.{h,cpp}` | modes and profiles, the guard temperatures, atomic JSON files |
| `src/client.{h,cpp}` | talks to the socket (`CPU_BOSS_SOCKET` overrides the path) |
| `src/backend.{h,cpp}` | the window's QObject: polls status, sends changes |
| `src/Main.qml` | the window layout and shortcuts |
| `src/theme.*`, `src/translator.*`, `src/i18n/*.json` | Omarchy theme and language, live |
| `plugin/cpu-boss-panel/` | the bar widget (id `io.github.clarkesp.cpu-boss`): `manifest.json`, `Panel.qml`, `Model.js`, `i18n/`, and the `README.md` for its own repo. `bin/sync-plugin` copies it to [omarchy-cpu-boss-plugin](https://github.com/clarkesp/omarchy-cpu-boss-plugin) for Omarchy's plugin directory |
| `systemd/cpu-boss.service` | the sandboxed root service |
| `pkgbuild/` | local PKGBUILD, install hooks, `.desktop`, icon |
| `packaging/omarchy-pkgs/cpu-boss/` | the files to offer to omacom/omarchy-pkgs |
| `tests/` | Qt Test suite (runs against a fake `/sys`) |
| `docs/cpu-and-fan-notes.md` | troubleshooting log, fan findings, quick checks |
| `GMKtec-M3-overheating-report.{pdf,docx}` | warranty report for GMKtec (personal, not part of the app) |
| `bin/build`, `bin/test`, `bin/install`, `bin/uninstall`, `bin/package-files`, `bin/fake-sys`, `bin/sync-plugin` | scripts (`sync-plugin` copies the widget to the plugin repo) |

### Installed system (package `cpu-boss`)

| Path | What |
|---|---|
| `/usr/bin/cpu-boss` | the binary |
| `/usr/lib/systemd/system/cpu-boss.service` | the service |
| `/usr/share/cpu-boss/omarchy-plugin/cpu-boss-panel/` | packaged bar widget |
| `~/.config/omarchy/plugins/io.github.clarkesp.cpu-boss` | symlink to the packaged widget, made by `cpu-boss bar install` (or a real folder, if the user added the plugin from Omarchy's plugin directory; bar install then uses it) |
| `~/.config/omarchy/shell.json` | bar layout; `io.github.clarkesp.cpu-boss` sits in `bar.layout.right` before `omarchy.power` |
| `/usr/share/applications/cpu-boss.desktop` | launcher entry (`Exec=cpu-boss popup`) |
| `/run/cpu-boss/socket`, `/run/cpu-boss/status.json` | live socket and status (gone when stopped) |
| `/var/lib/cpu-boss/config.json`, `factory.json` | guard temperatures (`normalTemp`, `maxTemp`) and factory limits |

Logs: `journalctl -u cpu-boss -b`.

## 4. Testing safely

This machine is the one we develop on. A mistake must never crash the OS,
lock up the desktop, or leave the CPU crippled. Work through these levels in
order and only move down when the level above passes.

### Golden rules

1. **Never write to `/sys` by hand** (`echo … > /sys/...`, `tee`, `sudo sh -c`).
   Only the daemon writes hardware, and only through the clamped
   `Hardware::setPowerLimits` / `setMaxSpeed`.
2. **Never raise anything above the factory values** (35 W / 45 W / 4.4 GHz on
   this machine). The code refuses to; do not "fix" that.
3. **Never touch** the fan (read only), the embedded controller (`ec_sys`, `/dev/port`), voltages, `intel_pstate` settings, `/dev/cpu/*/msr`,
   the BIOS, or `/usr/share/omarchy/`.
4. **Develop against the fake `/sys`.** Use the real hardware only for the
   final check, through the installed service.
5. **Don't restart the shell or Hyprland in a loop.** One
   `omarchy restart shell` is fine; never `killall quickshell` or `hyprctl reload`
   without a reason. Plugin edits under `~/.config/omarchy/plugins/` hot-reload,
   but `sed -i` breaks the file watch: use a normal editor, or restart the shell once.
6. **Agents: ask the user before anything with `sudo`,** `pacman`, `systemctl`,
   or a push. `sudo` needs a real terminal; an agent can't type the password.
7. **Keep a way back open** (section 5) before testing on real hardware.

### Level 1: unit tests (no hardware, no root)

```sh
bin/test        # builds tests/, runs the Qt tests offscreen against a temp fake /sys and a fake profile
```

### Level 2: the real daemon on a fake CPU (no root)

```sh
bin/build
D=/tmp/cpu-boss-dev
bin/fake-sys $D                  # FAKE_FAN_RPM=1450 bin/fake-sys $D adds a fan that reports RPM
build/cpu-boss daemon --sysfs $D/sys --socket $D/socket --status $D/status.json --state $D/state &
export CPU_BOSS_SOCKET=$D/socket

build/cpu-boss status            # reads the REAL profile over D-Bus (read only)
kill %1; cat $D/sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # 35000000
```

That last line is the most important check: **stopping must restore factory**.

The dev daemon reads the machine's real profile, so `cpu-boss mode` would
switch the real one: leave that for level 4. The guard's behaviour in each
mode is covered by `daemonFollowsTheProfile` in the tests, with a fake profile.

### Level 3: the window and bar against the fake daemon

```sh
CPU_BOSS_SOCKET=$D/socket build/cpu-boss open      # window talks to the fake daemon
```

For screenshots without touching the desktop, load `qrc:/Main.qml` offscreen
with `QT_QPA_PLATFORM=offscreen` and `QT_FORCE_STDERR_LOGGING=1`. The bar
widget always reads the real `/run/cpu-boss/status.json`, so check it at level 4.

### Level 4: the installed package on the real CPU

The user runs this in a real terminal (Super + Return), not through an agent:

```sh
bin/install                       # build, test, makepkg -fsi, enable service, bar icon
cpu-boss status                   # read only, safe any time
```

Then try one change at a time and watch it:

```sh
cpu-boss mode normal
# 60 s load on 8 threads, sampling the guard every 3 s (it should hold under 80 °C):
for i in $(seq 8); do timeout 60 sh -c 'while :; do :; done' & done
for t in $(seq 20); do jq -c '{mode,temperature,power,appliedPowerLimit,holding}' /run/cpu-boss/status.json; sleep 3; done
cpu-boss mode quiet
cat /sys/class/powercap/intel-rapl:0/constraint_1_power_limit_uw   # 45000000 again
```

Switching modes is a profile change, as safe as Omarchy's own menu. End a
test in quiet, so the session is back where every boot starts.

### Testing the pop-up

`build/cpu-boss popup` opens the window floating and centred, at 480×720.
Run it twice: the second call should focus the window, not open another
(`hyprctl clients -j | jq '[.[]|select(.class=="cpu-boss")]|length'` → 1).

## 5. If something goes wrong

From most to least gentle:

```sh
cpu-boss mode quiet                   # power-saver, guard off, factory limits now
sudo systemctl stop cpu-boss          # stops the service; it restores factory on the way out
cpu-boss bar uninstall                # icon off the bar if the shell misbehaves
omarchy restart shell                 # reload the bar once
bin/uninstall                         # remove everything (restores factory first)
```

A reboot always resets the RAPL and cpufreq limits to firmware values. The
service starts at every boot and follows whatever profile is active; the
session starts in quiet because Omarchy restores power-saver at login.
Even if all of that failed, the CPU's own 100 °C protection keeps working,
because CPU Boss never touches it.

## 6. Making changes

- C++ owns logic, QML owns layout. Comments explain why, in full sentences.
- The mode is the power profile and nothing else: don't add an on/off or a
  saved mode to the daemon, or the two can disagree. The user asked for the
  three profile buttons only, with no adjustments: don't bring sliders back.
  The buttons use Omarchy's own labels and icons (`power.profile*` keys),
  copied from its power panel, so the two look the same.
- Every visible string goes through `qsTr()` / `strings.t()`, with English and
  Portuguese in the `i18n/*.json` files.
- New hardware writes go only in `src/hardware.cpp`, clamped to what the
  hardware reports, with a test in `tests/cpu-boss_tests.cpp` against the fake tree.
- After a change: `bin/test`, then level 2, then ask the user to run `bin/install`.
- Commit messages are short and imperative ("Open the window as a pop-up").

## 7. Releasing and offering to Omarchy

1. Verify level 4 on the real machine.
2. Bump the version in the four places listed at the top, commit, then
   `git tag v1.0.0 && git push --tags`, and create a GitHub release.
3. Put the release tarball's sha256 in `packaging/omarchy-pkgs/cpu-boss/PKGBUILD`.
4. Open a PR to omacom/omarchy-pkgs adding `pkgbuilds/cpu-boss/`. Do this only
   when the user asks. Whether Omarchy ships it is up to its maintainers.
