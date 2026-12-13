import QtQuick
import QtQuick.Layouts
import Mixxx 1.0 as Mixxx

// Groove Station: the sequencer and synth of Mixxx's Groove panel, with the
// FX Station over its sound, as an app of its own.
Window {
    id: window

    // Each panel can be hidden; at least one is always shown
    property bool showGroove: true
    property bool showFx: true

    // With little height both panels don't fit: one at a time
    readonly property bool compact: height < 560
    onCompactChanged: {
        if (compact && showGroove && showFx) {
            showFx = false;
        }
    }

    color: "#0b0e13"
    height: 720
    title: "Groove Station"
    visibility: Window.FullScreen
    width: 1280

    Mixxx.ControlProxy {
        id: bpmControl

        group: "[FxStation]"
        key: "bpm"
    }

    Mixxx.ControlProxy {
        id: tapControl

        group: "[FxStation]"
        key: "tap"
    }

    // A button of the top bar: lit when active. With autoRepeat it acts on
    // press and repeats while held (the BPM buttons sweep the tempo)
    component BarButton: Rectangle {
        id: barButton

        property bool active: false
        property color activeColor: "#00e5ff"
        property bool autoRepeat: false
        property string text: ""
        signal clicked
        signal pressed
        signal released

        border.color: active ? activeColor : "#323a48"
        border.width: active ? 2 : 1
        color: barTap.pressed ? "#2a3240" : (active ? Qt.darker(activeColor, 2.6) : "#161b24")
        radius: 4
        scale: barTap.pressed ? 0.95 : 1.0

        Behavior on color {
            ColorAnimation {
                duration: 80
            }
        }
        Behavior on scale {
            NumberAnimation {
                duration: 70
            }
        }

        Text {
            anchors.centerIn: parent
            color: barButton.active ? "#ffffff" : "#b0bec5"
            font.bold: true
            font.pixelSize: 14
            text: barButton.text
        }
        Timer {
            id: repeatTimer

            interval: 350
            repeat: true

            onTriggered: {
                interval = 70;
                barButton.clicked();
            }
        }
        TapHandler {
            id: barTap

            gesturePolicy: TapHandler.ReleaseWithinBounds
            longPressThreshold: 3600

            onPressedChanged: {
                if (barTap.pressed) {
                    barButton.pressed();
                    if (barButton.autoRepeat) {
                        barButton.clicked();
                        repeatTimer.interval = 350;
                        repeatTimer.restart();
                    }
                } else {
                    repeatTimer.stop();
                    barButton.released();
                }
            }
            onTapped: {
                if (!barButton.autoRepeat) {
                    barButton.clicked();
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4

        // ---- Top bar ----
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: "#12161d"
            radius: 6

            RowLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 8

                Text {
                    color: "#b2ff59"
                    font.bold: true
                    font.letterSpacing: 2
                    font.pixelSize: 16
                    text: "GROOVE STATION"
                }
                // Tells this app from the first release when both are installed
                Rectangle {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredHeight: 20
                    Layout.preferredWidth: versionText.implicitWidth + 12
                    border.color: "#b2ff59"
                    color: "transparent"
                    radius: 10

                    Text {
                        id: versionText

                        anchors.centerIn: parent
                        color: "#b2ff59"
                        font.bold: true
                        font.pixelSize: 11
                        text: "2.0"
                    }
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 96
                    active: window.showGroove
                    activeColor: "#76ff03"
                    text: "GROOVE"
                    onClicked: {
                        if (window.compact) {
                            window.showGroove = true;
                            window.showFx = false;
                            return;
                        }
                        window.showGroove = !window.showGroove;
                        if (!window.showGroove && !window.showFx) {
                            window.showFx = true;
                        }
                    }
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 96
                    active: window.showFx
                    text: "FX ST"
                    onClicked: {
                        if (window.compact) {
                            window.showFx = true;
                            window.showGroove = false;
                            return;
                        }
                        window.showFx = !window.showFx;
                        if (!window.showGroove && !window.showFx) {
                            window.showGroove = true;
                        }
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                // Tap tempo, also with the FX panel hidden
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 64
                    text: "TAP"
                    onPressed: tapControl.value = 1
                    onReleased: tapControl.value = 0
                }
                Text {
                    color: "#90a4ae"
                    font.bold: true
                    font.pixelSize: 12
                    text: "BPM"
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 44
                    autoRepeat: true
                    text: "−"
                    onClicked: bpmControl.value = Math.max(20, Math.round(bpmControl.value) - 1)
                }
                Text {
                    Layout.preferredWidth: 64
                    color: "#ffffff"
                    font.bold: true
                    font.pixelSize: 22
                    horizontalAlignment: Text.AlignHCenter
                    text: Number(bpmControl.value).toFixed(1)
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 44
                    autoRepeat: true
                    text: "+"
                    onClicked: bpmControl.value = Math.min(300, Math.round(bpmControl.value) + 1)
                }
            }
        }

        // ---- Groove Station: sequencer, finger drums and synth keys ----
        GrooveStation {
            Layout.fillHeight: true
            Layout.fillWidth: true
            visible: window.showGroove

            onCloseRequested: {
                window.showGroove = false;
                window.showFx = true;
            }
        }

        // ---- FX Station: a strip under Groove, or the whole window alone ----
        FxStation {
            Layout.fillHeight: !window.showGroove
            Layout.fillWidth: true
            Layout.preferredHeight: window.showGroove ? Math.min(280, window.height * 0.4) : -1
            visible: window.showFx

            onCloseRequested: {
                window.showFx = false;
                window.showGroove = true;
            }
        }
    }
}
