# CPU Boss for the Omarchy bar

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

## License

MIT. See [LICENSE](LICENSE).
