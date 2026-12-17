import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    readonly property var report: backend.features.reports.models || ({})
    readonly property bool shown: backend.features.reports.models !== undefined || accounts.available
    visible: shown
    spacing: 12
    function takeFocus() {
        if (inventory.visible) refresh.forceActiveFocus(Qt.TabFocusReason)
        else accounts.takeFocus()
    }
    PanelHeading { Layout.fillWidth: true; icon: "sparkle"; title: qsTr("Agents and models") }
    AppPanel {
        id: inventory
        Layout.fillWidth: true
        visible: backend.features.reports.models !== undefined
        padding: 14
        ColumnLayout {
            width: parent.width
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                AppText {
                    Layout.fillWidth: true
                    font.weight: Font.DemiBold
                    text: qsTr("Local models")
                    wrapMode: Text.Wrap
                }
                AppButton {
                    id: refresh
                    objectName: "modelsRefresh"
                    text: qsTr("Refresh")
                    enabled: !root.report.busy
                    leadingIcon: "refresh"
                    spinning: !!root.report.busy
                    onClicked: backend.features.refresh("models")
                }
            }
            AppText {
                Layout.fillWidth: true
                secondary: true
                wrapMode: Text.Wrap
                text: qsTr("Check hardware fit and running models. Paired models use the last saved network report. Open Agents to download, update, remove, pair or share models.")
            }
            AppText {
                Layout.fillWidth: true
                visible: !!root.report.agentCommands && root.report.agentCommands.length > 0
                wrapMode: Text.Wrap
                text: qsTr("Agent commands on this computer · %1").arg((root.report.agentCommands || []).join(", "))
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
                color: theme.warningText
                visible: !!root.report.partial
                wrapMode: Text.Wrap
                text: qsTr("Some model information is unavailable. Check the local runtime and refresh.")
            }
            AppText {
                Layout.fillWidth: true
                visible: !!root.report.best
                text: qsTr("Recommended for this computer · %1").arg(root.report.best || "")
                wrapMode: Text.WrapAnywhere
            }
            AppText {
                Layout.fillWidth: true
                visible: !!root.report.rows && !root.report.rows.length && !root.report.partial
                text: qsTr("No models found.")
            }
            AppCombo {
                id: choice
                objectName: "modelInventory"
                Layout.fillWidth: true
                visible: count > 0
                label: qsTr("Model")
                model: root.report.rows || []
                textRole: "id"
                currentIndex: count > 0 ? 0 : -1
            }
            ColumnLayout {
                Layout.fillWidth: true
                readonly property var model: (root.report.rows || [])[choice.currentIndex] || ({})
                id: details
                visible: !!model.id
                AppText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: [details.model.name, details.model.kind, details.model.paired ? qsTr("Paired · cached") :
                          details.model.installed ? qsTr("Installed") : qsTr("Catalog")].join(" · ")
                }
                AppText {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    secondary: true
                    text: [details.model.offline ? qsTr("Offline") : details.model.unit === "active" ? qsTr("Running") :
                          details.model.unit || "", details.model.fit === "yes" ? qsTr("Fits") :
                          details.model.fit === "no" ? qsTr("Does not fit") : qsTr("Fit unknown"),
                          details.model.reason].filter(Boolean).join(" · ")
                }
                AppButton {
                    readonly property bool selected: root.report.agent === "local" && root.report.pin === details.model.id
                    visible: !!details.model.selectable || selected
                    enabled: !selected
                    text: selected ? qsTr("Default agent model") : qsTr("Use as default agent")
                    onClicked: {
                        const id = details.model.id
                        confirm.open_(qsTr("Change default agent?"), qsTr("Choose %1 as the local agent default. Omarchy checks its launcher, account dispatcher and shared instructions. It can create an instructions file. No model is started or downloaded.").arg(id),
                            [], qsTr("Use model"), false, function () { backend.features.change("models", "default", id) })
                    }
                }
            }
        }
    }
    FeatureControls {
        id: accounts
        Layout.fillWidth: true
        section: "accounts"
        title: qsTr("Account alerts")
        description: qsTr("Set the usage percentage at which Omarchy offers to switch accounts. You decide when to switch.")
    }
}
