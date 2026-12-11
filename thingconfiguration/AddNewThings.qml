import QtQuick
import Qt5Compat.GraphicalEffects
import QtQuick.Layouts
import QtQuick.Controls
import Nymea
import "../components"
import "../delegates"
import NymeaApp.Utils

Page {
    id: root
    bottomPadding: 0
    property int navigationFooterHeight: 0

    // EEBUS gateway thingClass ID – detected and handled specially so that the
    // directToDiscovery flow in SetupEEBUSWizard is used instead of the generic wizard.
    readonly property string eebusGatewayThingClassId: "d7448dd7-cafc-4ef7-9169-09ea657f755c"

    property string filterInterface: ""
    property var thingsListId: []
    property Thing thingDevice

    function combinedHiddenThingClassIds(limitedIds, proIds) {
        let ids = limitedIds.slice();
        for (let i = 0; i < proIds.length; ++i)
            ids.push(proIds[i]);
        return ids;
    }

    function refreshAllDelegates() {
        for (let i = 0; i < baseInterfaceRepeater.count; ++i) {
            let item = baseInterfaceRepeater.itemAt(i);
            if (item && item.refresh) {
                item.refresh();
            }
        }
    }

    StackView.onActivated: {
        refreshAllDelegates();
    }

    header: null

    CoHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        z: 1
        text: qsTr("Set up new device")
        onBackPressed: {
            pageStack.pop();
        }
    }

    Connections {
        target: engine.thingManager

        onThingAdded: function(thing) {
            thingDevice = thing
        }
    }

    function startWizard(thingClass) {
        if (!hemsManager.canSetUpThingClass(thingClass)) {
            console.warn("Cannot set up thing class: Pro feature unavailable", thingClass.id);
            return;
        }
        var page = pageStack.push(Qt.resolvedUrl("ConsolinnoSetupWizard.qml"), {thingClass: thingClass});
        page.done.connect(function() {
            var thingPage = "";
            if (thingClass.interfaces.includes("heatpump")) {
                thingPage = pageStack.push("../optimization/HeatingOptimization.qml", {
                    heatingConfiguration: hemsManager.heatingConfigurations.getHeatingConfiguration(thingDevice.id),
                    heatPumpThing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else if (thingClass.interfaces.includes("evcharger")) {
                thingPage = pageStack.push("../optimization/EvChargerOptimization.qml", {
                    thing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else if (thingClass.interfaces.includes("heatingrod")) {
                thingPage = pageStack.push("../optimization/HeatingElementOptimization.qml", {
                    heatingElementConfiguration: hemsManager.heatingElementConfigurations.getHeatingElementConfiguration(thingDevice.id),
                    heatRodThing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else if (thingClass.interfaces.includes("solarinverter")) {
                thingPage = pageStack.push("../optimization/PVOptimization.qml", {
                    pvConfiguration: hemsManager.pvConfigurations.getPvConfiguration(thingDevice.id),
                    thing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else if (thingClass.interfaces.includes("energystorage")) {
                thingPage = pageStack.push("../optimization/BatteryOptimization.qml", {
                    batteryConfiguration: hemsManager.batteryConfigurations.getBatteryConfiguration(thingDevice.id),
                    thing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else if (thingClass.interfaces.includes("powersocket")) {
                thingPage = pageStack.push("../optimization/SwitchableConsumerOptimization.qml", {
                    switchConfiguration: hemsManager.switchConfigurations.getSwitchConfiguration(thingDevice.id),
                    switchThing: thingDevice,
                    calledFromAssistant: true
                });
                navigateBack(thingPage);
            } else {
                pageStack.pop(root);
            }
        })
        page.aborted.connect(function() {
            pageStack.pop();
        })

        function navigateBack(thingPage){
            thingPage.done.connect(function() {
                pageStack.pop(root);
                pageStack.pop();
            })
        }
    }

    QtObject {
        id: d
        property var baseInterfacesWithThingClasses: ({})
    }

    ThingClassesProxy {
        id: allThingClassesProxy
        engine: _engine
        includeProvidedInterfaces: true
        groupByInterface: true
    }

    Component.onCompleted: {
        let map = {};
        for (let i = 0; i < allThingClassesProxy.count; ++i) {
            const item = allThingClassesProxy.get(i);
            const baseInterface = item.baseInterface;
            if (!map[baseInterface]) {
                map[baseInterface] = [];
            }
            map[baseInterface].push(item.id);
        }
        d.baseInterfacesWithThingClasses = map;
    }

    ThingsProxy {
        id: gridSupport
        engine: _engine
        shownInterfaces: ["gridsupport"]
    }

    ThingsProxy {
        id: epexDataSource
        engine: _engine
        shownInterfaces: ["epexdatasource"]
    }

    ThingsProxy {
        id: evCharger
        engine: _engine
        shownInterfaces: ["evcharger"]
    }

    ThingsProxy {
        id: heatPump
        engine: _engine
        shownInterfaces: ["heatpump"]
    }

    ThingsProxy {
        id: heatingRod
        engine: _engine
        shownInterfaces: ["heatingrod"]
    }

    ThingClassesProxy {
        id: thingClassesProxyEvCharger
        engine: _engine
        filterInterface: "evcharger"
        includeProvidedInterfaces: true
    }

    ThingClassesProxy {
        id: thingClassesProxyHeatPump
        engine: _engine
        filterInterface: "heatpump"
        includeProvidedInterfaces: true
    }
    ThingClassesProxy {
        id: thingClassesProxyElectrics
        engine: _engine
        filterInterface: "dynamicelectricitypricing"
        includeProvidedInterfaces: true
    }
    ThingClassesProxy {
        id: thingClassesProxyFeedInTariffs
        engine: _engine
        filterInterface: "feedintariff"
        includeProvidedInterfaces: true
    }
    ThingClassesProxy {
        id: thingClassesProxySmartHeatingRod
        engine: _engine
        filterInterface: "heatingrod"
        includeProvidedInterfaces: true
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        CoInputField {
            id: filterField
            Layout.fillWidth: true
            Layout.topMargin: header.height
            labelText: qsTr("Search")

            Component.onCompleted: {
                if (Qt.platform.os !== "android" && Qt.platform.os !== "ios") {
                    textField.forceActiveFocus()
                }
            }
        }

        Flickable {
            id: bodyFlickable
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Style.margins
            Layout.rightMargin: Style.margins
            contentHeight: layout.implicitHeight + layout.anchors.topMargin + layout.anchors.bottomMargin + root.navigationFooterHeight
            clip: true

            ColumnLayout {
                id: layout
                anchors { left: parent.left; right: parent.right; top: parent.top }
                anchors.bottomMargin: Style.margins
                spacing: Style.margins

                Repeater {
                    id: baseInterfaceRepeater
                    model: Object.keys(d.baseInterfacesWithThingClasses)

                    delegate: CoFrostyCard {
                        Layout.fillWidth: true
                        contentTopMargin: 8
                        headerText: app.interfaceToString(modelData)
                        visible: thingClassesProxy.count > 0

                        property var limitedThingClassIds: []

                        Component.onCompleted: {
                            refresh();
                        }

                        function refresh(){
                            var thingsListId = [];
                            if (evCharger.count >= 3) {
                                for (let i = 0; i < thingClassesProxyEvCharger.count; i++) {
                                    thingsListId[thingsListId.length] = thingClassesProxyEvCharger.get(i).id.toString();
                                }
                            }
                            if (heatPump.count === 1) {
                                for (let i = 0; i < thingClassesProxyHeatPump.count; i++) {
                                    thingsListId[thingsListId.length] = thingClassesProxyHeatPump.get(i).id.toString();
                                }
                            }
                            if (heatingRod.count === 1) {
                                for (let i = 0; i < thingClassesProxySmartHeatingRod.count; i++) {
                                    thingsListId[thingsListId.length] = thingClassesProxySmartHeatingRod.get(i).id.toString();
                                }
                            }
                            if (gridSupport.count === 1) {
                                thingsListId[thingsListId.length] = gridSupport.get(0).thingClass.id.toString();
                            }
                            if (epexDataSource.count === 1) {
                                thingsListId[thingsListId.length] = epexDataSource.get(0).thingClass.id.toString();
                            }
                            for (let i = 0; i < thingClassesProxyElectrics.count; i++) {
                                thingsListId[thingsListId.length] = thingClassesProxyElectrics.get(i).id.toString();
                            }
                            for (let i = 0; i < thingClassesProxyFeedInTariffs.count; i++) {
                                thingsListId[thingsListId.length] = thingClassesProxyFeedInTariffs.get(i).id.toString();
                            }
                            limitedThingClassIds = thingsListId;
                        }

                        ThingClassesProxy {
                            id: thingClassesProxy
                            engine: _engine
                            shownThingClassIds: d.baseInterfacesWithThingClasses[modelData]
                            filterString: filterField.displayText
                            hiddenThingClassIds: root.combinedHiddenThingClassIds(limitedThingClassIds, hemsManager.proRestrictedThingClassIds)
                        }

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            spacing: 0

                            Repeater {
                                id: thingClassesRepeater
                                model: thingClassesProxy
                                delegate: CoCard {
                                    property ThingClass thingClass: thingClassesProxy.get(index)

                                    Layout.fillWidth: true
                                    text: thingClass ? thingClass.displayName : ""
                                    helpText: thingClass ?
                                                  engine.thingManager.vendors.getVendor(thingClass.vendorId).displayName :
                                                  ""
                                    iconLeft: thingClass ? UiUtils.interfacesToIcon(thingClass.interfaces) : ""
                                    showChildrenIndicator: true
                                    visible: thingClass !== null

                                    onClicked: {
                                        if (thingClass.id.toString().replace(/[{}]/g, "").toLowerCase() === root.eebusGatewayThingClassId) {
                                            // EEBUS gateway: open the EEBUS wizard directly in discovery mode
                                            // so the device-list overview page is skipped.
                                            var page = pageStack.push("../wizards/SetupEEBUSWizard.qml", {directToDiscovery: true});
                                            page.done.connect(function(skip, abort, back) {
                                                pageStack.pop();
                                            });
                                        } else {
                                            root.startWizard(thingClass)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

    }
}
