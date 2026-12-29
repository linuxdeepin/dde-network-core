// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef ALLOWCALLERREGISTRY_H
#define ALLOWCALLERREGISTRY_H

#include <QObject>
#include <QDBusConnection>
#include <QMap>
#include <QMutex>
#include <QReadWriteLock>
#include <QString>
#include <QStringList>

namespace network {
namespace systemservice {

class AllowCallerRegistry : public QObject
{
    Q_OBJECT

public:
    explicit AllowCallerRegistry(const QDBusConnection &connection,
                                  const QString &stateFile,
                                  QObject *parent = nullptr);
    ~AllowCallerRegistry();

    bool addCaller(const QString &scope, const QString &sender, const QString &uniqueName, QString &errMsg);
    QStringList getAllowCallers() const;
    bool authorize(const QString &scope, const QString &sender, QString &errMsg) const;
    void removeCaller(const QString &uniqueName);
    uint getConnUID(const QString &connName) const;

    static constexpr uint INVALID_ID = ~uint(0);

private:
    bool authorizeRegistrar(const QString &sender, const QString &uniqueName, QString &errMsg);
    static QList<uint> getProcessGroups(uint pid, bool &processExited);
    uint getConnPID(const QString &connName) const;
    bool nameHasOwner(const QString &name) const;
    QString getBusID() const;
    bool load();
    bool saveLocked();

    QDBusConnection m_connection;
    QString m_stateFile;
    QString m_busID;
    uint m_privilegedGroupID;
    bool m_privilegedGroupValid;

    mutable QReadWriteLock m_callersLock;
    QMap<QString, QMap<QString, bool>> m_callers;
    QMutex m_persistMutex;
};

}
}

#endif
