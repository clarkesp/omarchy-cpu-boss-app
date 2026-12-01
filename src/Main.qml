import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 480
    height: 720
    minimumWidth: 400
    minimumHeight: 560
    visible: true
    title: "CPU Boss"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false

    readonly property var status: backend.status
    readonly property var settings: status.settings || ({})
    readonly property var hardware: status.hardware || ({})
    readonly property bool enabled: status.enabled === true
    readonly property real temperature: typeof status.temperature === "number" ? status.temperature : -1
    readonly property int tempLimit: settings.tempLimit || 85

    // Numbers in the language's own separators; reading translator.language
    // makes every binding that calls this re-render on a language switch.
    function fmt(value, decimals) {
        translator.language
        return Number(value).toLocaleString(Qt.locale(), 'f', decimals)
    }

    function temperatureColor(t) {
        if (t < 0) return "#808080"
        if (t >= 95) return "#ff5c57"
        if (enabled && t >= tempLimit) return "#ffb454"
        return theme.accent
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.setEnabled(!win.enabled) }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.applyPreset("quiet") }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.applyPreset("balanced") }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.applyPreset("full") }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ScrollView {
            id: scroller
            anchors.fill: parent
            contentWidth: availableWidth

            ColumnLayout {
                width: scroller.availableWidth
                spacing: 18

                Item { Layout.preferredHeight: 6 }

                // ---------- Header ----------
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: "CPU Boss"
                            font.pixelSize: 24
                            font.bold: true
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            opacity: 0.65
                            font.pixelSize: 13
                            text: !backend.connected ? qsTr("Service not running")
                                : !win.enabled ? qsTr("Off: the CPU runs on its factory limits")
                                : status.holding ? qsTr("Cooling down to %1 °C").arg(win.tempLimit)
                                : qsTr("Keeping the CPU under %1 °C").arg(win.tempLimit)
                        }
                    }

                    Switch {
                        id: powerSwitch
                        enabled: backend.connected
                        checked: win.enabled
                        onToggled: backend.setEnabled(checked)
                        Accessible.name: qsTr("CPU Boss on")
                    }
                }

                // ---------- Not running ----------
                Rectangle {
                    visible: backend.error !== ""
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    implicitHeight: errorText.implicitHeight + 24
                    radius: theme.radius
                    color: "#2a1a1a"
                    border.color: "#ff5c57"
                    border.width: 1

                    Label {
                        id: errorText
                        anchors.fill: parent
                        anchors.margins: 12
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                        text: backend.error
                        color: "#ffb0ad"
                    }
                }

                // ---------- Temperature ----------
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 10
                    visible: backend.connected

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: win.temperature >= 0 ? qsTr("%1 °C").arg(win.fmt(Math.round(win.temperature), 0)) : "—"
                            font.pixelSize: 56
                            font.bold: true
                            color: win.temperatureColor(win.temperature)
                        }
                        Item { Layout.fillWidth: true }
                        ColumnLayout {
                            spacing: 4
                            Stat { label: qsTr("Speed"); value: qsTr("%1 GHz").arg(win.fmt((status.speed || 0) / 1000, 1)) }
                            Stat {
                                label: qsTr("Power")
                                value: typeof status.power === "number" ? qsTr("%1 W").arg(win.fmt(status.power, 1)) : "—"
                            }
                            Stat {
                                label: qsTr("Fan")
                                value: typeof status.fanSpeed === "number" ? qsTr("%1 RPM").arg(win.fmt(status.fanSpeed, 0)) : qsTr("Not reported")
                            }
                            Stat {
                                visible: typeof status.throttles === "number" && status.throttles >= 0
                                label: qsTr("Throttles since boot")
                                value: win.fmt(status.throttles || 0, 0)
                            }
                        }
                    }

                    // A gauge from 30 to 100 °C with a tick at the limit.
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: 10
                        readonly property real low: 30
                        readonly property real high: 100
                        function fraction(t) { return Math.max(0, Math.min(1, (t - low) / (high - low))) }

                        Rectangle { anchors.fill: parent; radius: height / 2; color: "#26262b" }
                        Rectangle {
                            height: parent.height
                            radius: height / 2
                            width: Math.max(height, parent.width * parent.fraction(win.temperature))
                            color: win.temperatureColor(win.temperature)
                            Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
                        }
                        Rectangle {
                            visible: win.enabled
                            width: 2
                            height: parent.height + 8
                            anchors.verticalCenter: parent.verticalCenter
                            x: parent.width * parent.fraction(win.tempLimit) - 1
                            color: "white"
                            opacity: 0.8
                        }
                    }

                    Label {
                        visible: win.enabled && status.holding === true && hardware.powerControl === true
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: 0.65
                        font.pixelSize: 12
                        text: qsTr("Power held at %1 W to stay under the limit").arg(win.fmt(status.appliedPowerLimit || 0, 1))
                    }
                }

                MenuSeparator { Layout.fillWidth: true; visible: backend.connected }

                // ---------- Limits ----------
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 6
                    visible: backend.connected
                    enabled: backend.connected

                    Label { text: qsTr("LIMITS"); font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.2; opacity: 0.6 }

                    LimitSlider {
                        label: qsTr("Maximum temperature")
                        from: hardware.tempMinimum || 60
                        to: hardware.tempMaximum || 95
                        stepSize: 1
                        current: win.tempLimit
                        format: function(v) { return qsTr("%1 °C").arg(win.fmt(v, 0)) }
                        onCommitted: function(v) { backend.setTempLimit(Math.round(v)) }
                    }

                    LimitSlider {
                        visible: hardware.powerControl === true
                        label: qsTr("Power limit")
                        from: hardware.powerMinimum || 5
                        to: hardware.powerMaximum || 45
                        stepSize: 1
                        // 0 means no cap, shown at the right end of the track.
                        current: settings.powerLimit > 0 ? settings.powerLimit : to
                        format: function(v) { return v >= to ? qsTr("No cap") : qsTr("%1 W").arg(win.fmt(v, 0)) }
                        onCommitted: function(v) { backend.setPowerLimit(v >= to ? 0 : v) }
                    }

                    LimitSlider {
                        visible: hardware.speedControl === true
                        label: qsTr("Maximum speed")
                        from: Math.max(800, hardware.speedMinimum || 800)
                        to: hardware.speedMaximum || 4000
                        stepSize: 100
                        current: settings.maxSpeed > 0 ? settings.maxSpeed : to
                        format: function(v) { return v >= to ? qsTr("No cap") : qsTr("%1 GHz").arg(win.fmt(v / 1000, 1)) }
                        onCommitted: function(v) { backend.setMaxSpeed(v >= to ? 0 : Math.round(v)) }
                    }

                    Label {
                        visible: !win.enabled
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: 0.55
                        font.pixelSize: 12
                        text: qsTr("Limits are saved now and take effect when CPU Boss is on.")
                    }
                }

                MenuSeparator { Layout.fillWidth: true; visible: backend.connected }

                // ---------- Presets ----------
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 6
                    visible: backend.connected

                    Label { text: qsTr("PRESETS"); font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.2; opacity: 0.6 }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: [
                                { name: "quiet", title: qsTr("Quiet"), detail: qsTr("75 °C · 15 W") },
                                { name: "balanced", title: qsTr("Balanced"), detail: qsTr("85 °C · 25 W") },
                                { name: "full", title: qsTr("Full"), detail: qsTr("95 °C · no cap") }
                            ]
                            Button {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                flat: false
                                text: modelData.title + "\n" + modelData.detail
                                font.capitalization: Font.MixedCase
                                onClicked: backend.applyPreset(modelData.name)
                            }
                        }
                    }
                }

                // ---------- Bar ----------
                Button {
                    visible: !backend.onBar
                    Layout.leftMargin: 24
                    text: qsTr("Add the icon to the top bar")
                    font.capitalization: Font.MixedCase
                    onClicked: backend.addToBar()
                }

                Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.bottomMargin: 16
                    wrapMode: Text.WordWrap
                    opacity: 0.4
                    font.pixelSize: 11
                    text: qsTr("Version %1 · Press ? for shortcuts").arg(appVersion)
                }
            }
        }

        // ---------- Shortcuts overlay ----------
        Rectangle {
            anchors.fill: parent
            visible: win.helpVisible
            color: "#e00e0e10"

            MouseArea { anchors.fill: parent; onClicked: win.helpVisible = false }

            GridLayout {
                anchors.centerIn: parent
                columns: 2
                columnSpacing: 24
                rowSpacing: 10

                Repeater {
                    model: [
                        ["Space", qsTr("Switch CPU Boss on or off")],
                        ["1", qsTr("Quiet preset")],
                        ["2", qsTr("Balanced preset")],
                        ["3", qsTr("Full preset")],
                        ["?", qsTr("Show or hide shortcuts")],
                        ["Q", qsTr("Quit")]
                    ]
                    delegate: Item {
                        required property var modelData
                        required property int index
                        Layout.columnSpan: 2
                        implicitWidth: keyLabel.width + 24 + actionLabel.implicitWidth
                        implicitHeight: Math.max(keyLabel.implicitHeight, actionLabel.implicitHeight)
                        Label { id: keyLabel; width: 56; text: modelData[0]; font.bold: true; color: theme.accent; horizontalAlignment: Text.AlignRight }
                        Label { id: actionLabel; x: keyLabel.width + 24; text: modelData[1] }
                    }
                }
            }
        }
    }

    component Stat: RowLayout {
        property string label: ""
        property string value: ""
        Layout.alignment: Qt.AlignRight
        spacing: 10
        Label { text: parent.label; opacity: 0.6; font.pixelSize: 13 }
        Label { text: parent.value; font.pixelSize: 13; font.bold: true; Layout.minimumWidth: 64; horizontalAlignment: Text.AlignRight }
    }

    component LimitSlider: ColumnLayout {
        id: limit
        property string label: ""
        property real from: 0
        property real to: 1
        property real stepSize: 1
        property real current: 0
        property var format: function(v) { return String(v) }
        signal committed(real value)

        Layout.fillWidth: true
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Label { text: limit.label; Layout.fillWidth: true; elide: Text.ElideRight }
            Label {
                text: limit.format(slider.pressed ? slider.value : limit.current)
                font.bold: true
            }
        }

        Slider {
            id: slider
            Layout.fillWidth: true
            from: limit.from
            to: limit.to
            stepSize: limit.stepSize
            snapMode: Slider.SnapAlways
            // Follows the service except while the user holds the knob.
            Binding on value { value: limit.current; when: !slider.pressed }
            // The range arrives with the first status, after the value; a
            // value clamped to the old range would otherwise stay clamped.
            onToChanged: if (!pressed) value = limit.current
            onFromChanged: if (!pressed) value = limit.current
            onPressedChanged: if (!pressed && value !== limit.current) limit.committed(value)
            Keys.onReleased: function(event) {
                if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) limit.committed(value)
            }
        }
    }
}
