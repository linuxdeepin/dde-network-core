// SPDX-FileCopyrightText: 2024 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick 2.15
import QtQuick.Controls 2.15

import org.deepin.dtk 1.0 as D

import org.deepin.dcc 1.0
import org.deepin.dcc.network 1.0

DccTitleObject {
    id: root
    property var config: null
    property string connectionUuid: ""
    property string itemId: ""
    property string pwdState: "NoSecret"
    property string pwdStr: ""
    property bool secretHasSaved: false
    property int secretResetToken: 0
    property bool secretFetching: false

    property string errorKey: ""
    signal editClicked

    function setConfig(c) {
        errorKey = ""
        root.config = c !== undefined ? c : {}
        let flags = root.config.hasOwnProperty("password-flags") ? root.config["password-flags"] : 0
        root.secretHasSaved = !isNewConnection() && flags !== NetType.SecretFlagNotSaved
        root.pwdState = root.secretHasSaved ? "HasSecretNotFetched" : "NoSecret"
        root.pwdStr = ""
        root.secretResetToken++
    }
    function syncConfigPassword(state, text) {
        root.pwdState = state
        root.pwdStr = text
        if (state === "SecretFetched" || state === "SecretModified") {
            root.config.password = text
        } else {
            delete root.config.password
        }
    }
    function getConfig() {
        if (root.pwdState === "SecretFetched" || root.pwdState === "SecretModified") {
            root.config.password = root.pwdStr
        } else {
            delete root.config.password
        }
        return root.config
    }
    function checkInput() {
        if (!root.config.hasOwnProperty("username") || root.config.username.trim().length === 0) {
            errorKey = "username"
            return false
        }
        let needCheck = root.pwdState === "NoSecret" || root.pwdState === "SecretModified" || root.pwdState === "SecretFetched"
        if (needCheck && (!root.config.hasOwnProperty("password") || root.config.password.length === 0)) {
            errorKey = "password"
            return false
        }
        return true
    }

    name: "pppoeTitle"
    displayName: qsTr("PPPoE")
    canSearch: false
    DccObject {
        name: "pppoeGroup"
        parentName: root.parentName
        weight: root.weight + 20
        pageType: DccObject.Item
        enabled: !root.secretFetching
        page: DccGroupView {}
        DccObject {
            name: "username"
            parentName: root.parentName + "/pppoeGroup"
            displayName: qsTr("Username")
            canSearch: false
            weight: 10
            pageType: DccObject.Editor
            page: D.LineEdit {
                Accessible.id: "SectionPPPOE_LineEdit"
                placeholderText: qsTr("Required")
                text: root.config.hasOwnProperty("username") ? root.config.username : ""
                showAlert: errorKey === dccObj.name
                alertDuration: 2000
                onTextChanged: {
                    if (showAlert) {
                        errorKey = ""
                    }
                    if (root.config.username !== text) {
                        root.config.username = text
                        root.editClicked()
                    }
                }
                onShowAlertChanged: {
                    if (showAlert) {
                        DccApp.showPage(dccObj)
                        forceActiveFocus()
                    }
                }
            }
        }
        DccObject {
            name: "service"
            parentName: root.parentName + "/pppoeGroup"
            displayName: qsTr("Service")
            canSearch: false
            weight: 20
            pageType: DccObject.Editor
            page: D.LineEdit {
                Accessible.id: "SectionPPPOE_LineEdit"
                text: root.config.hasOwnProperty("service") ? root.config.service : ""
                onTextChanged: {
                    if (root.config.service !== text) {
                        root.config.service = text
                        root.editClicked()
                    }
                }
            }
        }
        DccObject {
            name: "password"
            parentName: root.parentName + "/pppoeGroup"
            displayName: qsTr("Password")
            canSearch: false
            weight: 30
            pageType: DccObject.Editor
            page: NetPasswordEdit {
                objectName: "Password"
                Accessible.role: Accessible.EditableText
                dataItem: root
                connectionUuid: root.connectionUuid
                itemId: root.itemId
                settingName: "pppoe"
                secretKey: "password"
                initialHasSaved: root.secretHasSaved
                initialText: root.pwdState === "SecretModified" || root.pwdState === "SecretFetched" ? root.pwdStr : ""
                resetToken: root.secretResetToken
                onFetchingChanged: root.secretFetching = fetching
                onSecretStateUpdated: function(state, text) {
                    root.syncConfigPassword(state, text)
                }
            }
        }
    }
}
