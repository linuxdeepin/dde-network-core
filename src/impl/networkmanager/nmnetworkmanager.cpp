// SPDX-FileCopyrightText: 2024 - 2027 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#include "nmnetworkmanager.h"

#include <QDBusConnection>
#include <QDBusMessage>

namespace {

QString objectPathOrRoot(const QString &path)
{
    return path.isEmpty() ? QStringLiteral("/") : path;
}

} // namespace

namespace NetworkManager {

QVariantMap compatActivateOptions(const QVariantMap &options)
{
    QVariantMap result = options;
#ifndef USE_DEEPIN_NMQT
    result.remove(QStringLiteral("flags"));
#endif
    return result;
}

uint compatReapplyFlags(uint flags)
{
#ifdef USE_DEEPIN_NMQT
    return flags;
#else
    // Keep only the standard PRESERVE_EXTERNAL_IP bit.  In particular, do
    // not pass the Deepin-only PRESERVE_DHCP value (0x2), which stock
    // NetworkManager rejects with "Invalid flags specified".
    return flags & 0x1u;
#endif
}

QDBusPendingReply<QDBusObjectPath> activateConnection2(const QString &connectionUni,
                                                       const QString &interfaceUni,
                                                       const QString &connectionParameter,
                                                       const QVariantMap &options)
{
#ifdef USE_DEEPIN_NMQT
    QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.freedesktop.NetworkManager"),
            QStringLiteral("/org/freedesktop/NetworkManager"),
            QStringLiteral("org.freedesktop.NetworkManager"),
            QStringLiteral("ActivateConnection2"));
    msg << QDBusObjectPath(connectionUni)
        << QDBusObjectPath(objectPathOrRoot(interfaceUni))
        << QDBusObjectPath(objectPathOrRoot(connectionParameter))
        << options;
    return QDBusConnection::systemBus().asyncCall(msg);
#else
    Q_UNUSED(options);

    // Stock NetworkManager has no ActivateConnection2.  The extra options
    // are Deepin extension metadata and can be ignored for the standard
    // ActivateConnection call.
    return activateConnection(connectionUni,
                              objectPathOrRoot(interfaceUni),
                              objectPathOrRoot(connectionParameter));
#endif
}

QDBusPendingReply<QDBusObjectPath, QDBusObjectPath, QVariantMap>
addAndActivateConnection2Compat(const NMVariantMapMap &connection,
                                const QString &interfaceUni,
                                const QString &connectionParameter,
                                const QVariantMap &options)
{
    return addAndActivateConnection2(connection,
                                     interfaceUni,
                                     connectionParameter,
                                     compatActivateOptions(options));
}

} // namespace NetworkManager
