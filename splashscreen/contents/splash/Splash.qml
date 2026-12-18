/*
    SPDX-FileCopyrightText: 2026 n4n0

    SPDX-License-Identifier: GPL-3.0-or-later
*/

import QtQuick
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    color: "#161616" // the background of the GIF

    // ksplashqml counts the startup stages up from 1 and closes the splash when it reaches stage 6,
    // so stage 5 is the last one on screen
    property int stage

    // the frame where "hello." is written out: the animation stops there, so a slow login keeps
    // the word instead of seeing it erased and written again
    readonly property int writtenFrame: 68
    // with animations turned off in the system settings, show the written word right away
    readonly property bool animate: Kirigami.Units.longDuration > 1

    onStageChanged: {
        if (stage == 2) {
            if (animate) {
                // start writing together with the fade-in, so the first strokes aren't missed
                writing.paused = false;
                introAnimation.running = true;
            } else {
                writing.currentFrame = writtenFrame;
                content.opacity = 1;
            }
        }
    }

    Item {
        id: content
        anchors.fill: parent
        opacity: 0

        AnimatedImage {
            id: writing
            anchors.centerIn: parent
            source: "images/splash.gif"
            paused: true
            fillMode: Image.PreserveAspectFit
            width: Math.min(sourceSize.width, root.width * 0.5)
            height: width * (sourceSize.height / Math.max(1, sourceSize.width))
            smooth: true

            onCurrentFrameChanged: {
                if (currentFrame >= root.writtenFrame) {
                    paused = true;
                }
            }
        }

        // fills up as the stages go by: empty at the first one, full at the last one on screen
        Rectangle {
            anchors.top: writing.bottom
            anchors.topMargin: 32
            anchors.horizontalCenter: parent.horizontalCenter
            width: 160
            height: 3
            radius: 2
            color: "#2a2a2a"

            Rectangle {
                height: parent.height
                radius: 2
                color: "#e0e0e0"
                width: parent.width * Math.max(0, Math.min(1, (root.stage - 1) / 4))
                Behavior on width {
                    enabled: root.animate
                    NumberAnimation { duration: 300; easing.type: Easing.OutCubic }
                }
            }
        }
    }

    OpacityAnimator {
        id: introAnimation
        target: content
        from: 0
        to: 1
        duration: 600
        easing.type: Easing.InOutQuad
        running: false
    }
}
