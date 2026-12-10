# CPU Boss: guide for developers and AI agents

Read this before changing anything. It says what CPU Boss is, how the pieces
fit, where every file lives (in the repo and on the installed system), and how
to test **without hurting the machine or the desktop you are running on**.

- Repo: `~/Desktop/MadeByUplift/omarchy-tools-project/tools/omarchy-cpu-boss-app`
- GitHub: https://github.com/clarkesp/omarchy-cpu-boss-app
- Version: 1.0.0 (`VERSION` in `cpu-boss.pro`, `version` in
  `plugin/cpu-boss-panel/manifest.json`, `pkgver` in both PKGBUILDs: keep all four equal)
- Authors: clarkesp (developer), Claude (co-author)
- Machine history, troubleshooting log and fan findings:
  [docs/cpu-and-fan-notes.md](docs/cpu-and-fan-notes.md). Add to it when you learn something new.

## 1. What it is

The dev machine is a GMKtec M3 mini PC (Intel Core i5-12450H) running Omarchy
(Arch Linux + Hyprland). Out of the box it lets the CPU jump to ~100 °C as soon
as one core gets busy, then throttles hard. CPU Boss lets the user pick a
**maximum temperature**, a **power limit** (watts) and a **maximum speed** (GHz)
from an icon in the Omarchy top bar, and holds the CPU under them.

It can only make the CPU **slower or cooler** than its factory limits, never
faster or hotter. Off means factory limits.

## 2. How it fits together

```text
 Omarchy top bar (Quickshell)                 user session, no root
 ┌──────────────────────────────────┐
 │ chip icon + "52°"  ← click        │  plugin/cpu-boss-panel/Panel.qml
 │  └ drop-down panel: on/off,       │    reads /run/cpu-boss/status.json every 1-2 s
 │    sliders, presets,              │    runs `cpu-boss set ... --json` to change things
 │    [Open CPU Boss] ───────────────┼──► `cpu-boss popup`
 └──────────────────────────────────┘        │ asks Hyprland for a float+centre rule
                                             ▼
 CPU Boss window (Qt Quick)  src/Main.qml + src/backend.cpp
   floating 480x720 in the middle of the screen, same controls
                     │  JSON over the socket /run/cpu-boss/socket
                     ▼
 cpu-boss daemon  (systemd: cpu-boss.service, root)  src/daemon.cpp
   every 0.5 s: read temperature → controller step → write limits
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
| `cpu-boss status [--json]` | print readings and limits |
| `cpu-boss on` / `off` | switch limits on / back to factory |
| `cpu-boss set temp-limit=80 power-limit=20 max-speed=2.5` | change limits (`off` = no cap) |
| `cpu-boss preset quiet\|balanced\|full` | 75 °C/15 W, 85 °C/25 W, 95 °C/no cap (sets limits, does not switch on) |
| `cpu-boss bar install` / `uninstall` | put the bar icon on / take it off |
| `cpu-boss daemon [--sysfs --socket --status --state]` | the root service |

### The control loop (src/controller.cpp)

Every 0.5 s the daemon reads the package temperature and moves the power cap:

- at or over the limit: cap down 1 W
- 3 °C or more over: cap down 3 W
- 4 °C or more under: cap up 0.5 W
- never above the user's power limit (or factory if none), never below 5 W

The fan is **read, never driven**. `Hardware::fanSpeed()` takes the fastest
hwmon `fan*_input` or ACPI `fan_speed_rpm`; status has `fanSpeed` (RPM, or
`null` when the machine reports none, as on the M3, whose embedded controller
runs the fan). Don't add fan control: on this hardware it would mean writing EC
registers, which can leave the fan off.

The same number is written to PL1 (long term) and PL2 (short term), on every
package zone, so bursts are capped too. Without RAPL (AMD) it moves the speed
cap instead.

### Worked example

The user clicks **Balanced** and switches CPU Boss on:

1. The panel runs `cpu-boss preset balanced --json`, then `cpu-boss on --json`.
2. The CLI sends `{"cmd":"preset","name":"balanced"}` and
   `{"cmd":"set","settings":{"enabled":true}}`, each one line of JSON, to
   `/run/cpu-boss/socket`. The daemon checks the caller is root or in `wheel`
   (SO_PEERCRED), saves `/var/lib/cpu-boss/config.json`, and answers with
   the new status.
3. The daemon writes 25 000 000 µW to PL1 and PL2. The CPU now idles as before
   but can never draw more than 25 W.
4. A compile starts and the package reaches 88 °C, 3 over the 85 limit. Each
   tick takes 3 W off: 22, 19, 16 W… until it drops under 88, then 1 W per
   tick until it is under 85.
5. The temperature falls to 80 °C (4 under), and the cap climbs back 0.5 W per
   tick up to 25 W.
6. The bar chip shows the live temperature throughout, in the alert colour
   while it is over 85.
7. The user switches off, or `systemctl stop cpu-boss` runs, or the package is
   removed. The daemon writes back the factory values recorded on first run,
   `/var/lib/cpu-boss/factory.json`: `{"powerLong":35,"powerShort":45,"speedMax":4400}`.

## 3. Where everything lives

### Repo

| Path | What |
|---|---|
| `cpu-boss.pro` | qmake project (Qt 6, C++20), version |
| `src/main.cpp` | picks CLI or GUI |
| `src/cli.{h,cpp}` | every command, `bar install`, `popup` |
| `src/daemon.{h,cpp}` | root service: socket, status file, factory restore, signals |
| `src/controller.{h,cpp}` | the step controller above |
| `src/hardware.{h,cpp}` | all sysfs reads and writes; takes a root path so tests use a fake `/sys` |
| `src/settings.{h,cpp}` | limits, ranges, presets, atomic JSON files |
| `src/client.{h,cpp}` | talks to the socket (`CPU_BOSS_SOCKET` overrides the path) |
| `src/backend.{h,cpp}` | the window's QObject: polls status, sends changes |
| `src/Main.qml` | the window layout and shortcuts |
| `src/theme.*`, `src/translator.*`, `src/i18n/*.json` | Omarchy theme and language, live |
| `plugin/cpu-boss-panel/` | the bar widget: `manifest.json`, `Panel.qml`, `Model.js`, `i18n/` |
| `systemd/cpu-boss.service` | the sandboxed root service |
| `pkgbuild/` | local PKGBUILD, install hooks, `.desktop`, icon |
| `packaging/omarchy-pkgs/cpu-boss/` | the files to offer to omacom/omarchy-pkgs |
| `tests/` | Qt Test suite (runs against a fake `/sys`) |
| `docs/cpu-and-fan-notes.md` | troubleshooting log, fan findings, quick checks |
| `GMKtec-M3-overheating-report.{pdf,docx}` | warranty report for GMKtec (personal, not part of the app) |
| `bin/build`, `bin/test`, `bin/install`, `bin/uninstall`, `bin/package-files`, `bin/fake-sys` | scripts |

### Installed system (package `cpu-boss`)

| Path | What |
|---|---|
| `/usr/bin/cpu-boss` | the binary |
| `/usr/lib/systemd/system/cpu-boss.service` | the service |
| `/usr/share/cpu-boss/omarchy-plugin/cpu-boss-panel/` | packaged bar widget |
| `~/.config/omarchy/plugins/cpu-boss-panel` | symlink to the packaged widget, made by `cpu-boss bar install` |
| `~/.config/omarchy/shell.json` | bar layout; `cpu-boss.panel` sits in `bar.layout.right` before `omarchy.power` |
| `/usr/share/applications/cpu-boss.desktop` | launcher entry (`Exec=cpu-boss popup`) |
| `/run/cpu-boss/socket`, `/run/cpu-boss/status.json` | live socket and status (gone when stopped) |
| `/var/lib/cpu-boss/config.json`, `factory.json` | saved settings and factory limits |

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
bin/test        # builds tests/, runs 16 Qt tests offscreen against a temp fake /sys
```

### Level 2: the real daemon on a fake CPU (no root)

```sh
bin/build
D=/tmp/cpu-boss-dev
bin/fake-sys $D                  # FAKE_FAN_RPM=1450 bin/fake-sys $D adds a fan that reports RPM
build/cpu-boss daemon --sysfs $D/sys --socket $D/socket --status $D/status.json --state $D/state &
export CPU_BOSS_SOCKET=$D/socket

build/cpu-boss preset balanced && build/cpu-boss on
cat $D/sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # 25000000

echo 92000 > $D/sys/class/thermal/thermal_zone0/temp                 # pretend 92 °C
sleep 3; cat $D/sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # falls toward 5000000

kill %1; cat $D/sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # back to 35000000
```

That last line is the most important check: **stopping must restore factory**.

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
cpu-boss set power-limit=20 && cpu-boss on
cat /sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # reading is safe: 20000000
# 30 s single-core load, then compare temperatures with CPU Boss off and on:
timeout 30 sh -c 'while :; do :; done'; cpu-boss status
cpu-boss off
cat /sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw   # 35000000 again
```

Don't test below about 10 W on the real machine. It is safe, but the desktop
gets sluggish and that looks like a hang.

### Testing the pop-up

`build/cpu-boss popup` opens the window floating and centred, at 480×720.
Run it twice: the second call should focus the window, not open another
(`hyprctl clients -j | jq '[.[]|select(.class=="cpu-boss")]|length'` → 1).

## 5. If something goes wrong

From most to least gentle:

```sh
cpu-boss off                          # factory limits now
sudo systemctl stop cpu-boss          # stops the service; it restores factory on the way out
cpu-boss bar uninstall                # icon off the bar if the shell misbehaves
omarchy restart shell                 # reload the bar once
bin/uninstall                         # remove everything (restores factory first)
```

A reboot always resets the RAPL and cpufreq limits to firmware values. The
service starts at every boot and always starts **off** (the daemon ignores the
saved on/off on start-up), keeping the user's last limits for when they switch on.
Even if all of that failed, the CPU's own 100 °C protection keeps working,
because CPU Boss never touches it.

## 6. Making changes

- C++ owns logic, QML owns layout. Comments explain why, in full sentences.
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
