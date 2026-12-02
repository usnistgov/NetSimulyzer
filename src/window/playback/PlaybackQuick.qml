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

    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Button {
            id: playPauseButton
            enabled: playbackController.controlsEnabled
            Layout.rightMargin: 8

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
        }

        Button {
            id: speedButton
            text: playbackController.speedLabel
            Layout.preferredWidth: implicitWidth

            onClicked: playbackController.openTimeStepDialog()
        }

        // Jump
        Button {
            id: jumpButton
            text: "Jump"
            enabled: playbackController.controlsEnabled

            onClicked: playbackController.openJumpDialog()
        }

        Label {
            id: timeLabel
            text: playbackController.timeLabel

            // System fixed-width font, provided from C++ (QFontDatabase)
            font: fixedFont
        }
    }
}