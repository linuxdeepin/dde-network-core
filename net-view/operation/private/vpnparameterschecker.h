// SPDX-FileCopyrightText: 2025-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef VPNPARAMETERSCHECKER_H
#define VPNPARAMETERSCHECKER_H

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/GenericTypes>
#include <NetworkManagerQt/VpnSetting>

namespace dde {
namespace network {
class VPNParametersChecker
{
public:
    explicit VPNParametersChecker(const NetworkManager::Connection::Ptr &connection);
    virtual ~VPNParametersChecker();

    virtual bool isValid() const;

    static VPNParametersChecker *createVpnChecker(const NetworkManager::Connection::Ptr &connection);

protected:
    NMStringMap data() const;
    const NetworkManager::VpnSetting *setting() const;
    bool hasSecret(const QString &secretName) const;

private:
    NetworkManager::Connection::Ptr m_connection;
    NetworkManager::VpnSetting::Ptr m_vpnSetting;
};

class L2TPChecker : public VPNParametersChecker
{
public:
    explicit L2TPChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class PPTPChecker : public VPNParametersChecker
{
public:
    explicit PPTPChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class VPNCChecker : public VPNParametersChecker
{
public:
    explicit VPNCChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class OpenVPNChecker : public VPNParametersChecker
{
public:
    explicit OpenVPNChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;

private:
    bool tlsIsValid() const;
    bool passIsValid() const;
    bool passTlsValid() const;
    bool staticKeyIsValid() const;
};

class StrongSwanChecker : public VPNParametersChecker
{
public:
    explicit StrongSwanChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class OpenConnectChecker : public VPNParametersChecker
{
public:
    explicit OpenConnectChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class SSTPChecker : public VPNParametersChecker
{
public:
    explicit SSTPChecker(const NetworkManager::Connection::Ptr &connection);
    bool isValid() const override;
};

class DefaultChecker : public VPNParametersChecker
{
public:
    explicit DefaultChecker(bool defaultValue = false);
    bool isValid() const override;

private:
    bool m_defaultValue;
};
} // namespace network
} // namespace dde

#endif // VPNPARAMETERSCHECKER_H
