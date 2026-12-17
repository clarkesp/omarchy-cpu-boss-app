<p align="center">
  <a href="https://grmlin.org"><img src="grmlin-logo.png" width="140" alt="Grmlin, free and open-source starter kits and tools" /></a>
</p>

<h1 align="center">CPU Boss for the Omarchy bar</h1>

<p align="center">
  A CPU temperature and power profile widget for the Omarchy bar.<br />
  Free and open source (MIT), from <a href="https://grmlin.org">Grmlin</a>.
</p>

![The CPU Boss drop-down in the Omarchy bar](preview.png)

**Keep your Omarchy CPU from hitting 100 °C.** A chip icon with the live CPU
temperature in the bar. Click it for Omarchy's three power profiles,
**Power-saver**, **Balanced** and **Performance**, with the same labels and
icons as Omarchy's own power panel. Balanced and Performance come with a
temperature guard that lowers the CPU's power cap the moment it passes 80 °C
or 90 °C, so you keep the speed and lose the 100 °C spikes.

Every boot starts on Power-saver, so the machine is under control without you
thinking about it. One click gives you more speed for the rest of the day.

Made for small machines that jump to 100 °C as soon as one core gets busy,
like the GMKtec NucBox M3 (Core i5-12450H) it was developed on. Full story,
test results and FAQ: [omarchy-cpu-boss-app](https://github.com/clarkesp/omarchy-cpu-boss-app).

## Overview

| | |
|---|---|
| **What it does** | Shows the CPU temperature in the bar and switches between three guarded power profiles |
| **Who it is for** | Omarchy users whose mini PC or laptop overheats or runs a loud fan |
| **Needs** | The service from [omarchy-cpu-boss-app](https://github.com/clarkesp/omarchy-cpu-boss-app) |
| **Built with** | QML, for the Omarchy shell (Quickshell) |
| **Price** | Free. No account, no tracking, no paid version |
| **License** | MIT |

## Dependencies

This widget is the face of CPU Boss. The guard itself is a small system
service that has to be installed separately, because it needs root to set
the CPU's power limit:

- **The `cpu-boss` package and its `cpu-boss` service**, from
  [omarchy-cpu-boss-app](https://github.com/clarkesp/omarchy-cpu-boss-app).
  The widget reads the service's status file `/run/cpu-boss/status.json` and
  runs the `cpu-boss` command to switch profiles.
- **`power-profiles-daemon`**, which Omarchy ships.

Without the service the panel says "Service not running" and tells you
where to get it. The widget itself never asks for your password, never runs
`sudo`, and never changes your configuration files.

## Install

The easiest way installs the service and puts this widget on the bar in one
go. In a terminal:

```sh
git clone https://github.com/clarkesp/omarchy-cpu-boss-app.git
cd omarchy-cpu-boss-app
bin/install
```

It builds the `cpu-boss` package, asks for your password for `pacman` and
`systemctl`, starts the service, and adds the widget to the right of the bar.

Or add just the widget from Omarchy's plugin directory, then install the
service as above (`bin/install` uses the widget you added instead of adding
a second one):

```sh
omarchy plugin add https://github.com/clarkesp/omarchy-cpu-boss-plugin.git --enable
```

## Use

Click the chip to open the panel and pick a profile. Arrow keys (or
`h j k l`) move between the buttons, Enter picks, Esc closes. The chip turns
the bar's alert colour while the CPU is over the guard's limit, and the panel
says "Cooling to 80 °C" while the guard is working.

| Button          | Temperature guard               |
|-----------------|---------------------------------|
| **Power-saver** | off (the profile keeps it cool) |
| **Balanced**    | holds the CPU under 80 °C       |
| **Performance** | holds the CPU under 90 °C       |

The panel also shows the speed, power draw, fan speed (where the machine
reports it) and throttle count. *Open CPU Boss* opens the same controls in a
floating window. English and Portuguese.

## Remove

If you added it from the plugin directory:

```sh
omarchy plugin remove io.github.clarkesp.cpu-boss
```

If it came with the `cpu-boss` package, take it off the bar with
`cpu-boss bar uninstall`, and remove the service and package, putting the
CPU's factory limits back, with `bin/uninstall` in the app's folder.

## More from Grmlin

This tool is made by the person behind [Grmlin](https://grmlin.org): free, open-source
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

- [CPU Boss](https://github.com/clarkesp/omarchy-cpu-boss-app): keeps the CPU from hitting 100 °C, with a temperature guard
- [Omarchy Everything](https://github.com/clarkesp/omarchy-everything): the whole machine in one drop-down: vitals, caches, packages
- [Files Double Doc](https://github.com/clarkesp/omarchy-double-doc): two Files windows side by side

## License

The code is [MIT](LICENSE): free to use, change, share and sell.
The Grmlin name, logo and mascot are not part of that license; see
[Grmlin's brand rules](https://github.com/grmlinjs/grmlin-kit-live-n-public/blob/main/TRADEMARKS.md).
