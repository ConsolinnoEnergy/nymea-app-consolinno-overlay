pragma Singleton

import QtQuick
import Nymea
import NymeaApp.Utils

Item {
    id: root

    function energyDisplayValueWithUnit(energyValue) {
        const value = energyValue >= 100000 ?
                    NymeaUtils.floatToLocaleString(energyValue / 1000, 2) :
                    NymeaUtils.floatToLocaleString(energyValue, 1);
        const unit = energyValue >= 100000 ? "MWh" : "kWh";
        return value + " " + unit;
    }

    function powerDisplayValue(powerValue) {
        return Math.abs(powerValue) >= 1000 ?
                    NymeaUtils.floatToLocaleString(powerValue / 1000, 2) :
                    NymeaUtils.floatToLocaleString(powerValue, 0);
    }

    function powerDisplayUnit(powerValue) {
        return Math.abs(powerValue) >= 1000 ? "kW" : "W";
    }

    function convertToKw(numberW){
        return (+(Math.round((numberW / 1000) * 100 ) / 100)).toLocaleString()
    }

    function batteryIconByLevel(batteryLevel) {
        let batteryLevelForIcon = NymeaUtils.pad(Math.round(batteryLevel / 10) * 10, 3);
        return Qt.resolvedUrl("qrc:/icons/battery/battery-" + batteryLevelForIcon + ".svg");
    }

    // Time of day only (no date) of a UnixTime state value given in seconds.
    function unixTimeToTimeString(seconds) {
        if (!seconds) {
            return "—";
        }
        const date = new Date(seconds * 1000);
        return date.toLocaleTimeString(Qt.locale(), "HH:mm") + qsTr("", "Placeholder for German \"Uhr\"");
    }

    function whiteGoodOperationStateToString(operationState) {
        switch (operationState) {
        case "Inactive":
            return qsTr("Inactive");
        case "Scheduled":
            return qsTr("Scheduled");
        case "Running":
            return qsTr("Running");
        case "Paused":
            return qsTr("Paused");
        case "Completed":
            return qsTr("Completed");
        case "Invalid":
            return qsTr("Invalid");
        default:
            return operationState;
        }
    }

    function durationMinutesToString(minutes) {
        if (!minutes) {
            return "—";
        }
        const hours = Math.floor(minutes / 60);
        const mins = minutes % 60;
        if (hours === 0) {
            return qsTr("%1 min").arg(mins);
        }
        if (mins === 0) {
            return qsTr("%1 h").arg(hours);
        }
        return qsTr("%1 h %2 min").arg(hours).arg(mins);
    }

    function thingToIcon(thing) {
        let ifaces = thing.thingClass.interfaces;
        if (ifaces.indexOf("battery") >= 0) {
            let batteryLevelState = thing.stateByName("batteryLevel");
            if (batteryLevelState) {
                let batteryLevel = batteryLevelState.value;
                return batteryIconByLevel(batteryLevel);
            } else {
                return Qt.resolvedUrl("qrc:/icons/battery/battery-060.svg");
            }
        }
        return interfacesToIcon(ifaces);
    }

    function interfacesToIcon(interfaces) {
        if (interfaces.includes("evcharger")) {
            return Qt.resolvedUrl("qrc:/icons/ev_station.svg")
        } else if (interfaces.includes("electricvehicle")) {
            return Qt.resolvedUrl("qrc:/icons/electric_car.svg")
        } else if (interfaces.includes("energystorage") ||
                   interfaces.includes("battery") ||
                   interfaces.includes("controllablebattery")) {
            return Qt.resolvedUrl("qrc:/icons/battery/battery-060.svg")
        } else if (interfaces.includes("heatingrod") ||
                   interfaces.includes("smartheatingrod")) {
            return Qt.resolvedUrl("qrc:/icons/water_heater.svg")
        } else if (interfaces.includes("pvsurplusheatpump") ||
                   interfaces.includes("heatpump") ||
                   interfaces.includes("smartgridheatpump") ||
                   interfaces.includes("simpleheatpump")) {
            return Qt.resolvedUrl("qrc:/icons/heat_pump.svg")
        } else if (interfaces.includes("smartwhitegood") ||
                   interfaces.includes("smartdishwasher") ||
                   interfaces.includes("smartdryer") ||
                   interfaces.includes("smartwashingmachine")) {
            return Qt.resolvedUrl("qrc:/icons/dishwasher.svg")
        } else if (interfaces.includes("gridsupport")) {
            return Qt.resolvedUrl("qrc:/icons/select-none.svg")
        } else if (interfaces.includes("powersocket")) {
            return Qt.resolvedUrl("qrc:/icons/powersocket.svg")
        } else if (interfaces.includes("solarinverter")) {
            return Qt.resolvedUrl("qrc:/icons/solar_power.svg")
        } else if (interfaces.includes("smartmeterconsumer")) {
            return Qt.resolvedUrl("qrc:/icons/interests.svg")
        } else if (interfaces.includes("smartmeter") ||
                   interfaces.includes("smartmeterproducer") ||
                   interfaces.includes("energymeter")) {
            return Qt.resolvedUrl("qrc:/icons/electric_meter.svg")
        } else if (interfaces.includes("dynamicelectricitypricing") ||
                   interfaces.includes("feedintariff")) {
            return Qt.resolvedUrl("qrc:/icons/euro.svg")
        } else if (interfaces.includes("light") ||
                   interfaces.includes("colorlight") ||
                   interfaces.includes("dimmablelight") ||
                   interfaces.includes("colortemperaturelight")) {
            return Qt.resolvedUrl("qrc:/icons/light-on.svg")
        } else if (interfaces.includes("sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors.svg")
        } else if (interfaces.includes("temperaturesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/temperature.svg")
        } else if (interfaces.includes("humiditysensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/humidity.svg")
        } else if (interfaces.includes("moisturesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/moisture.svg")
        } else if (interfaces.includes("lightsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/light.svg")
        } else if (interfaces.includes("conductivitysensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/conductivity.svg")
        } else if (interfaces.includes("pressuresensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/pressure.svg")
        } else if (interfaces.includes("noisesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/noise.svg")
        } else if (interfaces.includes("cosensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/co.svg")
        } else if (interfaces.includes("co2sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/co2.svg")
        } else if (interfaces.includes("no2sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/no2.svg")
        } else if (interfaces.includes("o3sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/o3.svg")
        } else if (interfaces.includes("vocsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/voc.svg")
        } else if (interfaces.includes("pm10sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/pm10.svg")
        } else if (interfaces.includes("pm25sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/pm25.svg")
        } else if (interfaces.includes("gassensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/gas.svg")
        } else if (interfaces.includes("daylightsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/light.svg")
        } else if (interfaces.includes("presencesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/presence.svg")
        } else if (interfaces.includes("closablesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/window-closed.svg")
        } else if (interfaces.includes("windspeedsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/windspeed.svg")
        } else if (interfaces.includes("watersensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/water.svg")
        } else if (interfaces.includes("vibrationsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/vibration.svg")
        } else if (interfaces.includes("waterlevelsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/water.svg")
        } else if (interfaces.includes("firesensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/fire.svg")
        } else if (interfaces.includes("o2sensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/o2.svg")
        } else if (interfaces.includes("phsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/ph.svg")
        } else if (interfaces.includes("orpsensor")) {
            return Qt.resolvedUrl("qrc:/icons/sensors/orp.svg")
        } else if (interfaces.includes("media") ||
                   interfaces.includes("mediacontroller") ||
                   interfaces.includes("mediaplayer")) {
            return Qt.resolvedUrl("qrc:/icons/media.svg")
        } else if (interfaces.includes("button") ||
                   interfaces.includes("longpressbutton") ||
                   interfaces.includes("simplemultibutton") ||
                   interfaces.includes("longpressmultibutton") ||
                   interfaces.includes("powerswitch")) {
            return Qt.resolvedUrl("qrc:/icons/system-shutdown.svg")
        } else if (interfaces.includes("weather")) {
            return Qt.resolvedUrl("qrc:/icons/weather-app-symbolic.svg")
        } else if (interfaces.includes("gateway")) {
            return Qt.resolvedUrl("qrc:/icons/cable.svg")
        } else if (interfaces.includes("notifications")) {
            return Qt.resolvedUrl("qrc:/icons/messaging-app-symbolic.svg")
        } else if (interfaces.includes("inputtrigger")) {
            return Qt.resolvedUrl("qrc:/icons/attention.svg")
        } else if (interfaces.includes("outputtrigger")) {
            return Qt.resolvedUrl("qrc:/icons/send.svg")
        } else if (interfaces.includes("shutter") ||
                   interfaces.includes("extendedshutter")) {
            return Qt.resolvedUrl("qrc:/icons/shutter/shutter-040.svg")
        } else if (interfaces.includes("blind") ||
                   interfaces.includes("extendedblind")) {
            return Qt.resolvedUrl("qrc:/icons/shutter/shutter-060.svg")
        } else if (interfaces.includes("garagedoor") ||
                   interfaces.includes("impulsegaragedoor") ||
                   interfaces.includes("statefulgaragedoor") ||
                   interfaces.includes("extendedstatefulgaragedoor") ||
                   interfaces.includes("garagegate")) {
            return Qt.resolvedUrl("qrc:/icons/garage/garage-100.svg")
        } else if (interfaces.includes("awning") ||
                   interfaces.includes("extendedawning")) {
            return Qt.resolvedUrl("qrc:/icons/awning/awning-100.svg")
        } else if (interfaces.includes("uncategorized")) {
            return Qt.resolvedUrl("qrc:/icons/select-none.svg")
        } else if (interfaces.includes("simpleclosable")) {
            return Qt.resolvedUrl("qrc:/icons/closable-move.svg")
        } else if (interfaces.includes("fingerprintreader")) {
            return Qt.resolvedUrl("qrc:/icons/fingerprint.svg")
        } else if (interfaces.includes("accesscontrol")) {
            return Qt.resolvedUrl("qrc:/icons/lock-closed.svg")
        } else if (interfaces.includes("heating")) {
            return Qt.resolvedUrl("qrc:/icons/thermostat/heating.svg")
        } else if (interfaces.includes("cooling")) {
            return Qt.resolvedUrl("qrc:/icons/thermostat/cooling.svg")
        } else if (interfaces.includes("thermostat")) {
            return Qt.resolvedUrl("qrc:/icons/dial.svg")
        } else if (interfaces.includes("doorbell")) {
            return Qt.resolvedUrl("qrc:/icons/notification.svg")
        } else if (interfaces.includes("irrigation")) {
            return Qt.resolvedUrl("qrc:/icons/irrigation.svg")
        } else if (interfaces.includes("ventilation")) {
            return Qt.resolvedUrl("qrc:/icons/ventilation.svg")
        } else if (interfaces.includes("power")) {
            return Qt.resolvedUrl("qrc:/icons/system-shutdown.svg")
        } else if (interfaces.includes("smartlock")) {
            return Qt.resolvedUrl("qrc:/icons/smartlock.svg")
        } else if (interfaces.includes("navigationpad") ||
                   interfaces.includes("extendednavigationpad")) {
            return Qt.resolvedUrl("qrc:/icons/navigationpad.svg")
        } else if (interfaces.includes("volumecontroller")) {
            return Qt.resolvedUrl("qrc:/icons/audio-speakers-symbolic.svg")
        } else if (interfaces.includes("shufflerepeat")) {
            return Qt.resolvedUrl("qrc:/icons/media-playlist-shuffle.svg")
        } else if (interfaces.includes("alert")) {
            return Qt.resolvedUrl("qrc:/icons/notification.svg")
        } else if (interfaces.includes("barcodescanner")) {
            return Qt.resolvedUrl("qrc:/icons/qrcode.svg")
        } else if (interfaces.includes("cleaningrobot")) {
            return Qt.resolvedUrl("qrc:/icons/cleaning-robot.svg")
        } else if (interfaces.includes("account")) {
            return Qt.resolvedUrl("qrc:/icons/account.svg")
        } else if (interfaces.includes("wirelessconnectable")) {
            return Qt.resolvedUrl("qrc:/icons/connections/network-wifi.svg")
        } else if (interfaces.includes("connectable")) {
            return Qt.resolvedUrl("qrc:/icons/stock_link.svg")
        } else if (interfaces.includes("update")) {
            return Qt.resolvedUrl("qrc:/icons/system-update.svg")
        } else {
            console.warn("UiUtils.interfacesToIcon: Unhandled interface", name)
            return Qt.resolvedUrl("qrc:/icons/select-none.svg")
        }
    }
}
