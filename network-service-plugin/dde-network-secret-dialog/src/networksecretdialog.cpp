// SPDX-FileCopyrightText: 2011 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "networksecretdialog.h"

#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QGridLayout>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShowEvent>

DWIDGET_USE_NAMESPACE

const QMap<QString, QString> ConnTypeIconKeyMap{
    { "802-3-ethernet", "network-wired" },
    { "802-11-wireless", "notification-network-wireless-full" },
    { "vpn", "network-vpn" },
    { "pppoe", "network-wired" },
};

NetworkSecretDialog::NetworkSecretDialog(const QJsonDocument &jsonDoc, QWidget *parent)
    : DDialog(parent)
    , m_secretKeyStrMap({
              { "psk", tr("Password") },
              { "wep-key0", tr("Key") },
              { "wep-key1", tr("Key") },
              { "wep-key2", tr("Key") },
              { "wep-key3", tr("key") },
              { "leap-password", "unknown" },
              { "password", tr("Password") },
              { "password-raw", "unknown" },
              { "ca-cert-password", "unknown" },
              { "client-cert-password", "unknown" },
              { "phase2-ca-cert-password", "unknown" },
              { "phase2-client-cert-password", "unknown" },
              { "private-key-password", tr("Private Pwd") },
              { "phase2-private-key-password", "unknown" },
              { "pin", "unknown" },
              { "proxy-password", tr("Proxy Password") },
              { "IPSec secret", tr("Password") },
              { "Xauth password", tr("Group Password") },
              { "cert-pass", tr("Private Pwd") },
      })
    , m_propMap({
              { "identity", tr("Username") },
      })
    , m_allInputValid(false)
{
    parseJsonData(jsonDoc);
    initUI();
}

void NetworkSecretDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        // override the return code when ESC key pressed
        qApp->exit(1);
    }

    DDialog::keyPressEvent(event);
}

void NetworkSecretDialog::showEvent(QShowEvent *event)
{
    DDialog::showEvent(event);

    // Focus requests issued before the window is mapped are dropped on
    // Wayland, which can leave the dialog without keyboard focus so that
    // modifier state (Shift) is never delivered to it. Activate the window
    // and move the focus into the first password field once it is shown.
    activateWindow();
    for (DLineEdit *lineEdit : m_lineEditList) {
        if (qobject_cast<DPasswordEdit *>(lineEdit)) {
            lineEdit->lineEdit()->setFocus(Qt::ActiveWindowFocusReason);
            return;
        }
    }
    if (!m_lineEditList.isEmpty()) {
        m_lineEditList.first()->lineEdit()->setFocus(Qt::ActiveWindowFocusReason);
    }
}

bool NetworkSecretDialog::eventFilter(QObject *watched, QEvent *event)
{
    // On some platforms (e.g. Fedora, where the dialog is spawned by the
    // session daemon with a minimal environment) Shift+letter key events may
    // arrive with an empty QKeyEvent::text(), so the upper-case letter never
    // reaches the editor. Recover it from the key code and the modifiers.
    if (event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        QLineEdit *editor = qobject_cast<QLineEdit *>(watched);
        const Qt::KeyboardModifiers reserved = Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
        if (editor && keyEvent->text().isEmpty()
            && (keyEvent->modifiers() & reserved) == 0
            && keyEvent->modifiers().testFlag(Qt::ShiftModifier)
            && keyEvent->key() >= Qt::Key_A && keyEvent->key() <= Qt::Key_Z) {
            editor->insert(QString(QChar(keyEvent->key())));
            return true;
        }
    }

    return DDialog::eventFilter(watched, event);
}

bool NetworkSecretDialog::isWaylandSession()
{
    // The dialog is spawned by the session daemon, whose environment may not
    // carry XDG_SESSION_TYPE (e.g. systemd/D-Bus activated services on
    // Fedora), so prefer the platform name resolved by Qt itself.
    const QString platformName = QGuiApplication::platformName();
    if (platformName.startsWith(QLatin1String("wayland"))) {
        return true;
    }
    if (platformName == QLatin1String("xcb")) {
        return false;
    }

    const QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    if (sessionType.contains(QLatin1String("wayland"))) {
        return true;
    }
    if (sessionType.contains(QLatin1String("x11"))) {
        return false;
    }
    return !qEnvironmentVariableIsSet("DISPLAY") && qEnvironmentVariableIsSet("WAYLAND_DISPLAY");
}

void NetworkSecretDialog::parseJsonData(const QJsonDocument &jsonDoc)
{
    m_jsonObj = jsonDoc.object();
    m_connName = m_jsonObj.value("connId").toString();
    m_connType = m_jsonObj.value("connType").toString();
    m_connSettingName = m_jsonObj.value("settingName").toString();
    m_propsObj = m_jsonObj.value("props").toObject();
    for (auto secret : m_jsonObj.value("secrets").toArray()) {
        m_secretKeyList.append(secret.toString());
    }
}

void NetworkSecretDialog::initUI()
{
    setAccessibleName("NetworkSecretDialog");
    bool bWayland = isWaylandSession();
    if (bWayland) {
        // Treeland cannot attach Qt::Tool/Frameless windows as popups.  Use
        // a regular dialog so the password request is actually mapped.
        setWindowFlags(Qt::Dialog | Qt::WindowStaysOnTopHint);
    } else {
        setWindowFlags(Qt::WindowStaysOnTopHint | Qt::Tool);
    }

    setOnButtonClickedClose(false);
    setCloseButtonVisible(false);
    setTitle(tr("Password required to connect <font color=\"%1\">%2</font>").arg(palette().highlight().color().name(), m_connName));
    addSpacing(10);

    const auto ratio = qApp->devicePixelRatio();
    QPixmap iconPix = QIcon::fromTheme(ConnTypeIconKeyMap.value(m_connType, "network-wired")).pixmap(QSize(64, 64) / ratio);
    iconPix.setDevicePixelRatio(ratio);
    setIcon(iconPix);

    addButtons(QStringList() << tr("Cancel") << tr("Connect"));
    setDefaultButton(1);
    getButton(1)->setEnabled(false);

    QWidget *widget = new QWidget;
    widget->setAccessibleName("DialogContentWidget");
    QGridLayout *gridLayout = new QGridLayout;
    widget->setLayout(gridLayout);

    addContent(widget);

    for (int row = 0; row < m_secretKeyList.size(); ++row) {
        const QString &secret = m_secretKeyList.at(row);

        DLineEdit *lineEdit = nullptr;
        QString label;
        if (m_propMap.contains(secret)) {
            lineEdit = new DLineEdit();
            label = m_propMap.value(secret);
        } else {
            lineEdit = new DPasswordEdit();
            label = m_secretKeyStrMap.value(secret);
        }
        if (m_propsObj.contains(secret))
            lineEdit->setText(m_propsObj.value(secret).toString());
        lineEdit->setClearButtonEnabled(true);
        lineEdit->setCopyEnabled(false);
        lineEdit->setCutEnabled(false);
        lineEdit->setObjectName("SecretDialogLineEdit_" + secret);
        lineEdit->lineEdit()->installEventFilter(this);
        gridLayout->addWidget(new QLabel(label + ":"), row, 0);
        gridLayout->addWidget(lineEdit, row, 1);
        m_lineEditList.append(lineEdit);

        if (qobject_cast<DPasswordEdit *>(lineEdit)) {
            lineEdit->lineEdit()->setFocus();
        }

        connect(lineEdit, &DLineEdit::textChanged, this, &NetworkSecretDialog::checkInputValid);
    }

    connect(this, &NetworkSecretDialog::buttonClicked, this, &NetworkSecretDialog::onButtonsClicked);
}

void NetworkSecretDialog::onButtonsClicked(int index, const QString &text)
{
    Q_UNUSED(text);

    if (index == 0) {
        qApp->exit(1);
    } else {
        submit();
    }
}

void NetworkSecretDialog::submit()
{
    if (m_allInputValid) {
        QJsonObject resultJsonObj;
        QJsonArray secretsJsonArray;
        for (auto lineEdit : m_lineEditList) {
            secretsJsonArray.append(lineEdit->text());
        }
        resultJsonObj.insert("secrets", secretsJsonArray);

        QFile file;
        if (!file.open(stdout, QFile::WriteOnly)) {
            qWarning() << "Open stdout failed";
            qApp->exit(-4);
        }
        file.write(QJsonDocument(resultJsonObj).toJson());
        file.flush();
        file.close();
        reject();
    } else {
        qDebug() << "Some input is invalid";
        m_lineEditList.at(0)->showAlertMessage(tr("Wrong password, please enter again!"), -1);
        m_lineEditList.at(0)->setAlert(true);
    }
}

void NetworkSecretDialog::checkInputValid()
{
    bool allValid = true;

    m_lineEditList.at(0)->hideAlertMessage();
    for (int i = 0; i < m_secretKeyList.size(); ++i) {
        DLineEdit *const lineEdit = m_lineEditList.at(i);
        if (!passwordIsValid(lineEdit->text(), m_secretKeyList.at(i))) {
            allValid = false;
            lineEdit->setAlert(true);
        } else {
            lineEdit->setAlert(false);
        }
    }

    m_allInputValid = allValid;

    getButton(1)->setEnabled(m_allInputValid);
}

bool NetworkSecretDialog::passwordIsValid(const QString &text, const QString &secretKey)
{
    bool valid = true;

    if (secretKey.startsWith("wep")) {
        valid = wepKeyIsValid(text, WepKeyType::Hex);
    } else if (secretKey == "psk") {
        valid = wpaPskIsValid(text);
    } else {
        valid = !text.isEmpty();
    }

    return valid;
}

bool NetworkSecretDialog::wepKeyIsValid(const QString &key, WepKeyType type)
{
    if (key.isEmpty()) {
        return false;
    }

    const int keylen = key.length();

    if (type != WepKeyType::NotSpecified) {
        if (type == WepKeyType::Hex) {
            return true;
        } else if (type == WepKeyType::Passphrase) {
            if (!keylen || keylen > 64) {
                return false;
            }

            return true;
        }
    }

    return false;
}

bool NetworkSecretDialog::wpaPskIsValid(const QString &psk)
{
    if (psk.isEmpty()) {
        return false;
    }

    const int psklen = psk.length();

    if (psklen < 8 || psklen > 64) {
        return false;
    }

    if (psklen == 64) {
        /* Hex PSK */
        for (int i = 0; i < psklen; ++i) {
            if (!psk.at(i).isLetterOrNumber()) {
                return false;
            }
        }
    }

    return true;
}
