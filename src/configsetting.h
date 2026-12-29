// SPDX-FileCopyrightText: 2022 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CONFIGSETTING_H
#define CONFIGSETTING_H

#include <QObject>

namespace dde {
namespace network {

class ConfigSetting : public QObject
{
    Q_OBJECT

public:
    static ConfigSetting *instance();
    void alawaysLoadFromNM();               // 始终从NM中加载数据
    bool serviceFromNetworkManager() const; // 来源于NetworkManager的接口，如果是false，则从后端读取数据

    QStringList networkCheckerUrls() const; // 网络检测地址，用于检测网络连通性
    bool enableConnectivity() const;        // 是否开启或者禁用前端检测网络连通性的功能
    bool supportCertifiedEscape() const;    // 默认是否支持是否回退到未经授权的网络
    bool showUnAuthorizeSwitch() const;     // 是否显示回退到未经授权的网络的开关
    int connectivityCheckInterval() const;  // 网络连通性检测时间间隔
    int wirelessScanInterval() const;       // 无线扫描间隔(ms)
    QString wpaEapAuthen() const;           // 企业网EAP认证方式
    QString wpaEapAuthmethod() const;       // 企业网内部认证方式
    bool networkAirplaneMode() const;       // 控制中心是否显示飞行模式模块
    bool enableAccountNetwork() const;
    bool enableEapInput() const;            // 点击未连接过的企业网是否弹出用户名和密码的输入
    bool dontSetIpIfConflict() const;       // 如果返回true，在手动设置IP之前检测当前IP是否冲突（浙商银行定制）
    bool showBrowserLink() const;           // 显示打开浏览器的文字链接
    QString browserUrl() const;             // 文字链接打开浏览器时默认网址
    bool nobindEthernetMacDefault() const;  // 控制中心添加有线连接默认选择不绑定网卡
    bool supportPortalPromp() const;        // 是否在任务栏给出
    bool disableConnectingAnimation() const; // 是否禁用连接动画
    bool disableAllNotify() const;           // 是否禁用所有网络通知
    bool inputPasswordByPopoutDialog() const; // 是否改用弹窗输入网络密码
    bool enablePasswordFlag() const;         // 是否启用密码选项下拉框
    bool showPasswordRevealButton() const;   // 是否显示密码明文查看按钮
    bool showWepOptions() const;             // 是否显示WEP安全选项
    int maxDnsCount() const;                 // DNS 输入框的最大数量
    int dadTimeout() const;                  // IPv4 DAD 超时时间(ms)，NM 仅实现 IPv4

signals:
    void checkUrlsChanged(const QStringList &);
    void enableConnectivityChanged(bool);
    void checkPortalChanged(bool);
    void connectivityCheckIntervalChanged(int);
    void wirelessScanIntervalChanged(int);
    void wpaEapAuthenChanged(const QString &);
    void wpaEapAuthmethodChanged(const QString &);
    void enableAirplaneModeChanged(bool);
    void supportCertifiedEscapeChanged(bool);
    void showUnAuthorizeSwitchChanged(bool);
    void showBrowserLinkChanged(bool);
    void browserUrlChanged(const QString &);
    void showPasswordRevealButtonChanged(bool);

private:
    explicit ConfigSetting(QObject *parent = nullptr);
    ~ConfigSetting();

private slots:
    void onValueChanged(const QString &key);

private:
    bool m_alwaysFromNM;
    bool m_loadServiceFromNM;
    bool m_enableConnectivity;
    bool m_supportCertifiedEscape;
    bool m_showUnAuthorizeSwitch;
    int m_connectivityCheckInterval;
    int m_wirelessScanInterval;
    QStringList m_networkUrls;
    QString m_wpaEapAuthen;
    QString m_wpaEapAuthmethod;
    bool m_networkAirplaneMode;
    bool m_enableAccountNetwork;
    bool m_enableEapInput;
    bool m_dontSetIpIfConflict;
    bool m_showBrowserLink;
    QString m_browserUrl;
    bool m_nobindEthernetMacDefault;
    QString m_portalProcessMode;
    bool m_disableConnectingAnimation;
    bool m_disableAllNotify;
    bool m_inputPasswordByPopoutDialog;
    bool m_enablePasswordFlag;
    bool m_showPasswordRevealButton;
    bool m_showWepOptions;
    int m_maxDnsCount;
    int m_dadTimeout;
};

} // namespace network
} // namespace dde

#endif // CONFIGSETTING_H
