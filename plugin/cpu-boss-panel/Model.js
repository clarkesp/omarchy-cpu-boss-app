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

// "hot" past the user's limit while CPU Boss is on, "critical" near the
// silicon's own limit whether it is on or not.
function heat(status) {
  if (!status) return "unknown"
  var t = number(status.temperature, -1)
  if (t < 0) return "unknown"
  if (t >= 95) return "critical"
  var limit = status.settings ? number(status.settings.tempLimit, 85) : 85
  if (status.enabled && t >= limit) return "hot"
  return "normal"
}

function clamp(value, low, high) {
  return Math.max(low, Math.min(high, value))
}
