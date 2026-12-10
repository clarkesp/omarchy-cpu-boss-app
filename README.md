# CPU Boss

![CPU Boss holding the CPU under 85 °C](docs/screenshot.png)

**Keep the CPU under a temperature you choose, right from the Omarchy bar.**

Some machines, small mini PCs especially, let the CPU jump to 100 °C the
moment one core gets busy, then throttle hard to cool down. CPU Boss puts a
chip icon with the live temperature in the Omarchy top bar. Click it to set:

- **Maximum temperature** (60–95 °C). CPU Boss keeps the package under it,
  lowering the power cap when it gets too warm and raising it again once it
  has cooled.
- **Power limit** (watts). A hard cap on what the CPU may draw, bursts
  included. This is the lever that stops the sudden spikes.
- **Maximum speed** (GHz). A ceiling on core frequency.
- **Presets**: Quiet (75 °C, 15 W), Balanced (85 °C, 25 W), Full (95 °C, no cap).
- **On / off**. Off means the CPU runs exactly as the firmware set it.

It also shows the speed, power draw and **fan speed** (in RPM, where the
machine reports it).

Version **1.0.0**.

## Is it safe?

Yes. CPU Boss can only make the CPU slower or cooler than its factory
limits, never faster or hotter:

- Every value is checked against what the hardware reports before it is
  written, and the factory limits are recorded the first time it runs.
- Turning it off, stopping the service, or uninstalling the package writes
  those factory limits back.
- The CPU's own protection at 100 °C keeps working whatever CPU Boss does.
- It never touches the fan, voltages, or the BIOS.

The worst a bad setting can do is make the machine slow, and switching
CPU Boss off undoes it.

## Install

From a checkout of this repository, in a terminal:

```sh
bin/install
```

That builds and installs the `cpu-boss` package (and runs the tests while it
builds), starts the service, and puts the icon on the bar to the left of the
power icon. It asks for your password for `pacman` and `systemctl`.

CPU Boss starts with the computer, and always starts **off**: installing it,
or booting, changes nothing about the CPU until you switch it on. The limits
you last chose are kept, ready for when you do.

If you install the package some other way (`pacman -U`, or from Omarchy's
package repository), finish with:

```sh
sudo systemctl enable --now cpu-boss
cpu-boss bar install
```

## Uninstall

```sh
bin/uninstall
```

That takes the icon off the bar, stops the service (putting the factory
limits back), and removes the package. Saved settings stay in
`/var/lib/cpu-boss`. Delete that folder to forget them.

## Use

**The bar.** Click the chip to open the panel, or right-click it to switch
CPU Boss on or off. The temperature turns the bar's alert colour when it is
over your limit. In the panel, arrow keys (or `h j k l`) move between rows,
Left and Right nudge a slider, Enter activates, and Esc closes.

**The pop-up.** *Open CPU Boss* at the bottom of the panel, or *CPU Boss* in
the app launcher (`Super + Space`), opens a window with the same controls,
floating in the middle of the screen.

| Key     | Action                     |
|---------|----------------------------|
| `Space` | Switch CPU Boss on or off  |
| `1`     | Quiet preset               |
| `2`     | Balanced preset            |
| `3`     | Full preset                |
| `?`     | Show or hide shortcuts     |
| `Q`     | Quit                       |

**The command line.** Handy for scripts and agents. Each command exits 0 on
success and 1 on failure, with the error on stderr, and `--json` prints the
status as JSON.

```sh
cpu-boss status                 # temperature, speed, power, fan, limits
cpu-boss on                     # or: cpu-boss off
cpu-boss set temp-limit=80 power-limit=20 max-speed=off
cpu-boss preset quiet           # quiet | balanced | full
cpu-boss bar install            # or: cpu-boss bar uninstall
cpu-boss popup                  # the window, floating in the middle of the screen
cpu-boss version
```

## How it works

One binary, three roles:

- `cpu-boss daemon` is a small systemd service running as root. It is the
  only part that writes to the hardware. Every half second it reads the
  package temperature and adjusts the power cap through Intel RAPL
  (`/sys/class/powercap`). On machines without RAPL it adjusts the
  frequency cap (`cpufreq scaling_max_freq`) instead. It publishes a status
  file at `/run/cpu-boss/status.json` and answers on the socket
  `/run/cpu-boss/socket`. Anyone may read the status. Changing settings
  needs root or a member of the `wheel` group (the people Omarchy lets use
  `sudo`), checked from the socket's peer credentials.
- `cpu-boss` and `cpu-boss open` are the window and the command line. They
  only talk to the service.
- The bar widget (`plugin/cpu-boss-panel`, id `cpu-boss.panel`) is an
  Omarchy shell plugin. It reads the status file and runs `cpu-boss` to
  change settings.

The service runs sandboxed (read-only system, no network, no home folders)
and keeps its settings in `/var/lib/cpu-boss`.

### Hardware

- **Intel CPUs with RAPL** (most from 2011 on): temperature, power cap, and
  speed cap. Developed on a GMKtec M3 (Core i5-12450H).
- **AMD and other CPUs**: temperature and speed cap. The temperature limit
  works through the speed cap.
- Some firmware locks the power limits. CPU Boss then shows the error the
  kernel gave in the panel instead of pretending it worked.

## Develop

```sh
bin/build     # build/cpu-boss
bin/test      # Qt Test suite, offscreen, against a fake /sys
bin/fake-sys /tmp/fake   # a pretend CPU to run the service against
```

[AGENTS.md](AGENTS.md) is the full guide for developers and AI agents: how the
pieces fit, every path, and how to test without risking the machine.

The service can run unprivileged against a fake `/sys` tree for
development:

```sh
bin/fake-sys /tmp/fake
build/cpu-boss daemon --sysfs /tmp/fake/sys --socket /tmp/fake/socket \
  --status /tmp/fake/status.json --state /tmp/fake/state
CPU_BOSS_SOCKET=/tmp/fake/socket build/cpu-boss status
```

C++20 with Qt Quick, built with qmake6 and make, in the same style as
Omarchy's own apps (Omacut, Hype, Monologue). The window follows the Omarchy
theme and language live and ships English and Portuguese.

## Submitting to Omarchy

`packaging/omarchy-pkgs/cpu-boss/` holds the files for
[omacom/omarchy-pkgs](https://github.com/omacom/omarchy-pkgs): a PKGBUILD
that builds from the tagged GitHub release, its install hooks, and
`.omarchy/package.json` watching this repository for new `v*` tags. To
offer it: tag a release, put the release tarball's checksum in that
PKGBUILD's `sha256sums`, and open a pull request adding the folder under
`pkgbuilds/cpu-boss/`. Whether Omarchy ships it is up to its maintainers.

## Authors

- **clarkesp**: developer and maintainer
- **Claude** (Anthropic): co-author, AI pair programmer

## License

MIT. See [LICENSE](LICENSE).
