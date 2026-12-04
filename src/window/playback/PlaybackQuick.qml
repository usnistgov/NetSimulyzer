import QtQuick
import QtQuick.Controls.Fusion
import QtQuick.Layouts

Item {
    id: root
    anchors.fill: parent

    palette {
        window: "#19232D"
        windowText: "#E0E1E3"
        base: "#19232D"
        text: "#E0E1E3"
        button: "#455364"
        buttonText: "#E0E1E3"
        light: "#54687A"
        midlight: "#455364"
        mid: "#37414F"
        dark: "#19232D"
        shadow: "#0E1419"
        highlight: "#346792"
        highlightedText: "#E0E1E3"

        disabled {
            button: "#37414F"
            buttonText: "#788D9C"
            windowText: "#788D9C"
            text: "#788D9C"
            highlight: "#37414F"
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#162633"
    }

    component PlaybackButton: Button {
        id: control
        implicitHeight: 28
        leftPadding: 14
        rightPadding: 14
        font.pixelSize: 13

        contentItem: Text {
            text: control.text
            font: control.font
            color: control.enabled ? "#E0E1E3" : "#6B7B88"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            implicitWidth: 60
            radius: 6
            color: !control.enabled ? "#1E2E3B"
                 : control.down ? "#3A4E60"
                 : control.hovered ? "#31424F"
                 : "#263644"
            border.width: 1
            border.color: control.visualFocus ? "#4A90D9" : "#2F4050"

            Behavior on color { ColorAnimation { duration: 80 } }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        PlaybackButton {
            id: playPauseButton
            enabled: playbackController.controlsEnabled
            Layout.rightMargin: 8
            Layout.preferredWidth: 60

            // Icon-only button (the SVGs are already light-colored)
            display: AbstractButton.IconOnly
            icon.width: 20
            icon.height: 20
            contentItem: Item {
                Image {
                    anchors.centerIn: parent
                    source: playPauseButton.icon.source
                    sourceSize: Qt.size(playPauseButton.icon.width, playPauseButton.icon.height)
                    opacity: playPauseButton.enabled ? 1.0 : 0.4
                }
            }

            icon.source: playbackController.atEnd && !playbackController.playing
                ? "qrc:/src/window/playback/icons/reset.svg"
                : (playbackController.playing ? "qrc:/src/window/playback/icons/pause.svg"
                    : "qrc:/src/window/playback/icons/play.svg")

            onClicked: playbackController.togglePlayPause()
        }

        Slider {
            id: timelineSlider
            enabled: playbackController.controlsEnabled
            Layout.fillWidth: true

            to: 1.0

            value: playbackController.sliderPosition
            onMoved: playbackController.sliderMoved(value)

            background: Rectangle {
                x: timelineSlider.leftPadding
                y: timelineSlider.topPadding + timelineSlider.availableHeight / 2 - height / 2
                implicitWidth: 200
                implicitHeight: 4
                width: timelineSlider.availableWidth
                height: implicitHeight
                radius: 2
                color: "#0F1A23"

                Rectangle {
                    width: timelineSlider.visualPosition * parent.width
                    height: parent.height
                    radius: 2
                    color: timelineSlider.enabled ? "#4A90D9" : "#2F4050"
                }
            }

            handle: Rectangle {
                x: timelineSlider.leftPadding + timelineSlider.visualPosition * (timelineSlider.availableWidth - width)
                y: timelineSlider.topPadding + timelineSlider.availableHeight / 2 - height / 2
                implicitWidth: 18
                implicitHeight: 18
                radius: 9
                color: timelineSlider.pressed ? "#C8CDD2" : "#E6E8EA"
                border.width: 1
                border.color: "#0B1218"
                opacity: timelineSlider.enabled ? 1.0 : 0.6
            }
        }

        PlaybackButton {
            id: speedButton
            text: playbackController.speedLabel
            Layout.preferredWidth: implicitWidth

            onClicked: playbackController.openTimeStepDialog()
        }

        PlaybackButton {
            id: jumpButton
            text: "Jump"
            enabled: playbackController.controlsEnabled

            onClicked: playbackController.openJumpDialog()
        }

        Label {
            id: timeLabel
            text: playbackController.timeLabel
            color: "#E0E1E3"
            Layout.leftMargin: 4

            // System fixed-width font, provided from C++ (QFontDatabase)
            font: fixedFont
        }
    }
}