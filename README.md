# CPU Boss

![CPU Boss holding the CPU under 85 °C](docs/screenshot.png)

**Three modes for the CPU, right from the Omarchy bar, each one guarded.**

Some machines, small mini PCs especially, let the CPU jump to 100 °C the
moment one core gets busy, then throttle hard to cool down. CPU Boss puts a
chip icon with the live temperature in the Omarchy top bar. Click it and
pick one of Omarchy's three power profiles, the same buttons as Omarchy's
own power panel. There is nothing else to adjust:

| Button          | Temperature guard               |
|-----------------|---------------------------------|
| **Power-saver** | off (the profile keeps it cool) |
| **Balanced**    | holds the CPU under 80 °C       |
| **Performance** | holds the CPU under 90 °C       |

The button switches the power profile; the CPU Boss service sees the change
and guards the temperature to match, lowering the power cap when it gets too
warm and raising it again once it has cooled. It follows the profile however
it was chosen, Omarchy's own menu included, so Balanced and Performance
never run unguarded.

**Every boot starts in Power-saver.** The buttons switch the profile for the day
only, so Omarchy keeps power-saver as the profile it restores at login.
Choosing a profile from Omarchy's own menu remembers it across reboots, as
Omarchy always has; the guard still follows it.

The panel also shows the speed, power draw, **fan speed** (in RPM, where the
machine reports it), and when the guard is actively cooling.

Version **1.1.0**.

## Is it safe?

Yes. CPU Boss can only make the CPU slower or cooler than its factory
limits, never faster or hotter:

- Every value is checked against what the hardware reports before it is
  written, and the factory limits are recorded the first time it runs.
- Power-saver, stopping the service, or uninstalling the package writes
  those factory limits back.
- The CPU's own protection at 100 °C keeps working whatever CPU Boss does.
- It never touches the fan, voltages, or the BIOS.

The worst a bad setting can do is make the machine slow, and Power-saver
undoes it.

## Install

From a checkout of this repository, in a terminal:

```sh
bin/install
```

That builds and installs the `cpu-boss` package (and runs the tests while it
builds), starts the service, and puts the icon on the bar to the left of the
power icon. It asks for your password for `pacman` and `systemctl`.

CPU Boss starts with the computer. It needs `power-profiles-daemon`, which
Omarchy ships.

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

**The bar.** Click the chip to open the panel and click a mode. The
temperature turns the bar's alert colour when it is over the guard's limit.
In the panel, arrow keys (or `h j k l`) move between the buttons, Enter
picks, and Esc closes.

**The pop-up.** *Open CPU Boss* at the bottom of the panel, or *CPU Boss* in
the app launcher (`Super + Space`), opens a window with the same controls,
floating in the middle of the screen.

| Key     | Action                     |
|---------|----------------------------|
| `1`     | Power-saver                |
| `2`     | Balanced                   |
| `3`     | Performance                |
| `?`     | Show or hide shortcuts     |
| `Q`     | Quit                       |

**The command line.** Handy for scripts and agents. Each command exits 0 on
success and 1 on failure, with the error on stderr, and `--json` prints the
status as JSON.

```sh
cpu-boss status                 # mode, temperature, speed, power, fan
cpu-boss mode normal            # quiet (power-saver) | normal (balanced) | max (performance)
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
  `/run/cpu-boss/socket`, which only answers status requests. The guard's
  temperatures are fixed at 80 and 90 °C; to change them, edit
  `/var/lib/cpu-boss/config.json` (`{"normalTemp":80,"maxTemp":90}`) as root
  and restart the service.
- `cpu-boss` and `cpu-boss open` are the window and the command line.
  `cpu-boss mode` switches the profile with `powerprofilesctl`; everything
  else talks to the service.
- The bar widget (`plugin/cpu-boss-panel`, id `cpu-boss.panel`) is an
  Omarchy shell plugin. It reads the status file and runs `cpu-boss mode`
  to switch modes.

The service runs sandboxed (read-only system, no network, no home folders)
and keeps its settings in `/var/lib/cpu-boss`.

### Hardware

- **Intel CPUs with RAPL** (most from 2011 on): the guard works through the
  power cap. Developed on a GMKtec M3 (Core i5-12450H).
- **AMD and other CPUs**: the guard works through the speed cap.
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
