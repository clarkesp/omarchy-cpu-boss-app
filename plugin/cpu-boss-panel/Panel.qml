import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Model.js" as Model

// CPU Boss in the Omarchy bar: the package temperature beside a chip icon,
// and a panel to switch the limits on and set them.
//
// The widget never touches the hardware. It reads the status file the root
// service rewrites every second, and changes settings by running the
// cpu-boss command, which asks the service over its socket.
Panel {
  id: root
  moduleName: "cpu-boss.panel"
  ipcTarget: "cpu-boss.panel"

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  property var status: null
  property string lastError: ""
  property var pendingCommand: null
  property int rowIndex: 0
  property int presetIndex: 1
  property bool cursorActive: false

  readonly property bool running: status !== null
  readonly property bool enabled: running && status.enabled === true
  readonly property var limits: running && status.settings ? status.settings : ({})
  readonly property var hardware: running && status.hardware ? status.hardware : ({})
  readonly property real temperature: running ? Model.number(status.temperature, -1) : -1
  readonly property int tempLimit: Model.number(limits.tempLimit, 85)
  readonly property string heat: Model.heat(status)
  readonly property bool showTemperature: setting("showTemperature", true) !== false

  readonly property real powerMin: Model.number(hardware.powerMinimum, 5)
  readonly property real powerMax: Model.number(hardware.powerMaximum, 45)
  readonly property real speedMin: Math.max(800, Model.number(hardware.speedMinimum, 800))
  readonly property real speedMax: Model.number(hardware.speedMaximum, 4000)

  readonly property var presets: ["quiet", "balanced", "full"]
  readonly property var rows: {
    if (!running) return ["open"]
    var list = ["switch", "temp"]
    if (hardware.powerControl === true) list.push("power")
    if (hardware.speedControl === true) list.push("speed")
    return list.concat(["presets", "open"])
  }
  readonly property string currentRow: cursorActive ? rows[Math.min(rowIndex, rows.length - 1)] : ""

  readonly property string heroMeta: {
    if (!running) return strings.t("notRunning")
    if (!enabled) return strings.t("off")
    return (status.holding ? strings.t("cooling") : strings.t("keeping")).arg(Commons.I18n.formatNumber(tempLimit, 0))
  }

  function readStatus(raw) {
    root.status = Model.parseStatus(raw, Date.now())
  }

  // One cpu-boss command at a time; while one runs, only the newest waiting
  // change is kept, so dragging a slider does not queue a dozen writes.
  function run(args) {
    if (actionProc.running) {
      pendingCommand = args
      return
    }
    lastError = ""
    actionProc.command = ["cpu-boss"].concat(args).concat(["--json"])
    actionProc.running = true
  }

  function setEnabled(on) { run([on ? "on" : "off"]) }
  function setTemp(value) { run(["set", "temp-limit=" + Math.round(value)]) }
  function setPower(value) { run(["set", "power-limit=" + (value >= powerMax ? "off" : Math.round(value))]) }
  function setSpeed(value) { run(["set", "max-speed=" + (value >= speedMax ? "off" : Math.round(value))]) }
  function applyPreset(name) { run(["preset", name]) }
  function openApp() {
    Quickshell.execDetached(["cpu-boss", "popup"])
    root.close()
  }

  function powerLabel(value) {
    return value >= powerMax ? strings.t("noCap") : Commons.I18n.formatNumber(Math.round(value), 0) + " W"
  }
  function speedLabel(value) {
    return value >= speedMax ? strings.t("noCap") : Commons.I18n.formatNumber(value / 1000, 1) + " GHz"
  }

  function adjust(row, direction) {
    if (row === "temp") setTemp(Model.clamp(tempLimit + direction, Model.number(hardware.tempMinimum, 60), Model.number(hardware.tempMaximum, 95)))
    else if (row === "power") {
      var watts = limits.powerLimit > 0 ? limits.powerLimit : powerMax
      setPower(Model.clamp(watts + direction, powerMin, powerMax))
    } else if (row === "speed") {
      var mhz = limits.maxSpeed > 0 ? limits.maxSpeed : speedMax
      setSpeed(Model.clamp(mhz + direction * 100, speedMin, speedMax))
    } else if (row === "presets") presetIndex = Model.clamp(presetIndex + direction, 0, presets.length - 1)
  }

  function moveCursor(dx, dy) {
    if (!cursorActive) { cursorActive = true; return }
    if (dy !== 0) rowIndex = Model.clamp(rowIndex + dy, 0, rows.length - 1)
    else if (dx !== 0) adjust(currentRow, dx)
  }

  function activateCursor() {
    if (currentRow === "switch") setEnabled(!enabled)
    else if (currentRow === "presets") applyPreset(presets[presetIndex])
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
      if (root.pendingCommand) {
        var next = root.pendingCommand
        root.pendingCommand = null
        root.run(next)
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
    onPressed: function(b) {
      if (b === Qt.RightButton && root.running) root.setEnabled(!root.enabled)
      else root.toggle()
    }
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
          trailingControl: Component {
            ToggleSwitch {
              visible: root.running
              checked: root.enabled
              hasCursor: root.currentRow === "switch"
              foreground: root.bar.foreground
              onToggled: root.setEnabled(!root.enabled)
              onHovered: function(h) { if (h) root.hoverRow("switch") }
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
              visible: root.enabled && root.status.holding === true && root.hardware.powerControl === true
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

        // ---------- Limits ----------
        PanelSeparator { visible: root.running; foreground: root.bar.foreground }

        Column {
          visible: root.running
          width: parent.width
          spacing: Style.space(6)

          PanelSectionHeader {
            text: strings.t("limits")
            foreground: root.bar.foreground
            fontFamily: root.bar.fontFamily
          }

          LimitRow {
            rowId: "temp"
            label: strings.t("maxTemperature")
            minimum: Model.number(root.hardware.tempMinimum, 60)
            maximum: Model.number(root.hardware.tempMaximum, 95)
            current: root.tempLimit
            format: function(v) { return Commons.I18n.formatNumber(Math.round(v), 0) + " °C" }
            onCommitted: function(v) { root.setTemp(v) }
          }

          LimitRow {
            visible: root.hardware.powerControl === true
            rowId: "power"
            label: strings.t("powerLimit")
            minimum: root.powerMin
            maximum: root.powerMax
            current: root.limits.powerLimit > 0 ? root.limits.powerLimit : root.powerMax
            format: function(v) { return root.powerLabel(v) }
            onCommitted: function(v) { root.setPower(v) }
          }

          LimitRow {
            visible: root.hardware.speedControl === true
            rowId: "speed"
            label: strings.t("maxSpeed")
            minimum: root.speedMin
            maximum: root.speedMax
            step: 100
            current: root.limits.maxSpeed > 0 ? root.limits.maxSpeed : root.speedMax
            format: function(v) { return root.speedLabel(v) }
            onCommitted: function(v) { root.setSpeed(v) }
          }

          Text {
            visible: !root.enabled
            width: parent.width
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: strings.t("savedWhileOff")
            color: root.bar.foreground
            opacity: 0.55
            font.family: root.bar.fontFamily
            font.pixelSize: Style.font.caption
          }
        }

        // ---------- Presets ----------
        PanelSeparator { visible: root.running; foreground: root.bar.foreground }

        Column {
          visible: root.running
          width: parent.width
          spacing: Style.space(10)

          PanelSectionHeader {
            text: strings.t("presets")
            foreground: root.bar.foreground
            fontFamily: root.bar.fontFamily
          }

          Row {
            id: presetRow
            width: parent.width
            spacing: Style.space(6)
            readonly property real cellWidth: (width - spacing * (root.presets.length - 1)) / root.presets.length

            Repeater {
              model: root.presets
              Button {
                required property string modelData
                required property int index
                width: presetRow.cellWidth
                text: strings.t(modelData)
                fontSize: Style.font.bodySmall
                foreground: root.bar.foreground
                fontFamily: root.bar.fontFamily
                bordered: true
                hasCursor: root.currentRow === "presets" && root.presetIndex === index
                onClicked: root.applyPreset(modelData)
                onHovered: function(h) {
                  if (h) {
                    root.hoverRow("presets")
                    root.presetIndex = index
                  }
                }
              }
            }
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

  // A labelled slider that follows the service and sends its value when the
  // knob is let go (or nudged from the keyboard).
  component LimitRow: Item {
    id: limitRow
    property string rowId: ""
    property string label: ""
    property real minimum: 0
    property real maximum: 1
    property real step: 1
    property real current: 0
    property var format: function(v) { return String(v) }
    signal committed(real value)

    width: parent ? parent.width : 0
    implicitHeight: limitColumn.implicitHeight + Style.space(8)

    Rectangle {
      anchors.fill: parent
      radius: Style.cornerRadius
      color: Qt.rgba(root.bar.foreground.r, root.bar.foreground.g, root.bar.foreground.b, 0.06)
      visible: root.currentRow === limitRow.rowId
    }

    HoverHandler {
      onHoveredChanged: if (hovered) root.hoverRow(limitRow.rowId)
    }

    Column {
      id: limitColumn
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.verticalCenter: parent.verticalCenter
      anchors.leftMargin: Style.space(4)
      anchors.rightMargin: Style.space(4)

      Item {
        width: parent.width
        implicitHeight: limitLabel.implicitHeight

        Text {
          id: limitLabel
          textFormat: Text.PlainText
          anchors.left: parent.left
          anchors.right: limitValue.left
          anchors.rightMargin: Style.space(8)
          text: limitRow.label
          elide: Text.ElideRight
          color: root.bar.foreground
          opacity: 0.75
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.bodySmall
        }

        Text {
          id: limitValue
          textFormat: Text.PlainText
          anchors.right: parent.right
          text: limitRow.format(slider.liveValue)
          color: root.bar.foreground
          font.family: root.bar.fontFamily
          font.pixelSize: Style.font.bodySmall
          font.bold: true
        }
      }

      PanelSlider {
        id: slider
        width: parent.width
        bar: root.bar
        minimum: limitRow.minimum
        maximum: limitRow.maximum
        step: limitRow.step
        value: limitRow.current
        onReleased: function(v) {
          var snapped = Math.round(v / limitRow.step) * limitRow.step
          if (snapped !== limitRow.current) limitRow.committed(snapped)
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
