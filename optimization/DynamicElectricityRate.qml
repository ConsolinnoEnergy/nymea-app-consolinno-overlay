import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Qt5Compat.GraphicalEffects

import Nymea
import NymeaApp.Utils
import "../components"
import "../delegates"
import "../optimization"
import "../thingconfiguration"

StackView {
    id: root

    property string startView

    initialItem: setUpComponent

    readonly property string epexDayAheadThingClassId: "{678dd2a6-b162-4bfb-98cc-47f225f9008c}"

    ThingsProxy {
        id: feedInTariffThings
        engine: _engine
        shownInterfaces: ["feedintariff"]
    }

    ThingsProxy {
        id: electricityTariffThings
        engine: _engine
        shownInterfaces: ["dynamicelectricitypricing"]
    }

    ThingClassesProxy {
        id: feedInTariffThingClasses
        engine: _engine
        filterInterface: "feedintariff"
        includeProvidedInterfaces: true
        hiddenThingClassIds: hemsManager.proRestrictedThingClassIds
    }

    Component {
        id: setUpComponent
        Page {
            id: setupPage
            bottomPadding: 0
            property int navigationFooterHeight: 0

            header: null

            CoHeader {
                id: header
                anchors { left: parent.left; right: parent.right; top: parent.top }
                z: 1
                blurSource: bodyFlickable
                text: qsTr("Tariff and export payments")
                backButtonVisible: true
                onBackPressed: {
                    pageStack.pop();
                }
            }

            Flickable {
                id: bodyFlickable
                anchors.fill: parent
                topMargin: header.height
                clip: true
                contentHeight: contentColumn.implicitHeight +
                               contentColumn.anchors.topMargin +
                               contentColumn.anchors.bottomMargin + navigationFooterHeight
                Component.onCompleted: Qt.callLater(() => contentY = -topMargin)

                ColumnLayout {
                    id: contentColumn
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    anchors.margins: Style.margins
                    spacing: Style.margins

                    CoFrostyCard {
                        Layout.fillWidth: true
                        contentTopMargin: noElectricityTariffCard.visible ? Style.smallMargins : Style.margins
                        headerText: qsTr("Electricity tariff")

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            spacing: 0

                            Repeater {
                                model: electricityTariffThings

                                delegate: CoCard {
                                    Layout.fillWidth: true
                                    iconLeft: Qt.resolvedUrl("/icons/euro.svg")
                                    text: model.name
                                    property Thing thing: electricityTariffThings.get(index)
                                    showChildrenIndicator: true
                                    deletable: true
                                    interactive: true
                                    property int pageStackPopsAfterConfigure: 1

                                    Component.onCompleted: {
                                        if (root.startView === "configure" && index === 0) {
                                            pageStackPopsAfterConfigure = 2;
                                            Qt.callLater(onClicked);
                                        }
                                    }

                                    onClicked: {
                                        var isEpexDayAheadThing =
                                                thing.thingClassId.toString() === root.epexDayAheadThingClassId;
                                        var pageUrl = isEpexDayAheadThing ?
                                                    "qrc:///ui/thingconfiguration/EpexDayAheadSetup.qml" :
                                                    "qrc:///ui/thingconfiguration/ConsolinnoSetupWizard.qml";
                                        var page = pageStack.push(Qt.resolvedUrl(pageUrl),
                                                                  { thing: thing });
                                        page.done.connect(function() {
                                            for (var i = 0; i < pageStackPopsAfterConfigure; i++) {
                                                pageStack.pop();
                                            }
                                        });
                                        page.aborted.connect(function() {
                                            for (var i = 0; i < pageStackPopsAfterConfigure; i++) {
                                                pageStack.pop();
                                            }
                                        });
                                    }
                                    onDeleteClicked: {
                                        var popup = removeDialogComponent.createObject(root, { thing: thing });
                                        popup.open();
                                    }
                                }
                            }

                            CoCard {
                                id: noElectricityTariffCard
                                Layout.fillWidth: true
                                topMargin: 0
                                visible: electricityTariffThings.count === 0
                                text: qsTr("There is no electricity tariff set up yet.")
                                interactive: false
                            }

                            CoComboBox {
                                id: energyRateComboBox
                                Layout.fillWidth: true
                                labelText: qsTr("Add Rate")
                                visible: electricityTariffThings.count === 0
                                textRole: "displayName"
                                valueRole: "id"
                                model: ThingClassesProxy {
                                    id: currentThing
                                    engine: _engine
                                    filterInterface: "dynamicelectricitypricing"
                                    includeProvidedInterfaces: true
                                    hiddenThingClassIds: hemsManager.proRestrictedThingClassIds
                                }
                            }

                            Button {
                                id: addElectricityTariffButton
                                Layout.fillWidth: true
                                Layout.rightMargin: Style.margins
                                Layout.leftMargin: Style.margins
                                visible: electricityTariffThings.count === 0
                                enabled: thingClass !== null
                                text: qsTr("Add")
                                property ThingClass thingClass: energyRateComboBox.currentIndex >= 0 ?
                                                                    currentThing.get(energyRateComboBox.currentIndex) :
                                                                    null

                                onClicked: {
                                    if (!hemsManager.canSetUpThingClass(thingClass)) {
                                        console.warn("Cannot set up thing class: Pro feature unavailable");
                                        return;
                                    }
                                    var isEpexDayAheadThing =
                                            thingClass.id.toString() === root.epexDayAheadThingClassId;
                                    var pageUrl = isEpexDayAheadThing ?
                                                "qrc:///ui/thingconfiguration/EpexDayAheadSetup.qml" :
                                                "qrc:///ui/thingconfiguration/ConsolinnoSetupWizard.qml";
                                    var page = pageStack.push(Qt.resolvedUrl(pageUrl), { thingClass: thingClass });
                                    page.done.connect(function() {
                                        pageStack.pop();
                                    });
                                    page.aborted.connect(function() {
                                        pageStack.pop();
                                    });
                                }
                            }
                        }
                    }

                    CoFrostyCard {
                        Layout.fillWidth: true
                        contentTopMargin: noExportTariffCard.visible ? Style.smallMargins : Style.margins
                        headerText: qsTr("Export tariff")

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            spacing: Style.smallMargins

                            Repeater {
                                model: feedInTariffThings

                                delegate: CoCard {
                                    Layout.fillWidth: true
                                    iconLeft: Qt.resolvedUrl("/icons/euro.svg")
                                    property Thing thing: feedInTariffThings.get(index)
                                    text: {
                                        if (!thing) { return ""; }
                                        let feedInRateParam = thing.paramByName("feedInRate");
                                        if (feedInRateParam) {
                                            return NymeaUtils.floatToLocaleString(feedInRateParam.value) + " ct/kWh";
                                        }
                                        return thing.name;
                                    }
                                    showChildrenIndicator: true
                                    deletable: true
                                    interactive: true
                                    property int pageStackPopsAfterConfigure: 1

                                    Component.onCompleted: {
                                        if (root.startView === "configure" && index === 0) {
                                            pageStackPopsAfterConfigure = 2;
                                            Qt.callLater(onClicked);
                                        }
                                    }

                                    onClicked: {
                                        var pageUrl = "qrc:///ui/thingconfiguration/ConsolinnoSetupWizard.qml";
                                        var page = pageStack.push(Qt.resolvedUrl(pageUrl),
                                                                  { thing: thing });
                                        page.done.connect(function() {
                                            for (var i = 0; i < pageStackPopsAfterConfigure; i++) {
                                                pageStack.pop();
                                            }
                                        });
                                        page.aborted.connect(function() {
                                            for (var i = 0; i < pageStackPopsAfterConfigure; i++) {
                                                pageStack.pop();
                                            }
                                        });
                                    }
                                    onDeleteClicked: {
                                        var popup = removeDialogComponent.createObject(root, { thing: thing });
                                        popup.open();
                                    }
                                }
                            }

                            CoCard {
                                id: noExportTariffCard
                                Layout.fillWidth: true
                                topMargin: 0
                                visible: feedInTariffThings.count === 0
                                text: qsTr("There is no export tariff set up yet.")
                                interactive: false
                            }

                            Button {
                                id: addExportTariffButton
                                Layout.fillWidth: true
                                Layout.rightMargin: Style.margins
                                Layout.leftMargin: Style.margins
                                visible: feedInTariffThings.count === 0
                                enabled: thingClass !== null
                                text: qsTr("Add")
                                property ThingClass thingClass: feedInTariffThingClasses.count > 0 ?
                                                                    feedInTariffThingClasses.get(0) :
                                                                    null

                                onClicked: {
                                    if (!hemsManager.canSetUpThingClass(thingClass)) {
                                        console.warn("Cannot set up thing class: Pro feature unavailable");
                                        return;
                                    }
                                    var pageUrl = "qrc:///ui/thingconfiguration/ConsolinnoSetupWizard.qml";
                                    var page = pageStack.push(Qt.resolvedUrl(pageUrl), { thingClass: thingClass });
                                    page.done.connect(function() {
                                        pageStack.pop();
                                    });
                                    page.aborted.connect(function() {
                                        pageStack.pop();
                                    });
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: removeDialogComponent
        NymeaDialog {
            id: removeDialog
            title: qsTr("Remove thing?")
            text: qsTr("Are you sure you want to remove %1 and all associated settings?").arg(thing.name)
            standardButtons: Dialog.Yes | Dialog.No

            property Thing thing: null

            onAccepted: {
                engine.thingManager.removeThing(thing.id);
            }
        }
    }
}
