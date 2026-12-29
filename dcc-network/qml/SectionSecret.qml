// SPDX-FileCopyrightText: 2024 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import Qt.labs.platform 1.1
import QtQml.Models

import org.deepin.dtk 1.0 as D

import org.deepin.dcc 1.0
import org.deepin.dcc.network 1.0
import "NetUtils.js" as NetUtils

DccTitleObject {
    id: root
    property var configWSecurity: ({})
    property var config802_1x: ({})
    property int type: NetType.WiredItem
    property string eapType: "peap"
    property int pwdFlays: 0
    property string keyMgmt: ""
    property string pwdState: "NoSecret"
    property string secretSetting: "802-11-wireless-security"
    property string secretKey: "psk"
    property bool secretHasSaved: false
    property string connectionUuid: ""
    property int wepKeyType: 2
    property string itemId: ""
    property bool secretFetching: false
    // 用户输入/已获取的密码缓存，key 为 settingName + secretKey
    property var userInputPasswordMap: ({})
    property int secretResetToken: 0

    property string errorKey: ""
    signal editClicked

    readonly property string pwdStr: userInputPasswordMap[cacheKey(secretSetting, secretKey)] || ""

    function cacheKey(setting, key) {
        return setting + ":" + key
    }
    function isNewConnection() {
        return connectionUuid === "" || connectionUuid === "{00000000-0000-0000-0000-000000000000}"
    }

    // 根据当前安全类型/EAP 类型确定密码字段与是否已有保存密码（不取明文）
    function refreshSecretTarget() {
        let flags = 0
        let hasKey = false
        switch (root.keyMgmt) {
        case "none":
            secretSetting = "802-11-wireless-security"
            secretKey = "wep-key0"
            root.wepKeyType = root.configWSecurity.hasOwnProperty("wep-key-type") ? root.configWSecurity["wep-key-type"] : 2
            flags = root.configWSecurity.hasOwnProperty("wep-key-flags") ? root.configWSecurity["wep-key-flags"] : 0
            hasKey = true
            break
        case "wpa-psk":
        case "sae":
            secretSetting = "802-11-wireless-security"
            secretKey = "psk"
            flags = root.configWSecurity.hasOwnProperty("psk-flags") ? root.configWSecurity["psk-flags"] : 0
            hasKey = true
            break
        case "wpa-eap":
            secretSetting = "802-1x"
            if (root.eapType === "tls") {
                secretKey = "private-key-password"
                flags = root.config802_1x.hasOwnProperty("private-key-password-flags") ? root.config802_1x["private-key-password-flags"] : 0
            } else {
                secretKey = "password"
                flags = root.config802_1x.hasOwnProperty("password-flags") ? root.config802_1x["password-flags"] : 0
            }
            hasKey = true
            break
        default:
            secretSetting = ""
            secretKey = ""
            break
        }
        root.pwdFlays = flags
        let isNotSaved = (flags === NetType.SecretFlagNotSaved)
        root.secretHasSaved = hasKey && !isNewConnection() && !isNotSaved
        if (userInputPasswordMap.hasOwnProperty(cacheKey(secretSetting, secretKey))) {
            root.pwdState = "SecretModified"
        } else {
            root.pwdState = root.secretHasSaved ? "HasSecretNotFetched" : "NoSecret"
            delete userInputPasswordMap[cacheKey(secretSetting, secretKey)]
            userInputPasswordMap = userInputPasswordMap
        }
        root.secretResetToken++
    }

    function secretStateUpdated(state, text) {
        let key = cacheKey(secretSetting, secretKey)
        root.pwdState = state
        if (state === "SecretFetched" || state === "SecretModified") {
            userInputPasswordMap[key] = text
        } else {
            delete userInputPasswordMap[key]
        }
        userInputPasswordMap = userInputPasswordMap
    }

    function setConfigWSecurity(c) {
        errorKey = ""
        // 重新加载配置时丢弃上一次未保存的用户输入/已获取明文
        root.userInputPasswordMap = ({})
        if (c) {
            root.configWSecurity = c
            root.keyMgmt = root.configWSecurity.hasOwnProperty("key-mgmt") ? root.configWSecurity["key-mgmt"] : ""
        } else {
            root.configWSecurity = {}
            root.keyMgmt = ""
        }
        root.refreshSecretTarget()
    }
    function getConfigWSecurity(c) {
        let config = {}
        let includePassword = root.pwdState === "SecretFetched" || root.pwdState === "SecretModified"
        switch (root.keyMgmt) {
        case "none":
            config["key-mgmt"] = root.keyMgmt
            if (includePassword)
                config["wep-key0"] = pwdStr
            config["wep-key-flags"] = root.pwdFlays
            config["wep-key-type"] = root.wepKeyType
            config["auth-alg"] = root.configWSecurity["auth-alg"]
            break
        case "wpa-psk":
        case "sae":
            config["key-mgmt"] = root.keyMgmt
            if (includePassword)
                config["psk"] = pwdStr
            config["psk-flags"] = root.pwdFlays
            break
        case "wpa-eap":
            config["key-mgmt"] = root.keyMgmt
            break
        default:
            return undefined
        }
        return config
    }

    function setConfig802_1x(c) {
        errorKey = ""
        if (root.keyMgmt === "" && c !== undefined) {
            root.keyMgmt = "wpa-eap"
        }
        switch (root.keyMgmt) {
        case "wpa-eap":
            root.config802_1x = c ? c : {}
            root.eapType = "peap"
            if (root.config802_1x && root.config802_1x.hasOwnProperty("eap") && root.config802_1x.eap.length > 0) {
                root.eapType = root.config802_1x["eap"][0]
            }
            break
        case "":
            // 无密码
            root.config802_1x = {}
            root.eapType = dccData.manager.wpaEapAuthen()
            break
        default:
            root.config802_1x = {}
            root.eapType = dccData.manager.wpaEapAuthen()
            break
        }
        root.refreshSecretTarget()
    }

    function getConfig802_1x() {
        let saveConfig = {}
        if (root.keyMgmt === "wpa-eap") {
            saveConfig.eap = [root.eapType]
            let includePassword = root.pwdState === "SecretFetched" || root.pwdState === "SecretModified"
            switch (root.eapType) {
            case "tls":
                saveConfig["identity"] = root.config802_1x["identity"]
                saveConfig["private-key-password-flags"] = root.pwdFlays
                if (includePassword)
                    saveConfig["private-key-password"] = pwdStr
                // 证书路径需要以 file:// 前缀并以 \0 结尾，否则会被 NetworkManager 当作 blob 数据
                if (root.config802_1x.hasOwnProperty("private-key") && root.config802_1x["private-key"] !== "") {
                    saveConfig["private-key"] = NetUtils.strToNmPathByteArray(root.config802_1x["private-key"])
                }
                if (root.config802_1x.hasOwnProperty("ca-cert") && root.config802_1x["ca-cert"] !== "") {
                    saveConfig["ca-cert"] = NetUtils.strToNmPathByteArray(root.config802_1x["ca-cert"])
                }
                if (root.config802_1x.hasOwnProperty("client-cert") && root.config802_1x["client-cert"] !== "") {
                    saveConfig["client-cert"] = NetUtils.strToNmPathByteArray(root.config802_1x["client-cert"])
                }
                break
            case "md5":
            case "leap":
                saveConfig["identity"] = root.config802_1x["identity"]
                saveConfig["password-flags"] = root.pwdFlays
                if (includePassword)
                    saveConfig["password"] = pwdStr
                break
            case "fast":
                saveConfig["identity"] = root.config802_1x["identity"]
                saveConfig["password-flags"] = root.pwdFlays
                if (includePassword)
                    saveConfig["password"] = pwdStr
                saveConfig["anonymous-identity"] = root.config802_1x["anonymous-identity"]
                saveConfig["phase1-fast-provisioning"] = root.config802_1x["phase1-fast-provisioning"]
                if (root.config802_1x.hasOwnProperty("pac-file") && root.config802_1x["pac-file"] !== "") {
                    saveConfig["pac-file"] = root.config802_1x["pac-file"]
                }
                saveConfig["phase2-auth"] = root.config802_1x["phase2-auth"]
                break
            case "ttls":
                saveConfig["identity"] = root.config802_1x["identity"]
                saveConfig["password-flags"] = root.pwdFlays
                if (includePassword)
                    saveConfig["password"] = pwdStr
                saveConfig["anonymous-identity"] = root.config802_1x["anonymous-identity"]
                if (root.config802_1x.hasOwnProperty("ca-cert") && root.config802_1x["ca-cert"] !== "") {
                    saveConfig["ca-cert"] = NetUtils.strToNmPathByteArray(root.config802_1x["ca-cert"])
                }
                saveConfig["phase2-auth"] = root.config802_1x["phase2-auth"]
                break
            case "peap":
                saveConfig["identity"] = root.config802_1x["identity"]
                saveConfig["password-flags"] = root.pwdFlays
                if (includePassword)
                    saveConfig["password"] = pwdStr
                saveConfig["anonymous-identity"] = root.config802_1x["anonymous-identity"]
                if (root.config802_1x.hasOwnProperty("ca-cert") && root.config802_1x["ca-cert"] !== "") {
                    saveConfig["ca-cert"] = NetUtils.strToNmPathByteArray(root.config802_1x["ca-cert"])
                }
                saveConfig["phase1-peapver"] = root.config802_1x["phase1-peapver"]
                saveConfig["phase2-auth"] = root.config802_1x["phase2-auth"]
                break
            }
        } else {
            // delete saveConfig
            return undefined
        }

        return saveConfig
    }
    function checkInput() {
        errorKey = ""
        let needPasswordCheck = root.pwdState === "SecretModified" || root.pwdState === "SecretFetched" || root.pwdState === "NoSecret"
        switch (root.keyMgmt) {
        case "none":
            if (root.pwdFlays !== NetType.SecretFlagNotSaved && needPasswordCheck && !dccData.CheckPasswordValid("wep-key0", pwdStr)) {
                errorKey = "password"
                return false
            }
            break
        case "wpa-psk":
        case "sae":
            if (root.pwdFlays !== NetType.SecretFlagNotSaved && needPasswordCheck && !dccData.CheckPasswordValid("psk", pwdStr)) {
                errorKey = "password"
                return false
            }
            break
        case "wpa-eap":
            console.log("identity", root.config802_1x["identity"], typeof root.config802_1x["identity"])
            if (!root.config802_1x["identity"] || root.config802_1x["identity"] === "") {
                errorKey = "identity"
                return false
            }
            if (root.pwdFlays !== NetType.SecretFlagNotSaved && needPasswordCheck && !dccData.CheckPasswordValid("password", pwdStr)) {
                errorKey = "password"
                return false
            }
            switch (root.eapType) {
            case "tls":
                if (!root.config802_1x["private-key"] || root.config802_1x["private-key"] === "") {
                    errorKey = "private-key"
                    return false
                }
                if (!root.config802_1x["client-cert"] || root.config802_1x["client-cert"] === "") {
                    errorKey = "client-cert"
                    return false
                }
                break
            default:
                break
            }
            break
        default:
            return true
        }
        return true
    }

    function removeTrailingNull(str) {
        return NetUtils.nmPathToString(str)
    }

    name: "secretTitle"
    displayName: qsTr("Security")
    canSearch: false
    ListModel {
        id: eapModelWired
        ListElement {
            text: "TLS"
            value: "tls"
        }
        ListElement {
            text: "MD5"
            value: "md5"
        }
        ListElement {
            text: "FAST"
            value: "fast"
        }
        ListElement {
            text: qsTr("Tunneled TLS")
            value: "ttls"
        }
        ListElement {
            text: qsTr("Protected EAP")
            value: "peap"
        }
    }
    ListModel {
        id: eapModelWireless
        ListElement {
            text: "TLS"
            value: "tls"
        }
        ListElement {
            text: "LEAP"
            value: "leap"
        }
        ListElement {
            text: "FAST"
            value: "fast"
        }
        ListElement {
            text: qsTr("Tunneled TLS")
            value: "ttls"
        }
        ListElement {
            text: qsTr("Protected EAP")
            value: "peap"
        }
    }
    ListModel {
        id: fastAuthModel
        ListElement {
            text: "GTC"
            value: "gtc"
        }
        ListElement {
            text: "MSCHAPV2"
            value: "mschapv2"
        }
    }
    ListModel {
        id: ttlsAuthModel
        ListElement {
            text: "PAP"
            value: "pap"
        }
        ListElement {
            text: "MSCHAP"
            value: "mschap"
        }
        ListElement {
            text: "MSCHAPV2"
            value: "mschapv2"
        }
        ListElement {
            text: "CHAP"
            value: "chap"
        }
    }
    ListModel {
        id: peapAuthModel
        ListElement {
            text: "GTC"
            value: "gtc"
        }
        ListElement {
            text: "MD5"
            value: "md5"
        }
        ListElement {
            text: "MSCHAPV2"
            value: "mschapv2"
        }
    }
    DccObject {
        name: "secretGroup"
        parentName: root.parentName
        weight: root.weight + 20
        canSearch: false
        pageType: DccObject.Item
        enabled: !root.secretFetching
        page: DccGroupView {}
        DccObject {
            name: "securityType"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Security")
            canSearch: false
            weight: 10
            visible: root.type === NetType.WirelessItem || root.type === NetType.WirelessHiddenItem
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox"
                flat: true
                textRole: "text"
                valueRole: "value"
                model: {
                    let items = [{
                            "text": qsTr("None"),
                            "value": ""
                        }]
                    // 当前连接已是 WEP 时仍需展示该选项，避免下拉框显示为空
                    if (dccData.manager.showWepOptions() || root.keyMgmt === "none") {
                        items.push({
                            "text": qsTr("WEP"),
                            "value": "none"
                        })
                    }
                    items.push({
                        "text": qsTr("WPA/WPA2 Personal"),
                        "value": "wpa-psk"
                    }, {
                        "text": qsTr("WPA/WPA2 Enterprise"),
                        "value": "wpa-eap"
                    }, {
                        "text": qsTr("WPA3 Personal"),
                        "value": "sae"
                    })
                    return items
                }
                currentIndex: indexOfValue(root.keyMgmt)
                onActivated: {
                    root.keyMgmt = currentValue
                    root.refreshSecretTarget()
                    root.editClicked()
                }
                Component.onCompleted: {
                    currentIndex = indexOfValue(root.keyMgmt)
                }
            }
        }
        DccObject {
            name: "security"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Security")
            canSearch: false
            weight: 20
            visible: root.type === NetType.WiredItem
            pageType: DccObject.Editor
            page: D.Switch {
                Accessible.id: "SectionSecret_Switch"
                objectName: "SectionSecret_Switch"
                checked: root.keyMgmt === "wpa-eap"
                onClicked: {
                    if ((root.keyMgmt === "wpa-eap") !== checked) {
                        root.keyMgmt = checked ? "wpa-eap" : ""
                        root.refreshSecretTarget()
                        root.editClicked()
                    }
                }
            }
        }
        DccObject {
            name: "eapAuth"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("EAP Auth")
            canSearch: false
            weight: 30
            visible: root.keyMgmt === "wpa-eap"
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_2"
                flat: true
                textRole: "text"
                valueRole: "value"
                currentIndex: indexOfValue(root.eapType)
                onActivated: {
                    root.eapType = currentValue
                    root.refreshSecretTarget()
                    root.editClicked()
                }
                model: root.type === NetType.WiredItem ? eapModelWired : eapModelWireless
                Component.onCompleted: {
                    currentIndex = indexOfValue(root.eapType)
                }
            }
        }
        DccObject {
            name: "identity"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Identity")
            canSearch: false
            weight: 40
            visible: root.keyMgmt === "wpa-eap"
            pageType: DccObject.Editor
            page: D.LineEdit {
                Accessible.id: "SectionSecret_LineEdit"
                placeholderText: qsTr("Required")
                text: root.config802_1x && root.config802_1x.hasOwnProperty("identity") ? root.config802_1x.identity : ""
                onTextChanged: {
                    if (showAlert) {
                        errorKey = ""
                    }
                    if (root.config802_1x.identity !== text) {
                        root.config802_1x.identity = text
                        root.editClicked()
                    }
                }
                showAlert: errorKey === dccObj.name
                alertDuration: 2000
                onShowAlertChanged: {
                    if (showAlert) {
                        DccApp.showPage(dccObj)
                        forceActiveFocus()
                    }
                }
            }
        }
        DccObject {
            name: "pwdOptions"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Pwd Options")
            canSearch: false
            weight: 50
            visible: root.keyMgmt !== ""
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_3"
                flat: true
                enabled: dccData.manager.enablePasswordFlag()
                textRole: "text"
                valueRole: "value"
                model: [{
                        "text": qsTr("Save password for this user"),
                        "value": 1
                    }, {
                        "text": qsTr("Save password for all users"),
                        "value": 0
                    }, {
                        "text": qsTr("Ask me always"),
                        "value": 2
                    }]
                currentIndex: indexOfValue(root.pwdFlays)
                onActivated: {
                    root.pwdFlays = currentValue
                    root.editClicked()
                }
                Component.onCompleted: {
                    currentIndex = indexOfValue(root.pwdFlays)
                }
            }
        }
        DccObject {
            name: "password"
            parentName: root.parentName + "/secretGroup"
            displayName: root.keyMgmt === "none" ? qsTr("Key") : (root.eapType === "tls" ? qsTr("Private Pwd") : qsTr("Password"))
            canSearch: false
            weight: 60
            visible: root.keyMgmt !== "" && root.pwdFlays !== NetType.SecretFlagNotSaved
            pageType: DccObject.Editor
            page: NetPasswordEdit {
                id: pwdEditor
                objectName: "RootPwdStr"
                Accessible.role: Accessible.EditableText
                dataItem: root
                connectionUuid: root.connectionUuid
                itemId: root.itemId
                settingName: root.secretSetting
                secretKey: root.secretKey
                initialHasSaved: root.secretHasSaved
                initialText: root.pwdState === "SecretModified" || root.pwdState === "SecretFetched" ? root.pwdStr : ""
                resetToken: root.secretResetToken
                onFetchingChanged: root.secretFetching = fetching
                onSecretStateUpdated: function(state, text) {
                    root.secretStateUpdated(state, text)
                }
            }
        }
        DccObject {
            name: "Authentication"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Authentication")
            canSearch: false
            weight: 70
            visible: root.keyMgmt === "none"
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_4"
                flat: true
                textRole: "text"
                valueRole: "value"
                model: [{
                        "text": qsTr("Shared key"),
                        "value": "shared"
                    }, {
                        "text": qsTr("Open system"),
                        "value": "open"
                    }]
                currentIndex: root.configWSecurity && root.configWSecurity.hasOwnProperty("auth-alg") ? indexOfValue(root.configWSecurity["auth-alg"]) : 0
                onActivated: {
                    root.configWSecurity["auth-alg"] = currentValue
                    root.editClicked()
                }
                Component.onCompleted: {
                    currentIndex = root.configWSecurity && root.configWSecurity.hasOwnProperty("auth-alg") ? indexOfValue(root.configWSecurity["auth-alg"]) : 0
                }
            }
        }
        DccObject {
            name: "private-key"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Private Key")
            canSearch: false
            weight: 80
            visible: root.keyMgmt === "wpa-eap" && root.eapType === "tls"
            pageType: DccObject.Editor
            page: NetFileChooseEdit {
                objectName: "PrivateKey"
                Accessible.role: Accessible.EditableText
                dataItem: root
                placeholderText: qsTr("Required")
                text: root.config802_1x && root.config802_1x.hasOwnProperty("private-key") ? removeTrailingNull(root.config802_1x["private-key"]) : ""
                onTextUpdated: root.config802_1x["private-key"] = text
            }
        }
        DccObject {
            name: "anonymousID"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Anonymous ID")
            canSearch: false
            weight: 90
            visible: root.keyMgmt === "wpa-eap" && (root.eapType === "fast" || root.eapType === "ttls" || root.eapType === "peap")
            pageType: DccObject.Editor
            page: D.LineEdit {
                Accessible.id: "SectionSecret_LineEdit"
                text: root.config802_1x && root.config802_1x.hasOwnProperty("anonymous-identity") ? root.config802_1x["anonymous-identity"] : ""
                onTextChanged: {
                    if (root.config802_1x["anonymous-identity"] !== text) {
                        root.config802_1x["anonymous-identity"] = text
                        root.editClicked()
                    }
                }
            }
        }
        DccObject {
            name: "provisioning"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Provisioning")
            canSearch: false
            weight: 100
            visible: root.keyMgmt === "wpa-eap" && root.eapType === "fast"
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_5"
                flat: true
                textRole: "text"
                valueRole: "value"
                currentIndex: (root.config802_1x && root.config802_1x.hasOwnProperty("phase1-fast-provisioning")) ? indexOfValue(root.config802_1x["phase1-fast-provisioning"]) : 0
                onActivated: {
                    root.config802_1x["phase1-fast-provisioning"] = currentValue
                    root.editClicked()
                }
                Component.onCompleted: {
                    currentIndex = (root.config802_1x && root.config802_1x.hasOwnProperty("phase1-fast-provisioning")) ? indexOfValue(root.config802_1x["phase1-fast-provisioning"]) : 0
                    if (!root.config802_1x.hasOwnProperty("phase1-fast-provisioning")) {
                        root.config802_1x["phase1-fast-provisioning"] = currentValue
                    }
                }
                model: [{
                        "text": qsTr("Disabled"),
                        "value": 0
                    }, {
                        "text": qsTr("Anonymous"),
                        "value": 1
                    }, {
                        "text": qsTr("Authenticated"),
                        "value": 2
                    }, {
                        "text": qsTr("Both"),
                        "value": 3
                    }]
            }
        }
        DccObject {
            name: "pac-file"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("PAC file")
            canSearch: false
            visible: root.keyMgmt === "wpa-eap" && root.eapType === "fast"
            weight: 110
            pageType: DccObject.Editor
            page: NetFileChooseEdit {
                objectName: "SectionSecret_NetFileChooseEdit"
                Accessible.role: Accessible.EditableText
                dataItem: root
                text: root.config802_1x && root.config802_1x.hasOwnProperty(dccObj.name) ? removeTrailingNull(root.config802_1x[dccObj.name]) : ""
                onTextUpdated: root.config802_1x[dccObj.name] = text
            }
        }
        DccObject {
            name: "ca-cert"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("CA Cert")
            canSearch: false
            weight: 120
            visible: root.keyMgmt === "wpa-eap" && (root.eapType === "tls" || root.eapType === "ttls" || root.eapType === "peap")
            pageType: DccObject.Editor
            page: NetFileChooseEdit {
                objectName: "SectionSecret_NetFileChooseEdit_2"
                Accessible.role: Accessible.EditableText
                dataItem: root
                text: root.config802_1x && root.config802_1x.hasOwnProperty(dccObj.name) ? removeTrailingNull(root.config802_1x[dccObj.name]) : ""
                onTextUpdated: root.config802_1x[dccObj.name] = text
            }
        }
        DccObject {
            name: "client-cert"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("User Cert")
            canSearch: false
            weight: 130
            visible: root.keyMgmt === "wpa-eap" && root.eapType === "tls"
            pageType: DccObject.Editor
            page: NetFileChooseEdit {
                objectName: "Required"
                Accessible.role: Accessible.EditableText
                dataItem: root
                placeholderText: qsTr("Required")
                text: root.config802_1x && root.config802_1x.hasOwnProperty(dccObj.name) ? removeTrailingNull(root.config802_1x[dccObj.name]) : ""
                onTextUpdated: root.config802_1x[dccObj.name] = text
            }
        }
        DccObject {
            name: "peapVersion"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("PEAP Version")
            canSearch: false
            weight: 140
            visible: root.keyMgmt === "wpa-eap" && root.eapType === "peap"
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_6"
                flat: true
                textRole: "text"
                valueRole: "value"
                currentIndex: (root.config802_1x && root.config802_1x.hasOwnProperty("phase1-peapver")) ? indexOfValue(root.config802_1x["phase1-peapver"]) : 0
                onActivated: {
                    root.config802_1x["phase1-peapver"] = currentValue
                    root.editClicked()
                }
                Component.onCompleted: {
                    currentIndex = (root.config802_1x && root.config802_1x.hasOwnProperty("phase1-peapver")) ? indexOfValue(root.config802_1x["phase1-peapver"]) : 0
                    if (!root.config802_1x.hasOwnProperty("phase1-peapver")) {
                        root.config802_1x["phase1-peapver"] = currentValue
                    }
                }
                model: [{
                        "text": qsTr("Automatic"),
                        "value": undefined
                    }, {
                        "text": qsTr("Version 0"),
                        "value": 0
                    }, {
                        "text": qsTr("Version 1"),
                        "value": 1
                    }]
            }
        }
        DccObject {
            name: "innerAuth"
            parentName: root.parentName + "/secretGroup"
            displayName: qsTr("Inner Auth")
            canSearch: false
            weight: 150
            visible: root.keyMgmt === "wpa-eap" && (root.eapType === "fast" || root.eapType === "ttls" || root.eapType === "peap")
            pageType: DccObject.Editor
            page: D.ComboBox {
                Accessible.id: "SectionSecret_ComboBox"
                objectName: "SectionSecret_ComboBox_7"
                flat: true
                textRole: "text"
                valueRole: "value"
                currentIndex: (root.config802_1x && root.config802_1x.hasOwnProperty("phase2-auth")) ? indexOfValue(root.config802_1x["phase2-auth"]) : 0
                onActivated: {
                    root.config802_1x["phase2-auth"] = currentValue
                    root.editClicked()
                }
                model: root.eapType === "peap" ? peapAuthModel : (root.eapType === "fast" ? fastAuthModel : ttlsAuthModel)
                Component.onCompleted: {
                    updateIndex()
                    if (!root.config802_1x.hasOwnProperty("phase2-auth")) {
                        root.config802_1x["phase2-auth"] = currentValue
                    }
                }
                function updateIndex() {
                    var cindex = (root.config802_1x && root.config802_1x.hasOwnProperty("phase2-auth")) ? indexOfValue(root.config802_1x["phase2-auth"]) : indexOfValue(dccData.manager.wpaEapAuthmethod().toLowerCase())
                    currentIndex = cindex < 0 ? 0 : cindex
                }
                Connections {
                    target: root
                    function onEapTypeChanged() {
                        updateIndex()
                    }
                }
            }
        }
    }
}
