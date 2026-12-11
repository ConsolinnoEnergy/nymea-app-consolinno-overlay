/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
*
* Copyright 2013 - 2020, nymea GmbH
* Contact: contact@nymea.io
*
* This file is part of nymea.
* This project including source code and documentation is protected by
* copyright law, and remains the property of nymea GmbH. All rights, including
* reproduction, publication, editing and translation, are reserved. The use of
* this project is subject to the terms of a license agreement to be concluded
* with nymea GmbH in accordance with the terms of use of nymea GmbH, available
* under https://nymea.io/license
*
* GNU General Public License Usage
* Alternatively, this project may be redistributed and/or modified under the
* terms of the GNU General Public License as published by the Free Software
* Foundation, GNU version 3. This project is distributed in the hope that it
* will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty
* of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General
* Public License for more details.
*
* You should have received a copy of the GNU General Public License along with
* this project. If not, see <https://www.gnu.org/licenses/>.
*
* For any further details and any questions please contact us under
* contact@nymea.io or see our FAQ/Licensing Information on
* https://nymea.io/license/faq
*
* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Nymea

import "../components"
import "../delegates"

Page {
    id: root
    bottomPadding: 0
    property int navigationFooterHeight: 0

    property ThingClass thingClass: thing ? thing.thingClass : null

    // Optional: If set, it will be reconfigred, otherwise a new one will be created
    property Thing thing: null

    signal aborted();
    signal done();

    property bool busy: busyOverlay.shown
    enabled: !busy
    property Component navbarControls: internalPageStack.currentItem
                                       && "navbarControls" in internalPageStack.currentItem
                                       ? internalPageStack.currentItem.navbarControls : null

    QtObject {
        id: d
        property string name: ""
        property var params: []

        function pairThing() {
            if (!root.thing && !hemsManager.canSetUpThingClass(root.thingClass)) {
                console.warn("Cannot set up thing class: Pro feature unavailable", root.thingClass.id);
                return;
            }
            if (root.thingClass.setupMethod !== 0) {
                console.warn("Unexpected setup method for ", root.thingClass.displayName);
                return;
            }

            if (root.thing) {
                engine.thingManager.reconfigureThing(root.thing.id, params);
            } else {
                engine.thingManager.addThing(root.thingClass.id, d.name, params);
            }

            busyOverlay.shown = true;
        }
    }

    Component.onCompleted: {
        console.debug("Starting setup wizard. Create Methods:",
                      root.thingClass.createMethods,
                      "Setup method:",
                      root.thingClass.setupMethod);

        if (root.thingClass.createMethods.indexOf("CreateMethodUser") === -1) {
            console.warn("Expected create method \"user\" not found");
            return;
        }

        if (!root.thing) {
            // Setting up a new thing
            console.debug("Setting up new thing");
            internalPageStack.push(paramsPage);
        } else if (root.thing) {
            // Reconfigure
            console.debug("Reconfiguring existing thing")
            if (root.thingClass.paramTypes.count > 0) {
                // There are params. Open params page in any case
                console.debug("Params:", root.thingClass.paramTypes.count)
                internalPageStack.push(paramsPage)
            } else {
                // No params... go straight to reconfigure/repair
                console.debug("No params")
                if (root.thingClass.setupMethod !== 0) {
                    console.warn("Unexpected setup method for ", root.thingClass.displayName);
                    return;
                }
                console.debug("reconfiguring...")
                // This totally does not make sense... Maybe we should hide the reconfigure button if there are no params?
                engine.thingManager.reconfigureThing(root.thing.id, [])
                busyOverlay.shown = true;
            }
        }
    }

    Connections {
        target: engine.thingManager
        onAddThingReply: function(commandId, thingError, thingId, displayMessage) {
            busyOverlay.shown = false;
            internalPageStack.push(resultsPage, {thingError: thingError, thingId: thingId, message: displayMessage})
        }
        onReconfigureThingReply: function(commandId, thingError, displayMessage) {
            busyOverlay.shown = false;
            internalPageStack.push(resultsPage, {thingError: thingError, thingId: root.thing.id, message: displayMessage})
        }
    }

    StackView {
        id: internalPageStack
        anchors.fill: parent
    }

    Binding {
        target: internalPageStack.currentItem
        property: "navigationFooterHeight"
        value: root.navigationFooterHeight
        when: internalPageStack.currentItem !== null
              && "navigationFooterHeight" in internalPageStack.currentItem
    }
    property QtObject pageStack: QtObject {
        function pop(item) {
            if (internalPageStack.depth > 1) {
                internalPageStack.pop(item)
            } else {
                root.aborted()
            }
        }
    }

    Component {
        id: paramsPage

        SettingsPageBase {
            id: paramsView
            title: root.thing ?
                       qsTr("Reconfigure %1").arg(root.thing.name) :
                       qsTr("Set up %1").arg(root.thingClass.displayName)

            property Component navbarControls: paramsPageControls

            Component {
                id: paramsPageControls
                ColumnLayout {
                    spacing: Style.smallMargins

                    CoNavbarButton {
                        Layout.alignment: Qt.AlignCenter
                        visible: root.thing ? true : false
                        flat: true
                        text: qsTr("Reset values to default")
                        onClicked: {
                            // Need to force reload of model here since otherwise the code below
                            // (to set the parameters to their default values) does not work once
                            // the user made changes to the parameters.
                            var model = paramRepeater.model;
                            paramRepeater.model = [];
                            paramRepeater.model = model;
                            for (var i = 0; i < paramRepeater.count; i++) {
                                paramRepeater.itemAt(i).value = paramRepeater.itemAt(i).paramType.defaultValue;
                            }
                        }
                    }

                    CoNavbarButton {
                        Layout.fillWidth: true
                        text: qsTr("Apply changes")
                        enabled: !root.thing || paramRepeater.dirty
                        onClicked: {
                            var params = [];
                            var leviesIsZero = false;
                            var variableGridFees = false;
                            var gridFeesIsZero = false;
                            let leviesParamId = root.thingClass.paramTypes.findByName("addedLevies").id.toString();
                            let gridFeesParamId = root.thingClass.paramTypes.findByName("addedGridFee").id.toString();
                            let variableGridFeesParamId = root.thingClass.paramTypes.findByName("variableGridFeesToggle").id.toString();
                            if (!leviesParamId) {
                                console.warn("Unable to get parameter ID for addedLevies parameter!");
                                return;
                            }
                            if (!gridFeesParamId) {
                                console.warn("Unable to get parameter ID for addedGridFee parameter!");
                                return;
                            }
                            if (!variableGridFeesParamId) {
                                console.warn("Unable to get parameter ID for variableGridFeesToggle parameter!");
                                return;
                            }
                            for (var i = 0; i < paramRepeater.count; i++) {
                                var param = {};
                                var paramType = paramRepeater.itemAt(i).paramType;
                                if (!paramType.readOnly) {
                                    param.paramTypeId = paramType.id;
                                    param.value = paramRepeater.itemAt(i).value;
                                    console.debug("adding param", param.paramTypeId, param.value);
                                    params.push(param);
                                    if (param.paramTypeId.toString() === leviesParamId) {
                                        leviesIsZero = param.value === 0;
                                    }
                                    if (param.paramTypeId.toString() === gridFeesParamId) {
                                        gridFeesIsZero = param.value === 0;
                                    }
                                    if (param.paramTypeId.toString() === variableGridFeesParamId) {
                                        variableGridFees = param.value;
                                    }
                                }
                            }

                            d.params = params;
                            d.name = nameTextField.text;
                            // When variable grid fees are activated, the grid fees parameter is not used.
                            if (leviesIsZero || (gridFeesIsZero && !variableGridFees)) {
                                var popup = continueWithNullParameterComponent.createObject(paramsView);
                                popup.open();
                            } else {
                                d.pairThing();
                            }
                        }
                    }
                }
            }

            headerText: paramsView.title

            QtObject {
                id: paramd
                property bool variableGridFees: false
            }

            ColumnLayout {
                id: layout
                Layout.fillWidth: true
                Layout.margins: Style.margins
                spacing: Style.margins

                CoFrostyCard {
                    id: nameGroup
                    Layout.fillWidth: true
                    headerText: qsTr("Name")
                    contentTopMargin: Style.smallMargins
                    visible: root.thing ? false : true

                    ColumnLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 0

                        CoInputField {
                            id: nameTextField
                            text: root.thingClass.displayName
                            labelText: qsTr("Please change name if necessary")
                            Layout.fillWidth: true
                        }
                    }
                }

                CoFrostyCard {
                    id: parametersGroup
                    Layout.fillWidth: true
                    headerText: qsTr("Parameters")
                    contentTopMargin: Style.smallMargins
                    visible: paramRepeater.count > 0

                    ColumnLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 0

                        Repeater {
                            id: paramRepeater

                            property bool dirty: false
                            function checkDirty() {
                                for (var i = 0; i < paramRepeater.count; i++) {
                                    if (paramRepeater.itemAt(i) && paramRepeater.itemAt(i).visible && paramRepeater.itemAt(i).dirty) { dirty = true; return; }
                                }
                                dirty = false;
                            }

                            Component.onCompleted: {
                                if (root.thing) {
                                    const param = root.thing.paramByName("variableGridFeesToggle");
                                    if (param) {
                                        paramd.variableGridFees = param.value;
                                    }
                                } else {
                                    const paramType = root.thingClass.paramTypes.findByName("variableGridFeesToggle");
                                    if (paramType) {
                                        paramd.variableGridFees = paramType.defaultValue;
                                    }
                                }
                            }

                            model: root.thingClass.paramTypes
                            delegate: CoParamDelegate {
                                Layout.fillWidth: true
                                enabled: !model.readOnly
                                paramType: root.thingClass.paramTypes.get(index)
                                visible: {
                                    if (paramType.name === "gridOperator") {
                                        return paramd.variableGridFees;
                                    } else if (paramType.name === "addedGridFee") {
                                        return !paramd.variableGridFees;
                                    } else {
                                        return true;
                                    }
                                }

                                onValueChanged: {
                                    if (paramType.name === "variableGridFeesToggle") {
                                        paramd.variableGridFees = value;
                                    }
                                }
                                onDirtyChanged: paramRepeater.checkDirty()
                                onVisibleChanged: paramRepeater.checkDirty()

                                value: {
                                    // Show current param value when reconfiguring a thing and default value
                                    // when setting up a new thing.
                                    if (root.thing) {
                                        var param = root.thing.params.getParam(paramType.id);
                                        return param.value;
                                    } else {
                                        return root.thingClass.paramTypes.get(index).defaultValue;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Component {
                id: continueWithNullParameterComponent
                NymeaDialog {
                    title: qsTr("Incomplete Price Information")
                    text: qsTr(
                              "At least one of your values for levies or grid fees is set to 0. \
As a result, the total price shown will not be complete. \
Please note that the actual final price may be higher.\
\n\nWould you like to continue anyway?"
                              )
                    standardButtons: Dialog.Yes | Dialog.No
                    onAccepted: {
                        d.pairThing();
                    }
                }
            }
        }
    }

    Component {
        id: resultsPage

        Page {
            id: resultsView
            header: CoHeader {
                text: root.thing ? qsTr("Reconfigure %1").arg(root.thing.name) : qsTr("Set up %1").arg(root.thingClass.displayName)
                onBackPressed: pageStack.pop()
            }

            property string thingId
            property int thingError
            property string message

            readonly property bool success: thingError === Thing.ThingErrorNoError

            readonly property Thing thing: root.thing ? root.thing : engine.thingManager.things.getThing(thingId)

            ColumnLayout {
                width: Math.min(500, parent.width - Style.margins * 2)
                anchors.centerIn: parent
                spacing: Style.margins * 2

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    text: resultsView.success ?
                              (root.thing ? qsTr("\“%1\” reconfigured!").arg(resultsView.thing.name) : qsTr("\“%1\” added!").arg(resultsView.thing.name)) :
                              qsTr("Uh oh")
                    color: Style.colors.typography_Headlines_H2
                    font: Style.newH2Font
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: resultsView.success ?
                              qsTr("All done. You can now start using \“%1\”.").arg(resultsView.thing.name) :
                              qsTr("Something went wrong setting up this thing...")
                    font: Style.newParagraphFont
                    color: Style.colors.typography_Basic_Default
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: resultsView.message
                    visible: resultsView.message.length > 0
                    font: Style.newParagraphFont
                    color: Style.colors.typography_Basic_Default
                }

                Button {
                    Layout.fillWidth: true
                    Layout.leftMargin: Style.margins
                    Layout.rightMargin: Style.margins
                    visible: !resultsView.success
                    text: qsTr("Retry")
                    onClicked: {
                        internalPageStack.pop({immediate: true});
                        internalPageStack.pop({immediate: true});
                        d.pairThing();
                    }
                }

                Button {
                    Layout.fillWidth: true
                    Layout.leftMargin: Style.margins
                    Layout.rightMargin: Style.margins
                    text: qsTr("Ok")
                    onClicked: {
                        root.done();
                    }
                }
            }
        }
    }

    BusyOverlay {
        id: busyOverlay
    }
}
