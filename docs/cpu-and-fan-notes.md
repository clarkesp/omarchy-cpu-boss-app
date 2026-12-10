# CPU and fan notes: GMKtec M3

A running log of what we found while troubleshooting the overheating, and
what CPU Boss does about it. The warranty report sent to GMKtec is beside the
repo root: `GMKtec-M3-overheating-report.pdf` / `.docx` (English and Brazilian
Portuguese).

## The machine

- GMKtec M3 mini PC, board GMKtec / GMKtec, BIOS 5.27
- Intel Core i5-12450H: 4 P-cores + 4 E-cores, 12 threads, 0.4 to 4.4 GHz
- Factory power limits: PL1 35 W (long term), PL2 45 W (burst)
- Omarchy (Arch Linux, Hyprland), kernel 7.2

## The problem

| Date | What happened |
|---|---|
| 2026-11-25 | Package jumped 58 → 100 °C at idle; about 14,800 throttle events in 8 h on Omarchy's default *performance* profile. Switching to *balanced* on AC (`omarchy-powerprofiles-set ac balanced`) calmed idle to 53–55 °C. |
| 2026-11-26 | Fan spike again. The cause was a stray `turbo --skip-infer daemon` from another project burning ~200 % CPU for 40+ min; package hit 95 °C. Fix: `npx turbo daemon stop` in that project. Not hardware. |
| 2026-11-30 | On balanced, a 30 s **single-core** busy loop took the package 55 → 100 °C and added ~850 throttle events, then fell back to 56 °C within seconds. 12,000 throttles in 14 h. A fast spike with fast recovery points at poor heatsink contact (paste) or a fan that ramps too late: hardware, so the warranty report. |
| 2026-11-30 | *Power-saver* keeps a 1-core load at 51 °C with 0 throttles but holds ~1.2 GHz. Turning turbo off is no middle ground: the firmware's base clock is 1.1 GHz (P) / 0.8 GHz (E). `max_perf_pct=70` read back 100 and still hit 100 °C. Machine left on power-saver. |
| 2026-12-01 | CPU Boss 1.0.0 built and installed to give the middle ground: full speed, but a temperature and power ceiling the user picks. |

## CPU Boss on this machine (2026-12-01)

- Installed as package `cpu-boss` 1.0.0; `cpu-boss.service` is **enabled**, so
  it starts at every boot.
- **Settings persist.** On/off and the limits are saved in
  `/var/lib/cpu-boss/config.json` and loaded at boot. Nothing has to be redone
  after turning the computer on. Last saved: off, Quiet (75 °C, 15 W).
- **Restoring works on the real hardware.** With CPU Boss off, both RAPL zones
  read 35 W / 45 W and the speed cap 4.4 GHz, matching the recorded factory
  values in `/var/lib/cpu-boss/factory.json`.
- **Load test** (CPU Boss on, 25 W cap, power-saver profile): a 20 s single-core
  loop went 45 → 49 °C and back to 46 °C. **0 throttle events** in the whole
  5 h 49 min uptime, against thousands a day before.

## The fan

**Linux cannot see the fan's speed on this machine, so there is no RPM figure
to read.** What was checked:

- **No RPM sensor.** None of the kernel's sensor drivers (`acpitz`, `nvme`,
  `coretemp`) has a `fan*_input`, and `sensors` lists no fan. The fan is driven
  by the board's embedded controller (ACPI `PNP0C09`), which does not tell the
  kernel its speed. Reading it would mean reverse-engineering the EC's
  registers as root, which we chose not to do on the machine we work on.
- **The ACPI fans are on/off switches only.** The firmware declares five
  ACPI fans (`\_TZ_.FAN0`–`FAN4`, `cooling_device0`–`4`), each with states
  0–1 and no `fan_speed_rpm`. They are tied to the ACPI thermal zone
  `acpitz` with active trip points at 40, 45, 50, 55 and 100 °C (critical
  105 °C).
- **That ACPI sensor is stuck.** `acpitz` reads **27.8 °C** all the time, even
  while the CPU package is at 45–49 °C under load. So the kernel's ACPI fan
  steps never switch on (all five stay at 0). The fan still runs, because the
  EC drives it on its own, but this is a firmware fault worth reporting to
  GMKtec: if the EC's own fan curve uses the same broken reading, it would
  explain the fan reacting too late. (Not proven, it's a question for them.)
- **CPU Boss never touches the fan.** It only lowers the CPU's power and speed
  limits, so it cannot stop or slow the fan. A cooler CPU simply gives the
  fan less to do.

How to check the fan without software:

- Listen and feel: run a heavy job and the fan should audibly speed up, with
  warm air at the vent.
- BIOS (Del or F2 at power-on): look for *Smart Fan* / *Fan Control*, make
  sure it is not set to silent or off; most GMKtec boards show the fan RPM
  there.

### Fan speed in CPU Boss

From the next build, CPU Boss shows a **Fan** reading in the window, the bar
panel and `cpu-boss status` (`fanSpeed` in `--json`):

- On machines that report it (a hwmon `fan*_input`, or an ACPI 4.0
  `fan_speed_rpm`), it shows the fastest fan in RPM, e.g. `Fan  1,450 RPM`.
- On this M3 it says **"Run by the firmware, speed not reported"**, rather
  than a made-up number. If a future BIOS or kernel driver exposes the speed,
  the RPM appears with no change to CPU Boss.

## Quick checks

```sh
cpu-boss status                                     # temperature, speed, power, fan, limits
sensors                                             # every sensor the kernel can read
cat /sys/devices/system/cpu/cpu0/thermal_throttle/package_throttle_count
cat /sys/class/thermal/thermal_zone0/temp           # acpitz: stuck at 27800
for c in 0 1 2 3 4; do cat /sys/class/thermal/cooling_device$c/cur_state; done   # ACPI fans, 0 = off
powerprofilesctl get                                # current power profile
top -o %CPU                                         # look for a stray turbo daemon first
```

## 2026-12-10: service never started at boot

Symptom: after a reboot the bar chip showed no data and `/run/cpu-boss` did not
exist; `systemctl status cpu-boss` said enabled but `inactive (dead)` with no
log lines. The system journal had the reason:

    multi-user.target: Found ordering cycle: cpu-boss.service/start after
    power-profiles-daemon.service/start after multi-user.target/start
    Job cpu-boss.service/start deleted to break ordering cycle

`power-profiles-daemon.service` declares `After=multi-user.target`, while
CPU Boss was `WantedBy=multi-user.target` and `After=power-profiles-daemon`.
Fix: drop the `After=power-profiles-daemon.service` line from the unit.
Check after any unit change: `journalctl -b | grep -i "ordering cycle"`.

## 2026-12-10: why 1.1 switched to modes

Load test on 1.0 (8 threads, 60 s, CPU Boss on at 70 °C / 25 W / 2.8 GHz):
the package only reached 54 °C at ~11 W and ~1.2 GHz, and the guard never
acted. The power-saver profile (set on 2026-11-30) was doing all the limiting,
so CPU Boss looked broken while working. Its "Balanced" preset was also
confused with Omarchy's balanced profile. 1.1 makes each mode a profile
(quiet = power-saver, normal = balanced, max = performance) with the guard
following the profile, so the speed comes from the profile and the guard
only steps in when that speed makes it hot.
