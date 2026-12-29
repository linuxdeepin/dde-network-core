// SPDX-FileCopyrightText: 2024 - 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick 2.15
import QtQuick.Window 2.15

import org.deepin.dtk 1.0 as D

import org.deepin.dcc 1.0
import org.deepin.dcc.network 1.0
import "NetUtils.js" as NetUtils

D.PasswordEdit {
    id: control
    Accessible.id: "NetPasswordEdit_PasswordEdit"
    property var dataItem
    objectName: "PasswordEdit"
    property bool newInput: false
    property bool initialized: false
    // 内部同步文本/回填时置位，避免误触发用户修改逻辑
    property bool applying: false
    property bool fetching: false
    property bool windowLocked: false
    property string placeholder: "ENC:CRYPTO"
    // 状态机状态：NoSecret / HasSecretNotFetched / SecretInputting / SecretFetched / SecretModified
    property string secretState: "NoSecret"
    property string requestId: ""

    // 父组件传入：连接标识 + 设置/密码字段 + 初始是否已保存
    property string connectionUuid: ""
    property string settingName: ""
    property string secretKey: ""
    property string itemId: ""
    // 父组件每次重置状态（切换安全类型/重新加载配置）时递增
    property int resetToken: 0
    property bool initialHasSaved: false
    // 父组件用于同步"用户已输入但尚未保存"的值（切回该安全类型时恢复）
    property string initialText: ""
    // 普通密码（不走 NM 按需获取，如应用代理/系统代理密码）
    property bool plainMode: false
    // 弹窗内使用时告警不触发页面跳转
    property bool navigateOnAlert: true
    property string plainText: ""
    signal textUpdated
    signal secretStateUpdated(string state, string text)

    placeholderText: qsTr("Required")
    enabled: !fetching
    echoButtonVisible: dccData.manager.showPasswordRevealButton ? true : newInput
    readOnly: fetching
    showAlert: dataItem.errorKey === dccObj.name
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: {
            if (mouse.button === Qt.RightButton) {
                mouse.accepted = true
            }
        }
    }

    function updateState(state, value) {
        if (control.secretState === state && control.text === value)
            return
        control.applying = true
        control.secretState = state
        control.text = value
        control.newInput = value.length === 0
        control.applying = false
        control.secretStateUpdated(state, value)
    }

    // 聚焦时若显示的是占位符，清空占位符进入输入态（对应 v20 handleSecretFocusIn）
    function onFocusIn() {
        if (control.applying || control.fetching)
            return
        if (control.secretState === "HasSecretNotFetched") {
            control.applying = true
            control.secretState = "SecretInputting"
            control.text = ""
            control.newInput = true
            control.applying = false
        }
    }

    // 失焦时若处于输入态且未输入，恢复占位符（对应 v20 handleSecretFocusOut）
    function onFocusOut() {
        if (control.applying || control.fetching)
            return
        if (control.secretState === "SecretInputting" && control.text.length === 0) {
            control.applying = true
            control.secretState = "HasSecretNotFetched"
            control.text = control.placeholder
            control.newInput = false
            control.echoMode = TextInput.Password
            control.applying = false
        }
    }

    function lockWindow() {
        NetUtils.lockWindow(DccApp.mainWindow())
    }

    function unlockWindow() {
        NetUtils.unlockWindow(DccApp.mainWindow())
    }

    function cancelSecrets() {
        if (control.windowLocked) {
            control.windowLocked = false
            unlockWindow()
        }
        if (!control.fetching)
            return
        control.fetching = false
        dccData.exec(NetManager.CancelRequestSecrets, control.itemId, {
                         "requestId": control.requestId
                     })
        control.requestId = ""
    }


    function resetFromConfig() {
        cancelSecrets()
        control.fetching = false
        control.applying = true
        control.echoMode = TextInput.Password
        control.applying = false
        if (control.plainMode) {
            updateState(control.plainText.length > 0 ? "SecretModified" : "NoSecret", control.plainText)
        } else if (control.initialText.length > 0) {
            updateState("SecretFetched", control.initialText)
        } else if (control.initialHasSaved) {
            updateState("HasSecretNotFetched", control.placeholder)
        } else {
            updateState("NoSecret", "")
        }
    }

    function requestSecrets() {
        if (control.fetching)
            return
        if (connectionUuid === "" || connectionUuid === "{00000000-0000-0000-0000-000000000000}"
                || settingName === "" || secretKey === "")
            return
        control.fetching = true
        if (!control.windowLocked) {
            control.windowLocked = true
            lockWindow()
        }
        control.requestId = "req-" + Date.now() + "-" + Math.floor(Math.random() * 1000000)
        dccData.exec(NetManager.RequestSecrets, control.itemId, {
                         "uuid": control.connectionUuid,
                         "setting": control.settingName,
                         "keys": [control.secretKey],
                         "requestId": control.requestId
                     })
    }

    onResetTokenChanged: resetFromConfig()
    onEchoModeChanged: {
        if (control.applying)
            return
        if (control.secretState === "HasSecretNotFetched") {
            // 未获取密码前不允许显示占位符明文，始终回到掩码；仅首次触发取密
            control.applying = true
            control.echoMode = TextInput.Password
            control.applying = false
            if (!control.fetching) {
                requestSecrets()
            }
        }
    }
    onActiveFocusChanged: {
        if (activeFocus)
            onFocusIn()
        else
            onFocusOut()
    }
    onPlainTextChanged: {
        if (!initialized || !control.plainMode)
            return
        control.applying = true
        control.secretState = plainText.length > 0 ? "SecretModified" : "NoSecret"
        control.text = plainText
        control.newInput = plainText.length === 0
        control.applying = false
    }
    onTextChanged: {
        if (!initialized || control.applying)
            return
        if (showAlert) {
            dataItem.errorKey = ""
        }
        control.newInput = text.length === 0
        var nextState = control.secretState
        if (control.secretState === "HasSecretNotFetched") {
            // 用户直接输入（清除按钮/粘贴等也会触发空文本），转为输入态
            nextState = text.length === 0 ? "SecretInputting" : "SecretModified"
        } else if (control.secretState === "SecretInputting") {
            if (text.length > 0)
                nextState = "SecretModified"
        } else if (control.secretState === "SecretFetched" || control.secretState === "NoSecret") {
            nextState = "SecretModified"
        }
        if (nextState !== control.secretState) {
            control.secretState = nextState
            control.secretStateUpdated(nextState, text)
        } else {
            control.secretStateUpdated(nextState, text)
        }
        textUpdated()
        dataItem.editClicked()
    }
    alertDuration: 2000
    onShowAlertChanged: {
        if (showAlert && navigateOnAlert) {
            DccApp.showPage(dccObj)
            forceActiveFocus()
        }
    }
    Connections {
        target: DccApp
        function onActiveObjectChanged() {
            cancelSecrets()
        }
    }
    Connections {
        target: dccData
        function onRequest(cmd, id, param) {
            if (cmd !== NetManager.SecretsFetched || !control.fetching)
                return
            if (param.requestId !== control.requestId)
                return
            control.fetching = false
            if (control.windowLocked) {
                control.windowLocked = false
                unlockWindow()
            }
            if (param.success) {
                var secrets = param.secrets || {}
                var value = secrets.hasOwnProperty(control.secretKey) ? String(secrets[control.secretKey]) : ""
                control.applying = true
                control.echoMode = TextInput.Normal
                control.applying = false
                updateState("SecretFetched", value)
            } else {
                control.applying = true
                control.echoMode = TextInput.Password
                control.applying = false
            }
        }
    }
    Component.onCompleted: {
        resetFromConfig()
        initialized = true
    }
    Component.onDestruction: cancelSecrets()
    onVisibleChanged: {
        if (!visible)
            cancelSecrets()
    }
}
