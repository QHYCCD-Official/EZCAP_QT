#include "mcpIpcServer.h"

#include "ezCap.h"
#include "myStruct.h"

#include <QLocalServer>
#include <QLocalSocket>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QDateTime>
#include <QCoreApplication>
#include <QDebug>
#include <QMetaObject>
#include <QPixmap>
#include <QDir>

#include "include/dllqhyccd.h"
#include "mainMenu.h"
#include "managementMenu.h"
#include "ui_managementMenu.h"
#include <QAction>

extern qhyccd_handle *camhandle;
extern QString g_mcpRequestedCamId;

McpIpcServer::McpIpcServer(EZCAP *mainWindow, QObject *parent)
    : QObject(parent),
      m_mainWindow(mainWindow),
      m_server(new QLocalServer(this))
{
    connect(m_server, &QLocalServer::newConnection,
            this, &McpIpcServer::onNewConnection);
}

bool McpIpcServer::start(const QString &serverName, QString *errorMessage)
{
    if (m_server->isListening()) {
        return true;
    }

    m_serverName = serverName;
    QLocalServer::removeServer(serverName);
    if (!m_server->listen(serverName)) {
        if (errorMessage) {
            *errorMessage = m_server->errorString();
        }
        return false;
    }
    return true;
}

void McpIpcServer::stop()
{
    if (!m_server->isListening()) {
        return;
    }
    m_server->close();
    if (!m_serverName.isEmpty()) {
        QLocalServer::removeServer(m_serverName);
    }
    m_buffers.clear();
}

bool McpIpcServer::isRunning() const
{
    return m_server->isListening();
}

bool McpIpcServer::isEnabledByArgs(const QStringList &args)
{
    return args.contains("--mcp-ipc");
}

bool McpIpcServer::isEnabledByEnv()
{
    return qEnvironmentVariableIsSet("EZCAP_MCP_IPC")
        && qgetenv("EZCAP_MCP_IPC") == "1";
}

QString McpIpcServer::defaultServerName()
{
    return QStringLiteral("ezcap_mcp");
}

void McpIpcServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QLocalSocket *socket = m_server->nextPendingConnection();
        if (!socket) {
            continue;
        }
        m_buffers.insert(socket, QByteArray());
        connect(socket, &QLocalSocket::readyRead,
                this, &McpIpcServer::onSocketReadyRead);
        connect(socket, &QLocalSocket::disconnected,
                this, &McpIpcServer::onSocketDisconnected);
    }
}

void McpIpcServer::onSocketReadyRead()
{
    QLocalSocket *socket = qobject_cast<QLocalSocket *>(sender());
    if (!socket) {
        return;
    }
    QByteArray &buffer = m_buffers[socket];
    buffer.append(socket->readAll());

    int newlineIndex = buffer.indexOf('\n');
    while (newlineIndex >= 0) {
        QByteArray line = buffer.left(newlineIndex);
        buffer.remove(0, newlineIndex + 1);
        handleLine(socket, line);
        newlineIndex = buffer.indexOf('\n');
    }
}

void McpIpcServer::onSocketDisconnected()
{
    QLocalSocket *socket = qobject_cast<QLocalSocket *>(sender());
    if (!socket) {
        return;
    }
    m_buffers.remove(socket);
    socket->deleteLater();
}

void McpIpcServer::handleLine(QLocalSocket *socket, const QByteArray &line)
{
    QByteArray trimmed = line.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(trimmed, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        QJsonObject error = makeError(-32700, QStringLiteral("Parse error"), QJsonValue(QJsonValue::Null));
        sendResponse(socket, error);
        return;
    }

    bool isNotification = false;
    int errorCode = 0;
    QString errorMessage;
    QJsonObject response = handleRequest(doc.object(), &isNotification, &errorCode, &errorMessage);
    if (isNotification) {
        return;
    }

    if (errorCode != 0) {
        QJsonObject error = makeError(errorCode, errorMessage, doc.object().value("id"));
        sendResponse(socket, error);
        return;
    }
    sendResponse(socket, response);
}

QJsonObject McpIpcServer::makeError(int code, const QString &message, const QJsonValue &id) const
{
    QJsonObject errorObject;
    errorObject.insert("code", code);
    errorObject.insert("message", message);

    QJsonObject response;
    response.insert("jsonrpc", "2.0");
    response.insert("id", id.isUndefined() ? QJsonValue() : id);
    response.insert("error", errorObject);
    return response;
}

QJsonObject McpIpcServer::handleRequest(const QJsonObject &request, bool *isNotification, int *errorCode, QString *errorMessage) const
{
    if (!request.contains("method") || !request.value("method").isString()) {
        if (errorCode) {
            *errorCode = -32600;
        }
        if (errorMessage) {
            *errorMessage = QStringLiteral("Invalid Request");
        }
        return QJsonObject();
    }

    QString method = request.value("method").toString();
    QJsonValue idValue = request.value("id");
    if (isNotification) {
        *isNotification = idValue.isUndefined();
    }

    if (m_mainWindow && m_mainWindow->fpgaUpgradeActive() &&
        method.startsWith(QLatin1String("camera.")) && method != QLatin1String("camera.status")) {
        if (errorCode)
            *errorCode = -32000;
        if (errorMessage)
            *errorMessage = QStringLiteral("FPGA upgrade in progress");
        return QJsonObject();
    }

    QJsonObject result;
    if (method == QLatin1String("app.ping")) {
        result.insert("status", "ok");
        result.insert("time", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    } else if (method == QLatin1String("app.info")) {
        result.insert("name", QCoreApplication::applicationName());
        result.insert("pid", static_cast<qint64>(QCoreApplication::applicationPid()));
        result.insert("qtVersion", QT_VERSION_STR);
        result.insert("buildTime", QStringLiteral(__DATE__ " " __TIME__));
        if (m_mainWindow) {
            result.insert("version", m_mainWindow->EZCAP_VER);
            result.insert("releaseTime", m_mainWindow->RELEASE_TIME);
        }
    } else if (method == QLatin1String("camera.status")) {
        result.insert("connected", ix.isConnected);
        result.insert("camId", ix.CamID);
        result.insert("camModel", ix.CamModel);
        result.insert("cameraState", ix.cameraState);
        result.insert("workMode", ix.workMode);
        result.insert("fps", ix.fps);
        result.insert("liveMode", ix.onLiveMode);
    } else if (method == QLatin1String("camera.list")) {
        QJsonArray cams;
        if (libqhyccd) {
            int num = 0;
            if (libqhyccd->ScanQHYCCD) {
                num = (int)libqhyccd->ScanQHYCCD();
            }
            for (int i = 0; i < num; ++i) {
                char id[128] = {0};
                if (libqhyccd->GetQHYCCDId && libqhyccd->GetQHYCCDId(i, id) == QHYCCD_SUCCESS) {
                    cams.append(QString::fromLatin1(id));
                }
            }
            result.insert("scanCount", num);
        }
        result.insert("cameras", cams);
        result.insert("connected", ix.isConnected);
        result.insert("camId", ix.CamID);
    } else if (method == QLatin1String("camera.connect")) {
        QJsonObject p = request.value("params").toObject();
        const QString mode = p.value("mode").toString(QStringLiteral("single")).toLower();
        const bool isLive = (mode == QLatin1String("live") || mode == QLatin1String("continuous"));
        bool invoked = false;
        if (mainMenuBar) {
            QAction *act = isLive ? mainMenuBar->actCntLive : mainMenuBar->actConnect;
            if (act) {
                act->trigger();
                invoked = true;
            }
        }
        result.insert("invoked", invoked);
        result.insert("mode", isLive ? QStringLiteral("live") : QStringLiteral("single"));
        result.insert("connected", ix.isConnected);
        result.insert("camId", ix.CamID);
        result.insert("camModel", ix.CamModel);
        result.insert("imageW", static_cast<int>(ix.ImageW_Min));
        result.insert("imageH", static_cast<int>(ix.ImageH_Min));
        result.insert("camStreamMode", static_cast<int>(ix.camStreamMode));    } else if (method == QLatin1String("camera.select")) {
        QJsonObject p = request.value("params").toObject();
        const QString wanted = p.value("id").toString();
        const QString mode = p.value("mode").toString(QStringLiteral("live")).toLower();
        const bool isLive = (mode != QLatin1String("single"));
        bool invoked = false;
        if (m_mainWindow && !wanted.isEmpty() && mainMenuBar) {
            g_mcpRequestedCamId = wanted;
            QAction *act = isLive ? mainMenuBar->actCntLive : mainMenuBar->actConnect;
            if (act) {
                act->trigger();
                invoked = true;
            }
            g_mcpRequestedCamId.clear();
        }
        result.insert("invoked", invoked);
        result.insert("requestedId", wanted);
        result.insert("mode", isLive ? QStringLiteral("live") : QStringLiteral("single"));
        result.insert("connected", ix.isConnected);
        result.insert("camId", ix.CamID);
        result.insert("camModel", ix.CamModel);
    } else if (method == QLatin1String("camera.live")) {
        bool on = request.value("params").toObject().value("on").toBool(true);
        const char *slotName = on ? "mgrMenu_pBtn_live_preview_clicked" : "mgrMenu_pBtn_stop_clicked";
        bool invoked = false;
        if (m_mainWindow) {
            invoked = QMetaObject::invokeMethod(m_mainWindow, slotName, Qt::DirectConnection);
        }
        result.insert("invoked", invoked);
        result.insert("onLiveMode", ix.onLiveMode);
        result.insert("workMode", ix.workMode);
        result.insert("cameraState", ix.cameraState);
    } else if (method == QLatin1String("camera.preview")) {
        bool invoked = false;
        if (m_mainWindow) {
            invoked = QMetaObject::invokeMethod(m_mainWindow, "mgrMenu_pBtn_preview_clicked", Qt::DirectConnection);
        }
        result.insert("invoked", invoked);
        result.insert("onLiveMode", ix.onLiveMode);
        result.insert("workMode", ix.workMode);
        result.insert("cameraState", ix.cameraState);
    } else if (method == QLatin1String("camera.setStreamMode")) {
        QJsonObject p = request.value("params").toObject();
        const int mode = p.contains("mode") ? p.value("mode").toInt() : 1;
        ix.camStreamMode = static_cast<uint32_t>(mode);
        bool applied = false;
        if (camhandle && libqhyccd && libqhyccd->SetQHYCCDStreamMode) {
            applied = (libqhyccd->SetQHYCCDStreamMode(camhandle, ix.camStreamMode) == QHYCCD_SUCCESS);
            if (applied) {
                ix.lastCamStreamMode = ix.camStreamMode;
            }
        }
        result.insert("camStreamMode", static_cast<int>(ix.camStreamMode));
        result.insert("applied", applied);
        result.insert("connected", ix.isConnected);
    } else if (method == QLatin1String("camera.setResolution")) {
        QJsonObject p = request.value("params").toObject();
        const int w = p.value("w").toInt(static_cast<int>(ix.ImageW_Min));
        const int h = p.value("h").toInt(static_cast<int>(ix.ImageH_Min));
        bool applied = false;
        if (managerMenu && managerMenu->ui) {
            managerMenu->ui->lineEdit_sizex_Roi->setText(QString::number(w));
            managerMenu->ui->lineEdit_sizey_Roi->setText(QString::number(h));
            applied = QMetaObject::invokeMethod(managerMenu, "on_pushButton_SetROI_clicked", Qt::DirectConnection);
        } else if (camhandle && libqhyccd && libqhyccd->SetQHYCCDResolution) {
            ix.RoiX = 0;
            ix.RoiY = 0;
            ix.RoiW = static_cast<uint32_t>(w);
            ix.RoiH = static_cast<uint32_t>(h);
            applied = (libqhyccd->SetQHYCCDResolution(camhandle, ix.RoiX, ix.RoiY, ix.RoiW, ix.RoiH) == QHYCCD_SUCCESS);
        }
        result.insert("applied", applied);
        result.insert("roiX", static_cast<int>(ix.RoiX));
        result.insert("roiY", static_cast<int>(ix.RoiY));
        result.insert("roiW", static_cast<int>(ix.RoiW));
        result.insert("roiH", static_cast<int>(ix.RoiH));
        result.insert("connected", ix.isConnected);
    } else if (method == QLatin1String("camera.autoHistogram")) {
        bool invoked = false;
        if (managerMenu && managerMenu->ui) {
            managerMenu->ui->pBtn_auto_histogram->click();
            invoked = true;
        }
        result.insert("invoked", invoked);
        result.insert("autoStretchMode", static_cast<int>(ix.autoStretchMode));
        result.insert("bPos", (managerMenu && managerMenu->ui) ? managerMenu->ui->hSlider_bPos->value() : -1);
        result.insert("wPos", (managerMenu && managerMenu->ui) ? managerMenu->ui->hSlider_wPos->value() : -1);
    } else if (method == QLatin1String("app.screenshot")) {
        QJsonObject p = request.value("params").toObject();
        QString path = p.value("path").toString();
        if (path.isEmpty()) {
            path = QDir::temp().filePath(QStringLiteral("ezcap_screenshot.png"));
        }
        bool ok = false;
        int shotW = 0;
        int shotH = 0;
        if (m_mainWindow) {
            QPixmap pm = m_mainWindow->grab();
            ok = pm.save(path, "PNG");
            shotW = pm.width();
            shotH = pm.height();
        }
        result.insert("ok", ok);
        result.insert("path", path);
        result.insert("width", shotW);
        result.insert("height", shotH);
} else if (method == QLatin1String("help.methods")) {
        QJsonArray methods;
        methods.append("app.ping");
        methods.append("app.info");
        methods.append("camera.status");
        methods.append("camera.list");
        methods.append("camera.connect");
        methods.append("camera.live");
        methods.append("camera.setResolution");
        methods.append("camera.setStreamMode");
        methods.append("camera.select");
        methods.append("camera.autoHistogram");
        methods.append("app.screenshot");
        methods.append("camera.preview");
        methods.append("help.methods");
        result.insert("methods", methods);
    } else {
        if (errorCode) {
            *errorCode = -32601;
        }
        if (errorMessage) {
            *errorMessage = QStringLiteral("Method not found");
        }
        return QJsonObject();
    }

    QJsonObject response;
    response.insert("jsonrpc", "2.0");
    response.insert("id", idValue.isUndefined() ? QJsonValue() : idValue);
    response.insert("result", result);
    return response;
}

void McpIpcServer::sendResponse(QLocalSocket *socket, const QJsonObject &response)
{
    if (!socket) {
        return;
    }
    QJsonDocument doc(response);
    QByteArray payload = doc.toJson(QJsonDocument::Compact);
    payload.append('\n');
    socket->write(payload);
    socket->flush();
}
