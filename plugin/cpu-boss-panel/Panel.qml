import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Model.js" as Model

// CPU Boss in the Omarchy bar: the package temperature beside a chip icon,
// and a panel with three modes. Each mode is an Omarchy power profile; the
// root service follows the profile and guards the temperature in Normal and
// Max.
//
// The widget never touches the hardware. It reads the status file the root
// service rewrites every second, and switches modes by running
// `cpu-boss mode`, which changes the power profile.
Panel {
  id: root
  moduleName: "io.github.clarkesp.cpu-boss"
  ipcTarget: "io.github.clarkesp.cpu-boss"

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  property var status: null
  property string lastError: ""
  property string pendingMode: ""
  property int rowIndex: 0
  property int modeIndex: 0
  property bool cursorActive: false

  readonly property bool running: status !== null
  readonly property string mode: running ? String(status.mode || "") : ""
  readonly property bool guard: running && status.guard === true
  readonly property var limits: running && status.settings ? status.settings : ({})
  readonly property real temperature: running ? Model.number(status.temperature, -1) : -1
  readonly property int tempLimit: running ? Model.number(status.tempLimit, 0) : 0
  readonly property string heat: Model.heat(status)
  readonly property bool showTemperature: setting("showTemperature", true) !== false

  readonly property var modes: ["quiet", "normal", "max"]
  readonly property var rows: running ? ["modes", "open"] : ["open"]
  readonly property string currentRow: cursorActive ? rows[Math.min(rowIndex, rows.length - 1)] : ""

  readonly property string heroMeta: {
    if (!running) return strings.t("notRunning")
    if (!guard) return strings.t("guardOff")
    return (status.holding ? strings.t("cooling") : strings.t("keeping")).arg(Commons.I18n.formatNumber(tempLimit, 0))
  }

  function modeDetail(name) {
    if (name === "quiet") return strings.t("quietDetail")
    var limit = name === "max" ? Model.number(limits.maxTemp, 90) : Model.number(limits.normalTemp, 80)
    return strings.t("under").arg(Commons.I18n.formatNumber(limit, 0))
  }

  function readStatus(raw) {
    root.status = Model.parseStatus(raw, Date.now())
  }

  // One cpu-boss command at a time; a click while one runs is kept and sent
  // after it, so the last mode clicked is the one that sticks.
  function setMode(name) {
    if (actionProc.running) {
      pendingMode = name
      return
    }
    lastError = ""
    actionProc.command = ["cpu-boss", "mode", name, "--json"]
    actionProc.running = true
  }

  function openApp() {
    Quickshell.execDetached(["cpu-boss", "popup"])
    root.close()
  }

  function moveCursor(dx, dy) {
    if (!cursorActive) {
      cursorActive = true
      modeIndex = Math.max(0, modes.indexOf(mode))
      return
    }
    if (dy !== 0) rowIndex = Model.clamp(rowIndex + dy, 0, rows.length - 1)
    else if (dx !== 0 && currentRow === "modes") modeIndex = Model.clamp(modeIndex + dx, 0, modes.length - 1)
  }

  function activateCursor() {
    if (currentRow === "modes") setMode(modes[modeIndex])
    else if (currentRow === "open") openApp()
  }

  function hoverRow(id) {
    cursorActive = true
    rowIndex = Math.max(0, rows.indexOf(id))
  }

  onOpenedChanged: {
    if (opened) {
      cursorActive = false
      rowIndex = 0
      statusFile.reload()
    }
  }

  FileView {
    id: statusFile
    path: "/run/cpu-boss/status.json"
    printErrors: false
    onLoaded: root.readStatus(text())
    onLoadFailed: root.readStatus("")
  }

  // The file is replaced by a rename every second, which a file watch
  // loses, so it is simply re-read: more often while the panel is open.
  Timer {
    interval: root.opened ? 1000 : 2000
    running: true
    repeat: true
    onTriggered: statusFile.reload()
  }

  Process {
    id: actionProc
    stderr: StdioCollector {
      waitForEnd: true
      onStreamFinished: root.lastError = String(text || "").replace(/^cpu-boss: /, "").trim()
    }
    onExited: {
      statusFile.reload()
      if (root.pendingMode !== "") {
        const next = root.pendingMode
        root.pendingMode = ""
        root.setMode(next)
      }
    }
  }

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: ""
    labelText: root.showTemperature && !vertical && root.temperature >= 0
      ? Commons.I18n.formatNumber(Math.round(root.temperature), 0) + "°"
      : ""
    slotSize: Style.bar.iconSlot * (labelText !== "" ? 2 : 1)
    // Over the limit (or near the silicon's own) the bar's urgent colour, as
    // Omarchy marks anything else that wants attention.
    active: root.heat === "hot" || root.heat === "critical"
    dimmed: !root.running
    tooltipText: ""
    onPressed: function(b) { root.toggle() }
  }

  KeyboardPanel {
    id: panel
    anchorItem: button
    owner: root
    bar: root.bar
    open: root.opened
    focusTarget: panel.loadedContent
    contentWidth: panel.fittedContentWidth(Style.space(360))
    contentHeight: panel.fittedContentHeight(panel.loadedContentHeight)

    content: PanelKeyCatcher {
      anchors.fill: parent
      implicitHeight: column.implicitHeight
      onMoveRequested: function(dx, dy) { root.moveCursor(dx, dy) }
      onActivateRequested: root.activateCursor()
      onCloseRequested: root.close()
      onTabRequested: function(direction) { root.switchPanel(direction) }

      Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        spacing: Style.space(14)

        PanelHero {
          title: strings.t("title")
          meta: root.heroMeta
          foreground: root.bar.foreground
          fontFamily: root.bar.fontFamily
          iconComponent: Component {
            Text {
              textFormat: Text.PlainText
              text: ""
              color: root.bar.foreground
              font.family: root.bar.fontFamily
              font.pixelSize: Style.font.display
            }
          }
        }

        // ---------- Not running ----------
        Text {
          visible: !root.running
          width: parent.width
          wrapMode: Text.WordWrap
          textFormat: Text.PlainText
          text: strings.t("notRunningHelp")
          color: root.bar.foreground
          opacity: 0.7
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.bodySmall
        }

        // ---------- Readings ----------
        Item {
          visible: root.running
          width: parent.width
          implicitHeight: Math.max(bigTemp.implicitHeight, readings.implicitHeight)

          Text {
            id: bigTemp
            textFormat: Text.PlainText
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: root.temperature >= 0 ? Commons.I18n.formatNumber(Math.round(root.temperature), 0) + "°" : "—"
            color: root.heat === "hot" || root.heat === "critical" ? root.bar.urgent : root.bar.foreground
            font.family: root.bar.fontFamily
            font.pixelSize: Style.font.displayLarge
            font.bold: true
            Behavior on color { ColorAnimation { duration: Style.duration(200) } }
          }

          Column {
            id: readings
            anchors.left: bigTemp.right
            anchors.leftMargin: Style.space(20)
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Style.spacing.labelGap

            InfoPair {
              label: strings.t("speed")
              value: root.running ? Commons.I18n.formatNumber(Model.number(root.status.speed, 0) / 1000, 1) + " GHz" : "—"
            }
            InfoPair {
              label: strings.t("power")
              value: root.running && typeof root.status.power === "number" ? Commons.I18n.formatNumber(root.status.power, 1) + " W" : "—"
            }
            InfoPair {
              visible: root.guard && root.status.holding === true && root.status.hardware && root.status.hardware.powerControl === true
              label: strings.t("powerNow")
              value: root.running ? Commons.I18n.formatNumber(Model.number(root.status.appliedPowerLimit, 0), 1) + " W" : ""
            }
            InfoPair {
              label: strings.t("fan")
              value: !root.running ? "—"
                : typeof root.status.fanSpeed === "number" ? Commons.I18n.formatNumber(root.status.fanSpeed, 0) + " RPM"
                : strings.t("fanNotReported")
            }
            InfoPair {
              visible: root.running && Model.number(root.status.throttles, -1) >= 0
              label: strings.t("throttles")
              value: root.running ? Commons.I18n.formatNumber(Model.number(root.status.throttles, 0), 0) : ""
            }
          }
        }

        Text {
          visible: root.lastError !== "" || (root.running && typeof root.status.error === "string")
          width: parent.width
          wrapMode: Text.WordWrap
          textFormat: Text.PlainText
          text: root.lastError !== "" ? root.lastError : (root.running ? String(root.status.error || "") : "")
          color: root.bar.urgent
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.bodySmall
        }

        // ---------- Modes ----------
        PanelSeparator { visible: root.running; foreground: root.bar.foreground }

        Column {
          visible: root.running
          width: parent.width
          spacing: Style.space(10)

          PanelSectionHeader {
            text: strings.t("powerProfile")
            foreground: root.bar.foreground
            fontFamily: root.bar.fontFamily
          }

          Row {
            id: modeRow
            width: parent.width
            spacing: Style.space(6)
            readonly property real cellWidth: (width - spacing * (root.modes.length - 1)) / root.modes.length

            Repeater {
              model: root.modes
              Button {
                required property string modelData
                required property int index
                width: modeRow.cellWidth
                iconText: Model.profileIcon(modelData)
                iconSize: Style.font.title
                text: Model.profileLabel(modelData, Commons.I18n.t)
                tooltipText: root.modeDetail(modelData)
                fontSize: Style.font.bodySmall
                foreground: root.bar.foreground
                fontFamily: root.bar.fontFamily
                horizontalPadding: Style.spacing.controlPaddingX
                verticalPadding: Style.spacing.controlPaddingY + Style.space(2)
                bordered: true
                active: root.mode === modelData
                hasCursor: root.currentRow === "modes" && root.modeIndex === index
                onClicked: root.setMode(modelData)
                onHovered: function(h) {
                  if (h) {
                    root.hoverRow("modes")
                    root.modeIndex = index
                  }
                }
              }
            }
          }

          Text {
            width: parent.width
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: root.modeDetail(root.mode !== "" ? root.mode : "quiet") + " · " + strings.t("bootsQuiet")
            color: root.bar.foreground
            opacity: 0.55
            font.family: root.bar.fontFamily
            font.pixelSize: Style.font.caption
          }
        }

        PanelSeparator { foreground: root.bar.foreground }

        Button {
          width: parent.width
          text: strings.t("openApp")
          fontSize: Style.font.bodySmall
          foreground: root.bar.foreground
          fontFamily: root.bar.fontFamily
          hasCursor: root.currentRow === "open"
          onClicked: root.openApp()
          onHovered: function(h) { if (h) root.hoverRow("open") }
        }
      }
    }
  }

  component InfoPair: Row {
    property string label: ""
    property string value: ""

    width: parent.width
    spacing: Style.space(8)

    Text {
      textFormat: Text.PlainText
      text: parent.label
      color: root.bar.foreground
      opacity: 0.6
      font.family: root.bar.fontFamily
      font.pixelSize: Style.font.bodySmall
    }
    Item { width: Math.max(0, parent.width - parent.children[0].implicitWidth - parent.children[2].implicitWidth - parent.spacing * 2); height: 1 }
    Text {
      textFormat: Text.PlainText
      text: parent.value
      color: root.bar.foreground
      font.family: root.bar.fontFamily
      font.pixelSize: Style.font.bodySmall
    }
  }
}
