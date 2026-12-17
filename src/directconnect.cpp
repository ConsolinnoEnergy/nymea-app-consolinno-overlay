// Copyright (C) 2026 Consolinno Energy GmbH
// SPDX-License-Identifier: GPL-3.0-or-later

#include "directconnect.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QSslError>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>

#include "config.h"
#include "jsonrpc/jsonrpcclient.h"
#include "logging.h"
#include "supportsession.h"

NYMEA_LOGGING_CATEGORY(dcDirectConnect, "DirectConnect")

namespace {

// The device management endpoints are compiled in on purpose: the deep link
// only carries an environment key, never a URL.
const QList<DirectConnectEndpoint> &compiledEndpoints()
{
    static const QList<DirectConnectEndpoint> endpoints = {
        { QStringLiteral("test"), QStringLiteral("https://service-ui-api.services-test.consolinno-it.de") },
        { QStringLiteral("qa"), QStringLiteral("https://service-ui-api.services-qa.consolinno.de") },
        { QStringLiteral("prod"), QStringLiteral("https://service-ui-api.services.consolinno.de") },
    };
    return endpoints;
}

// Tunnel proxies are shared between environments: a device registered in the
// test inventory may be attached to the production proxy and vice versa. All
// three endpoints are publicly CA-signed and are the only hosts the app will
// connect to for a direct connect session.
bool isKnownTunnelEndpoint(const QString &host, int port)
{
    static const QSet<QString> hosts = {
        QStringLiteral("hems-remoteproxy.services.consolinno.de"),
        QStringLiteral("hems-remoteproxy.services-qa.consolinno.de"),
        QStringLiteral("hems-remoteproxy.services-test.consolinno-it.de"),
    };
    return port == 2213 && hosts.contains(host.toLower());
}

constexpr int kRedeemTimeoutMs = 8000;
constexpr qint64 kMaxResponseBytes = 4096;

} // namespace

DirectConnect::DirectConnect(QObject *parent)
    : QObject(parent)
{
    m_network = new QNetworkAccessManager(this);
    m_elapsed.start();

    if (!SupportSession::isActive()) {
        return;
    }

    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &DirectConnect::logSessionEnd);

    QString code;
    const QString error = parseUrl(QUrl(SupportSession::deepLink()), QStringLiteral(DEEP_LINK_SCHEME), &m_environment, &code);
    if (!error.isEmpty()) {
        fail(QStringLiteral("invalid-link"), error);
        return;
    }
    m_code = code;
    qCInfo(dcDirectConnect()) << "Accepted direct connect request for environment" << m_environment;
}

DirectConnect::~DirectConnect() = default;

DirectConnect *DirectConnect::instance()
{
    static DirectConnect *instance = nullptr;
    if (!instance) {
        instance = new DirectConnect(QCoreApplication::instance());
    }
    return instance;
}

QObject *DirectConnect::qmlSingleton(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return instance();
}

DirectConnect::State DirectConnect::state() const
{
    return m_state;
}

QString DirectConnect::errorReason() const
{
    return m_errorReason;
}

QString DirectConnect::environment() const
{
    return m_environment;
}

QString DirectConnect::parseUrl(const QUrl &url, const QString &scheme, QString *environment, QString *code)
{
    // QUrl lower cases the scheme and host
    if (!url.isValid() || scheme.isEmpty() || url.scheme() != scheme.toLower()) {
        return QStringLiteral("invalid URL or scheme");
    }
    if (url.host() != QStringLiteral("connect") || !(url.path().isEmpty() || url.path() == QStringLiteral("/"))
            || url.hasFragment() || !url.userInfo().isEmpty() || url.port() != -1) {
        return QStringLiteral("unexpected action or URL components");
    }

    const QUrlQuery query(url);
    const QStringList envValues = query.allQueryItemValues(QStringLiteral("env"), QUrl::FullyDecoded);
    const QStringList codeValues = query.allQueryItemValues(QStringLiteral("code"), QUrl::FullyDecoded);
    if (envValues.count() != 1 || codeValues.count() != 1) {
        return QStringLiteral("env and code must be given exactly once");
    }

    if (!endpointForKey(envValues.first())) {
        return QStringLiteral("unknown environment");
    }

    static const QRegularExpression codePattern(QStringLiteral("^[A-Za-z0-9_-]{16,512}$"));
    if (!codePattern.match(codeValues.first()).hasMatch()) {
        return QStringLiteral("malformed handoff code");
    }

    *environment = envValues.first();
    *code = codeValues.first();
    return QString();
}

void DirectConnect::start()
{
    if (m_state != StateIdle || m_code.isEmpty()) {
        return;
    }

    const DirectConnectEndpoint *endpoint = endpointForKey(m_environment);
    const QUrl url(endpoint->managementBaseUrl + QStringLiteral("/session/handoff/redeem"));

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_code.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    // HTTP/1.1 only: the HTTP/2 stack is unnecessary for a single request and
    // has shown stalls with the platform TLS backend.
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);

    // The code is single use: it is sent exactly once and dropped right away.
    m_code.fill(QChar(0));
    m_code.clear();

    qCInfo(dcDirectConnect()) << "Redeeming handoff code at" << url.host();
    setState(StateRedeeming);
    m_reply = m_network->post(request, QByteArray());

    // Strict TLS: never ignore certificate errors on this path.
    connect(m_reply, &QNetworkReply::sslErrors, this, [](const QList<QSslError> &errors) {
        qCWarning(dcDirectConnect()) << "TLS error while redeeming handoff code:" << errors;
    });

    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(kRedeemTimeoutMs);
    connect(m_timeout, &QTimer::timeout, this, [this]() {
        if (m_reply && m_reply->isRunning()) {
            m_reply->setProperty("timedOut", true);
            m_reply->abort();
        }
    });
    m_timeout->start();

    const qint64 startedAt = m_elapsed.elapsed();
    connect(m_reply, &QNetworkReply::finished, this, [this, startedAt]() {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        m_timeout->stop();
        m_timeout->deleteLater();
        m_timeout = nullptr;
        qCInfo(dcDirectConnect()) << "Redeem request finished after" << (m_elapsed.elapsed() - startedAt) << "ms";
        onRedeemFinished(reply);
        reply->deleteLater();
    });
}

QUrl DirectConnect::tunnelUrl() const
{
    return m_tunnelUrl;
}

bool DirectConnect::applyToken(JsonRpcClient *client)
{
    if (!client || m_state != StateConnecting || m_token.isEmpty() || m_serverUuid.isEmpty()) {
        return false;
    }

    const bool applied = client->setSessionToken(QUuid(m_serverUuid), m_token);

    // The client owns the token for the lifetime of the session. Drop our copy.
    m_token.fill('\0');
    m_token.clear();

    return applied;
}

void DirectConnect::setConnected()
{
    if (m_state != StateConnecting) {
        return;
    }
    qCInfo(dcDirectConnect()) << "Connected to server" << m_serverUuid << "via" << m_tunnelUrl.host() << m_tunnelUrl.port()
                              << "after" << m_elapsed.elapsed() << "ms";
    setState(StateConnected);
}

void DirectConnect::fail(const QString &reason, const QString &details)
{
    if (m_state == StateFailed) {
        return;
    }
    m_errorReason = reason;
    m_code.fill(QChar(0));
    m_code.clear();
    m_token.fill('\0');
    m_token.clear();

    qCWarning(dcDirectConnect()).noquote() << "Direct connect failed:" << reason << (details.isEmpty() ? QString() : "(" + details + ")")
                                           << "after" << m_elapsed.elapsed() << "ms";
    setState(StateFailed);
}

void DirectConnect::setState(State state)
{
    if (m_state == state) {
        return;
    }
    m_state = state;
    emit stateChanged();
}

void DirectConnect::onRedeemFinished(QNetworkReply *reply)
{
    const QVariant statusAttribute = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    const int status = statusAttribute.isValid() ? statusAttribute.toInt() : 0;
    const QByteArray requestId = reply->rawHeader("X-Request-Id");
    qCInfo(dcDirectConnect()) << "Redeem response: HTTP status" << status << "network error" << reply->error()
                              << (requestId.isEmpty() ? QByteArray() : "request id " + requestId.left(64));

    if (reply->property("timedOut").toBool()) {
        fail(QStringLiteral("timeout"), QStringLiteral("no response within %1 ms").arg(kRedeemTimeoutMs));
        return;
    }
    if (status == 401 || status == 403 || status == 410) {
        fail(QStringLiteral("invalid-code"), QStringLiteral("HTTP %1").arg(status));
        return;
    }
    if (status == 0) {
        fail(QStringLiteral("network"), reply->errorString());
        return;
    }
    if (reply->error() != QNetworkReply::NoError || status != 200) {
        fail(QStringLiteral("server-error"), QStringLiteral("HTTP %1").arg(status));
        return;
    }

    const QByteArray body = reply->read(kMaxResponseBytes + 1);
    if (body.size() > kMaxResponseBytes) {
        fail(QStringLiteral("invalid-response"), QStringLiteral("response too large"));
        return;
    }

    const QJsonDocument document = QJsonDocument::fromJson(body);
    if (!document.isObject()) {
        fail(QStringLiteral("invalid-response"), QStringLiteral("no JSON object"));
        return;
    }

    const QJsonObject object = document.object();
    const QString serverUuid = object.value(QStringLiteral("serverUuid")).toString();
    const QString tunnelServer = object.value(QStringLiteral("tunnelServer")).toString();
    const int tunnelPort = object.value(QStringLiteral("tunnelPort")).toInt();
    const QString token = object.value(QStringLiteral("token")).toString();

    // The response must point at one of the known tunnel proxies. Anything
    // else is rejected before a connection is attempted.
    if (!isKnownTunnelEndpoint(tunnelServer, tunnelPort)) {
        fail(QStringLiteral("invalid-response"), QStringLiteral("unexpected tunnel endpoint %1:%2").arg(tunnelServer.left(128)).arg(tunnelPort));
        return;
    }

    const QUuid uuid(serverUuid);
    if (uuid.isNull() || token.isEmpty() || token.size() > 512) {
        fail(QStringLiteral("invalid-response"), QStringLiteral("missing or invalid server uuid or token"));
        return;
    }

    QUrl tunnelUrl;
    tunnelUrl.setScheme(QStringLiteral("tunnels"));
    tunnelUrl.setHost(tunnelServer.toLower());
    tunnelUrl.setPort(tunnelPort);
    QUrlQuery tunnelQuery;
    tunnelQuery.addQueryItem(QStringLiteral("uuid"), uuid.toString(QUuid::WithoutBraces));
    tunnelUrl.setQuery(tunnelQuery);

    m_serverUuid = uuid.toString();
    m_token = token.toUtf8();
    m_tunnelUrl = tunnelUrl;

    qCInfo(dcDirectConnect()) << "Redeemed handoff code for server" << m_serverUuid
                              << "via" << tunnelUrl.host() << tunnelUrl.port();
    setState(StateConnecting);
}

void DirectConnect::logSessionEnd() const
{
    qCInfo(dcDirectConnect()) << "Support session closed after" << m_elapsed.elapsed() / 1000 << "s, state" << m_state
                              << (m_errorReason.isEmpty() ? QString() : "reason " + m_errorReason)
                              << "server" << m_serverUuid;
}

const DirectConnectEndpoint *DirectConnect::endpointForKey(const QString &key)
{
    for (const DirectConnectEndpoint &endpoint : compiledEndpoints()) {
        if (endpoint.key == key) {
            return &endpoint;
        }
    }
    return nullptr;
}
