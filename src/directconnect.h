// Copyright (C) 2026 Consolinno Energy GmbH
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef DIRECTCONNECT_H
#define DIRECTCONNECT_H

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QUrl>

class QJSEngine;
class QQmlEngine;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class JsonRpcClient;

struct DirectConnectEndpoint {
    QString key;
    QString managementBaseUrl;
};

/**
 * Handles the `<scheme>://connect?env=<test|qa|prod>&code=<code>` deep link of
 * a support session (see SupportSession in nymea-app). The scheme comes from
 * NYMEA_DEEP_LINK_SCHEME.
 *
 * The deep link only carries an environment key and a single-use handoff code.
 * The code is redeemed at the environment's device management endpoint, which
 * returns the tunnel connection data and a freshly created nymea session token.
 *
 * The session token never leaves this class: it is only handed to the
 * `JsonRpcClient` through `applyToken()`, never exposed as a QML property and
 * never written to disk. Neither the code nor the token are ever logged.
 */
class DirectConnect : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString errorReason READ errorReason NOTIFY stateChanged)
    Q_PROPERTY(QString environment READ environment CONSTANT)

public:
    enum State {
        StateIdle,
        StateRedeeming,
        StateConnecting,
        StateConnected,
        StateFailed
    };
    Q_ENUM(State)

    explicit DirectConnect(QObject *parent = nullptr);
    ~DirectConnect() override;

    static DirectConnect *instance();
    static QObject *qmlSingleton(QQmlEngine *engine, QJSEngine *scriptEngine);

    State state() const;
    QString errorReason() const;
    QString environment() const;

    // Redeems the handoff code of the support session deep link.
    Q_INVOKABLE void start();

    // Applies the redeemed session token to the given client. The token is
    // consumed here and never exposed to QML.
    Q_INVOKABLE bool applyToken(JsonRpcClient *client);

    // tunnels:// url including the server uuid query parameter.
    Q_INVOKABLE QUrl tunnelUrl() const;

    // Progress reported by the QML hook while connecting to the device.
    Q_INVOKABLE void setConnected();
    Q_INVOKABLE void fail(const QString &reason, const QString &details = QString());

    // Validates a deep link. Returns the error reason or an empty string.
    static QString parseUrl(const QUrl &url, const QString &scheme, QString *environment, QString *code);

signals:
    void stateChanged();

private:
    static const DirectConnectEndpoint *endpointForKey(const QString &key);

    void setState(State state);
    void onRedeemFinished(QNetworkReply *reply);
    void logSessionEnd() const;

    QNetworkAccessManager *m_network = nullptr;
    QTimer *m_timeout = nullptr;
    QPointer<QNetworkReply> m_reply;
    QElapsedTimer m_elapsed;

    State m_state = StateIdle;
    QString m_errorReason;

    QString m_environment;
    QString m_code;
    QByteArray m_token;
    QString m_serverUuid;
    QUrl m_tunnelUrl;
};

#endif // DIRECTCONNECT_H
