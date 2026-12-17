import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    readonly property bool shown: camera.available || microphone.available
    visible: shown
    spacing: 12
    function takeFocus() { (camera.available ? camera : microphone).takeFocus() }

    PanelHeading { Layout.fillWidth: true; title: qsTr("Device controls"); icon: "sliders" }
    FeatureControls {
        id: camera
        Layout.fillWidth: true
        section: "camera"
        title: qsTr("Camera image")
        description: qsTr("Read the saved image settings for a tuned camera without starting a video stream.")
    }
    FeatureControls {
        id: microphone
        Layout.fillWidth: true
        section: "mv7plus"
        title: qsTr("Shure MV7+")
        description: qsTr("Read the microphone’s onboard settings. Use manual level for gain, limiter and compressor controls.")
    }
}
