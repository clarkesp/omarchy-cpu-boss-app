// Pure helpers for the CPU Boss bar widget, kept out of the QML so the
// rules are in one place.

// The service rewrites its status file every second; older than this means
// it has stopped (it removes the file on a clean stop, but not on a crash).
var staleAfterMs = 6000

function parseStatus(raw, nowMs) {
  try {
    var status = JSON.parse(raw || "")
    if (!status || typeof status !== "object" || Array.isArray(status)) return null
    if (typeof status.updated !== "number" || nowMs - status.updated > staleAfterMs) return null
    return status
  } catch (e) {
    return null
  }
}

function number(value, fallback) {
  return typeof value === "number" && isFinite(value) ? value : fallback
}

// "hot" past the mode's limit while the guard is on, "critical" near the
// silicon's own limit in any mode.
function heat(status) {
  if (!status) return "unknown"
  var t = number(status.temperature, -1)
  if (t < 0) return "unknown"
  if (t >= 95) return "critical"
  var limit = number(status.tempLimit, 0)
  if (status.guard === true && limit > 0 && t >= limit) return "hot"
  return "normal"
}

function clamp(value, low, high) {
  return Math.max(low, Math.min(high, value))
}

// The three modes are Omarchy's power profiles, shown the way Omarchy's own
// power panel shows them: the same icons and the same (translated) labels.
function profileFor(mode) {
  if (mode === "quiet") return "power-saver"
  if (mode === "max") return "performance"
  return "balanced"
}

function profileIcon(mode) {
  var profile = profileFor(mode)
  if (profile === "power-saver") return "󰌪"
  if (profile === "performance") return "󰓅"
  return "󰊚"
}

function profileLabel(mode, tr) {
  var profile = profileFor(mode)
  if (profile === "power-saver") return tr("power.profilePowerSaver", "Power-saver")
  if (profile === "performance") return tr("power.profilePerformance", "Performance")
  return tr("power.profileBalanced", "Balanced")
}
