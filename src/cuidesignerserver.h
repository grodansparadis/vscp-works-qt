// cuidesignerserver.h
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2027 Ake Hedman, the VSCP project
// <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#ifndef CUIDESIGNERSERVER_H
#define CUIDESIGNERSERVER_H

#include <QByteArray>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QHttpServer;
class QProcess;
class QHttpServerRequest;
class QHttpServerResponder;
class QTcpServer;

/*!
  The local web server of the UI designer.

  Serves the designer (a web page opened in the user's browser), keeps the
  user interface projects as JSON files in the share folder, previews them
  and exports them as static web sites.

  The designer and its API listen on 127.0.0.1 only. The API answers only
  requests from this computer that name the server as Host, have no
  foreign Origin and carry the header "X-VSCP-UI: 1" (which a web page of
  another site cannot send without a CORS preflight that is never allowed).

  A second listener can be opened on all interfaces for trying the preview
  on a phone or tablet. It serves the preview pages and nothing else.
*/
class CUiDesignerServer : public QObject {
  Q_OBJECT

public:
  explicit CUiDesignerServer(const QString& shareFolder, QObject* parent = nullptr);
  ~CUiDesignerServer();

  /// Start listening (on the first free port from 8095). True when listening.
  bool start(QString* error = nullptr);

  /// Stop both listeners
  void stop(void);

  bool isRunning(void) const;

  quint16 port(void) const { return m_port; }

  /// The designer's address in the browser
  QUrl designerUrl(void) const;

  /// Open or close the preview to the local network
  bool setLanPreview(bool enable, QString* error = nullptr);

  bool isLanPreview(void) const;

  /// Addresses the preview has on the local network
  QStringList lanUrls(void) const;

  QString projectsFolder(void) const { return m_projectsFolder; }
  QString widgetsFolder(void) const { return m_widgetsFolder; }
  QString sitesFolder(void) const { return m_sitesFolder; }
  QString snippetsFolder(void) const { return m_snippetsFolder; }

  /// Folder of the designer's web files: the built-in resources, or a
  /// folder given by VSCPWORKS_UIDESIGNER_WEB (for working on them)
  QString webRoot(void) const { return m_webRoot; }

private:
  void handleLocal(const QHttpServerRequest& req, QHttpServerResponder& resp);
  void handleLan(const QHttpServerRequest& req, QHttpServerResponder& resp);
  void handleApi(const QString& path, const QHttpServerRequest& req, QHttpServerResponder& resp);
  bool servePreview(const QString& path, QHttpServerResponder& resp);
  bool serveFile(const QString& relPath, QHttpServerResponder& resp);

  bool apiAllowed(const QHttpServerRequest& req, QString& why) const;

  void sendJson(QHttpServerResponder& resp, const QJsonDocument& doc, int status = 200);
  void sendError(QHttpServerResponder& resp, int status, const QString& message);

  static bool validProjectName(const QString& name);
  QString projectPath(const QString& name) const;
  bool readProject(const QString& name, QByteArray& json, QString* error) const;
  QByteArray appJs(const QByteArray& projectJson) const;
  QStringList siteFiles(void) const;
  QByteArray vscpEvents(void);
  QJsonObject info(void) const;

  static QByteArray mimeType(const QString& path);

  // The Android and iOS app (Export): its folder, and a build of the
  // Android app when Gradle and the Android SDK are found
  void handleSnippets(const QStringList& parts, const QHttpServerRequest& req, QHttpServerResponder& resp);
  void writeApp(const QString& name, const QHttpServerRequest& req, QHttpServerResponder& resp);
  void startAppBuild(const QHttpServerRequest& req, QHttpServerResponder& resp);
  QJsonObject appBuildState(void) const;
  static bool androidTools(const QString& appDir, QString* gradle, QString* sdk);

  QString m_shareFolder;
  QString m_projectsFolder;
  QString m_widgetsFolder;
  QString m_sitesFolder;
  QString m_snippetsFolder;
  QString m_webRoot;

  QHttpServer* m_http    = nullptr;
  QTcpServer* m_tcp      = nullptr;
  QHttpServer* m_lanHttp = nullptr;
  QTcpServer* m_lanTcp   = nullptr;
  quint16 m_port         = 0;
  quint16 m_lanPort      = 0;

  QByteArray m_eventsCache;

  QStringList m_appDirs;          // Folders the designer made apps in
  QProcess* m_appBuild = nullptr; // The Android build that runs, if any
  QByteArray m_appBuildLog;
  QString m_appBuildDir;
  QString m_appBuildError;
  bool m_appBuildOk = false;
};

#endif // CUIDESIGNERSERVER_H
