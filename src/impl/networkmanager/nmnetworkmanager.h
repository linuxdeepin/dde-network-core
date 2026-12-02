// SPDX-FileCopyrightText: 2024 - 2027 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <QDBusPendingReply>
#include <QVariantMap>

#include <networkmanagerqt/manager.h>

// ENABLE_DEEPIN_NMQT is the existing build-time switch for Deepin's
// patched NetworkManagerQt.  CMake defines USE_DEEPIN_NMQT when it is ON;
// stock NetworkManager builds, including Fedora's, leave it undefined.
#ifdef USE_DEEPIN_NMQT
inline constexpr bool useDeepinNmqt = true;
#else
inline constexpr bool useDeepinNmqt = false;
#endif

namespace NetworkManager {

// Deepin's NetworkManager fork adds the ActivateConnection2 method and the
// "flags" option used by AddAndActivateConnection2.  Stock NetworkManager
// (including Fedora's) rejects unknown options and has no
// ActivateConnection2 method.  The choice is fixed at build time so there
// is no runtime introspection cost or ambiguity about the ABI.
inline constexpr bool supportsActivateConnection2()
{
    return useDeepinNmqt;
}

// Remove options that only the Deepin NetworkManager fork understands.
QVariantMap compatActivateOptions(const QVariantMap &options);

// Stock NetworkManager only defines NM_DEVICE_REAPPLY_FLAGS_NONE (0) and
// PRESERVE_EXTERNAL_IP (0x1).  Deepin's fork adds PRESERVE_DHCP (0x2).
// Keep the requested flags on Deepin and mask unsupported bits on stock NM.
uint compatReapplyFlags(uint flags);

// Activate an existing connection.  Uses ActivateConnection2 with the
// Deepin-specific options when available, otherwise falls back to the
// standard ActivateConnection method.
QDBusPendingReply<QDBusObjectPath> activateConnection2(const QString &connectionUni,
                                                       const QString &interfaceUni,
                                                       const QString &connectionParameter,
                                                       const QVariantMap &options);

// AddAndActivateConnection2 with options filtered for the running
// NetworkManager implementation.
QDBusPendingReply<QDBusObjectPath, QDBusObjectPath, QVariantMap>
addAndActivateConnection2Compat(const NMVariantMapMap &connection,
                                const QString &interfaceUni,
                                const QString &connectionParameter,
                                const QVariantMap &options);

} // namespace NetworkManager

#endif // NETWORKMANAGER_H
