// Copyright (C) 2026 Consolinno Energy GmbH
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Overlay hook for the support session deep link
// (<scheme>://connect?env=<test|qa|prod>&code=<handoff-code>).
//
// Only loaded for the single ephemeral host of a support session process. The
// redeem request is done in C++ (DirectConnect); this hook applies the session
// token, connects and covers the session view with progress or a persistent
// error until the device is connected.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Nymea
import "../components"

Rectangle {
    id: hook

    property var engine: null
    property var nymeaDiscovery: null

    readonly property var client: engine ? engine.jsonRpcClient : null
    readonly property bool failed: DirectConnect.state === DirectConnect.StateFailed

    visible: DirectConnect.state !== DirectConnect.StateConnected
    color: Style.backgroundColor

    // Swallow all input for the covered session view
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: (wheel) => wheel.accepted = true
    }

    Component.onCompleted: {
        if (DirectConnect.state === DirectConnect.StateIdle) {
            DirectConnect.start()
        } else if (DirectConnect.state === DirectConnect.StateConnecting) {
            connectToDevice()
        }
    }

    Connections {
        target: DirectConnect

        function onStateChanged() {
            if (DirectConnect.state === DirectConnect.StateConnecting) {
                hook.connectToDevice()
            } else if (DirectConnect.state === DirectConnect.StateFailed) {
                connectTimeout.stop()
            }
        }
    }

    Connections {
        target: hook.client

        function onConnectedChanged() {
            if (hook.client.connected && DirectConnect.state === DirectConnect.StateConnecting) {
                connectTimeout.stop()
                DirectConnect.setConnected()
            }
        }

        function onAuthenticationRequiredChanged() {
            if (hook.client.authenticationRequired) {
                hook.client.disconnectFromHost()
                DirectConnect.fail("auth-rejected", "session token not accepted by the device")
            }
        }

        function onCurrentHostChanged() {
            // Without a host the session view would fall back to the connection wizard
            if (hook.client.currentHost === null && DirectConnect.state === DirectConnect.StateConnected) {
                DirectConnect.fail("disconnected", "connection closed")
            }
        }
    }

    Timer {
        id: connectTimeout
        interval: 20000
        repeat: false
        onTriggered: {
            hook.client.disconnectFromHost()
            DirectConnect.fail("connect-timeout", "device not connected within " + interval + " ms")
        }
    }

    function connectToDevice() {
        if (!client || !nymeaDiscovery) {
            DirectConnect.fail("internal", "missing engine or discovery")
            return
        }
        if (!DirectConnect.applyToken(client)) {
            DirectConnect.fail("internal", "session token could not be applied")
            return
        }
        var host = nymeaDiscovery.nymeaHosts.createCloudHost(Configuration.systemName, DirectConnect.tunnelUrl())
        connectTimeout.start()
        client.connectToHost(host)
    }

    function errorText(reason) {
        switch (reason) {
        case "invalid-link":
            return qsTr("The link is invalid. Please open the connection again from the service portal.")
        case "invalid-code":
            return qsTr("The link has expired or has already been used. Please open the connection again from the service portal.")
        case "timeout":
        case "network":
            return qsTr("The server could not be reached. Please check the internet connection and open the connection again from the service portal.")
        case "server-error":
        case "invalid-response":
            return qsTr("The server could not process the request. Please open the connection again from the service portal.")
        case "connect-timeout":
            return qsTr("The device could not be reached. It may be offline.")
        case "auth-rejected":
            return qsTr("The device rejected the access.")
        case "disconnected":
            return qsTr("The connection to the device has been closed.")
        }
        return qsTr("The support session could not be started.")
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Style.margins, 400)
        spacing: Style.margins

        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            visible: !hook.failed
            running: visible
        }

        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font: Style.newH2Font
            color: Style.foregroundColor
            text: {
                if (hook.failed) {
                    return qsTr("Support session failed")
                }
                if (DirectConnect.state === DirectConnect.StateConnecting) {
                    return qsTr("Connecting to the device…")
                }
                return qsTr("Starting support session…")
            }
        }

        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            font: Style.newParagraphFont
            color: Style.foregroundColor
            visible: hook.failed
            text: hook.errorText(DirectConnect.errorReason)
        }

        CoNavbarButton {
            Layout.fillWidth: true
            visible: hook.failed
            text: qsTr("Close")
            onClicked: Qt.quit()
        }
    }
}
