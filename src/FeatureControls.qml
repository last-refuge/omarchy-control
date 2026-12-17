import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppPanel {
    id: root
    required property string section
    required property string title
    required property string description
    readonly property var report: backend.features.reports[section] || ({})
    readonly property bool available: backend.features.reports[section] !== undefined
    visible: available
    padding: 14
    function takeFocus() { refresh.forceActiveFocus(Qt.TabFocusReason) }
    function apply(key, value) {
        const commit = function() { backend.features.change(root.section, key, value) }
        if (section === "camera") {
            confirm.open_(qsTr("Save camera adjustments?"),
                qsTr("Omarchy will save this setting and may restart the camera relay. This can interrupt an active video call."),
                [], qsTr("Save"), false, commit)
        } else if (key === "preset") {
            confirm.open_(qsTr("Apply microphone preset?"),
                qsTr("This replaces several microphone settings and unmutes the microphone. There is no automatic undo."),
                [], qsTr("Apply and unmute"), true, commit)
        } else if (key === "mute" && value === "0") {
            confirm.open_(qsTr("Unmute the MV7+?"), qsTr("Apps using this microphone may hear you immediately."),
                [], qsTr("Unmute"), false, commit)
        } else {
            commit()
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            AppText {
                Layout.fillWidth: true
                text: root.title
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Accessible.role: Accessible.Heading
            }
            AppButton {
                id: refresh
                objectName: root.section + "Refresh"
                leadingIcon: "refresh"
                spinning: !!root.report.busy
                enabled: !root.report.busy
                text: qsTr("Refresh")
                Accessible.name: qsTr("Refresh %1").arg(root.title)
                onClicked: backend.features.refresh(root.section)
            }
        }
        AppText {
            Layout.fillWidth: true
            secondary: true
            wrapMode: Text.Wrap
            text: root.description
        }
        AppText {
            Layout.fillWidth: true
            visible: text.length > 0
            color: root.report.error ? theme.warningText : theme.foreground
            wrapMode: Text.Wrap
            text: root.report.error || root.report.message || ""
        }
        AppText {
            Layout.fillWidth: true
            visible: !!root.report.partial
            color: theme.warningText
            wrapMode: Text.Wrap
            text: qsTr("Some settings could not be read. Only available controls are shown.")
        }
        Repeater {
            model: root.report.controls || []
            delegate: ColumnLayout {
                id: row
                required property var modelData
                objectName: root.section + "Control_" + modelData.key
                readonly property bool choice: modelData.options.length > 0
                Layout.fillWidth: true
                spacing: 4
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.hairline }
                RowLayout {
                    Layout.fillWidth: true
                    AppText {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: row.modelData.label
                    }
                    AppCombo {
                        id: combo
                        visible: row.choice
                        Layout.preferredWidth: Math.min(root.width * 0.48, implicitWidth)
                        model: row.modelData.options
                        currentIndex: row.choice ? row.modelData.value : -1
                        label: row.modelData.label
                        proportional: true
                        onActivated: function(index) {
                            const requested = String(index)
                            currentIndex = Qt.binding(function() { return row.modelData.value })
                            root.apply(row.modelData.key, requested)
                        }
                    }
                    AppText {
                        visible: !row.choice
                        mono: true
                        text: slider.value.toFixed(root.section === "camera" ? 2 : row.modelData.step < 1 ? 1 : 0)
                              + (root.section === "accounts" ? "%" : "")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: !row.choice
                    AppSlider {
                        id: slider
                        Layout.fillWidth: true
                        Layout.minimumWidth: 48
                        label: row.modelData.label
                        from: row.modelData.min
                        to: row.modelData.max
                        stepSize: row.modelData.step
                        snapMode: Slider.SnapAlways
                        value: row.modelData.value
                    }
                    AppButton {
                        text: qsTr("Apply")
                        Accessible.name: qsTr("Apply %1").arg(row.modelData.label)
                        enabled: Math.abs(slider.value - row.modelData.value) > 0.00001
                        onClicked: root.apply(row.modelData.key, slider.value.toFixed(2))
                    }
                }
            }
        }
        Flow {
            Layout.fillWidth: true
            Layout.preferredHeight: childrenRect.height
            visible: root.section === "mv7plus" && !!root.report.controls && !root.report.partial
            spacing: 8
            AppButton { text: qsTr("Neutral preset"); onClicked: root.apply("preset", "neutral") }
            AppButton { text: qsTr("Factory preset"); onClicked: root.apply("preset", "factory") }
        }
    }
}
