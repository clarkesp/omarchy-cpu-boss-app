<p align="center">
  <a href="https://grmlin.org"><img src="docs/grmlin-logo.png" width="140" alt="Grmlin, free and open-source starter kits and tools" /></a>
</p>

<h1 align="center">CPU Boss</h1>

<p align="center">
  CPU temperature control and power profiles for Omarchy, Hyprland and Arch Linux.<br />
  Free and open source (MIT), from <a href="https://grmlin.org">Grmlin</a>.<br />
  Made by <a href="https://github.com/clarkesp">clarkesp</a> on GitHub.
</p>

**Three power profiles for the CPU, right from the Omarchy bar, each one guarded.**

| The drop-down in the Omarchy bar | The pop-up window |
|---|---|
| ![The CPU Boss drop-down in the Omarchy bar, on Balanced](docs/dropdown.png) | ![The CPU Boss pop-up window, on Balanced](docs/popup.png) |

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

The panel also shows the speed, power draw, **fan speed** (in RPM, where the
machine reports it), and when the guard is actively cooling.

### Every day starts on Power-saver

Each time the computer starts, CPU Boss is on **Power-saver**. That is on
purpose: it means the machine is always under control without you having to
think about it. Power-saver keeps the CPU cool and quiet on its own, so
nothing can run hot in the background while you check your mail, or after
you have forgotten what you picked yesterday.

When you want more speed, one click on **Balanced** or **Performance**
gives it to you for the rest of the day, with the guard watching the
temperature. The next morning it is back on Power-saver, ready to be
chosen again.

How it works: the buttons switch the profile for the day only, so Omarchy
keeps Power-saver as the profile it restores at login. Choosing a profile
from Omarchy's own menu instead remembers it across reboots, as Omarchy
always has, and the guard still follows it.

### What the guard did in a test

On the GMKtec M3 (Core i5-12450H), 8 threads busy for 15 seconds on
**Balanced**: the CPU reached 79 °C in four seconds at full power (45 W).
When a burst touched 88 °C, the guard lowered the power cap to 41 W, then
38 W, and held the CPU at 77–79 °C for the rest of the test, still running
at 2.3–3 GHz with no throttling. On Power-saver the same machine stays
around 1.2 GHz.

Version **1.1.0**.

## Overview

| | |
|---|---|
| **What it does** | Keeps the CPU under 80 or 90 °C by lowering its power cap when it gets too warm |
| **Who it is for** | Omarchy users whose mini PC or laptop overheats, throttles or runs a loud fan |
| **What you get** | A bar widget, a pop-up window, a command line and a small system service |
| **Works with** | Omarchy and `power-profiles-daemon`; Intel through RAPL, AMD through the speed cap |
| **Built with** | C++20, Qt Quick and Quickshell |
| **Price** | Free. No account, no tracking, no paid version |
| **License** | MIT |

## Sound familiar?

CPU Boss was written for a GMKtec NucBox M3 mini PC (Intel Core i5-12450H)
that went from 58 °C to 100 °C at idle and throttled thousands of times a
day on Omarchy's default *performance* profile. It is not the only machine.
These are real reports from Omarchy users and others, quoted word for word:

> "When I play games, my CPU gets very hot. Sometimes it is 100°C."
>
> "They don't speed up when the CPU is hot."

An Omarchy 3.1 user on an HP Victus (Ryzen 7 7840HS):
[Help with overheating on HP Victus? Fans are slow.](https://github.com/basecamp/omarchy/discussions/2720)
(Omarchy discussion #2720). The same user also asked elsewhere: "Am I dealing
with a hardware malfunction, or is this a common Linux issue?"
([HP Victus Laptop CPU Hitting 100°C but Fans Are Too Quiet](https://yomotherboard.com/question/hp-victus-laptop-cpu-hitting-100c-but-fans-are-too-quiet-is-this-normal/))

> "Even during light usage, the fans often run at full speed, which is quite noisy."

An Omarchy user on an ASUS G14:
[Battery and Fan Noise Management on ASUS G14 (Omarchy Setup)](https://github.com/basecamp/omarchy/discussions/621)
(Omarchy discussion #621). The advice in the thread: switch the power profile
from Performance to Balanced.

> "Fans run at full speed constantly on 100W + Performance mode"

An Omarchy user on an HP ZBook 8 G1i (Core Ultra 9 285H):
[HP ZBook 8 G1i; power throttling on 65W charger, excessive fan noise](https://bbs.archlinux.org/viewtopic.php?id=313672)
(Arch Linux forums).

> "runs at 100 °C under almost any sustained load"
>
> "The fan starts too late."

A Framework Laptop 13 Pro owner on Fedora:
[CPU at 100 °C at only 33 W, fan stays at 0 RPM while the die heats up](https://community.frame.work/t/laptop-13-pro-core-ultra-x7-358h-cpu-at-100-c-at-only-33-w-fan-stays-at-0-rpm-while-the-die-heats-up/85914)
(Framework community). What helped: switching from the *performance* to the
*balanced* profile.

And the hardware review of the machine CPU Boss was made on is titled
[GMKtec NucBox M3 mini PC review: Core i5-12450H is just too power-hungry](https://www.notebookcheck.net/GMKtec-NucBox-M3-mini-PC-review-Core-i5-12450H-is-just-too-power-hungry.765996.0.html)
(Notebookcheck).

The pattern is the same in every thread: a fast CPU in a small or quiet
case, a *performance* profile that lets it draw full power at once, and a fan
that reacts seconds too late. The usual advice is "switch to balanced", which
helps but trades away speed and still lets short bursts spike. CPU Boss makes
that advice one click in the bar, and adds a guard that cuts the power cap the
moment the CPU passes your profile's limit, so you keep the speed and lose the
100 °C spikes.

## Questions people ask

**Why does my CPU hit 100 °C on Omarchy?**
Omarchy sets the *performance* profile on AC power when it can. On small
machines and thin laptops that lets the CPU draw its full burst power (45 W
on an i5-12450H) instantly, faster than the cooler can respond. 100 °C is the
chip's own safety limit, so it throttles hard, cools, and does it again.

**Is 100 °C dangerous? Is my CPU broken?**
Usually neither: the CPU protects itself at 100 °C. But living there means
constant throttling, a loud fan and a hot case. If it happens at idle, check
for a runaway process first (`btop`), then the cooler.

**Why are my fans so loud on Omarchy, even when idle?**
Often the same cause: the performance profile keeps boosting the CPU, so the
fan never gets a break. Power-saver or Balanced with CPU Boss's guard usually
quiets it.

**How do I change the power profile on Omarchy?**
Omarchy's menu (Super + Alt + Space, then Setup, then Power Profiles), its
battery panel, or `powerprofilesctl set balanced`. With CPU Boss, click
Power-saver, Balanced or Performance in its drop-down.

**Can CPU Boss control my fan or make it spin faster?**
No. CPU Boss never touches the fan: on many machines (the M3 included) an
embedded controller runs it, and writing to that can leave the fan off. CPU
Boss lowers the heat instead, by capping the CPU's power when it gets too hot.

**Will this work on my machine?**
On Omarchy (or any Arch Linux with `power-profiles-daemon`) with an Intel CPU
that exposes RAPL, which is most Intel CPUs from 2011 on, the guard works
through the power cap. On AMD it works through the speed cap. It was
developed and tested on a GMKtec NucBox M3 (Core i5-12450H).

**Does it make the CPU slower?**
Only when it is about to overheat, and only as much as needed. In the test
above the CPU held 2.3–3 GHz on Balanced while the guard kept it under
80 °C. Power-saver alone holds about 1.2 GHz.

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
- The bar widget (`plugin/cpu-boss-panel`, id `io.github.clarkesp.cpu-boss`) is an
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

## More from Grmlin

This tool is made by [clarkesp](https://github.com/clarkesp), the person behind [Grmlin](https://grmlin.org): free, open-source
starter kits for people building software on their own. Everything is MIT
licensed, with no paid tier.

- **[SaaS starter kit](https://grmlin.org)**: a free, open-source SaaS
  boilerplate on React Router, Bun and Tailwind CSS, with auth, billing
  (Stripe, Paddle or Polar), teams and a back office, for a one-person SaaS.
- **[React Native starter kits](https://grmlin.org/react-native-starter-kits)**:
  free Expo app templates for e-commerce, food delivery, fitness, banking,
  travel, meditation, learning and AI chat.
- **UI kits**: [Grmlin UI](https://ui.grmlin.org), React components on Base UI
  and Tailwind CSS in the style of shadcn/ui, and
  [Grmlin React Native](https://react-native.grmlin.org), components for Expo
  and NativeWind.

All the code: [grmlinjs/grmlin-kit-live-n-public](https://github.com/grmlinjs/grmlin-kit-live-n-public).

Other free Omarchy tools:

- [CPU Boss bar widget](https://github.com/clarkesp/omarchy-cpu-boss-plugin): the CPU temperature and power profiles in the Omarchy bar
- [Omarchy Everything](https://github.com/clarkesp/omarchy-everything): the whole machine in one drop-down: vitals, caches, packages
- [Files Double Doc](https://github.com/clarkesp/omarchy-double-doc): two Files windows side by side

## License

The code is [MIT](LICENSE): free to use, change, share and sell.
The theme and language classes follow other MIT projects, credited in [NOTICE](NOTICE).
The Grmlin name, logo and mascot are not part of that license; see
[Grmlin's brand rules](https://github.com/grmlinjs/grmlin-kit-live-n-public/blob/main/TRADEMARKS.md).
