pragma Singleton

import QtQuick 2.5

ConfigurationBase {
    id: configID
    systemName: "Leaflet HEMS"
    appName: "Consolinno HEMS"
    // Must match PACKAGE_URN in build_windows.ps1 and IOS_BUNDLE_PREFIX + "." +
    // IOS_BUNDLE_NAME in build_ios.sh - all three express the same reverse-DNS
    // app identifier but are kept separately since they belong to different
    // build stages (QML runtime vs. platform packaging scripts).
    appId: "hems.consolinno.energy"

    connectionWizard: "/ui/wizards/ConnectionWizard.qml"

    //////////////////////////////////////////////////////////////////////////////////////
    //Wizard Complete
    property bool isIntroIcon: true

    //////////////////////////////////////////////////////////////////////////////////////
    // Defines the minimal compatible HEMS version
    property string minSysVersion: "2.3.0"

    // Identifier used for branding (e.g. to register for push notifications)
    property string branding: "consolinno"

    // Identifier used for legal text (e.g. privacy policy)
    property string companyName: "Consolinno Energy GmbH"

    // Branding names visible to the user
    property string appBranding: "Consolinno Energy"
    property string coreBranding: "Leaflet"
    property string deviceName: "Leaflet HEMS"

    //Branding contact-email
    property string contactEmail: "office@consolinno.de"
    property string serviceEmail: "service@consolinno.de"
    property string serviceTel: "+49 (0) 0941 20300 333"

    //Branding company
    property string companyAddress: "Rudolf-Vogt-Straße 8"
    property string companyZip: "93053"
    property string companyLocation: "Regensburg"
    property string companyTel: "+49 (0) 941 20 300 000"

    //////////////////////////////////////////////////////////////////////////////////////
    // Will be shown in About page
    property string githubLink: "https://github.com/ConsolinnoEnergy/nymea-app"
    property string privacyPolicyUrl: "https://consolinno.de/hems-datenschutz/"
    property string termsOfConditionsUrl: "https://consolinno.de/hems-agb/"
    property string downloadMedia: "https://consolinno.de/produkte/energy-management-solutions/einfamilienhaeuser/#downloads"
    property string privacyPolicyUserAccountSection: "6"

    //////////////////////////////////////////////////////////////////////////////////////

    //Styles
    // Button
    readonly property color iconColor: "#87BD26"
    readonly property color highlightForeground: "#000000"

    //static things colors
    //producers
    readonly property color rootMeterAcquisitionColor: "#F37B8E"
    readonly property color rootMeterReturnColor: "#45B4E4"
    readonly property color inverterColor: "#FCE487"

    //other things
    readonly property color epexMainLineColor: "#6CCB56"
    readonly property color epexAverageColor: "#C65B5A"

    //other consumers
    readonly property color heatpumpColor: "#F7B772"
    readonly property color wallboxColor: "#ACE3E2"
    readonly property color heatingRodColor: "#639F86"
    readonly property color consumedColor: "#ADB9E3"

    //batteries
    readonly property color batteriesColor: "#BDD786"
    readonly property color batteryChargeColor: batteriesColor
    readonly property color batteryDischargeColor: "#F7B772"
    readonly property color batteryDischargeHighlightColor: "#FF8400"
    readonly property color batteryIdleColor: "#B5B5B5"

    //static array of thing colors
    property var consumerColors: ["#FF8954", "#D9F6C5", "#437BC4", "#AA5DC2", "#C6C73F", "#9B4F96", "#124D99", "#462559", "#E0E0E0", "#BEBEBE", "#949494"]
    readonly property var totalColors: [consumedColor, inverterColor, rootMeterAcquisitionColor, rootMeterReturnColor, batteryChargeColor, batteryDischargeColor]

    //custom Color for Graph
    readonly property bool customColor: false

    readonly property color customInverterColor: configID.inverterColor
    readonly property color customGridDownColor: configID.rootMeterAcquisitionColor
    readonly property color customGridUpColor: configID.rootMeterReturnColor
    readonly property color customBatteryPlusColor: configID.batteryChargeColor
    readonly property color customBatteryMinusColor: configID.batteryDischargeColor
    readonly property color customPowerSockerColor: configID.consumedColor

    //////////////////////////////////////////////////////////////////////////////////////
    //Help links
    property ListModel softwareLinksApp: ListModel {
        ListElement { component: "Suru icons"; url: "https://github.com/snwh/suru-icon-theme" }
        ListElement { component: "Ubuntu font"; url: "https://design.ubuntu.com/font" }
        ListElement { component: "Oswald font"; url: "https://fonts.google.com/specimen/Oswald" }
        ListElement { component: "QTZeroConf"; url: "https://github.com/jbagg/QtZeroConf" }
        ListElement { component: "Android OpenSSL"; url: "https://github.com/ConsolinnoEnergy/android_openssl" }
        ListElement { component: "Firebase"; url: "https://github.com/firebase/firebase-cpp-sdk" }
        ListElement { component: "OpenSSl"; url: "https://www.openssl.org/" }
        ListElement { component: "Nymea App"; url: "https://github.com/ConsolinnoEnergy/nymea-app" }
        ListElement { component: "Nymea Remoteproxy"; url: "https://github.com/ConsolinnoEnergy/nymea-remoteproxy" }
        ListElement { component: "Consolinno Overlay"; url: "https://github.com/ConsolinnoEnergy/nymea-app-consolinno-overlay" }
        ListElement { component: "DM Sans font"; url: "https://fonts.google.com/specimen/DM+Sans" }
        ListElement { component: "Poppins font"; url: "https://fonts.google.com/specimen/Poppins" }
        ListElement { component: "QR Code Generator QML"; url: "https://github.com/KDABLabs/QR-Code-Generator-QML" }
        ListElement { component: "qrcode-svg"; url: "https://github.com/papnkukn/qrcode-svg" }
    }

    property ListModel licensesApp: ListModel {
        ListElement { component: "GNU General Public License, Version 3.0"; license: "GPL3" }
        ListElement { component: "GNU Lesser General Public License, Version 3.0"; license: "LGPL3" }
        ListElement { component: "OpenSSL"; license: "OpenSSL" }
        ListElement { component: "Apache License, Version 2.0"; license: "APACHE2" }
        ListElement { component: "Creative Commons Attribution-ShareAlike 3.0 Unported"; license: "CC-BY-SA-3.0" }
        ListElement { component: "SIL Open Font License, Version 1.1"; license: "OFL" }
        ListElement { component: "Ubuntu font licence, Version 1.0"; license: "UFL" }
        ListElement { component: "DM Sans font license"; license: "DMSans" }
        ListElement { component: "Poppins font license"; license: "Poppins" }
        ListElement { component: "QR Code Generator QML license"; license: "QRCodeGeneratorQML" }
        ListElement { component: "qrcode-svg license"; license: "qrcodeSvg" }
    }

    property ListModel thirdPartyComponents: ListModel {
        ListElement {
            name: "Suru icons"
            url: "https://github.com/snwh/suru-icon-theme"
            licenseName: "GNU General Public License, Version 3.0"
            license: "GPL3"
        }
        ListElement {
            name: "Ubuntu font"
            url: "https://design.ubuntu.com/font"
            licenseName: "Ubuntu font licence, Version 1.0"
            license: "UFL"
        }
        ListElement {
            name: "Oswald font"
            url: "https://fonts.google.com/specimen/Oswald"
            licenseName: "SIL Open Font License, Version 1.1"
            license: "OFL"
        }
        ListElement {
            name: "QTZeroConf"
            url: "https://github.com/jbagg/QtZeroConf"
            licenseName: "GNU Lesser General Public License, Version 3.0"
            license: "LGPL3"
        }
        ListElement {
            name: "Android OpenSSL"
            url: "https://github.com/ConsolinnoEnergy/android_openssl"
            licenseName: "Apache License, Version 2.0"
            license: "APACHE2"
        }
        ListElement {
            name: "Firebase"
            url: "https://github.com/firebase/firebase-cpp-sdk"
            licenseName: "Apache License, Version 2.0"
            license: "APACHE2"
        }
        ListElement {
            name: "OpenSSL"
            url: "https://www.openssl.org/"
            licenseName: "OpenSSL"
            license: "OpenSSL"
        }
        ListElement {
            name: "Nymea App"
            url: "https://github.com/ConsolinnoEnergy/nymea-app"
            licenseName: "GNU General Public License, Version 3.0"
            license: "GPL3"
        }
        ListElement {
            name: "Nymea Remoteproxy"
            url: "https://github.com/ConsolinnoEnergy/nymea-remoteproxy"
            licenseName: "GNU General Public License, Version 3.0"
            license: "GPL3"
        }
        ListElement {
            name: "Consolinno Overlay"
            url: "https://github.com/ConsolinnoEnergy/nymea-app-consolinno-overlay"
            licenseName: "GNU General Public License, Version 3.0"
            license: "GPL3"
        }
        ListElement {
            name: "DM Sans font"
            url: "https://fonts.google.com/specimen/DM+Sans"
            licenseName: "DM Sans font license"
            license: "DMSans"
        }
        ListElement {
            name: "Poppins font"
            url: "https://fonts.google.com/specimen/Poppins"
            licenseName: "Poppins font license"
            license: "Poppins"
        }
        ListElement {
            name: "QR Code Generator QML"
            url: "https://github.com/KDABLabs/QR-Code-Generator-QML"
            licenseName: "QR Code Generator QML license"
            license: "QRCodeGeneratorQML"
        }
        ListElement {
            name: "qrcode-svg"
            url: "https://github.com/papnkukn/qrcode-svg"
            licenseName: "qrcode-svg license"
            license: "qrcodeSvg"
        }
    }

    //////////////////////////////////////////////////////////////////////////////////////
    // !! SBOM MAINTENANCE REQUIRED !!
    // When you add or remove an entry in softwareLinksApp or licensesApp above, you MUST
    // also update the machine-readable Software Bill of Materials (SBOM) extra layer at:
    //
    //   configuration-files/Consolinno-HEMS/sbom-extra.spdx.json
    //
    // That file is merged into the CI-generated SBOM for every build of this variant and
    // covers dependencies embedded in Qt resources (fonts, icons, QML/JS libs, etc.) that
    // automated scanners cannot detect. Forgetting to update it causes NIS2/CRA compliance
    // gaps. Use valid SPDX 2.3 license identifiers (see https://spdx.org/licenses/).
    //////////////////////////////////////////////////////////////////////////////////////

    //////////////////////////////////////////////////////////////////////////////////////
    //Connection & Settings
    // Default value when manually adding a tunnel proxy
    property string defaultTunnelProxyUrl: "hems-remoteproxy.services.consolinno.de"


    // Hides shutdown button in general settings menu
    property bool hideShutdownButton: true

    // Hides Restart button in general settings menu
    property bool hideRestartButton: true

    // Shows Reboot button in general settings menu
    property bool hideRebootButton: false

    // Shows Factory Reset butom in general settings menu
    property bool hideFactoryResetButton: false

    // Shows Developer button in general settings menu
    property bool developerSettingsEnabled: false

    //////////////////////////////////////////////////////////////////////////////////////
    // Additional MainViews
    property var additionalMainViews: ListModel {
        ListElement { name: "consolinnoDashboard"; source: "CoDashboardView"; displayName: qsTr("Dashboard") ; icon: "home" }
        ListElement { name: "consolinnoStats"; source: "CoStatsView"; displayName: qsTr("History") ; icon: "bar_chart" }
        // TODO: remove once CoStatsView fully replaces DetailedGraphsPage - kept temporarily for A/B testing during the transition.
        ListElement { name: "consolinnoStatsOld"; source: "DetailedGraphsPage"; displayName: qsTr("History old") ; icon: "bar_chart" }
        ListElement { name: "consolinnoSettings"; source: "../ConsolinnoSettingsPage"; displayName: qsTr("Settings"); icon: "settings" }
    }

    property list<string> hiddenMainViews: ["consolinnoSettings"]

    // Main views filter: Only those main views are enabled
    //property var mainViewsFilter: ["consolinno"]

    defaultMainViews: ["consolinnoDashboard", "consolinnoStats"]

    magicEnabled: true
    networkSettingsEnabled: true
    apiSettingsEnabled: true
    mqttSettingsEnabled: true
    webServerSettingsEnabled: true
    zigbeeSettingsEnabled: true
    modbusSettingsEnabled: true
    pluginSettingsEnabled: true

    mainMenuLinks: [ 
        {
            text: qsTr("Help"),
            iconName: "qrc:/icons/help.svg",
            page: "info/Help/HelpPage.qml"
        },
    ] 

    }
