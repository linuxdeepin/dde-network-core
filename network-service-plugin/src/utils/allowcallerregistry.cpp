// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "allowcallerregistry.h"

#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSet>
#include <QTextStream>

#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
#define SPLIT_SKIP_EMPTY_PARTS Qt::SkipEmptyParts
#else
#define SPLIT_SKIP_EMPTY_PARTS QString::SkipEmptyParts
#endif
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <grp.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace network::systemservice;

static const QLoggingCategory &LCR()
{
    static const QLoggingCategory category("org.deepin.service.SystemNetwork.AllowCaller");
    return category;
}

AllowCallerRegistry::AllowCallerRegistry(const QDBusConnection &connection,
                                           const QString &stateFile,
                                           QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_stateFile(stateFile)
    , m_privilegedGroupID(INVALID_ID)
    , m_privilegedGroupValid(false)
{
    struct group *grp = getgrnam("deepin-daemon");
    if (grp) {
        m_privilegedGroupID = grp->gr_gid;
        m_privilegedGroupValid = true;
    } else {
        qCWarning(LCR()) << "failed to resolve privileged group deepin-daemon";
    }

    m_busID = getBusID();
    load();

    QDBusConnectionInterface *iface = m_connection.interface();
    if (iface) {
        connect(iface, &QDBusConnectionInterface::serviceOwnerChanged, this,
                [this](const QString &name, const QString &oldOwner, const QString &newOwner) {
                    if (name.startsWith(":") && !oldOwner.isEmpty() && newOwner.isEmpty())
                        removeCaller(name);
                });
    }
}

AllowCallerRegistry::~AllowCallerRegistry() = default;

QString AllowCallerRegistry::getBusID() const
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
            "org.freedesktop.DBus",
            "/org/freedesktop/DBus",
            "org.freedesktop.DBus",
            "GetId");
    QDBusReply<QString> reply = m_connection.call(msg);
    if (reply.isValid())
        return reply.value();

    qCWarning(LCR()) << "failed to get system bus ID:" << reply.error().message();
    return QString();
}

uint AllowCallerRegistry::getConnUID(const QString &connName) const
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
            "org.freedesktop.DBus",
            "/org/freedesktop/DBus",
            "org.freedesktop.DBus",
            "GetConnectionUnixUser");
    msg << connName;
    QDBusReply<uint> reply = m_connection.call(msg);
    if (reply.isValid())
        return reply.value();
    return INVALID_ID;
}

uint AllowCallerRegistry::getConnPID(const QString &connName) const
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
            "org.freedesktop.DBus",
            "/org/freedesktop/DBus",
            "org.freedesktop.DBus",
            "GetConnectionUnixProcessID");
    msg << connName;
    QDBusReply<uint> reply = m_connection.call(msg);
    if (reply.isValid())
        return reply.value();
    return INVALID_ID;
}

bool AllowCallerRegistry::nameHasOwner(const QString &name) const
{
    QDBusMessage msg = QDBusMessage::createMethodCall(
            "org.freedesktop.DBus",
            "/org/freedesktop/DBus",
            "org.freedesktop.DBus",
            "NameHasOwner");
    msg << name;
    QDBusReply<bool> reply = m_connection.call(msg);
    return reply.isValid() && reply.value();
}

/* getProcessGroups 通过 processExited 输出参数区分两种返回空列表的原因：
 * - ENOENT（进程已退出）：processExited 设为 true
 * - 其他错误（EACCES/EIO 等）：processExited 保持 false
 *
 * /proc/<pid>/status 是内核伪文件，Gid: 和 Groups: 行由内核保证始终存在，
 * 文件能打开就一定能读到组信息，不存在"文件打开成功但读不到组信息"的场景。
 *
 * 同时存在 PID 复用的 TOCTOU 风险：从 D-Bus 获取 PID 到读取 /proc 之间
 * 进程可能退出且 PID 被复用，导致组信息和父子关系检查评估到错误进程。
 * 但 D-Bus 策略（deepin-daemon 组）和 UID 一致性检查提供了纵深防御，
 * 使该窗口可利用性极低。若需彻底消除可考虑 pidfd_open + pidfd_getfd（需内核 5.3+）。 */
QList<uint> AllowCallerRegistry::getProcessGroups(uint pid, bool &processExited)
{
    processExited = false;

    QByteArray path = QString("/proc/%1/status").arg(pid).toUtf8();
    int fd = ::open(path.constData(), O_RDONLY);
    if (fd < 0) {
        int savedErrno = errno;
        if (savedErrno == ENOENT) {
            qCDebug(LCR()) << "process" << pid << "has exited (ENOENT)";
            processExited = true;
        } else {
            qCWarning(LCR()) << "failed to open" << path << ", errno:" << savedErrno << strerror(savedErrno);
        }
        return {};
    }

    char buf[4096];
    ssize_t n = ::read(fd, buf, sizeof(buf) - 1);
    ::close(fd);
    if (n <= 0)
        return {};
    buf[n] = 0;

    QList<uint> groups;
    QByteArray data(buf, n);
    QList<QByteArray> lines = data.split('\n');
    for (const QByteArray &line : lines) {
        if (!line.startsWith("Gid:") && !line.startsWith("Groups:"))
            continue;

        QList<QByteArray> parts = line.split(':');
        if (parts.size() < 2)
            continue;
        QList<QByteArray> vals = parts[1].trimmed().split(' ');
        for (const QByteArray &val : vals) {
            if (val.isEmpty())
                continue;
            bool ok;
            uint gid = val.toUInt(&ok);
            if (ok)
                groups.append(gid);
        }
    }
    return groups;
}

/* TODO: 若需彻底消除 PID 复用 TOCTOU 风险，可考虑 pidfd_open（需内核 5.3+）。
 * 当前不采用的原因：D-Bus 策略（at=allow group=deepin-daemon）是主要访问控制边界，
 * PID 复用窗口内即使读到错误进程的组信息，攻击者仍需同时满足 deepin-daemon 组成员身份、
 * 与目标同 UID、D-Bus 策略授权，实际可利用性极低。
 * 后续内核满足要求后可作为独立优化任务重新评估。 */

/* 验证 SetAllowCaller 调用者（sender）是否有权为 uniqueName 注册授权。
 * 检查项：UID 非零时验证 deepin-daemon 组成员身份、UID 一致性。
 * sender 进程已退出（ENOENT）时跳过组检查，读取异常（非 ENOENT）时拒绝注册。
 * 授权由三层保障：D-Bus 策略（group=deepin-daemon）、组成员检查、UID 一致性检查。
 * @param sender    SetAllowCaller 的 D-Bus 调用者唯一名
 * @param uniqueName 待注册的目标 D-Bus 连接唯一名
 * @param errMsg    失败时的错误描述
 * @return true 验证通过，false 拒绝注册 */
bool AllowCallerRegistry::authorizeRegistrar(const QString &sender, const QString &uniqueName, QString &errMsg)
{
    uint senderUID = getConnUID(sender);
    if (senderUID == INVALID_ID) {
        errMsg = QString("get SetAllowCaller sender %1 UID failed").arg(sender);
        return false;
    }
    if (senderUID == 0)
        return true;

    uint senderPID = getConnPID(sender);
    QList<uint> groups;
    bool senderProcessAlive = false;
    bool senderProcessExited = false;
    if (senderPID != INVALID_ID && senderPID != 0) {
        groups = getProcessGroups(senderPID, senderProcessExited);
        senderProcessAlive = !groups.isEmpty();
    }

    if (senderProcessAlive) {
        if (!m_privilegedGroupValid) {
            errMsg = "privileged group deepin-daemon is unavailable";
            return false;
        }
        if (!groups.contains(m_privilegedGroupID)) {
            errMsg = QString("D-Bus caller %1 is not in privileged group deepin-daemon").arg(sender);
            return false;
        }
    } else if (senderProcessExited) {
        /* sender 进程已退出（ENOENT），跳过组检查。
         * deepin-security-loader-exec 使用异步 D-Bus 调用
         * SetAllowCaller 后立即退出，服务端处理时发送方进程已不存在。
         * D-Bus 策略（group=deepin-daemon）和 UID 一致性检查提供纵深防御。 */
        qCWarning(LCR()) << "sender process" << senderPID << "already exited, skipping group check, trusting D-Bus policy";
    } else {
        /* getProcessGroups 读取 /proc/<pid>/status 异常（非 ENOENT），采用 fail-closed。
         * 这些错误（EACCES、EIO 等）不是正常运行时的预期行为：
         * - ENOENT 对应进程已退出，由 senderProcessExited 分支处理
         * - 服务运行为 root，读取 /proc/<pid>/status 不会产生 EACCES
         * 因此非 ENOENT 错误表明环境异常，应拒绝注册。 */
        errMsg = QString("failed to read /proc/%1/status for sender %2, refusing registration").arg(senderPID).arg(sender);
        return false;
    }

    uint targetUID = getConnUID(uniqueName);
    if (targetUID == INVALID_ID) {
        errMsg = QString("get target caller %1 UID failed").arg(uniqueName);
        return false;
    }
    if (targetUID != senderUID) {
        errMsg = QString("SetAllowCaller sender UID %1 does not own target %2 with UID %3")
                         .arg(senderUID)
                         .arg(uniqueName)
                         .arg(targetUID);
        return false;
    }

    return true;
}

/* 将 uniqueName 注册为 scope 的授权调用者。
 * 先验证参数和 D-Bus 连接有效性，再通过 authorizeRegistrar 验证注册权限，
 * 最后写入内存并持久化到状态文件。
 * @param scope     授权作用域（如 D-Bus 接口路径）
 * @param sender    发起注册的 D-Bus 调用者唯一名
 * @param uniqueName 待注册的目标 D-Bus 连接唯一名
 * @param errMsg    失败时的错误描述
 * @return true 注册成功，false 注册失败 */
bool AllowCallerRegistry::addCaller(const QString &scope, const QString &sender,
                                     const QString &uniqueName, QString &errMsg)
{
    if (scope.isEmpty()) {
        errMsg = "scope is empty";
        return false;
    }
    if (sender.isEmpty()) {
        errMsg = "D-Bus sender is empty";
        return false;
    }
    if (!uniqueName.startsWith(":")) {
        errMsg = QString("invalid D-Bus unique name \"%1\"").arg(uniqueName);
        return false;
    }

    if (!nameHasOwner(uniqueName)) {
        errMsg = QString("D-Bus caller \"%1\" has no owner").arg(uniqueName);
        return false;
    }
    if (!authorizeRegistrar(sender, uniqueName, errMsg))
        return false;

    QMutexLocker persistLocker(&m_persistMutex);
    {
        QWriteLocker callerLocker(&m_callersLock);
        if (m_callers[scope].contains(uniqueName))
            return true;

        m_callers[scope][uniqueName] = true;
        if (!saveLocked()) {
            m_callers[scope].remove(uniqueName);
            if (m_callers[scope].isEmpty())
                m_callers.remove(scope);
            errMsg = "failed to persist allow callers state";
            return false;
        }
    }

    qCInfo(LCR()) << "registered security-loader caller" << uniqueName << "for" << scope;
    return true;
}

/* 验证 sender 是否已通过白名单注册为 scope 的授权调用者。
 * root 用户（UID 0）直接通过。
 * @param scope   授权作用域
 * @param sender  待验证的 D-Bus 调用者唯一名
 * @param errMsg  失败时的错误描述
 * @return true 已授权，false 未授权 */
bool AllowCallerRegistry::authorize(const QString &scope, const QString &sender, QString &errMsg) const
{
    if (sender.isEmpty()) {
        errMsg = "D-Bus sender is empty";
        return false;
    }

    uint uid = getConnUID(sender);
    if (uid == INVALID_ID) {
        errMsg = QString("get caller %1 UID failed").arg(sender);
        return false;
    }
    if (uid == 0)
        return true;

    QReadLocker locker(&m_callersLock);
    if (!m_callers.value(scope).contains(sender)) {
        errMsg = QString("D-Bus caller %1 is not authorized for %2").arg(sender).arg(scope);
        return false;
    }
    return true;
}

QStringList AllowCallerRegistry::getAllowCallers() const
{
    QReadLocker locker(&m_callersLock);
    QSet<QString> callers;
    for (auto it = m_callers.constBegin(); it != m_callers.constEnd(); ++it) {
        for (auto cit = it.value().constBegin(); cit != it.value().constEnd(); ++cit)
            callers.insert(cit.key());
    }
    QStringList result = callers.values();
    result.sort();
    return result;
}

void AllowCallerRegistry::removeCaller(const QString &uniqueName)
{
    if (uniqueName.isEmpty())
        return;

    QMutexLocker persistLocker(&m_persistMutex);
    bool changed = false;

    QWriteLocker callerLocker(&m_callersLock);
    QMap<QString, QMap<QString, bool>> removedEntries;
    for (auto it = m_callers.begin(); it != m_callers.end();) {
        if (it.value().contains(uniqueName)) {
            if (!removedEntries.contains(it.key()))
                removedEntries.insert(it.key(), it.value());
            it.value().remove(uniqueName);
            changed = true;
            if (it.value().isEmpty())
                it = m_callers.erase(it);
            else
                ++it;
        } else {
            ++it;
        }
    }
    if (!changed)
        return;
    if (!saveLocked()) {
        qCWarning(LCR()) << "failed to persist removal of security-loader caller" << uniqueName;
        for (auto rit = removedEntries.constBegin(); rit != removedEntries.constEnd(); ++rit) {
             m_callers[rit.key()] = rit.value();
        }
    }
}

/* 将当前内存中的授权调用者列表原子写入状态文件。
 * 使用 mkstemp 创建临时文件，设置 0600 权限，写入后 fsync+rename 原子替换。
 * 调用方须持有 m_persistMutex 和 m_callersLock。
 * @return true 写入成功，false 写入失败 */
bool AllowCallerRegistry::saveLocked()
{
    if (m_busID.isEmpty()) {
        qCWarning(LCR()) << "system bus ID is empty";
        return false;
    }

    QJsonObject root;
    root["busId"] = m_busID;

    QJsonObject callersObj;
    for (auto it = m_callers.constBegin(); it != m_callers.constEnd(); ++it) {
        QJsonArray arr;
        QStringList names = it.value().keys();
        names.sort();
        for (const QString &name : names)
            arr.append(name);
        callersObj[it.key()] = arr;
    }
    root["callers"] = callersObj;

    QByteArray content = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QDir dir(QFileInfo(m_stateFile).absolutePath());
    if (!dir.mkpath(".")) {
        qCWarning(LCR()) << "create runtime directory failed";
        return false;
    }

    QByteArray tmpTemplate = (dir.absolutePath() + "/.allow-callers-XXXXXX").toUtf8();
    char *tmpName = tmpTemplate.data();
    int fd = mkstemp(tmpName);
    if (fd < 0) {
        qCWarning(LCR()) << "create temp state file failed";
        return false;
    }

    if (fchmod(fd, 0600) != 0) {
        close(fd);
        unlink(tmpName);
        qCWarning(LCR()) << "chmod temp state file failed";
        return false;
    }

    const char *ptr = content.constData();
    ssize_t remaining = content.size();
    while (remaining > 0) {
        ssize_t written = ::write(fd, ptr, remaining);
        if (written <= 0) {
            int savedErrno = errno;
            close(fd);
            unlink(tmpName);
            qCWarning(LCR()) << "write state file failed:" << strerror(savedErrno);
            return false;
        }
        ptr += written;
        remaining -= written;
    }
    if (fsync(fd) != 0) {
        int savedErrno = errno;
        close(fd);
        unlink(tmpName);
        qCWarning(LCR()) << "fsync state file failed:" << strerror(savedErrno);
        return false;
    }
    close(fd);

    if (rename(tmpName, m_stateFile.toUtf8().constData()) != 0) {
        unlink(tmpName);
        qCWarning(LCR()) << "rename state file failed";
        return false;
    }

    return true;
}

/* 从状态文件恢复授权调用者列表到内存。
 * 仅加载文件所有者为 root、权限不超过 0600 的状态文件，
 * 每个条目通过 nameHasOwner() 验证，仅保留当前存活的 D-Bus 连接。
 * @return true 加载成功或文件不存在，false 加载失败 */
bool AllowCallerRegistry::load()
{
    QFile file(m_stateFile);
    if (!file.exists())
        return true;

    /* 纵深防御：验证状态文件由 root 拥有且权限为 0600，
     * 防止目录权限不当或文件被替换时加载未授权条目。 */
    QFileInfo fi(file);
    if (fi.ownerId() != 0) {
        qCWarning(LCR()) << "state file owner is not root, skipping load:" << m_stateFile;
        return false;
    }
    if ((fi.permissions() & 0x077) != 0) {
        qCWarning(LCR()) << "state file has excessive permissions, skipping load:" << m_stateFile;
        return false;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(LCR()) << "failed to open state file:" << m_stateFile;
        return false;
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return false;

    QJsonObject rootObj = doc.object();
    QString busID = rootObj["busId"].toString();
    if (busID.isEmpty() || busID != m_busID)
        return true;

    QJsonObject callersObj = rootObj["callers"].toObject();

    {
        QMutexLocker persistLocker(&m_persistMutex);
        QWriteLocker callerLocker(&m_callersLock);
        for (auto it = callersObj.constBegin(); it != callersObj.constEnd(); ++it) {
            const QString scope = it.key();
            if (scope.isEmpty())
                continue;
            const QJsonArray arr = it.value().toArray();
            for (const QJsonValue &val : arr) {
                const QString uniqueName = val.toString();
                if (!uniqueName.startsWith(":"))
                    continue;
                if (!nameHasOwner(uniqueName))
                    continue;
                m_callers[scope][uniqueName] = true;
            }
        }
        if (!saveLocked())
            qCWarning(LCR()) << "failed to persist allow callers after load";
    }
    return true;
}
