// SPDX-FileCopyrightText: 2024 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "systemservice.h"
#include "systemcontainer.h"
#include "systemipconfilct.h"
#include "connectivityprocesser.h"
#include "networkinitialization.h"
#include "nmaccess.h"
#include "allowcallerregistry.h"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/GenericTypes>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/Utils>
#include <NetworkManagerQt/VpnSetting>

#include <QDBusConnection>
#include <QDBusError>
#include <QMetaObject>
#include <QThread>

using namespace network::systemservice;
using namespace NetworkManager;

namespace {

// 检查 secrets map 中是否包含指定非空密码
bool checkSecretValue(const NMVariantMapMap &secretsMapMap,
                      const NetworkManager::ConnectionSettings::Ptr &settings,
                      const QString &settingName,
                      const QString &secretName)
{
    if (settings->connectionType() == NetworkManager::ConnectionSettings::ConnectionType::Vpn) {
        NetworkManager::Setting::Ptr setting = settings->setting(NetworkManager::Setting::SettingType::Vpn);
        if (setting.isNull())
            return false;
        NetworkManager::VpnSetting::Ptr vpnSetting = setting.staticCast<NetworkManager::VpnSetting>();
        if (vpnSetting.isNull())
            return false;

        const QVariantMap vpnSecretsVariant = secretsMapMap.value(vpnSetting->name());
        if (!vpnSecretsVariant.contains(QLatin1String("secrets")))
            return false;
        const NMStringMap vpnSecretMap = qdbus_cast<NMStringMap>(vpnSecretsVariant.value(QLatin1String("secrets")));
        return vpnSecretMap.contains(secretName) && !vpnSecretMap.value(secretName).isEmpty();
    }

    if (!secretsMapMap.contains(settingName))
        return false;

    const QVariantMap secretMap = secretsMapMap.value(settingName);
    return secretMap.contains(secretName) && !secretMap.value(secretName).toString().isEmpty();
}

} // namespace

SystemService::SystemService(SystemContainer *network, QObject *parent)
    : QObject(parent)
    , m_network(network)
    , m_allowCallers(new AllowCallerRegistry(QDBusConnection::systemBus(),
                                               "/run/deepin-service-manager/system_network_allow_callers.json",
                                               this))
{
    connect(m_network->ipConfilctedChecker(), &SystemIPConflict::ipConflictChanged, this, &SystemService::IpConflictChanged);
    connect(m_network->connectivityProcesser(), &ConnectivityProcesser::connectivityChanged, this, [ this ](const network::service::Connectivity &connectivity) {
        emit ConnectivityChanged(static_cast<int>(connectivity));
    });
    connect(m_network->connectivityProcesser(), &ConnectivityProcesser::portalDetected, this, &SystemService::PortalDetected);
    // 确保 NetworkManagerQt 单例已锚定到 NM 线程
    ensureNetworkManagerInitialized();
}

SystemService::~SystemService() = default;

bool SystemService::IpConflicted(const QString &devicePath)
{
    return m_network->ipConfilctedChecker()->ipConflicted(devicePath);
}

void SystemService::CheckConnectivity()
{
    m_network->connectivityProcesser()->checkConnectivity();
}

void SystemService::UpdateLanguage(const QString &locale)
{
    // NetworkInitialization 运行在 NM 线程；本 D-Bus 入口在插件线程，
    // 直接调用会跨线程访问 NetworkManagerQt，必须排队到其所属线程。
    QMetaObject::invokeMethod(m_network->initializator(),
                             &NetworkInitialization::updateLanguage,
                             Qt::QueuedConnection,
                             locale);
}

bool SystemService::hasSecret(const QString &connectionPath, const QString &settingName, const QString &secretName)
{
    if (calledFromDBus()) {
        QString errMsg;
        if (!m_allowCallers->authorize(SystemNetworkScope, message().service(), errMsg)) {
            qCWarning(DSM()) << "hasSecret access denied:" << errMsg;
            sendErrorReply(QDBusError::AccessDenied, errMsg);
            return false;
        }
    }

    // NetworkManagerQt 调用必须在 NM 线程执行（system 进程插件线程不能直接访问）。
    // 使用 BlockingQueuedConnection 在 NM 线程执行并等待结果；若已在 NM 线程则直接执行。
    bool result = false;
    auto task = [connectionPath, settingName, secretName, &result]() {
        NetworkManager::Connection::Ptr connection = NetworkManager::findConnection(connectionPath);
        if (!connection)
            return;
        NetworkManager::ConnectionSettings::Ptr settings = connection->settings();
        if (!settings) {
            qCWarning(DSM()) << "hasSecret: connection settings is null for" << connectionPath;
            return;
        }
        QDBusPendingReply<NMVariantMapMap> reply = connection->secrets(settingName);
        reply.waitForFinished();
        if (reply.isError()) {
            qCWarning(DSM()) << "hasSecret: failed to get secrets for" << connectionPath << reply.error().message();
            return;
        }
        result = checkSecretValue(reply.value(), settings, settingName, secretName);
    };

    if (isNetworkManagerThread()) {
        task();
    } else {
        QMetaObject::invokeMethod(networkManagerContext(), task, Qt::BlockingQueuedConnection);
    }
    return result;
}

QStringList SystemService::GetAllowCallers()
{
    if (calledFromDBus()) {
        uint uid = m_allowCallers->getConnUID(message().service());
        if (uid == AllowCallerRegistry::INVALID_ID || uid != 0) {
            qCWarning(DSM()) << "GetAllowCallers access denied";
            sendErrorReply(QDBusError::AccessDenied, "only root is allowed to call GetAllowCallers");
            return {};
        }
    }
    return m_allowCallers->getAllowCallers();
}

bool SystemService::SetAllowCaller(const QString &uniqueName)
{
    if (!calledFromDBus()) {
        qCDebug(DSM()) << "SetAllowCaller called internally, skipping";
        return false;
    }

    const QString caller = message().service();
    QString errMsg;
    if (!m_allowCallers->addCaller(SystemNetworkScope, caller, uniqueName, errMsg)) {
        qCWarning(DSM()) << "SetAllowCaller failed, caller:" << caller << "target:" << uniqueName << errMsg;
        return false;
    }
    return true;
}

int SystemService::Connectivity()
{
    return static_cast<int>(m_network->connectivityProcesser()->connectivity());
}

QString SystemService::PortalUrl()
{
    return m_network->connectivityProcesser()->portalUrl();
}
