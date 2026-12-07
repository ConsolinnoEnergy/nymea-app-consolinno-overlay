#include "hemsmanager.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaEnum>
#include <QMetaProperty>

#include "Configurations/controlconfigurationenums.h"
#include "logging.h"

NYMEA_LOGGING_CATEGORY(dcHems, "Hems");

namespace {
constexpr int OptimizationStrategyNoStrategy = 0;
constexpr int OptimizationStrategyPvOptimized = 1;
constexpr int OptimizationStrategyDynamicTariff = 2;
constexpr int OptimizationStrategyTimeControlled = 4;
const QString OperatingModeSystemic = QStringLiteral("Systemic");
const QString OperatingModeStrategyControlled = QStringLiteral("StrategyControlled");
const QString OperatingModeManual = QStringLiteral("Manual");
const QString OperatingModeNoControl = QStringLiteral("NoControl");

bool hasOptimizationStrategy(const QVariant &value, int strategy)
{
    return (value.toInt() & strategy) != 0;
}

// operatingMode is a Q_ENUM on the backend and therefore transmitted over
// JSON-RPC as its enum key name (e.g. "StrategyControlled"), not as an integer.
QString operatingModeToString(ControlConfig::OperatingMode operatingMode)
{
    const QMetaEnum metaEnum = QMetaEnum::fromType<ControlConfig::OperatingMode>();
    return QString::fromLatin1(metaEnum.valueToKey(operatingMode));
}

ControlConfig::OperatingMode operatingModeFromString(const QString &operatingMode, ControlConfig::OperatingMode fallback = ControlConfig::NoControl)
{
    const QMetaEnum metaEnum = QMetaEnum::fromType<ControlConfig::OperatingMode>();
    bool ok = false;
    const int value = metaEnum.keyToValue(operatingMode.toUtf8().constData(), &ok);
    if (!ok) {
        qCWarning(dcHems()) << "Unknown operatingMode received:" << operatingMode << "- falling back to" << operatingModeToString(fallback);
        return fallback;
    }
    return static_cast<ControlConfig::OperatingMode>(value);
}

// insufficientPowerBehavior is a Q_ENUM on the backend as well, transmitted
// over JSON-RPC as its enum key name (e.g. "PauseCharging").
QString insufficientPowerBehaviorToString(ChargingConfiguration::InsufficientPowerBehavior insufficientPowerBehavior)
{
    const QMetaEnum metaEnum = QMetaEnum::fromType<ChargingConfiguration::InsufficientPowerBehavior>();
    return QString::fromLatin1(metaEnum.valueToKey(insufficientPowerBehavior));
}

ChargingConfiguration::InsufficientPowerBehavior insufficientPowerBehaviorFromString(const QString &insufficientPowerBehavior, ChargingConfiguration::InsufficientPowerBehavior fallback = ChargingConfiguration::ChargeWithMinimumCurrent)
{
    const QMetaEnum metaEnum = QMetaEnum::fromType<ChargingConfiguration::InsufficientPowerBehavior>();
    bool ok = false;
    const int value = metaEnum.keyToValue(insufficientPowerBehavior.toUtf8().constData(), &ok);
    if (!ok) {
        qCWarning(dcHems()) << "Unknown insufficientPowerBehavior received:" << insufficientPowerBehavior << "- falling back to" << insufficientPowerBehaviorToString(fallback);
        return fallback;
    }
    return static_cast<ChargingConfiguration::InsufficientPowerBehavior>(value);
}

void logSetConfigurationResponse(const QString &configurationName, const QVariantMap &data)
{
    const QString error = data.value("hemsError").toString();
    if (error.isEmpty() || error == QStringLiteral("HemsErrorNoError")) {
        qCDebug(dcHems()) << "Set" << configurationName << "configuration succeeded";
    } else {
        qCWarning(dcHems()) << "Setting" << configurationName << "configuration failed:" << error;
    }
}
}

HemsManager::HemsManager(QObject *parent) : QObject(parent)
{
    m_heatingConfigurations = new HeatingConfigurations(this);
    m_chargingConfigurations = new ChargingConfigurations(this);
    m_pvConfigurations = new PvConfigurations(this);
    m_heatingElementConfigurations = new HeatingElementConfigurations(this);
    m_dynamicElectricPricingConfigurations = new DynamicElectricPricingConfigurations(this);
    m_batteryConfigurations = new BatteryConfigurations(this);
    m_chargingSessionConfigurations = new ChargingSessionConfigurations(this);
    m_conEMSState = new ConEMSState(this);
    m_userConfigurations = new UserConfigurations(this);
    m_emsConfiguration = new EmsConfiguration(this);
    m_switchConfigurations = new SwitchConfigurations(this);
    m_cloudConfiguration = new CloudConfiguration(this);
    m_devConfigPvSurplus = new DevConfigPvSurplus(this);
    m_whiteGoodConfigurations = new WhiteGoodConfigurations(this);
}

HemsManager::~HemsManager()
{
    if (m_engine) {
        m_engine->jsonRpcClient()->unregisterNotificationHandler(this);
    }

}

Engine *HemsManager::engine() const
{
    return m_engine;
}

void HemsManager::setEngine(Engine *engine)
{
    if (m_engine == engine)
        return;

    if (m_engine) {
        qCritical() << "Already have an engine:" << m_engine;
        m_engine->jsonRpcClient()->unregisterNotificationHandler(this);
        disconnect(m_engine->jsonRpcClient(), &JsonRpcClient::connectedChanged,
                   this, &HemsManager::initJsonRpcCommunication);
        disconnect(m_engine->thingManager(), &ThingManager::fetchingDataChanged,
                   this, &HemsManager::onThingManagerFetchingDataChanged);
        disconnect(m_engine->thingManager()->thingClasses(), &ThingClasses::countChanged,
                   this, &HemsManager::proRestrictedThingClassIdsChanged);
    }

    resetFeatureStatus();
    if (m_fetchingData) {
        m_fetchingData = false;
        emit fetchingDataChanged();
    }
    m_engine = engine;
    emit engineChanged();
    emit proRestrictedThingClassIdsChanged();

    if (m_engine) {
        // React to disconnection so we can reset state when the connection drops.
        connect(m_engine->jsonRpcClient(), &JsonRpcClient::connectedChanged,
                this, &HemsManager::initJsonRpcCommunication);
        // Wait until GetThingClasses/GetThings have completed before flooding the server
        // with Hems.Get* commands — otherwise they queue up ahead of GetThings and cause
        // the "Lade Daten" screen to stay visible for an unnecessarily long time.
        connect(m_engine->thingManager(), &ThingManager::fetchingDataChanged,
                this, &HemsManager::onThingManagerFetchingDataChanged);
        connect(m_engine->thingManager()->thingClasses(), &ThingClasses::countChanged,
                this, &HemsManager::proRestrictedThingClassIdsChanged);
        initJsonRpcCommunication();
    }
}

bool HemsManager::available() const
{
    return m_available;
}

bool HemsManager::fetchingData() const
{
    return m_fetchingData;
}

QVariantMap HemsManager::featureStatus() const
{
    return m_featureStatus;
}

bool HemsManager::proFeaturesAvailable() const
{
    return m_proFeaturesAvailable;
}

bool HemsManager::canSetUpThingClass(ThingClass *thingClass) const
{
    if (!thingClass)
        return false;
    const QStringList interfaces = thingClass->interfaces();
    return m_proFeaturesAvailable
        || (!interfaces.contains(QStringLiteral("fullymanagedbattery"))
            && !interfaces.contains(QStringLiteral("schedule")));
}

QList<QUuid> HemsManager::proRestrictedThingClassIds() const
{
    QList<QUuid> ids;
    if (m_engine && !m_proFeaturesAvailable) {
        const auto classes = m_engine->thingManager()->thingClasses()->thingClasses();
        for (ThingClass *thingClass : classes) {
            if (!canSetUpThingClass(thingClass))
                ids.append(thingClass->id());
        }
    }
    return ids;
}

void HemsManager::setProFeaturesAvailable(bool available)
{
    if (m_proFeaturesAvailable == available)
        return;
    m_proFeaturesAvailable = available;
    emit proFeaturesAvailableChanged();
    emit proRestrictedThingClassIdsChanged();
}

void HemsManager::resetFeatureStatus()
{
    m_featureStatusRequest = -1;
    m_featureStatusIntrospectionRequest = -1;
    if (!m_featureStatus.isEmpty()) {
        m_featureStatus.clear();
        emit featureStatusChanged();
    }
    setProFeaturesAvailable(false);
}

void HemsManager::updateFeatureStatus(const QVariantMap &data)
{
    const QString status = data.value("status").toString();
    const QVariant active = data.value("active");
    const QVariant type = data.value("subscriptionType");
    if ((status != QLatin1String("active") && status != QLatin1String("inactive")
         && status != QLatin1String("unknown"))
        || active.metaType().id() != QMetaType::Bool
        || type.metaType().id() != QMetaType::QString
        || active.toBool() != (status == QLatin1String("active"))) {
        qCWarning(dcHems()) << "Invalid Hems feature status:" << data;
        resetFeatureStatus();
        return;
    }
    if (!data.value("error").toString().isEmpty())
        qCWarning(dcHems()) << "Hems feature status:" << data.value("error").toString();
    if (m_featureStatus != data) {
        m_featureStatus = data;
        emit featureStatusChanged();
    }
    setProFeaturesAvailable(active.toBool() && type.toString() == QLatin1String("PRO"));
}

HemsManager::HemsUseCases HemsManager::availableUseCases() const
{
    return m_availableUseCases;
}

uint HemsManager::housholdPhaseLimit() const
{
    return m_housholdPhaseLimit;
}

int HemsManager::setHousholdPhaseLimit(uint housholdPhaseLimit)
{
    QVariantMap params;
    params.insert("housholdPhaseLimit", housholdPhaseLimit);
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetHousholdPhaseLimit", params, this, "setHousholdPhaseLimitResponse");
}

bool HemsManager::remoteConnectionEnabled() const
{
    return m_remoteConnectionEnabled;
}

int HemsManager::setRemoteConnectionEnabled(bool enabled)
{
    QVariantMap params;
    params.insert("enabled", enabled);
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetRemoteConnectionEnabled", params, this, "setRemoteConnectionEnabledResponse");
}

bool HemsManager::remoteConnectionEndpointsAvailable() const
{
    return m_remoteConnectionEndpointsAvailable;
}

HeatingConfigurations *HemsManager::heatingConfigurations() const
{
    return m_heatingConfigurations;
}

ChargingConfigurations *HemsManager::chargingConfigurations() const
{
    return m_chargingConfigurations;
}

ChargingSessionConfigurations *HemsManager::chargingSessionConfigurations() const
{

    return m_chargingSessionConfigurations;
}

PvConfigurations *HemsManager::pvConfigurations() const
{
    return m_pvConfigurations;
}

HeatingElementConfigurations *HemsManager::heatingElementConfigurations() const
{
    return m_heatingElementConfigurations;
}

DynamicElectricPricingConfigurations *HemsManager::dynamicElectricPricingConfigurations() const
{
    return m_dynamicElectricPricingConfigurations;
}

BatteryConfigurations *HemsManager::batteryConfigurations() const
{
    return m_batteryConfigurations;
}

EmsConfiguration *HemsManager::emsConfiguration() const
{
    return m_emsConfiguration;
}

SwitchConfigurations *HemsManager::switchConfigurations() const
{
    return m_switchConfigurations;
}

ConEMSState *HemsManager::conEMSState() const
{
    return m_conEMSState;
}

UserConfigurations *HemsManager::userConfigurations() const
{
    return m_userConfigurations;
}

int HemsManager::setPvConfiguration(const QUuid &pvThingId, const QVariantMap &data)
{
    PvConfiguration *configuration = m_pvConfigurations->getPvConfiguration(pvThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << pvThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("pvThingId", pvThingId);
        dummyConfig.insert("longitude", 0);
        dummyConfig.insert("latitude", 0);
        dummyConfig.insert("roofPitch", 0);
        dummyConfig.insert("alignment", 0);
        dummyConfig.insert("wPeak", 0);
        dummyConfig.insert("controllableLocalSystem", false);

        addOrUpdatePvConfiguration(dummyConfig);
        // and get the dummy Config
        configuration =  m_pvConfigurations->getPvConfiguration(pvThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        if(data.contains(metaObj->property(i).name()))
            {
                //qCDebug(dcHems()) << "Data value: " << data.value(metaObj->property(i).name());
                config.insert(metaObj->property(i).name(), data.value(metaObj->property(i).name()));
            }else{
                //qCDebug(dcHems())<< "type: " << metaObj->property(i).type() << "value: " << metaObj->property(i).read(configuration);
                config.insert(metaObj->property(i).name(), metaObj->property(i).read(configuration) );
            }
    }

    QVariantMap params;
    params.insert("pvConfiguration", config);
    qCDebug(dcHems()) << "Set pv configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetPvConfiguration", params, this, "setPvConfigurationResponse");
}

int HemsManager::setHeatingElementConfiguration(const QUuid &heatingRodThingId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "setHeatingElementConfiguration" << data;
    HeatingElementConfiguration *configuration = m_heatingElementConfigurations->getHeatingElementConfiguration(heatingRodThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << heatingRodThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("heatingRodThingId", heatingRodThingId);
        dummyConfig.insert("maxElectricalPower", 0);
        dummyConfig.insert("operatingMode", OperatingModeNoControl);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyNoStrategy);
        dummyConfig.insert("controllableLocalSystem", false);

        addOrUpdateHeatingElementConfiguration(dummyConfig);
        // and get the dummy Config
        configuration =  m_heatingElementConfigurations->getHeatingElementConfiguration(heatingRodThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        const QMetaProperty prop = metaObj->property(i);
        const char *name = prop.name();
        QVariant value = data.contains(name) ? data.value(name) : prop.read(configuration);

        // operatingMode is transmitted over JSON-RPC as its enum key name
        // (e.g. "StrategyControlled"), not as an integer, so convert explicitly.
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        }

        config.insert(name, value);
    }

    QVariantMap params;
    params.insert("heatingRodConfiguration", config);
    qCDebug(dcHems()) << "Set heatingelement configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetHeatingRodConfiguration", params, this, "setHeatingElementConfigurationResponse");
}


int HemsManager::setHeatingConfiguration(const QUuid &heatPumpThingId, const QVariantMap &data)
{

    HeatingConfiguration *configuration = m_heatingConfigurations->getHeatingConfiguration(heatPumpThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << heatPumpThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("heatPumpThingId", heatPumpThingId);
        dummyConfig.insert("operatingMode", OperatingModeNoControl);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyPvOptimized);
        dummyConfig.insert("floorHeatingArea", 0);
        dummyConfig.insert("maxElectricalPower", 0);
        dummyConfig.insert("maxThermalEnergy",  0);
        dummyConfig.insert("priceThreshold", 0.30);
        dummyConfig.insert("controllableLocalSystem", false);
        dummyConfig.insert("heatMeterThingId", QUuid());
        dummyConfig.insert("sgReadyState", 1);

        addOrUpdateHeatingConfiguration(dummyConfig);
        // and get the dummy Config
        configuration =  m_heatingConfigurations->getHeatingConfiguration(heatPumpThingId);
    }
    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    qCDebug(dcHems()) << "Setting Heating Configuration with data: " << data;
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        const QMetaProperty prop = metaObj->property(i);
        const char *name = prop.name();

        // Pick the source value: explicit data wins, otherwise fall back to the
        // current configuration so the RPC request is complete.
        QVariant value;
        if (data.contains(name)) {
            value = data.value(name);
        } else {
            value = prop.read(configuration);
            qCDebug(dcHems()) << "Using existing value for" << name
                              << "type:" << prop.type() << "value:" << value;
        }

        // Central UUID sanitisation: nymea rejects the null UUID
        // ("00000000-0000-0000-0000-000000000000", with or without braces),
        // so any QUuid-typed property whose value resolves to a null UUID must
        // be omitted from the request entirely. QVariant::toUuid handles all
        // common encodings (QUuid, "{uuid}", "uuid", empty, invalid).
        if (prop.type() == QVariant::Uuid) {
            QUuid uuid = value.toUuid();
            if (uuid.isNull()) {
                qCDebug(dcHems()) << "Skipping null UUID property:" << name;
                continue;
            }
            value = uuid;
        }

        // operatingMode is transmitted over JSON-RPC as its enum key name
        // (e.g. "StrategyControlled"), not as an integer, so convert explicitly.
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        }

        config.insert(name, value);
    }

    qCDebug(dcHems()) << "heatMeterThingId in config:" << config.value("heatMeterThingId") << "Type:" << config.value("heatMeterThingId").typeName();

    QVariantMap params;
    params.insert("heatingConfiguration", config);
    qCDebug(dcHems()) << "Set heating configuration" << params;
    qCDebug(dcHems()) << "Set heating configuration" << QJsonDocument(QJsonObject::fromVariantMap(params)).toJson(QJsonDocument::Compact);

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetHeatingConfiguration", params, this, "setHeatingConfigurationResponse");
}


int HemsManager::setDynamicElectricPricingConfiguration(const QUuid &electricThingId, const QVariantMap &data)
{

    DynamicElectricPricingConfiguration *configuration = m_dynamicElectricPricingConfigurations->getElectricConfiguration(electricThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << electricThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("electricThingId", electricThingId);

        addOrUpdateDynamicElectricPricingConfiguration(dummyConfig);

        // and get the dummy Config
        configuration =  m_dynamicElectricPricingConfigurations->getElectricConfiguration(electricThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        if(data.contains(metaObj->property(i).name()))
        {
            //qCDebug(dcHems()) << "Data value: " << data.value(metaObj->property(i).name());
            config.insert(metaObj->property(i).name(), data.value(metaObj->property(i).name()) );
        }else{
            //qCDebug(dcHems())<< "type: " << metaObj->property(i).type() << "value: " << metaObj->property(i).read(configuration);
            config.insert(metaObj->property(i).name(), metaObj->property(i).read(configuration) );
        }
    }

    QVariantMap params;
    params.insert("dynamicElectricPricingConfiguration", config);
    qCDebug(dcHems()) << "Set electric configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.setDynamicElectricPricingConfiguration", params, this, "setDynamicElectricPricingConfigurationResponse");
}


int HemsManager::setChargingConfiguration(const QUuid &evChargerThingId, const QVariantMap &data )
{

    ChargingConfiguration *configuration = m_chargingConfigurations->getChargingConfiguration(evChargerThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << evChargerThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("uniqueIdentifier", QUuid::createUuid());
        dummyConfig.insert("evChargerThingId", evChargerThingId);
        dummyConfig.insert("operatingMode", OperatingModeManual);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyPvOptimized);
        dummyConfig.insert("insufficientPowerBehavior", "ChargeWithMinimumCurrent");
        dummyConfig.insert("carThingId", "{00000000-0000-0000-0000-000000000000}");
        dummyConfig.insert("endTime", "0:00:00");
        dummyConfig.insert("targetPercentage", 100);
        dummyConfig.insert("controllableLocalSystem", false);
        dummyConfig.insert("priceThreshold", 0);
        dummyConfig.insert("timeSchedule", "");
        dummyConfig.insert("desiredPhaseCount", 3);

        addOrUpdateChargingConfiguration(dummyConfig);
        // and get the dummy Config
        configuration =  m_chargingConfigurations->getChargingConfiguration(evChargerThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();

    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i) {
        const QMetaProperty prop = metaObj->property(i);
        const char *name = prop.name();
        QVariant value = data.contains(name) ? data.value(name) : prop.read(configuration);

        // operatingMode / insufficientPowerBehavior are transmitted over
        // JSON-RPC as their enum key name (e.g. "StrategyControlled"), not
        // as an integer, so convert explicitly.
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        } else if (qstrcmp(name, "insufficientPowerBehavior") == 0) {
            value = insufficientPowerBehaviorToString(static_cast<ChargingConfiguration::InsufficientPowerBehavior>(value.toInt()));
        }

        config.insert(name, value);
    }

    // nymea's JSON-RPC validator rejects null UUIDs, so an unassigned car must be omitted
    if (config.value("carThingId").toUuid().isNull()) {
        config.remove("carThingId");
    }

    QVariantMap params;
    params.insert("chargingConfiguration", config);

    qCDebug(dcHems()) << "Set charging configuration" << params;
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetChargingConfiguration", params, this, "setChargingConfigurationResponse");
}


int HemsManager::setChargingSessionConfiguration(const QUuid carThingId, const QUuid evChargerThingid, const QString started_at, const QString finished_at, const float initial_battery_energy, const int duration, const float energy_charged, const float energy_battery, const int battery_level, const QUuid sessionId, const int state, const int timestamp)
{
    Q_UNUSED(sessionId);
    QUuid chargingSession;

    QVariantMap chargingSessionConfiguration;
    chargingSessionConfiguration.insert("carThingId", carThingId);
    chargingSessionConfiguration.insert("evChargerThingId", evChargerThingid);
    chargingSessionConfiguration.insert("startedAt", started_at );
    chargingSessionConfiguration.insert("finishedAt", finished_at );
    chargingSessionConfiguration.insert("initialBatteryEnergy", initial_battery_energy);
    chargingSessionConfiguration.insert("duration", duration);
    chargingSessionConfiguration.insert("energyCharged", energy_charged);
    chargingSessionConfiguration.insert("energyBattery", energy_battery);
    chargingSessionConfiguration.insert("batteryLevel", battery_level);
    chargingSessionConfiguration.insert("sessionId", chargingSession.createUuid());
    chargingSessionConfiguration.insert("state", state);
    chargingSessionConfiguration.insert("timestamp", timestamp);

    QVariantMap params;
    params.insert("chargingSessionConfiguration", chargingSessionConfiguration);

    qCDebug(dcHems()) << "Set chargingSession configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetChargingSessionConfiguration", params, this, "setChargingSessionConfigurationResponse");
}

int HemsManager::setConEMSState( int currentState, int operationMode, int timestamp)
{
    QString state;
    if(currentState == 1){
        state = "Running";
    } else if( currentState == 2){
        state = "Optimizer_Busy";
    } else if( currentState == 3){
        state = "Restarting";
    } else if( currentState == 4){
        state = "Error";
    } else{
        state = "Unknown";
    }

    QVariantMap conEMSState;
    conEMSState.insert("ConEMSStateID", "f002d80e-5f90-445c-8e95-a0256a0b464e");
    conEMSState.insert("currentState", state);
    conEMSState.insert("operationMode", operationMode);
    conEMSState.insert("timestamp", timestamp);
    QVariantMap params;
    params.insert("conEMSState", conEMSState);

    qCDebug(dcHems()) << "Set CONEMSState" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetConEMSState", params, this, "setConEMSStateResponse");

}

int HemsManager::setUserConfiguration(const QVariantMap &data){

// We need this because the UserConfig is a bit special in the sense that it is not bound to a Thing
    UserConfiguration *configuration = m_userConfigurations->getUserConfiguration(QUuid("528b3820-1b6d-4f37-aea7-a99d21d42e72"));
    if (!configuration){
        QVariantMap userConfig;
        userConfig.insert("userConfigID", "528b3820-1b6d-4f37-aea7-a99d21d42e72");
        userConfig.insert("defaultChargingMode", 2);
        userConfig.insert("installerName", "");
        userConfig.insert("installerEmail", "");
        userConfig.insert("installerPhoneNr", "");
        userConfig.insert("installerWorkplace", "");

        addOrUpdateUserConfiguration(userConfig);
        configuration = m_userConfigurations->getUserConfiguration(QUuid("528b3820-1b6d-4f37-aea7-a99d21d42e72"));
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap userConfiguration;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        if(data.contains(metaObj->property(i).name()))
            {
                //qCDebug(dcHems()) << "Data value: " << data.value(metaObj->property(i).name());
                userConfiguration.insert(metaObj->property(i).name(), data.value(metaObj->property(i).name()) );
            }else{
                //qCDebug(dcHems())<< "type: " << metaObj->property(i).type() << "value: " << metaObj->property(i).read(configuration);
                userConfiguration.insert(metaObj->property(i).name(), metaObj->property(i).read(configuration) );
            }
    }
    QVariantMap params;
    params.insert("userConfiguration", userConfiguration);

    qCDebug(dcHems()) << "Set user configuration" << params;
    return  m_engine->jsonRpcClient()->sendCommand("Hems.SetUserConfiguration", params, this, "setUserConfigurationResponse");
}

int HemsManager::setBatteryConfiguration(const QUuid &batteryThingId, const QVariantMap &data){

    BatteryConfiguration *configuration = m_batteryConfigurations->getBatteryConfiguration(batteryThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << batteryThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("batteryThingId", batteryThingId);
        dummyConfig.insert("avoidZeroFeedInActive", false);
        dummyConfig.insert("avoidZeroFeedInEnabled", false);
        dummyConfig.insert("operatingMode", OperatingModeStrategyControlled);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyPvOptimized);
        dummyConfig.insert("priceThreshold", 0);
        dummyConfig.insert("dischargePriceThreshold", 0);
        dummyConfig.insert("relativePriceEnabled", false);
        dummyConfig.insert("chargeOnce", false);
        dummyConfig.insert("controllableLocalSystem", false);
        dummyConfig.insert("blockBatteryOnGridConsumption", BatteryConfiguration::EvCharger);

        addOrUpdateBatteryConfiguration(dummyConfig);
        // and get the dummy Config
        configuration =  m_batteryConfigurations->getBatteryConfiguration(batteryThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        const QMetaProperty prop = metaObj->property(i);
        const char *name = prop.name();
        QVariant value = data.contains(name) ? data.value(name) : prop.read(configuration);

        // operatingMode is transmitted over JSON-RPC as its enum key name
        // (e.g. "StrategyControlled"), not as an integer, so convert explicitly.
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        }

        config.insert(name, value);
    }

    // QList<int> does not serialize to JSON via the meta-object system, convert explicitly
    if (!data.contains("targetSocPvSurplus")) {
        QVariantList targetSocPvSurplusList;
        foreach (int v, configuration->targetSocPvSurplus()) {
            targetSocPvSurplusList.append(v);
        }
        config.insert("targetSocPvSurplus", targetSocPvSurplusList);
    }

    QVariantMap params;
    params.insert("batteryConfiguration", config);
    qCDebug(dcHems()) << "Set battery configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetBatteryConfiguration", params, this, "setBatteryConfigurationResponse");
}

int HemsManager::setSwitchConfiguration(const QUuid &switchThingId, const QVariantMap &data)
{
    SwitchConfiguration *configuration = m_switchConfigurations->getSwitchConfiguration(switchThingId);
    if (!configuration) {
        qCDebug(dcHems()) << "Adding a dummy Switch config" << switchThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("switchThingId", switchThingId);
        dummyConfig.insert("operatingMode", OperatingModeNoControl);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyPvOptimized);
        dummyConfig.insert("manualEnabled", false);
        dummyConfig.insert("maxElectricalPower", 0.0);
        dummyConfig.insert("pvSurplusThreshold", 500.0);
        dummyConfig.insert("durationMinAfterTurnOn", 15.0);
        dummyConfig.insert("durationMaxTotal", 240.0);
        dummyConfig.insert("controllableLocalSystem", false);
        addOrUpdateSwitchConfiguration(dummyConfig);
        configuration = m_switchConfigurations->getSwitchConfiguration(switchThingId);
    }

    // Make a MetaObject of an configuration
    const QMetaObject *metaObj = configuration->metaObject();
    // add the values from data which match with the MetaObject
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i) {
        const QMetaProperty prop = metaObj->property(i);
        const char *name = prop.name();
        QVariant value = data.contains(name) ? data.value(name) : prop.read(configuration);

        // operatingMode is transmitted over JSON-RPC as its enum key name
        // (e.g. "StrategyControlled"), not as an integer, so convert explicitly.
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        }

        config.insert(name, value);
    }

    QVariantMap params;
    params.insert("switchConfiguration", config);
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetSwitchConfiguration", params, this, "setSwitchConfigurationResponse");
}

// notification Handling -> atm mostly for added, removed, changed
void HemsManager::notificationReceived(const QVariantMap &data)
{
    QString notification = data.value("notification").toString();
    QVariantMap params = data.value("params").toMap();

    qCDebug(dcHems()) << "Hems notification received" << notification << params;

    if (notification == "Hems.FeatureStatusChanged") {
        m_featureStatusRequest = -1;
        m_featureStatusIntrospectionRequest = -1;
        updateFeatureStatus(params);
    } else if (notification == "Hems.AvailableUseCasesChanged") {
        updateAvailableUsecases(params.value("availableUseCases").toStringList());
        qCDebug(dcHems()) << "Available use cases changed" << m_availableUseCases;
    } else if (notification == "Hems.HousholdPhaseLimitChanged") {
        uint phaseLimit = params.value("housholdPhaseLimit").toUInt();
        if (m_housholdPhaseLimit != phaseLimit) {
            m_housholdPhaseLimit = phaseLimit;
            emit housholdPhaseLimitChanged(m_housholdPhaseLimit);
        }
    } else if (notification == "Hems.RemoteConnectionEnabledChanged") {
        bool enabled = params.value("remoteConnectionEnabled").toBool();
        if (m_remoteConnectionEnabled != enabled) {
            m_remoteConnectionEnabled = enabled;
            emit remoteConnectionEnabledChanged(m_remoteConnectionEnabled);
        }
    } else if (notification == "Hems.PluggedInChanged") {
        qCDebug(dcHems()) << "the PluggedInEventTriggered";

    } else if (notification == "Hems.ChargingConfigurationAdded") {
        addOrUpdateChargingConfiguration(params.value("chargingConfiguration").toMap());
    } else if (notification == "Hems.ChargingConfigurationRemoved") {
        qCDebug(dcHems()) << "Charging configuration removed" << params.value("evChargerThingId").toUuid();
        m_chargingConfigurations->removeConfiguration(params.value("evChargerThingId").toUuid());
    } else if (notification == "Hems.ChargingConfigurationChanged") {
        addOrUpdateChargingConfiguration(params.value("chargingConfiguration").toMap());

    } else if (notification == "Hems.ConEMSStateChanged") {
        qCDebug(dcHems()) << "ConEMSStateChanged Notification";
        addOrUpdateConEMSState(params.value("conEMSState").toMap());
    } else if (notification == "Hems.ChargingSessionConfigurationAdded") {
        addOrUpdateChargingSessionConfiguration(params.value("chargingSessionConfiguration").toMap());
    } else if (notification == "Hems.ChargingSessionConfigurationRemoved") {
        qCDebug(dcHems()) << "Charging Session configuration removed" << params.value("evChargerThingId").toUuid();
        m_chargingSessionConfigurations->removeConfiguration(params.value("evChargerThingId").toUuid());
    } else if (notification == "Hems.ChargingSessionConfigurationChanged") {
        addOrUpdateChargingSessionConfiguration(params.value("chargingSessionConfiguration").toMap());

    } else if (notification == "Hems.UserConfigurationAdded") {
        addOrUpdateUserConfiguration(params.value("userConfiguration").toMap());
    } else if (notification == "Hems.UserConfigurationRemoved") {
        qCDebug(dcHems()) << "User configuration removed" << params.value("userConfigId").toUuid();
        m_userConfigurations->removeConfiguration(params.value("userConfigId").toUuid());
    } else if (notification == "Hems.UserConfigurationChanged") {
        addOrUpdateUserConfiguration(params.value("userConfiguration").toMap());

    } else if (notification == "Hems.HeatingConfigurationAdded") {
        addOrUpdateHeatingConfiguration(params.value("heatingConfiguration").toMap());
    } else if (notification == "Hems.HeatingConfigurationRemoved") {
        qCDebug(dcHems()) << "Heating configuration removed" << params.value("heatPumpThingId").toUuid();
        m_heatingConfigurations->removeConfiguration(params.value("heatPumpThingId").toUuid());
    } else if (notification == "Hems.HeatingConfigurationChanged") {
        addOrUpdateHeatingConfiguration(params.value("heatingConfiguration").toMap());

    } else if (notification == "Hems.ElectricConfigurationAdded") {
        addOrUpdateDynamicElectricPricingConfiguration(params.value("dynamicElectricPricingConfiguration").toMap());
    } else if (notification == "Hems.ElectricConfigurationRemoved") {
        qCDebug(dcHems()) << "Electric configuration removed" << params.value("electricThingId").toUuid();
        m_dynamicElectricPricingConfigurations->removeConfiguration(params.value("electricThingId").toUuid());
    } else if (notification == "Hems.ElectricConfigurationChanged") {
        addOrUpdateDynamicElectricPricingConfiguration(params.value("dynamicElectricPricingConfiguration").toMap());

    } else if (notification == "Hems.WhiteGoodConfigurationAdded") {
        addOrUpdateWhiteGoodConfiguration(params.value("whiteGoodConfiguration").toMap());
    } else if (notification == "Hems.WhiteGoodConfigurationRemoved") {
        qCDebug(dcHems()) << "White good configuration removed" << params.value("whiteGoodThingId").toUuid();
        m_whiteGoodConfigurations->removeConfiguration(params.value("whiteGoodThingId").toUuid());
    } else if (notification == "Hems.WhiteGoodConfigurationChanged") {
        addOrUpdateWhiteGoodConfiguration(params.value("whiteGoodConfiguration").toMap());

    } else if (notification == "Hems.BatteryConfigurationAdded") {
        addOrUpdateBatteryConfiguration(params.value("batteryConfiguration").toMap());
    } else if (notification == "Hems.BatteryConfigurationRemoved") {
        qCDebug(dcHems()) << "Battery configuration removed" << params.value("batteryThingId").toUuid();
        m_batteryConfigurations->removeConfiguration(params.value("batteryThingId").toUuid());
    } else if (notification == "Hems.BatteryConfigurationChanged") {
        addOrUpdateBatteryConfiguration(params.value("batteryConfiguration").toMap());

    } else if (notification == "Hems.PvConfigurationAdded") {
        addOrUpdatePvConfiguration(params.value("pvConfiguration").toMap());
    } else if (notification == "Hems.PvConfigurationRemoved") {
        qCDebug(dcHems()) << "PV configuration removed" << params.value("pvThingId").toUuid();
        m_pvConfigurations->removeConfiguration(params.value("pvThingId").toUuid());
    } else if (notification == "Hems.PvConfigurationChanged") {
        addOrUpdatePvConfiguration(params.value("pvConfiguration").toMap());
    } else if (notification == "Hems.HeatingRodConfigurationAdded") {
        addOrUpdateHeatingElementConfiguration(params.value("heatingRodConfiguration").toMap());
    } else if (notification == "Hems.HeatingRodConfigurationRemoved") {
        qCDebug(dcHems()) << "HeatingElement configuration removed" << params.value("heatingRodThingId").toUuid();
        m_heatingElementConfigurations->removeConfiguration(params.value("heatingRodThingId").toUuid());
    } else if (notification == "Hems.HeatingRodConfigurationChanged") {
        addOrUpdateHeatingElementConfiguration(params.value("heatingRodConfiguration").toMap());
    } else if (notification == "Hems.SwitchConfigurationAdded") {
        addOrUpdateSwitchConfiguration(params.value("switchConfiguration").toMap());
    } else if (notification == "Hems.SwitchConfigurationRemoved") {
        qCDebug(dcHems()) << "Switch configuration removed" << params.value("switchThingId").toUuid();
        m_switchConfigurations->removeConfiguration(params.value("switchThingId").toUuid());
    } else if (notification == "Hems.SwitchConfigurationChanged") {
        addOrUpdateSwitchConfiguration(params.value("switchConfiguration").toMap());
    } else if (notification == "Hems.EmsConfigurationChanged") {
        qCDebug(dcHems()) << "EMS configuration changed";
        updateEmsConfiguration(params.value("emsConfiguration").toMap());
    } else if (notification == "Hems.CloudConfigurationChanged") {
        qCDebug(dcHems()) << "Cloud configuration changed";
        QVariantMap configMap = params.value("cloudConfiguration").toMap();
        m_cloudConfiguration->setCloudEnabled(configMap.value("cloudConnectionEnabled").toBool());
        m_cloudConfiguration->setEnergyMonitoringEnabled(configMap.value("energyMonitoringEnabled").toBool());
        m_cloudConfiguration->setResearchDataEnabled(configMap.value("researchDataEnabled").toBool());
        // TODO(ESEMS-2936): The MQTT connection state is assumed to be published as
        // cloudConfiguration.mqttConnected in:
        //   - Hems.GetCloudConfiguration response
        //   - Hems.CloudConfigurationChanged notification
        // This needs to be implemented in nymea-energy-plugin-consolinno by forwarding
        // the Leaflet MQTT connector state as a bool field `mqttConnected` in the
        // `cloudConfiguration` object.
        m_cloudConfiguration->setMqttConnected(configMap.value("mqttConnected").toBool());
    } else if (notification == "Hems.DevConfigPvSurplusChanged") {
        qCDebug(dcHems()) << "DevConfigPvSurplus changed";
        QVariantMap configMap = params.value("devConfigPvSurplus").toMap();
        m_devConfigPvSurplus->setFilterTimeConstant(configMap.value("filterTimeConstant", 600).toInt());
        m_devConfigPvSurplus->setPostSwitchTimeout(configMap.value("postSwitchTimeout", 60).toInt());
        m_devConfigPvSurplus->setPidKp(configMap.value("pidKp", 0.05).toDouble());
        m_devConfigPvSurplus->setPidKi(configMap.value("pidKi", 0.0).toDouble());
        m_devConfigPvSurplus->setPidKd(configMap.value("pidKd", 0.0).toDouble());
        m_devConfigPvSurplus->setPidSetpoint(configMap.value("pidSetpoint", 0.0).toDouble());
    }


}

void HemsManager::getAvailableUseCasesResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    updateAvailableUsecases(data.value("availableUseCases").toStringList());
    qCDebug(dcHems()) << "Available use cases" << m_availableUseCases;
}

void HemsManager::getHousholdPhaseLimitResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    uint phaseLimit = data.value("housholdPhaseLimit").toUInt();
    qCDebug(dcHems()) << "Houshold phase limit" << phaseLimit << "A";
    if (m_housholdPhaseLimit != phaseLimit) {
        m_housholdPhaseLimit = phaseLimit;
        emit housholdPhaseLimitChanged(m_housholdPhaseLimit);
    }
}

void HemsManager::getFeatureStatusResponse(int commandId, const QVariantMap &data)
{
    if (commandId != m_featureStatusRequest)
        return;
    m_featureStatusRequest = -1;
    if (data.isEmpty()) {
        qCWarning(dcHems()) << "Hems.GetFeatureStatus failed; checking whether the endpoint exists.";
        m_featureStatusIntrospectionRequest = m_engine->jsonRpcClient()->sendCommand(
            "JSONRPC.Introspect", QVariantMap(), this, "getFeatureStatusIntrospectionResponse");
        return;
    }
    updateFeatureStatus(data);
}

void HemsManager::getFeatureStatusIntrospectionResponse(int commandId, const QVariantMap &data)
{
    if (commandId != m_featureStatusIntrospectionRequest)
        return;
    m_featureStatusIntrospectionRequest = -1;
    const QVariantMap methods = data.value("methods").toMap();
    if (methods.isEmpty() || !methods.contains(QStringLiteral("JSONRPC.Introspect"))) {
        qCWarning(dcHems()) << "Could not determine whether Hems.GetFeatureStatus is available.";
        return;
    }
    if (methods.contains(QStringLiteral("Hems.GetFeatureStatus"))) {
        qCWarning(dcHems()) << "Hems.GetFeatureStatus exists but the request failed.";
        return;
    }
    qCInfo(dcHems()) << "Hems.GetFeatureStatus is not available; allowing legacy setup.";
    setProFeaturesAvailable(true);
}

void HemsManager::getRemoteConnectionEnabledResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);

    // Detect whether the core system's energy plugin provides the remote
    // connection endpoints at all. Old plugins (without the endpoints) get an
    // error reply from the server for the unknown method; the JsonRpcClient
    // forwards error replies to the response callback with empty params. In
    // that case fall back to the legacy variant (app edits the tunnel proxy
    // configuration directly).
    if (!data.contains("remoteConnectionEnabled")) {
        if (m_remoteConnectionEndpointsAvailable) {
            qCDebug(dcHems()) << "Hems.GetRemoteConnectionEnabled not available on this core system."
                              << "Falling back to legacy remote connection handling.";
            m_remoteConnectionEndpointsAvailable = false;
            emit remoteConnectionEndpointsAvailableChanged(m_remoteConnectionEndpointsAvailable);
        }
        return;
    }

    // Re-detection on (re)connect: a previous connection may have been to an old
    // core system without the endpoints. If this connection provides them, flip
    // the flag back so the new endpoints are used again.
    if (!m_remoteConnectionEndpointsAvailable) {
        qCDebug(dcHems()) << "Hems remote connection endpoints now available on this core system.";
        m_remoteConnectionEndpointsAvailable = true;
        emit remoteConnectionEndpointsAvailableChanged(m_remoteConnectionEndpointsAvailable);
    }

    bool enabled = data.value("remoteConnectionEnabled").toBool();
    qCDebug(dcHems()) << "Remote connection enabled:" << enabled;
    if (m_remoteConnectionEnabled != enabled) {
        m_remoteConnectionEnabled = enabled;
        emit remoteConnectionEnabledChanged(m_remoteConnectionEnabled);
    }
}

void HemsManager::getHeatingConfigurationsResponse(int commandId, const QVariantMap &data)
{

    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Heating configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("heatingConfigurations").toList()) {
        addOrUpdateHeatingConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getDynamicElectricPricingConfigurationResponse(int commandId, const QVariantMap &data)
{

    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Electric configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("dynamicElectricPricingConfiguration").toList()) {
        addOrUpdateDynamicElectricPricingConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getBatteryConfigurationResponse(int commandId, const QVariantMap &data)
{

    Q_UNUSED(commandId);
    foreach (const QVariant &configurationVariant, data.value("batteryConfigurations").toList()) {
        addOrUpdateBatteryConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getSwitchConfigurationsResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Switch configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("switchConfigurations").toList()) {
        addOrUpdateSwitchConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getEmsConfigurationResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "EMS configuration" << data;
    if (!data.contains("emsConfigurations")) {
        qCWarning(dcHems()) << "Missing entry \"emsConfigurations\"";
        return;
    }

    updateEmsConfiguration(data.value("emsConfigurations").toList()[0].toMap());
}

void HemsManager::getPvConfigurationsResponse(int commandId, const QVariantMap &data)
{


    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Pv configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("pvConfigurations").toList()) {

        addOrUpdatePvConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getHeatingElementConfigurationsResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Heating Element configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("heatingRodConfigurations").toList()) {
        addOrUpdateHeatingElementConfiguration(configurationVariant.toMap());
    }
    m_fetchingData = false;
    emit fetchingDataChanged();
}


void HemsManager::getChargingConfigurationsResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Charging configuration" << data;
    foreach (const QVariant &configurationVariant, data.value("chargingConfigurations").toList()) {
        addOrUpdateChargingConfiguration(configurationVariant.toMap());
    }
}


void HemsManager::getChargingSessionConfigurationsResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "ChargingSession configuration" << data;
    foreach (const QVariant &configurationVariant, data.value("chargingSessionConfigurations").toList()) {
        addOrUpdateChargingSessionConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::getConEMSStateResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "ConEMS State" << data;
    addOrUpdateConEMSState(data.value("conEMSState").toList()[0].toMap());
}

void HemsManager::getUserConfigurationsResponse(int commandId, const QVariantMap &data)
{

    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "User configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("userConfigurations").toList()) {
        addOrUpdateUserConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::setHousholdPhaseLimitResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Set houshold phase limit response" << data.value("hemsError").toString();
    emit setHousholdPhaseLimitReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setRemoteConnectionEnabledResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Set remote connection enabled response" << data.value("hemsError").toString();
    emit setRemoteConnectionEnabledReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setHeatingConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("heating"), data);
    emit setHeatingConfigurationReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setDynamicElectricPricingConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("dynamic electric pricing"), data);
    emit setDynamicElectricPricingConfigurationReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setBatteryConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("battery"), data);
    emit setBatteryConfigurationReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setSwitchConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("switch"), data);
    emit setSwitchConfigurationReply(commandId, data.value("hemsError").toString());
}

int HemsManager::factoryReset()
{
    return m_engine->jsonRpcClient()->sendCommand("Hems.FactoryReset", QVariantMap(), this, "factoryResetResponse");
}

int HemsManager::setPVSurplusPriolist(const QVariantList &pvSurplusPriolist)
{
    auto uuidListToVariant = [](const QList<QUuid> &uuids) {
        QVariantList list;
        foreach (const QUuid &uuid, uuids)
            list.append(uuid.toString());
        return list;
    };

    auto pvEntriesToVariant = [](const PvSurplusEntries &entries) {
        QVariantList list;
        foreach (const PvSurplusEntry &entry, entries) {
            QVariantMap map;
            map.insert("thingId", entry.thingId().toString());
            map.insert("locked", entry.locked());
            list.append(map);
        }
        return list;
    };

    QVariantMap emsConfiguration;
    emsConfiguration.insert("pvSurplusPriolist", pvSurplusPriolist);
    // Include all other lists unchanged — omitting them would cause the backend to clear them.
    emsConfiguration.insert("defaultPvSurplusPriolist", pvEntriesToVariant(m_emsConfiguration->defaultPvSurplusPriolist()));
    emsConfiguration.insert("limitPriolist", uuidListToVariant(m_emsConfiguration->limitPriolist()));
    emsConfiguration.insert("defaultLimitPriolist", uuidListToVariant(m_emsConfiguration->defaultLimitPriolist()));

    QVariantMap params;
    params.insert("emsConfiguration", emsConfiguration);
    qCDebug(dcHems()) << "Set PV surplus priolist" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetEmsConfiguration", params, this, "setEmsConfigurationResponse");
}

void HemsManager::factoryResetResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Factory reset response" << data.value("hemsError").toString();
    emit factoryResetReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setEmsConfigurationResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Set EMS configuration response" << data.value("hemsError").toString();
    emit setPVSurplusPriolistReply(commandId, data.value("hemsError").toString());
}

CloudConfiguration *HemsManager::cloudConfiguration() const
{
    return m_cloudConfiguration;
}

bool HemsManager::cloudConfigurationSupported() const
{
    return m_cloudConfigurationSupported;
}

int HemsManager::setCloudConfiguration(const QVariantMap &data)
{
    QVariantMap cloudConfig;
    cloudConfig.insert("cloudConnectionEnabled", data.contains("cloudEnabled") ? data.value("cloudEnabled") : m_cloudConfiguration->cloudEnabled());
    cloudConfig.insert("energyMonitoringEnabled", data.contains("energyMonitoringEnabled") ? data.value("energyMonitoringEnabled") : m_cloudConfiguration->energyMonitoringEnabled());
    cloudConfig.insert("researchDataEnabled", data.contains("researchDataEnabled") ? data.value("researchDataEnabled") : m_cloudConfiguration->researchDataEnabled());

    QVariantMap params;
    params.insert("cloudConfiguration", cloudConfig);

    m_cloudConfiguration->setCloudEnabled(cloudConfig.value("cloudConnectionEnabled").toBool());
    m_cloudConfiguration->setEnergyMonitoringEnabled(cloudConfig.value("energyMonitoringEnabled").toBool());
    m_cloudConfiguration->setResearchDataEnabled(cloudConfig.value("researchDataEnabled").toBool());

    qCDebug(dcHems()) << "Set cloud configuration" << params;
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetCloudConfiguration", params, this, "setCloudConfigurationResponse");
}

void HemsManager::getCloudConfigurationResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "Cloud configuration" << data;

    // Silent fail: if the daemon does not support GetCloudConfiguration,
    // the response will not contain "cloudConfiguration". In that case we
    // leave m_cloudConfigurationSupported = false so the UI hides the menu entry.
    if (!data.contains("cloudConfiguration")) {
        qCWarning(dcHems()) << "Hems.GetCloudConfiguration not supported by this daemon - hiding cloud preferences menu.";
        return;
    }

    if (!m_cloudConfigurationSupported) {
        m_cloudConfigurationSupported = true;
        emit cloudConfigurationSupportedChanged(m_cloudConfigurationSupported);
    }

    QVariantMap configMap = data.value("cloudConfiguration").toMap();
    m_cloudConfiguration->setCloudEnabled(configMap.value("cloudConnectionEnabled").toBool());
    m_cloudConfiguration->setEnergyMonitoringEnabled(configMap.value("energyMonitoringEnabled").toBool());
    m_cloudConfiguration->setResearchDataEnabled(configMap.value("researchDataEnabled").toBool());
    // TODO(ESEMS-2936): Once nymea-energy-plugin-consolinno adds the `mqttConnected` field
    // to the Hems.GetCloudConfiguration response in nymea-energy-plugin-consolinno.
    // The Leaflet MQTT connector's connection state should be forwarded here (and in
    // the Hems.CloudConfigurationChanged notification handler in
    // nymea-energy-plugin-consolinno/consolinnojsonhandler.cpp) as a bool field
    // `mqttConnected` inside `cloudConfiguration`.
    m_cloudConfiguration->setMqttConnected(configMap.value("mqttConnected").toBool());
}

void HemsManager::setCloudConfigurationResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Set cloud configuration response" << data.value("hemsError").toString();
    emit setCloudConfigurationReply(commandId, data.value("hemsError").toString());
}

DevConfigPvSurplus *HemsManager::devConfigPvSurplus() const
{
    return m_devConfigPvSurplus;
}

WhiteGoodConfigurations *HemsManager::whiteGoodConfigurations() const
{
    return m_whiteGoodConfigurations;
}

int HemsManager::setDevConfigPvSurplus(const QVariantMap &data)
{
    QVariantMap config;
    config.insert("filterTimeConstant", data.contains("filterTimeConstant") ? data.value("filterTimeConstant") : m_devConfigPvSurplus->filterTimeConstant());
    config.insert("postSwitchTimeout", data.contains("postSwitchTimeout") ? data.value("postSwitchTimeout") : m_devConfigPvSurplus->postSwitchTimeout());
    config.insert("pidKp", data.contains("pidKp") ? data.value("pidKp") : m_devConfigPvSurplus->pidKp());
    config.insert("pidKi", data.contains("pidKi") ? data.value("pidKi") : m_devConfigPvSurplus->pidKi());
    config.insert("pidKd", data.contains("pidKd") ? data.value("pidKd") : m_devConfigPvSurplus->pidKd());
    config.insert("pidSetpoint", data.contains("pidSetpoint") ? data.value("pidSetpoint") : m_devConfigPvSurplus->pidSetpoint());

    QVariantMap params;
    params.insert("devConfigPvSurplus", config);

    qCDebug(dcHems()) << "Set devConfigPvSurplus" << params;
    return m_engine->jsonRpcClient()->sendCommand("Hems.SetDevConfigPvSurplus", params, this, "setDevConfigPvSurplusResponse");
}

int HemsManager::setWhiteGoodConfiguration(const QUuid &whiteGoodThingId, const QVariantMap &data)
{
    WhiteGoodConfiguration *configuration = m_whiteGoodConfigurations->getWhiteGoodConfiguration(whiteGoodThingId);
    // if the configuration does not exist yet. Set up a dummy configuration
    // This ensures that if the Thing does not exist that the program wont crash
    if (!configuration){
        qCDebug(dcHems()) << "Adding a dummy Config" << whiteGoodThingId;
        QVariantMap dummyConfig;
        dummyConfig.insert("whiteGoodThingId", whiteGoodThingId);
        dummyConfig.insert("operatingMode", OperatingModeStrategyControlled);
        dummyConfig.insert("optimizationStrategies", OptimizationStrategyPvOptimized);
        dummyConfig.insert("controllableLocalSystem", false);
        dummyConfig.insert("priceThreshold", 0.0);
        dummyConfig.insert("dischargePriceThreshold", QVariant());
        dummyConfig.insert("timeSchedule", QString());

        addOrUpdateWhiteGoodConfiguration(dummyConfig);

        // and get the dummy Config
        configuration =  m_whiteGoodConfigurations->getWhiteGoodConfiguration(whiteGoodThingId);
    }

    const QMetaObject *metaObj = configuration->metaObject();
    QVariantMap config;
    for (int i = metaObj->propertyOffset(); i < metaObj->propertyCount(); ++i){
        const char *name = metaObj->property(i).name();
        QVariant value = data.contains(name) ? data.value(name) : metaObj->property(i).read(configuration);

        // operatingMode is transmitted over JSON-RPC as its enum key name
        if (qstrcmp(name, "operatingMode") == 0) {
            value = operatingModeToString(static_cast<ControlConfig::OperatingMode>(value.toInt()));
        }
        config.insert(name, value);
    }

    QVariantMap params;
    params.insert("whiteGoodConfiguration", config);
    qCDebug(dcHems()) << "Set white good configuration" << params;

    return m_engine->jsonRpcClient()->sendCommand("Hems.SetWhiteGoodConfiguration",
                                                  params,
                                                  this,
                                                  "setWhiteGoodConfigurationResponse");

}

void HemsManager::getDevConfigPvSurplusResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "GetDevConfigPvSurplus response" << data;

    if (!data.contains("devConfigPvSurplus")) {
        qCWarning(dcHems()) << "Hems.GetDevConfigPvSurplus not supported by this daemon.";
        return;
    }

    QVariantMap configMap = data.value("devConfigPvSurplus").toMap();
    m_devConfigPvSurplus->setFilterTimeConstant(configMap.value("filterTimeConstant", 600).toInt());
    m_devConfigPvSurplus->setPostSwitchTimeout(configMap.value("postSwitchTimeout", 60).toInt());
    m_devConfigPvSurplus->setPidKp(configMap.value("pidKp", 0.05).toDouble());
    m_devConfigPvSurplus->setPidKi(configMap.value("pidKi", 0.0).toDouble());
    m_devConfigPvSurplus->setPidKd(configMap.value("pidKd", 0.0).toDouble());
    m_devConfigPvSurplus->setPidSetpoint(configMap.value("pidSetpoint", 0.0).toDouble());
}

void HemsManager::getWhiteGoodConfigurationsResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);
    qCDebug(dcHems()) << "White good configurations" << data;
    foreach (const QVariant &configurationVariant, data.value("whiteGoodConfiguration").toList()) {
        addOrUpdateWhiteGoodConfiguration(configurationVariant.toMap());
    }
}

void HemsManager::setDevConfigPvSurplusResponse(int commandId, const QVariantMap &data)
{
    qCDebug(dcHems()) << "Set devConfigPvSurplus response" << data.value("hemsError").toString();
    emit setDevConfigPvSurplusReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setWhiteGoodConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("white good"), data);
    emit setWhiteGoodConfigurationReply(commandId, data.value("hemsError").toString());
}

int HemsManager::getConEMSDeviceSchedules()
{
    if (!m_engine || !m_engine->jsonRpcClient()->connected()) {
        return -1;
    }

    return m_engine->jsonRpcClient()->sendCommand("Hems.GetConEMSDeviceSchedules",
                                                   QVariantMap(),
                                                   this,
                                                   "getConEMSDeviceSchedulesResponse");
}

void HemsManager::getConEMSDeviceSchedulesResponse(int commandId, const QVariantMap &data)
{
    Q_UNUSED(commandId);

    if (!data.contains("deviceSchedules")) {
        emit conEMSDeviceSchedulesReceived(QVariantList(), false);
        return;
    }

    emit conEMSDeviceSchedulesReceived(data.value("deviceSchedules").toList(), true);
}

void HemsManager::initJsonRpcCommunication()
{
    qCDebug(dcHems()) << "initJsonRpcCommunication:"
                        << "host:" << (m_engine->jsonRpcClient()->currentHost() ? m_engine->jsonRpcClient()->currentHost()->name() : QString{ "No host" })
                        << "connected?" << m_engine->jsonRpcClient()->connected()
                        << "connectionStatus:" <<m_engine->jsonRpcClient()->connectionStatus()
                        << "authenticated?" <<m_engine->jsonRpcClient()->authenticated();

    if (!m_engine->jsonRpcClient()->connected()) {
        qCDebug(dcHems()) << "JsonRpcClient not ready yet";
        m_engine->jsonRpcClient()->unregisterNotificationHandler(this);
        resetFeatureStatus();
        if (m_fetchingData) {
            m_fetchingData = false;
            emit fetchingDataChanged();
        }
        return;
    }
    if (!m_engine->jsonRpcClient()->experiences().contains("Hems")) {
        qCWarning(dcHems()) << "Hems experience not available on core system.";
        setProFeaturesAvailable(true);
        m_available = true;
        emit availableChanged();
        return;
    }

    m_available = true;
    emit availableChanged();

    // Defer the actual Hems.Get* commands until GetThingClasses/GetThings have completed.
    // Sending them immediately on connection floods the server queue ahead of GetThings,
    // which causes the "Lade Daten" loading screen to stay visible for an unnecessarily
    // long time on slow embedded hardware.
    if (m_engine->thingManager()->fetchingData()) {
        qCDebug(dcHems()) << "ThingManager still fetching — deferring Hems data fetch.";
        return;
    }

    // Guard against being called again while a fetch is already running (e.g. reconnect).
    if (m_fetchingData) {
        return;
    }

    m_fetchingData = true;
    emit fetchingDataChanged();

    // Register notifications
    m_engine->jsonRpcClient()->registerNotificationHandler(this, "Hems", "notificationReceived");

    // Fetch initial data
    m_featureStatusRequest = m_engine->jsonRpcClient()->sendCommand(
        "Hems.GetFeatureStatus", QVariantMap(), this, "getFeatureStatusResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetUserConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getUserConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetAvailableUseCases",
                                           QVariantMap(),
                                           this,
                                           "getAvailableUseCasesResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetHousholdPhaseLimit",
                                           QVariantMap(),
                                           this,
                                           "getHousholdPhaseLimitResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetRemoteConnectionEnabled",
                                           QVariantMap(),
                                           this,
                                           "getRemoteConnectionEnabledResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetHeatingConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getHeatingConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetChargingConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getChargingConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetPvConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getPvConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetChargingSessionConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getChargingSessionConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetDynamicElectricPricingConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getDynamicElectricPricingConfigurationResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetBatteryConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getBatteryConfigurationResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetEmsConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getEmsConfigurationResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetSwitchConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getSwitchConfigurationsResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetCloudConfiguration",
                                           QVariantMap(),
                                           this,
                                           "getCloudConfigurationResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetDevConfigPvSurplus",
                                           QVariantMap(),
                                           this,
                                           "getDevConfigPvSurplusResponse");
    m_engine->jsonRpcClient()->sendCommand("Hems.GetWhiteGoodConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getWhiteGoodConfigurationsResponse");
    // ATTENTION: This call should be the last one here since it sets m_fetchingData to false
    //            in it's response handler.
    m_engine->jsonRpcClient()->sendCommand("Hems.GetHeatingRodConfigurations",
                                           QVariantMap(),
                                           this,
                                           "getHeatingElementConfigurationsResponse");
}

void HemsManager::setPvConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("PV"), data);
    emit setPvConfigurationReply(commandId, data.value("hemsError").toString());

}

void HemsManager::setHeatingElementConfigurationResponse(int commandId, const QVariantMap &data)
{
    logSetConfigurationResponse(QStringLiteral("heating element"), data);
    emit setHeatingElementConfigurationReply(commandId, data.value("hemsError").toString());

}

void HemsManager::setChargingConfigurationResponse(int commandId, const QVariantMap &data)
{

    logSetConfigurationResponse(QStringLiteral("charging"), data);
    emit setChargingConfigurationReply(commandId, data.value("hemsError").toString());
}


void HemsManager::setChargingSessionConfigurationResponse(int commandId, const QVariantMap &data)
{

    logSetConfigurationResponse(QStringLiteral("charging session"), data);
    emit setChargingSessionConfigurationReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setConEMSStateResponse(int commandId, const QVariantMap &data)
{

    qCDebug(dcHems()) << "Set CONEMSSTATE response" << data.value("hemsError").toString();
    emit setConEMSStateReply(commandId, data.value("hemsError").toString());
}

void HemsManager::setUserConfigurationResponse(int commandId, const QVariantMap &data)
{

    logSetConfigurationResponse(QStringLiteral("user"), data);
    emit setUserConfigurationReply(commandId, data.value("hemsError").toString());
}

void HemsManager::addOrUpdateHeatingConfiguration(const QVariantMap &configurationMap)
{
    qCDebug(dcHems()) << "add or Update Heatpump Config configurationMap: " << configurationMap;
    QUuid heatPumpUuid = configurationMap.value("heatPumpThingId").toUuid();

    HeatingConfiguration *configuration = m_heatingConfigurations->getHeatingConfiguration(heatPumpUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new HeatingConfiguration(this);
        configuration->setHeatPumpThingId(heatPumpUuid);
    }

    configuration->setHeatMeterThingId(configurationMap.value("heatMeterThingId").toUuid());
    configuration->setFloorHeatingArea(configurationMap.value("floorHeatingArea").toDouble());
    configuration->setMaxThermalEnergy(configurationMap.value("maxThermalEnergy").toDouble());
    configuration->setOperatingMode(operatingModeFromString(configurationMap.value("operatingMode").toString()));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setPriceThreshold(configurationMap.value("priceThreshold").toDouble());
    configuration->setMaxElectricalPower(configurationMap.value("maxElectricalPower").toDouble());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());
    configuration->setPvSurplusThreshold(configurationMap.value("pvSurplusThreshold").toDouble());
    configuration->setDurationMinAfterTurnOn(configurationMap.value("durationMinAfterTurnOn").toInt());
    configuration->setDurationMaxTotal(configurationMap.value("durationMaxTotal").toDouble());
    configuration->setDurationMinDwell(configurationMap.value("durationMinDwell", 600).toUInt());
    configuration->setMeanSgr2(configurationMap.value("meanSgr2", 500.0).toDouble());
    configuration->setMeanSgr3(configurationMap.value("meanSgr3", 1500.0).toDouble());
    configuration->setSgReadyState(configurationMap.value("sgReadyState", 1).toUInt());

    if (newConfiguration) {
        qCDebug(dcHems()) << "Heating configuration added" << configuration->heatPumpThingId();
        m_heatingConfigurations->addConfiguration(configuration);

    } else {
        qCDebug(dcHems()) << "Heating configuration changed" << configuration->heatPumpThingId();

    }
}

void HemsManager::addOrUpdateDynamicElectricPricingConfiguration(const QVariantMap &configurationMap)
{
    qCDebug(dcHems()) << "add or Update Electric Config configurationMap: " << configurationMap;
    QUuid electricUuid = configurationMap.value("electricThingId").toUuid();

    DynamicElectricPricingConfiguration *configuration = m_dynamicElectricPricingConfigurations->getElectricConfiguration(electricUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new DynamicElectricPricingConfiguration(this);
        configuration->setDynamicElectricPricingThingID(electricUuid);
    }

    if (newConfiguration) {
        qCDebug(dcHems()) << "Electric configuration added" << configuration->dynamicElectricPricingThingID();
        m_dynamicElectricPricingConfigurations->addConfiguration(configuration);

    } else {
        qCDebug(dcHems()) << "Electric configuration changed" << configuration->dynamicElectricPricingThingID();

    }
}

void HemsManager::addOrUpdateBatteryConfiguration(const QVariantMap &configurationMap)
{
    qCDebug(dcHems()) << "add or Update Battery Config configurationMap: " << configurationMap;
    QUuid batteryUuid = configurationMap.value("batteryThingId").toUuid();

    BatteryConfiguration *configuration = m_batteryConfigurations->getBatteryConfiguration(batteryUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new BatteryConfiguration(this);
        configuration->setBatteryThingId(batteryUuid);
    }

    configuration->setOperatingMode(operatingModeFromString(configurationMap.value("operatingMode").toString()));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setAvoidZeroFeedInEnabled(configurationMap.value("avoidZeroFeedInEnabled").toBool());
    configuration->setAvoidZeroFeedInActive(configurationMap.value("avoidZeroFeedInActive").toBool());
    configuration->setPriceThreshold(configurationMap.value("priceThreshold").toDouble());
    configuration->setDischargePriceThreshold(configurationMap.value("dischargePriceThreshold").toDouble());
    configuration->setRelativePriceEnabled(configurationMap.value("relativePriceEnabled").toBool());
    configuration->setChargeOnce(configurationMap.value("chargeOnce").toBool());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());
    configuration->setBlockBatteryOnGridConsumption(configurationMap.value("blockBatteryOnGridConsumption").toInt());
    configuration->setMaxElectricalPower(configurationMap.value("maxElectricalPower").toDouble());

    QList<int> targetSocPvSurplus;
    foreach (const QVariant &v, configurationMap.value("targetSocPvSurplus").toList()) {
        targetSocPvSurplus.append(v.toInt());
    }
    configuration->setTargetSocPvSurplus(targetSocPvSurplus);

    configuration->setMaxSoC(configurationMap.value("maxSoC", 95).toInt());
    configuration->setMinSoC(configurationMap.value("minSoC", 5).toInt());
    configuration->setTaperSoC(configurationMap.value("taperSoC", 5).toInt());
    configuration->setFullymanagableBattery(configurationMap.value("fullymanagableBattery", false).toBool());
    configuration->setBatteryPowerMargin(configurationMap.value("batteryPowerMargin", 100.0).toDouble());
    configuration->setBatteryPowerRateLimit(configurationMap.value("batteryPowerRateLimit", 50.0).toDouble());

    if (newConfiguration) {
        qCDebug(dcHems()) << "Battery configuration added" << configuration->batteryThingId();
        m_batteryConfigurations->addConfiguration(configuration);

    } else {
        qCDebug(dcHems()) << "Battery configuration changed" << configuration->batteryThingId();
        emit batteryConfigurationChanged(configuration);
    }
}

void HemsManager::updateEmsConfiguration(const QVariantMap &configurationMap)
{
    auto uuidListFromVariant = [](const QVariant &v) {
        QList<QUuid> result;
        foreach (const QVariant &entry, v.toList())
            result.append(QUuid(entry.toString()));
        return result;
    };

    auto pvEntriesFromVariant = [](const QVariant &v) {
        PvSurplusEntries result;
        foreach (const QVariant &item, v.toList()) {
            QVariantMap map = item.toMap();
            result.append(PvSurplusEntry(QUuid(map.value("thingId").toString()), map.value("locked").toBool()));
        }
        return result;
    };

    m_emsConfiguration->setPvSurplusPriolist(pvEntriesFromVariant(configurationMap.value("pvSurplusPriolist")));
    m_emsConfiguration->setDefaultPvSurplusPriolist(pvEntriesFromVariant(configurationMap.value("defaultPvSurplusPriolist")));
    m_emsConfiguration->setLimitPriolist(uuidListFromVariant(configurationMap.value("limitPriolist")));
    m_emsConfiguration->setDefaultLimitPriolist(uuidListFromVariant(configurationMap.value("defaultLimitPriolist")));
}

void HemsManager::addOrUpdateChargingConfiguration(const QVariantMap &configurationMap)
{
    QUuid evChargerUuid = configurationMap.value("evChargerThingId").toUuid();
    ChargingConfiguration *configuration = m_chargingConfigurations->getChargingConfiguration(evChargerUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new ChargingConfiguration(this);
        configuration->setEvChargerThingId(evChargerUuid);
    }

    configuration->setOperatingMode(operatingModeFromString(configurationMap.value("operatingMode").toString()));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setInsufficientPowerBehavior(insufficientPowerBehaviorFromString(configurationMap.value("insufficientPowerBehavior").toString()));
    configuration->setCarThingId(configurationMap.value("carThingId").toUuid());
    configuration->setEndTime(configurationMap.value("endTime").toString());
    configuration->setTargetPercentage(configurationMap.value("targetPercentage").toUInt());
    configuration->setUniqueIdentifier(configurationMap.value("uniqueIdentifier").toUuid());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());
    configuration->setPriceThreshold(configurationMap.value("priceThreshold").toDouble());
    configuration->setTimeSchedule(configurationMap.value("timeSchedule").toString());
    configuration->setDesiredPhaseCount(configurationMap.value("desiredPhaseCount").toUInt());
    configuration->setDurationMinAfterTurnOn(configurationMap.value("durationMinAfterTurnOn").toUInt());
    configuration->setSwitchDelayPhase(configurationMap.value("switchDelayPhase").toUInt());

    if (newConfiguration) {
        qCDebug(dcHems()) << "Charging configuration added" << configuration->evChargerThingId();
        m_chargingConfigurations->addConfiguration(configuration);
    } else {
        qCDebug(dcHems()) << "Charging configuration changed" << configuration->evChargerThingId();
        emit chargingConfigurationChanged(configuration);
    }
}

void HemsManager::addOrUpdateChargingSessionConfiguration(const QVariantMap &configurationMap)
{
    QUuid chargingSessionUuid = configurationMap.value("evChargerThingId").toUuid();
    ChargingSessionConfiguration *configuration = m_chargingSessionConfigurations->getChargingSessionConfiguration(chargingSessionUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new ChargingSessionConfiguration(this);
        configuration->setEvChargerThingId(chargingSessionUuid);
    }

    configuration->setCarThingId(configurationMap.value("carThingId").toUuid());
    configuration->setStartedAt(configurationMap.value("startedAt").toTime());
    configuration->setFinishedAt(configurationMap.value("finishedAt").toString());
    configuration->setInitialBatteryEnergy(configurationMap.value("initialBatteryEnergy").toFloat());
    configuration->setDuration(configurationMap.value("duration").toInt());
    configuration->setEnergyCharged(configurationMap.value("energyCharged").toFloat());
    configuration->setEnergyBattery(configurationMap.value("energyBattery").toFloat());
    configuration->setBatteryLevel(configurationMap.value("batteryLevel").toInt());
    configuration->setSessionId(configurationMap.value("sessionId").toUuid());
    configuration->setState(configurationMap.value("state").toInt());
    configuration->setTimestamp(configurationMap.value("timestamp").toInt());


    if (newConfiguration) {
        qCDebug(dcHems()) << "ChargingSession configuration added" << configuration->evChargerThingId();
        m_chargingSessionConfigurations->addConfiguration(configuration);
    } else {
        qCDebug(dcHems()) << "ChargingSession configuration changed" << configuration->evChargerThingId();
        emit chargingSessionConfigurationChanged(configuration);


    }
}

void HemsManager::addOrUpdatePvConfiguration(const QVariantMap &configurationMap)
{

    QUuid pvUuid = configurationMap.value("pvThingId").toUuid();
    PvConfiguration *configuration = m_pvConfigurations->getPvConfiguration(pvUuid);
    bool newConfiguration = false;
    if(!configuration){
        newConfiguration = true;
        configuration = new PvConfiguration(this);
        configuration->setPvThingId(pvUuid);
    }

    configuration->setLongitude(configurationMap.value("longitude").toDouble());
    configuration->setLatitude(configurationMap.value("latitude").toDouble());
    configuration->setRoofPitch(configurationMap.value("roofPitch").toInt());
    configuration->setAlignment(configurationMap.value("alignment").toInt());
    configuration->setWPeak(configurationMap.value("wPeak").toDouble());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());

     if (newConfiguration){
         qCDebug(dcHems()) << "Pv configuration added" << configuration->pvThingId();
         m_pvConfigurations->addConfiguration(configuration);

     }else{
        qCDebug(dcHems()) << "Pv configuration changed" << configuration->pvThingId();
        emit pvConfigurationChanged(configuration);

     }
}

void HemsManager::addOrUpdateHeatingElementConfiguration(const QVariantMap &configurationMap)
{

    QUuid heatingElementUuid = configurationMap.value("heatingRodThingId").toUuid();
    HeatingElementConfiguration *configuration = m_heatingElementConfigurations->getHeatingElementConfiguration(heatingElementUuid);
    bool newConfiguration = false;
    if(!configuration){
        newConfiguration = true;
        configuration = new HeatingElementConfiguration(this);


        configuration->setHeatingRodThingId(heatingElementUuid);
    }

    configuration->setMaxElectricalPower(configurationMap.value("maxElectricalPower").toDouble());
    configuration->setOperatingMode(operatingModeFromString(configurationMap.value("operatingMode").toString()));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());

     if (newConfiguration){
         qCDebug(dcHems()) << "HeatingElement configuration added" << configuration->heatingRodThingId();
         m_heatingElementConfigurations->addConfiguration(configuration);

     }else{
        qCDebug(dcHems()) << "Heating Element configuration changed" << configuration->heatingRodThingId();
        emit heatingElementConfigurationChanged(configuration);

     }
}

void HemsManager::addOrUpdateSwitchConfiguration(const QVariantMap &configurationMap)
{
    QUuid switchUuid = configurationMap.value("switchThingId").toUuid();
    SwitchConfiguration *configuration = m_switchConfigurations->getSwitchConfiguration(switchUuid);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new SwitchConfiguration(this);
        configuration->setSwitchThingId(switchUuid);
    }

    const QString operatingMode = configurationMap.value("operatingMode").toString();
    configuration->setOperatingMode(operatingModeFromString(operatingMode));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setManualEnabled(configurationMap.value("manualEnabled").toBool());

    configuration->setMaxElectricalPower(configurationMap.value("maxElectricalPower").toDouble());
    configuration->setPvSurplusThreshold(configurationMap.value("pvSurplusThreshold").toDouble());
    configuration->setDurationMinAfterTurnOn(configurationMap.value("durationMinAfterTurnOn").toDouble());
    configuration->setDurationMaxTotal(configurationMap.value("durationMaxTotal").toDouble());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());

    if (newConfiguration) {
        qCDebug(dcHems()) << "Switch configuration added" << switchUuid;
        m_switchConfigurations->addConfiguration(configuration);
    } else {
        qCDebug(dcHems()) << "Switch configuration changed" << switchUuid;
        emit switchConfigurationChanged(configuration);
    }
}

void HemsManager::addOrUpdateWhiteGoodConfiguration(const QVariantMap &configurationMap)
{
    qCDebug(dcHems()) << "add or Update white good Config configurationMap: " << configurationMap;
    QUuid whiteGoodThingId = configurationMap.value("whiteGoodThingId").toUuid();

    WhiteGoodConfiguration *configuration = m_whiteGoodConfigurations->getWhiteGoodConfiguration(whiteGoodThingId);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new WhiteGoodConfiguration(this);
        configuration->setWhiteGoodThingId(whiteGoodThingId);
    }

    configuration->setOperatingMode(operatingModeFromString(configurationMap.value("operatingMode").toString()));
    configuration->setOptimizationStrategies(configurationMap.value("optimizationStrategies").toInt());
    configuration->setControllableLocalSystem(configurationMap.value("controllableLocalSystem").toBool());
    configuration->setPriceThreshold(configurationMap.value("priceThreshold").toDouble());
    const QVariant discharge = configurationMap.value("dischargePriceThreshold");
    configuration->setDischargePriceThreshold(discharge.isNull() ? QVariant() : QVariant(discharge.toDouble()));
    configuration->setTimeSchedule(configurationMap.value("timeSchedule").toString());

    if (newConfiguration) {
        qCDebug(dcHems()) << "White good configuration added" << configuration->whiteGoodThingId();
        m_whiteGoodConfigurations->addConfiguration(configuration);
    } else {
        qCDebug(dcHems()) << "White good configuration changed" << configuration->whiteGoodThingId();
    }
}

void HemsManager::addOrUpdateConEMSState(const QVariantMap &ConEMSStateMap){

    qCDebug(dcHems()) << ConEMSStateMap.value("currentState").toMap();
    qCDebug(dcHems()) << ConEMSStateMap.value("timestamp");

    QJsonDocument jsonResponse = QJsonDocument::fromVariant(ConEMSStateMap.value("currentState").toMap());

    if(m_conEMSState->timestamp() != ConEMSStateMap.value("timestamp").toLongLong())
    {

        m_conEMSState->setTimestamp(ConEMSStateMap.value("timestamp").toLongLong());
        // Also check if the state iteself has changed
        if(m_conEMSState->currentState() != ConEMSStateMap.value("currentState"))
        {
            m_conEMSState->setCurrentState(jsonResponse.object());
            emit conEMSOperatingStateChanged(m_conEMSState);
        }

        qCDebug(dcHems()) << "ConEMS state changed (" << m_conEMSState->timestamp() << ")";
        emit conEMSStateChanged(m_conEMSState);
    }

}

void HemsManager::addOrUpdateUserConfiguration(const QVariantMap &configurationMap)
{
    QUuid userConfigId = configurationMap.value("userConfigID").toUuid();
    qCDebug(dcHems()) << "addOrUpdateUserConfig" << configurationMap;
    UserConfiguration *configuration = m_userConfigurations->getUserConfiguration(userConfigId);
    bool newConfiguration = false;
    if (!configuration) {
        newConfiguration = true;
        configuration = new UserConfiguration(this);
        // I think I dont need that since the UUid is set default and should not be changed
        //configuration->set(evChargerUuid);
    }
    configuration->setDefaultChargingMode(configurationMap.value("defaultChargingMode").toInt());

    configuration->setInstallerName(configurationMap.value("installerName").toString());
    configuration->setInstallerEmail(configurationMap.value("installerEmail").toString());
    configuration->setInstallerPhoneNr(configurationMap.value("installerPhoneNr").toString());
    configuration->setInstallerWorkplace(configurationMap.value("installerWorkplace").toString());


    if (newConfiguration) {
        qCDebug(dcHems()) << "User configuration added" << configuration->userConfigID();
        m_userConfigurations->addConfiguration(configuration);
    } else {
        qCDebug(dcHems()) << "User configuration changed" << configuration->userConfigID();
        emit userConfigurationChanged(configuration);
    }
}

void HemsManager::updateAvailableUsecases(const QStringList &useCasesList)
{
    HemsUseCases availableUseCases;
    QMetaEnum metaFlag = QMetaEnum::fromType<HemsManager::HemsUseCase>();
    foreach (const QString &flagValueString, useCasesList) {
        HemsUseCase usecase = static_cast<HemsManager::HemsUseCase>(metaFlag.keyToValue(flagValueString.toUtf8()));
        availableUseCases = availableUseCases.setFlag(usecase);
    }

    if (m_availableUseCases != availableUseCases) {
        m_availableUseCases = availableUseCases;
        emit availableUseCasesChanged(m_availableUseCases);
    }
}

void HemsManager::onThingManagerFetchingDataChanged()
{
    if (!m_engine || m_engine->thingManager()->fetchingData()) {
        return;
    }
    // ThingManager finished loading GetThingClasses/GetThings — now safe to send
    // Hems.Get* commands without delaying the "Lade Daten" loading screen.
    initJsonRpcCommunication();
}
