import QtQuick
import QtQuick.Layouts

AppPanel {
    id: root
    readonly property bool shown: backend.features.reports.rollcall !== undefined
    readonly property var report: backend.features.reports.rollcall || ({})
    visible: shown
    padding: 16
    function takeFocus() { run.forceActiveFocus(Qt.TabFocusReason) }

    ColumnLayout {
        width: parent.width
        spacing: 10
        PanelHeading {
            Layout.fillWidth: true
            title: qsTr("Rollcall")
            icon: "chip"
            AppButton {
                id: run
                objectName: "rollcallRun"
                leadingIcon: "refresh"
                enabled: !root.report.busy
                spinning: !!root.report.busy
                text: qsTr("Run checks")
                onClicked: backend.features.refresh("rollcall")
            }
        }
        AppText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            secondary: true
            text: root.report.error || (root.report.checks
                  ? qsTr("%1 passed · %2 failed · %3 skipped").arg(root.report.passed).arg(root.report.failed).arg(root.report.skipped)
                  : qsTr("Check hardware, drivers and system services. The report stays in this window."))
        }
        Repeater {
            model: root.report.checks || []
            delegate: ColumnLayout {
                id: row
                required property var modelData
                Layout.fillWidth: true
                spacing: 4
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: theme.hairline }
                RowLayout {
                    Layout.fillWidth: true
                    AppText { Layout.fillWidth: true; mono: true; text: row.modelData.id }
                    AppText {
                        text: row.modelData.result === "pass" ? qsTr("Passed") : row.modelData.result === "fail" ? qsTr("Failed") : qsTr("Skipped")
                        color: row.modelData.result === "fail" ? theme.dangerText : row.modelData.result === "pass" ? theme.accentText : theme.muted
                    }
                }
                AppText {
                    Layout.fillWidth: true
                    secondary: true
                    wrapMode: Text.Wrap
                    text: row.modelData.detail
                }
            }
        }
    }
}
