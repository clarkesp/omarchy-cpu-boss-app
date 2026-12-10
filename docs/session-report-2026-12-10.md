# Session report: 2026-12-10

What we did, what we measured, and where to pick up next time. For how the
app works see [AGENTS.md](../AGENTS.md); for the machine's history see
[cpu-and-fan-notes.md](cpu-and-fan-notes.md).

## Done

1. **Service never started at boot: fixed.** `After=power-profiles-daemon`
   made an ordering cycle with `multi-user.target`, so systemd dropped
   CPU Boss from every boot. The line is gone.
2. **CPU Boss 1.1.0: three power profiles, nothing else to adjust.** The
   panel and the pop-up show Omarchy's Power-saver, Balanced and Performance
   (Omarchy's own labels and icons). The service follows the active profile
   over D-Bus and guards the temperature: off on Power-saver, under 80 °C on
   Balanced, under 90 °C on Performance. Sliders, the on/off switch, presets
   and `cpu-boss set` are gone.
3. **Every day starts on Power-saver.** The buttons switch the profile with
   `powerprofilesctl` for the session only, so Omarchy restores power-saver
   at login.
4. **Omarchy plugin directory rules.** Widget id is now
   `io.github.clarkesp.cpu-boss`; `cpu-boss bar install` moves a 1.0 bar
   over. The widget has its own public repo,
   [omarchy-cpu-boss-plugin](https://github.com/clarkesp/omarchy-cpu-boss-plugin),
   kept in step with `bin/sync-plugin`. Passes `omarchy plugin validate`.
5. **README:** why each day starts on Power-saver, real quoted reports of
   Omarchy CPUs hitting 100 °C (linked), a FAQ, new screenshots. GitHub
   description and topics set on both repos.
6. Tests: 16 pass. Everything merged into `main` and pushed.

## Measured on the real machine (8 threads, 15 s)

| Profile | Peak | Held at | Power cap | Speed | Guard |
|---|---|---|---|---|---|
| Performance (guard 90 °C) | 88 °C | 75–81 °C | 45 W, firmware dropped to 35 W | 1.5–3.2 GHz | never needed |
| Balanced (guard 80 °C) | 88 °C burst | 77–79 °C | cut to 41, 38, 36 W | 2.3–3.0 GHz | held it |

0 throttles in both. Power-saver alone holds ~1.2 GHz. At idle on
Power-saver the temperature flickers 53–67 °C from background apps (Zed,
Postgres, Docker), which is normal.

## State at the end

- Installed: `cpu-boss` 1.1.0, service enabled and starting at boot.
- Profile: power-saver.
- Not yet tagged or released; no omarchy-pkgs PR; not submitted to
  plugins.omarchy.org.

## Next time

1. Reboot once and check: `cpu-boss status` says power-saver, and
   `journalctl -b | grep -i "ordering cycle"` prints nothing.
2. Submit the widget to [plugins.omarchy.org](https://plugins.omarchy.org/publish.html)
   (GitHub issue on omacom/omarchy-plugin-marketplace; category System; tags
   power-management, bar, hyprland). It uses a root service, so expect a
   manual review. Draft it for the user to check before sending.
3. Tag `v1.1.0`, make the GitHub release, fill the sha256 in
   `packaging/omarchy-pkgs/cpu-boss/PKGBUILD`.
4. Maybe: show a few-second average temperature in the bar so it flickers
   less (the guard keeps reacting to the instant reading).
