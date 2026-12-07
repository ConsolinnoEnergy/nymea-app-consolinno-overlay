#ifndef HEMSMANAGER_H
#define HEMSMANAGER_H

#include <QObject>


#include "engine.h"
#include "Configurations/heatingconfigurations.h"
#include "Configurations/chargingconfigurations.h"
#include "Configurations/chargingsessionconfigurations.h"
#include "Configurations/pvconfigurations.h"
#include "Configurations/userconfigurations.h"
#include "Configurations/conemsstate.h"
#include "Configurations/heatingelementconfigurations.h"
#include "Configurations/dynamicelectricpricingconfigurations.h"
#include "Configurations/batteryconfigurations.h"
#include "Configurations/conemsstate.h"
#include "Configurations/emsconfiguration.h"
#include "Configurations/switchconfigurations.h"
#include "Configurations/cloudconfiguration.h"
#include "Configurations/devconfigpvsurplus.h"
#include "Configurations/whitegoodconfigurations.h"



class HemsManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Engine *engine READ engine WRITE setEngine NOTIFY engineChanged)
    Q_PROPERTY(bool fetchingData READ fetchingData NOTIFY fetchingDataChanged)

    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantMap featureStatus READ featureStatus NOTIFY featureStatusChanged)
    Q_PROPERTY(bool proFeaturesAvailable READ proFeaturesAvailable NOTIFY proFeaturesAvailableChanged)
    Q_PROPERTY(QList<QUuid> proRestrictedThingClassIds READ proRestrictedThingClassIds NOTIFY proRestrictedThingClassIdsChanged)
    Q_PROPERTY(HemsUseCases availableUseCases READ availableUseCases NOTIFY availableUseCasesChanged)
    Q_PROPERTY(uint housholdPhaseLimit READ housholdPhaseLimit NOTIFY housholdPhaseLimitChanged)
    Q_PROPERTY(bool remoteConnectionEnabled READ remoteConnectionEnabled NOTIFY remoteConnectionEnabledChanged)
    Q_PROPERTY(bool remoteConnectionEndpointsAvailable READ remoteConnectionEndpointsAvailable NOTIFY remoteConnectionEndpointsAvailableChanged)
    Q_PROPERTY(HeatingConfigurations *heatingConfigurations READ heatingConfigurations CONSTANT)
    Q_PROPERTY(DynamicElectricPricingConfigurations *dynamicElectricPricingConfigurations READ dynamicElectricPricingConfigurations CONSTANT)
    Q_PROPERTY(BatteryConfigurations *batteryConfigurations READ batteryConfigurations CONSTANT)
    Q_PROPERTY(ChargingConfigurations *chargingConfigurations READ chargingConfigurations CONSTANT)
    Q_PROPERTY(PvConfigurations *pvConfigurations READ pvConfigurations CONSTANT)
    Q_PROPERTY(ChargingSessionConfigurations *chargingSessionConfigurations READ chargingSessionConfigurations CONSTANT)
    Q_PROPERTY(ConEMSState *conEMSState READ conEMSState CONSTANT)
    Q_PROPERTY(UserConfigurations *userConfigurations READ userConfigurations CONSTANT)
    Q_PROPERTY(HeatingElementConfigurations *heatingElementConfigurations READ heatingElementConfigurations CONSTANT)
    Q_PROPERTY(EmsConfiguration *emsConfiguration READ emsConfiguration CONSTANT)
    Q_PROPERTY(SwitchConfigurations *switchConfigurations READ switchConfigurations CONSTANT)
    Q_PROPERTY(CloudConfiguration *cloudConfiguration READ cloudConfiguration CONSTANT)
    Q_PROPERTY(bool cloudConfigurationSupported READ cloudConfigurationSupported NOTIFY cloudConfigurationSupportedChanged)
    Q_PROPERTY(DevConfigPvSurplus *devConfigPvSurplus READ devConfigPvSurplus CONSTANT)
    Q_PROPERTY(WhiteGoodConfigurations *whiteGoodConfigurations READ whiteGoodConfigurations CONSTANT)

public:
    enum HemsUseCase {
        HemsUseCaseNone = 0x00,
        HemsUseCaseBlackoutProtection = 0x01,
        HemsUseCaseHeating = 0x02,
        HemsUseCaseCharging = 0x04,
        HemsUseCasePv = 0x08,
        HemsUseCaseBattery = 0x10,
        HemsUseCaseDynamicEPricing = 0x40,
        HemsUseCaseHeatingRod = 0x20,
        HemsUseCaseAll = 0xff,
        HemsUseCaseAvoidZeroCompensation = 0x100,
        HemsUseCaseWashingMachine = 0x80,
        HemsUseCaseSwitch = 0x200,
    };

    Q_ENUM(HemsUseCase)
    Q_DECLARE_FLAGS(HemsUseCases, HemsUseCase)
    Q_FLAG(HemsUseCases)

    explicit HemsManager(QObject *parent = nullptr);
    ~HemsManager();

    Engine *engine() const;
    void setEngine(Engine *engine);

    bool available() const;
    bool fetchingData() const;
    QVariantMap featureStatus() const;
    bool proFeaturesAvailable() const;
    QList<QUuid> proRestrictedThingClassIds() const;
    Q_INVOKABLE bool canSetUpThingClass(ThingClass *thingClass) const;

    HemsUseCases availableUseCases() const;

    uint housholdPhaseLimit() const;
    Q_INVOKABLE int setHousholdPhaseLimit(uint housholdPhaseLimit);

    bool remoteConnectionEnabled() const;
    Q_INVOKABLE int setRemoteConnectionEnabled(bool enabled);

    // True if the core system's energy plugin provides the
    // Hems.Get/SetRemoteConnectionEnabled endpoints (and the
    // Hems.RemoteConnectionEnabledChanged notification). Determined at
    // runtime: an old plugin answers Hems.GetRemoteConnectionEnabled with an
    // error, which the JsonRpcClient forwards as an empty response. If false,
    // the app falls back to the legacy variant (editing the tunnel proxy
    // configuration directly from the app).
    bool remoteConnectionEndpointsAvailable() const;

    HeatingConfigurations *heatingConfigurations() const;
    ChargingConfigurations *chargingConfigurations() const;
    PvConfigurations *pvConfigurations() const;
    ChargingSessionConfigurations *chargingSessionConfigurations() const;
    ConEMSState *conEMSState() const;
    UserConfigurations *userConfigurations() const;
    HeatingElementConfigurations *heatingElementConfigurations() const;
    DynamicElectricPricingConfigurations *dynamicElectricPricingConfigurations() const;
    BatteryConfigurations *batteryConfigurations() const;
    EmsConfiguration *emsConfiguration() const;
    SwitchConfigurations *switchConfigurations() const;
    CloudConfiguration *cloudConfiguration() const;
    bool cloudConfigurationSupported() const;
    DevConfigPvSurplus *devConfigPvSurplus() const;
    WhiteGoodConfigurations *whiteGoodConfigurations() const;

    // write and read
    Q_INVOKABLE int setPvConfiguration(const QUuid &pvThingId, const QVariantMap &data);
    Q_INVOKABLE int setHeatingConfiguration(const QUuid &heatPumpThingId, const QVariantMap &data);
    Q_INVOKABLE int setChargingConfiguration(const QUuid &evChargerThingId, const QVariantMap &data );
    Q_INVOKABLE int setUserConfiguration(const QVariantMap &data);
    Q_INVOKABLE int setHeatingElementConfiguration(const QUuid &heatingRodThingId, const QVariantMap &data);
    Q_INVOKABLE int setDynamicElectricPricingConfiguration(const QUuid &electricThingId, const QVariantMap &data);

    Q_INVOKABLE int setBatteryConfiguration(const QUuid &batteryThingId, const QVariantMap &data);
    Q_INVOKABLE int setSwitchConfiguration(const QUuid &switchThingId, const QVariantMap &data);
    Q_INVOKABLE int setCloudConfiguration(const QVariantMap &data);
    Q_INVOKABLE int setDevConfigPvSurplus(const QVariantMap &data);
    Q_INVOKABLE int setWhiteGoodConfiguration(const QUuid &whiteGoodThingId, const QVariantMap &data);

    // read only
    Q_INVOKABLE int setChargingSessionConfiguration(const QUuid carThingId, const QUuid evChargerThingid, const QString started_at, const QString finished_at, const float initial_battery_energy, const int duration, const float energy_charged, const float energy_battery, const int battery_level, const QUuid sessionId, const int state, const int timestamp);
    Q_INVOKABLE int setConEMSState(int currentState, int operationMode, int timestamp);

    // System operations
    Q_INVOKABLE int factoryReset();

    Q_INVOKABLE int setPVSurplusPriolist(const QVariantList &pvSurplusPriolist);
    Q_INVOKABLE int getConEMSDeviceSchedules();
signals:

    void engineChanged();
    void availableChanged();
    void fetchingDataChanged();
    void featureStatusChanged();
    void proFeaturesAvailableChanged();
    void proRestrictedThingClassIdsChanged();

    void availableUseCasesChanged(HemsUseCases availableUseCases);
    void housholdPhaseLimitChanged(uint housholdPhaseLimit);
    void remoteConnectionEnabledChanged(bool remoteConnectionEnabled);
    void remoteConnectionEndpointsAvailableChanged(bool remoteConnectionEndpointsAvailable);

    void chargingSessionConfigurationChanged(ChargingSessionConfiguration *configuration);
    void chargingConfigurationChanged(ChargingConfiguration *configuration);
    void conEMSStateChanged(ConEMSState *state);
    void conEMSOperatingStateChanged(ConEMSState *state);
    void pvConfigurationChanged(PvConfiguration *configuration);
    void userConfigurationChanged(UserConfiguration *configuration);
    void heatingElementConfigurationChanged(HeatingElementConfiguration *configuration);
    void dynamicElectricPricingConfigurationChanged(DynamicElectricPricingConfiguration *configuration);
    void batteryConfigurationChanged(BatteryConfiguration *configuration);
    void switchConfigurationChanged(SwitchConfiguration *configuration);
    void whiteGoodConfigurationChanged(WhiteGoodConfiguration *configuration);

    void setHousholdPhaseLimitReply(int commandId, const QString &error);
    void setRemoteConnectionEnabledReply(int commandId, const QString &error);

    void setPvConfigurationReply(int commandId, const QString &error);
    void setHeatingConfigurationReply(int commandId, const QString &error);
    void setChargingConfigurationReply(int commandId, const QString &error);
    void setChargingSessionConfigurationReply(int commandId, const QString &error);
    void setConEMSStateReply(int commandId, const QString &error);
    void setUserConfigurationReply(int commandId, const QString &error);
    void setHeatingElementConfigurationReply(int commandId, const QString &error);
    void setDynamicElectricPricingConfigurationReply(int commandId, const QString &error);
    void setBatteryConfigurationReply(int commandId, const QString &error);
    void setSwitchConfigurationReply(int commandId, const QString &error);
    void setCloudConfigurationReply(int commandId, const QString &error);
    void setDevConfigPvSurplusReply(int commandId, const QString &error);
    void setWhiteGoodConfigurationReply(int commandId, const QString &error);

    void factoryResetReply(int commandId, const QString &error);

    void cloudConfigurationSupportedChanged(bool supported);

    void setPVSurplusPriolistReply(int commandId, const QString &error);
    void conEMSDeviceSchedulesReceived(const QVariantList &deviceSchedules, bool success);

private slots:
    Q_INVOKABLE void notificationReceived(const QVariantMap &data);

    Q_INVOKABLE void getAvailableUseCasesResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getHousholdPhaseLimitResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getRemoteConnectionEnabledResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getFeatureStatusResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getFeatureStatusIntrospectionResponse(int commandId, const QVariantMap &data);

    Q_INVOKABLE void getHeatingConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getChargingConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getChargingSessionConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getPvConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getConEMSStateResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getUserConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getHeatingElementConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getDynamicElectricPricingConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getBatteryConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getEmsConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getSwitchConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getCloudConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getDevConfigPvSurplusResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getWhiteGoodConfigurationsResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void getConEMSDeviceSchedulesResponse(int commandId, const QVariantMap &data);

    Q_INVOKABLE void setHousholdPhaseLimitResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setRemoteConnectionEnabledResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setPvConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setHeatingConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setChargingConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setChargingSessionConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setConEMSStateResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setUserConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setHeatingElementConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setDynamicElectricPricingConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setBatteryConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setEmsConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setSwitchConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setCloudConfigurationResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setDevConfigPvSurplusResponse(int commandId, const QVariantMap &data);
    Q_INVOKABLE void setWhiteGoodConfigurationResponse(int commandId, const QVariantMap &data);

    Q_INVOKABLE void factoryResetResponse(int commandId, const QVariantMap &data);


private:
    QPointer<Engine> m_engine = nullptr;
    bool m_fetchingData = false;
    bool m_available = false;
    QVariantMap m_featureStatus;
    bool m_proFeaturesAvailable = false;
    int m_featureStatusRequest = -1;
    int m_featureStatusIntrospectionRequest = -1;

    HemsUseCases m_availableUseCases;
    uint m_housholdPhaseLimit = 25;
    bool m_remoteConnectionEnabled = true;
    bool m_remoteConnectionEndpointsAvailable = true;

    HeatingConfigurations *m_heatingConfigurations = nullptr;
    ChargingConfigurations *m_chargingConfigurations = nullptr;
    ChargingSessionConfigurations *m_chargingSessionConfigurations = nullptr;
    PvConfigurations *m_pvConfigurations = nullptr;
    ConEMSState *m_conEMSState = nullptr;
    UserConfigurations *m_userConfigurations = nullptr;
    HeatingElementConfigurations *m_heatingElementConfigurations = nullptr;
    DynamicElectricPricingConfigurations *m_dynamicElectricPricingConfigurations = nullptr;
    BatteryConfigurations *m_batteryConfigurations = nullptr;
    EmsConfiguration *m_emsConfiguration = nullptr;
    SwitchConfigurations *m_switchConfigurations = nullptr;
    CloudConfiguration *m_cloudConfiguration = nullptr;
    bool m_cloudConfigurationSupported = false;
    DevConfigPvSurplus *m_devConfigPvSurplus = nullptr;
    WhiteGoodConfigurations *m_whiteGoodConfigurations = nullptr;

    void initJsonRpcCommunication();
    void onThingManagerFetchingDataChanged();
    void resetFeatureStatus();
    void updateFeatureStatus(const QVariantMap &data);
    void setProFeaturesAvailable(bool available);

    void addOrUpdateHeatingConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateChargingConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateChargingSessionConfiguration(const QVariantMap &configurationMap);
    void addOrUpdatePvConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateConEMSState(const QVariantMap &configurationMap);
    void addOrUpdateUserConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateHeatingElementConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateDynamicElectricPricingConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateBatteryConfiguration(const QVariantMap &configurationMap);
    void updateEmsConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateSwitchConfiguration(const QVariantMap &configurationMap);
    void addOrUpdateWhiteGoodConfiguration(const QVariantMap &configurationMap);

    void updateAvailableUsecases(const QStringList &useCasesList);
    HemsManager::HemsUseCases unpackUseCases(const QStringList &useCasesList);
};

Q_DECLARE_OPERATORS_FOR_FLAGS(HemsManager::HemsUseCases)

#endif // HEMSMANAGER_H
