// SPDX-FileCopyrightText: 2018 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef NETMANAGER_H
#define NETMANAGER_H

#include "nettype.h"

#include <QMap>
#include <QObject>

namespace dde {
namespace network {
class NetItem;
class NetManagerPrivate;

// 业务处理，线程内
class NetManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(NetItem* root READ root)

public:
    // explicit NetManager(QObject *parent = nullptr, bool tipsLinkEnabled = true);
    explicit NetManager(NetType::NetManagerFlags flags, QObject *parent = nullptr);
    ~NetManager() override;

    void setServerKey(const QString &serverKey);
    Q_INVOKABLE static bool CheckPasswordValid(const QString &key, const QString &password);

    enum ConnectionType { Unknown = 0, Adsl, Bluetooth, Bond, Bridge, Cdma, Gsm, Infiniband, OLPCMesh, Pppoe, Vlan, Vpn, Wimax, Wired, Wireless, Team, Generic, Tun, IpTunnel };

    void setAutoScanInterval(int ms);      // 设置自动扫描无线网间隔，0为不扫描
    void setAutoScanEnabled(bool enabled); // 设置自动扫描，网络面板关闭时禁用
    void setEnabled(bool enabled);         // 禁用时不发通知，不请求交互
    NetType::NetManagerFlags flags() const;

    // const bool isGreeterMode() const;
    NetItem *root() const;

    // bool isAirplaneMode() const; // 开启了飞行模式
    NetManager::ConnectionType primaryConnectionType() const;

    enum CmdType {
        EnabledDevice,     // 启用
        DisabledDevice,    // 禁用
        RequestScan,       // 请求刷新
        Disconnect,        // 断开网络
        Connect,           // 连接网络
        ConnectOrInfo,     // 连接网络,不能连接则打开配置（控制中心使用）
        UserCancelRequest, // 用户取消输入
        GoToControlCenter, // 跳转到控制中心
        GoToSecurityTools, // 跳转到安全工具
        RequestPassword,   // 请求密码
        CheckInput,        // 检查输入
        InputValid,        // 输入有效(检查输入的返回)
        CloseInput,        // 关闭输入框
        InputError,        // 输入错误
        ToggleExpand,      // 切换展开状态
        ConnectInfo,       // 获取网络配置
        SetConnectInfo,    // 设置网络
        DeleteConnect,     // 删除配置
        ImportConnect,     // 导入配置
        ImportError,       // 导入出错
        ExportConnect,     // 导出配置
        ShowPage,          // 查找配置 任务栏打开网络配置界面
        OpenUrl,           // 打开指定网页
        RequestSecrets,        // 请求连接密码（按需获取）
        CancelRequestSecrets,  // 取消未完成的密码获取请求
        SecretsFetched         // 密码获取结果返回
    };
    Q_ENUM(CmdType)

    void exec(CmdType cmd, const QString &id, const QVariantMap &param = QVariantMap()); // 执行操作

    void setWiredEnabled(bool enabled);
    void setWirelessEnabled(bool enabled);
    void setVPNEnabled(bool enabled);
    void setProxyEnabled(bool enabled);

    void updateLanguage(const QString &locale);

    static int StrengthLevel(int strength);
    static QString StrengthLevelString(int level);

    Q_INVOKABLE QString wpaEapAuthen() const;     // 企业网EAP认证方式
    Q_INVOKABLE QString wpaEapAuthmethod() const; // 企业网内部认证方式
    Q_INVOKABLE bool enablePasswordFlag() const;    // 是否启用密码选项下拉框
    bool showPasswordRevealButton() const; // 是否显示密码明文查看按钮
    Q_PROPERTY(bool showPasswordRevealButton READ showPasswordRevealButton NOTIFY showPasswordRevealButtonChanged)
    Q_INVOKABLE bool showWepOptions() const;        // 是否显示WEP安全选项
    Q_INVOKABLE int maxDnsCount() const;            // DNS 输入框的最大数量

public Q_SLOTS:
    void gotoControlCenter(const QString &token = QString());
    void gotoCheckNet();

    bool netCheckAvailable();

Q_SIGNALS:
    void request(CmdType cmd, const QString &id, const QVariantMap &param);
    void airplaneModeChanged(bool enabled);
    // clang-format off
    void networkNotify(const QString &inAppName, int replacesId, const QString &appIcon, const QString &summary, const QString &body, const QStringList &actions, const QVariantMap &hints, int expireTimeout);
    // clang-format on
    void languageChange(const QString &locale);
    void toControlCenter();
    void netCheckAvailableChanged(const bool &netCheckAvailable);
    void primaryConnectionTypeChanged(ConnectionType type);
    void showPasswordRevealButtonChanged();
    void vpnStatusChanged();

private:
    QScopedPointer<NetManagerPrivate> d_ptrNetManager;
    Q_DECLARE_PRIVATE_D(d_ptrNetManager, NetManager)
    Q_DISABLE_COPY(NetManager)
};
} // namespace network
} // namespace dde

Q_DECLARE_METATYPE(dde::network::NetManager::CmdType)

#endif //  NETMANAGER_H
