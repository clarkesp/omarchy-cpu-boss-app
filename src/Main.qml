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
    readonly property string mode: status.mode || ""
    readonly property bool guard: status.guard === true
    readonly property real temperature: typeof status.temperature === "number" ? status.temperature : -1
    readonly property int tempLimit: status.tempLimit || 0

    // Numbers in the language's own separators; reading translator.language
    // makes every binding that calls this re-render on a language switch.
    function fmt(value, decimals) {
        translator.language
        return Number(value).toLocaleString(Qt.locale(), 'f', decimals)
    }

    function temperatureColor(t) {
        if (t < 0) return "#808080"
        if (t >= 95) return "#ff5c57"
        if (guard && t >= tempLimit) return "#ffb454"
        return theme.accent
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.setMode("quiet") }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.setMode("normal") }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; enabled: backend.connected; onActivated: backend.setMode("max") }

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
                                : !win.guard ? qsTr("Power-saver, guard off")
                                : status.holding ? qsTr("Cooling down to %1 °C").arg(win.tempLimit)
                                : qsTr("Guard keeping the CPU under %1 °C").arg(win.tempLimit)
                        }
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
                            visible: win.guard
                            width: 2
                            height: parent.height + 8
                            anchors.verticalCenter: parent.verticalCenter
                            x: parent.width * parent.fraction(win.tempLimit) - 1
                            color: "white"
                            opacity: 0.8
                        }
                    }

                    Label {
                        visible: win.guard && status.holding === true && hardware.powerControl === true
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: 0.65
                        font.pixelSize: 12
                        text: qsTr("Power held at %1 W to stay under the limit").arg(win.fmt(status.appliedPowerLimit || 0, 1))
                    }
                }

                MenuSeparator { Layout.fillWidth: true; visible: backend.connected }

                // ---------- Modes ----------
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    spacing: 6
                    visible: backend.connected

                    Label { text: qsTr("POWER PROFILE"); font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.2; opacity: 0.6 }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: [
                                { name: "quiet", title: qsTr("Power-saver"), detail: qsTr("Guard off") },
                                { name: "normal", title: qsTr("Balanced"), detail: qsTr("Under %1 °C").arg(win.settings.normalTemp || 80) },
                                { name: "max", title: qsTr("Performance"), detail: qsTr("Under %1 °C").arg(win.settings.maxTemp || 90) }
                            ]
                            Button {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                highlighted: win.mode === modelData.name
                                text: modelData.title + "\n" + modelData.detail
                                font.capitalization: Font.MixedCase
                                onClicked: backend.setMode(modelData.name)
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: 0.55
                        font.pixelSize: 12
                        text: qsTr("Every boot starts in Power-saver.")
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
                        ["1", qsTr("Power-saver")],
                        ["2", qsTr("Balanced")],
                        ["3", qsTr("Performance")],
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
}
