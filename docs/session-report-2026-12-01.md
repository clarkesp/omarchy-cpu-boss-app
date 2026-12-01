# Session report: 2026-12-01

What we did, what we measured, and where to pick up next time. For the
machine's full troubleshooting history see [cpu-and-fan-notes.md](cpu-and-fan-notes.md);
for how the app works and how to test it safely see [AGENTS.md](../AGENTS.md).

## Done

1. **CPU Boss 1.0.0 built and pushed** (first commit `43f0d9a`): bar icon with
   live temperature, drop-down panel, window, CLI, and a sandboxed root service
   that caps power (Intel RAPL) and speed (cpufreq) to hold a chosen maximum
   temperature. Installs and uninstalls as the Arch package `cpu-boss`
   (`bin/install`, `bin/uninstall`). Files for an omarchy-pkgs submission are
   in `packaging/omarchy-pkgs/`.
2. **Installed on the GMKtec M3.** `bin/install` has to run in a real terminal:
   through Claude Code's `!` prompt, `sudo` cannot ask for the password.
3. **Pop-up.** New `cpu-boss popup`: the window opens floating and centred
   (480×720), and a second call focuses it instead of opening another. The
   panel's *Open CPU Boss* button and the app launcher entry both use it. It
   sets a runtime Hyprland window rule with `hyprctl eval`, so the user's
   Hyprland config is not edited.
4. **Fan reading.** A *Fan* row in the window, the panel and `cpu-boss status`
   (`fanSpeed` in JSON): RPM where the machine reports it, otherwise "Run by
   the firmware, speed not reported". Read only, never driven.
5. **Fixes.** `status` no longer shows a saved cap as if it were in force while
   CPU Boss is off ("cap 25.0 W when on"). "Throttles since boot" no longer
   hides when the count is 0. Status JSON rounds cleanly (4.8, not
   4.800000000000001).
6. **Docs.** `AGENTS.md` (+ `CLAUDE.md` pointing to it) for Zed and AI agents:
   architecture, every path, a worked example, and four levels of safe
   testing. `bin/fake-sys` builds a pretend M3 `/sys` to test against.
   `docs/cpu-and-fan-notes.md` holds the troubleshooting log.
7. Tests: 17 pass.

## Measured on the real machine

| Check | Result |
|---|---|
| Restore when off | Both RAPL zones 35 W / 45 W, speed cap 4.4 GHz = factory |
| Persistence | Service enabled at boot; on/off and limits saved in `/var/lib/cpu-boss/config.json` |
| 20 s single-core load (CPU Boss on, 25 W, power-saver) | 45 → 49 °C, back to 46 °C, 0 throttles |
| 30 s all-core load (power-saver, CPU Boss off) | 48 → 57 °C, back to 51 °C 10 s after, 0 throttles |
| 40 s with WebStorm working (power-saver) | 50–54 °C, clocks 650–1,245 MHz, 4.6–11.2 W, 0 throttles |
| Throttle events since boot | 0 in ~6 h (thousands a day before) |
| Fan RPM | Not readable: the embedded controller runs the fan and does not report its speed |
| ACPI fan control | 5 on/off fans with trips at 40/45/50/55/100 °C, tied to `acpitz`, which is **stuck at 27.8 °C**, so they never switch on |

**Verdict:** healthy on power-saver. The hardware fault remains: on balanced
or performance one busy core still reaches 100 °C in seconds, and the fan's
real curve can't be seen from Linux.

## State at the end

- Installed: `cpu-boss` 1.0.0 from the first commit. The pop-up, fan row and
  fixes are committed but **not installed** yet.
- CPU Boss: **off**, Quiet preset saved (75 °C / 15 W).
- Power profile: **power-saver**.
- Not tagged or released yet; no omarchy-pkgs PR.
- Personal files kept out of git: the GMKtec warranty report
  (`GMKtec-M3-overheating-report.pdf` / `.docx`) sits in the repo folder but
  is listed in `.gitignore`, so it stays on this machine only.

## Next time

1. Run `bin/install` in a terminal to get the pop-up, fan row and fixes.
   Check the panel's Fan row and the *Open CPU Boss* pop-up in the real bar
   (only seen in offscreen screenshots so far).
2. Real-hardware test of the point of the app: switch to *balanced*, CPU Boss
   on Balanced (85 °C / 25 W), 30 s single-core load. Expect it to hold
   around 85 °C instead of hitting 100 °C.
3. BIOS (Del / F2): look for Smart Fan / Fan Control, note the fan curve and
   RPM. A fan curve that starts earlier is the real fix.
4. Add the stuck `acpitz` sensor (27.8 °C) to the GMKtec warranty report.
5. Once 2 passes: tag `v1.0.0`, make the GitHub release, fill the sha256 in
   `packaging/omarchy-pkgs/cpu-boss/PKGBUILD`, and decide about the
   omarchy-pkgs PR.
