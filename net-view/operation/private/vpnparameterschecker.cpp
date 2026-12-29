// SPDX-FileCopyrightText: 2025-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "vpnparameterschecker.h"

#include "networkconst.h"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/VpnSetting>

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QHostAddress>

using namespace NetworkManager;

namespace dde {
namespace network {
#define ServiceTypeL2TP "org.freedesktop.NetworkManager.l2tp"
#define ServiceTypePPTP "org.freedesktop.NetworkManager.pptp"
#define ServiceTypeVPNC "org.freedesktop.NetworkManager.vpnc"
#define ServiceTypeOpenVPN "org.freedesktop.NetworkManager.openvpn"
#define ServiceTypeStrongSwan "org.freedesktop.NetworkManager.strongswan"
#define ServiceTypeOpenConnect "org.freedesktop.NetworkManager.openconnect"
#define ServiceTypeSSTP "org.freedesktop.NetworkManager.sstp"

VPNParametersChecker::VPNParametersChecker(const NetworkManager::Connection::Ptr &connection)
    : m_connection(connection)
    , m_vpnSetting(connection && !connection->settings().isNull()
                   ? connection->settings()->setting(NetworkManager::Setting::SettingType::Vpn).staticCast<NetworkManager::VpnSetting>()
                   : NetworkManager::VpnSetting::Ptr())
{
}

VPNParametersChecker::~VPNParametersChecker() { }

bool VPNParametersChecker::isValid() const
{
    return true;
}

VPNParametersChecker *VPNParametersChecker::createVpnChecker(const NetworkManager::Connection::Ptr &connection)
{
    if (connection.isNull() || connection->settings().isNull())
        return new DefaultChecker;

    if (connection->settings()->connectionType() != NetworkManager::ConnectionSettings::ConnectionType::Vpn)
        return new DefaultChecker;

    if (connection->settings()->id().isEmpty() || connection->settings()->name().isEmpty())
        return new DefaultChecker;

    NetworkManager::VpnSetting::Ptr vpnSetting = connection->settings()->setting(NetworkManager::Setting::SettingType::Vpn).staticCast<NetworkManager::VpnSetting>();
    QString serviceType = vpnSetting.isNull() ? QString() : vpnSetting->serviceType();
    if (serviceType == ServiceTypeL2TP) {
        return new L2TPChecker(connection);
    }
    if (serviceType == ServiceTypePPTP) {
        return new PPTPChecker(connection);
    }
    if (serviceType == ServiceTypeVPNC) {
        return new VPNCChecker(connection);
    }
    if (serviceType == ServiceTypeOpenVPN) {
        return new OpenVPNChecker(connection);
    }
    if (serviceType == ServiceTypeStrongSwan) {
        return new StrongSwanChecker(connection);
    }
    if (serviceType == ServiceTypeOpenConnect) {
        return new OpenConnectChecker(connection);
    }
    if (serviceType == ServiceTypeSSTP) {
        return new SSTPChecker(connection);
    }

    return new DefaultChecker;
}

NMStringMap VPNParametersChecker::data() const
{
    if (m_vpnSetting.isNull())
        return {};
    return m_vpnSetting->data();
}

const VpnSetting *VPNParametersChecker::setting() const
{
    return m_vpnSetting.data();
}

bool VPNParametersChecker::hasSecret(const QString &secretName) const
{
    if (m_connection.isNull())
        return false;

    QDBusInterface iface("org.deepin.dde.Network1",
                         "/org/deepin/service/SystemNetwork",
                         "org.deepin.service.SystemNetwork",
                         QDBusConnection::systemBus());
    if (!iface.isValid()) {
        qCWarning(DNC) << "hasSecret: unable to connect to system network service";
        return false;
    }

    QDBusReply<bool> reply = iface.call("hasSecret", m_connection->path(), "vpn", secretName);
    if (reply.isValid())
        return reply.value();

    qCWarning(DNC) << "hasSecret DBus call failed:" << reply.error().name() << reply.error().message();
    return false;
}

L2TPChecker::L2TPChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool L2TPChecker::isValid() const
{
    NMStringMap vpnData = data();
    const QString gateWay = vpnData.value("gateway");
    if (gateWay.isEmpty())
        return false;

    if (QHostAddress(gateWay).protocol() == QAbstractSocket::IPv6Protocol)
        return false;

    if (vpnData.value("user").isEmpty())
        return false;

    QString passwordFlags = vpnData.value("password-flags");
    if ((passwordFlags == "0" || passwordFlags.isEmpty()) && !hasSecret("password"))
        return false;

    return true;
}

PPTPChecker::PPTPChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool PPTPChecker::isValid() const
{
    NMStringMap vpnData = data();
    const QString gateWay = vpnData.value("gateway");
    if (gateWay.isEmpty())
        return false;

    if (QHostAddress(gateWay).protocol() == QAbstractSocket::IPv6Protocol)
        return false;

    if (vpnData.value("user").isEmpty())
        return false;

    QString passwordFlags = vpnData.value("password-flags");
    if ((passwordFlags == "0" || passwordFlags.isEmpty()) && !hasSecret("password"))
        return false;

    return true;
}

VPNCChecker::VPNCChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool VPNCChecker::isValid() const
{
    NMStringMap dataMap = data();
    // 网关不能为空
    if (dataMap.value("IPSec gateway").isEmpty())
        return false;

    // 用户名不能为空
    if (dataMap.value("Xauth username").isEmpty())
        return false;

    // 密码选项如果是已保存的，密码不能为空
    QString passwordFlags = dataMap.value("Xauth password-flags");
    if ((passwordFlags.isEmpty() || passwordFlags == "0") && !hasSecret("Xauth password"))
        return false;

    // 组名不能为空
    if (dataMap.value("IPSec ID").isEmpty())
        return false;

    passwordFlags = dataMap.value("IPSec secret-flags");
    if ((passwordFlags.isEmpty() || passwordFlags == "0") && !hasSecret("IPSec secret"))
        return false;

    return true;
}

OpenVPNChecker::OpenVPNChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool OpenVPNChecker::isValid() const
{
    NMStringMap vpnData = data();
    if (vpnData.value("remote").isEmpty())
        return false;

    const QString connectionType = vpnData.value("connection-type");
    if (connectionType == "tls") {
        return tlsIsValid();
    }
    if (connectionType == "password") {
        return passIsValid();
    }
    if (connectionType == "password-tls") {
        return passTlsValid();
    }
    if (connectionType == "static-key") {
        return staticKeyIsValid();
    }

    return true;
}

bool OpenVPNChecker::tlsIsValid() const
{
    NMStringMap vpnData = data();
    if (vpnData.value("ca").isEmpty())
        return false;
    if (vpnData.value("cert").isEmpty())
        return false;
    if (vpnData.value("key").isEmpty())
        return false;
    QString certPassFlags = vpnData.value("cert-pass-flags");
    if ((certPassFlags.isEmpty() || certPassFlags == "0" || certPassFlags == "1") && !hasSecret("cert-pass"))
        return false;

    return true;
}

bool OpenVPNChecker::passIsValid() const
{
    NMStringMap vpnData = data();
    if (vpnData.value("ca").isEmpty())
        return false;
    if (vpnData.value("username").isEmpty())
        return false;
    QString passFlags = vpnData.value("password-flags");
    if ((passFlags.isEmpty() || passFlags == "0" || passFlags == "1") && !hasSecret("password"))
        return false;

    return true;
}

bool OpenVPNChecker::passTlsValid() const
{
    NMStringMap vpnData = data();
    if (vpnData.value("ca").isEmpty())
        return false;
    if (vpnData.value("username").isEmpty())
        return false;
    QString passFlags = vpnData.value("password-flags");
    if ((passFlags.isEmpty() || passFlags == "0" || passFlags == "1") && !hasSecret("password"))
        return false;

    if (vpnData.value("cert").isEmpty())
        return false;
    if (vpnData.value("key").isEmpty())
        return false;
    QString certPassFlags = vpnData.value("cert-pass-flags");
    if ((certPassFlags.isEmpty() || certPassFlags == "0" || certPassFlags == "1") && !hasSecret("cert-pass"))
        return false;

    return true;
}

bool OpenVPNChecker::staticKeyIsValid() const
{
    NMStringMap vpnData = data();
    if (vpnData.value("static-key").isEmpty())
        return false;

    if (vpnData.value("remote-ip").isEmpty())
        return false;

    if (vpnData.value("local-ip").isEmpty())
        return false;

    return true;
}

StrongSwanChecker::StrongSwanChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool StrongSwanChecker::isValid() const
{
    // StrongSwan的vpn只需检测网关是否为空即可
    return !data().value("address").isEmpty();
}

OpenConnectChecker::OpenConnectChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool OpenConnectChecker::isValid() const
{
    NMStringMap dataMap = data();
    if (dataMap.value("gateway").isEmpty())
        return false;
    if (dataMap.value("usercert").isEmpty())
        return false;
    if (dataMap.value("userkey").isEmpty())
        return false;

    return true;
}

SSTPChecker::SSTPChecker(const NetworkManager::Connection::Ptr &connection)
    : VPNParametersChecker(connection)
{
}

bool SSTPChecker::isValid() const
{
    return true;
}

DefaultChecker::DefaultChecker(bool defaultValue)
    : VPNParametersChecker(NetworkManager::Connection::Ptr())
    , m_defaultValue(defaultValue)
{
}

bool DefaultChecker::isValid() const
{
    return m_defaultValue;
}

} // namespace network
} // namespace dde
