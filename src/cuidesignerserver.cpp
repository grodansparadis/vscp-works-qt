// cuidesignerserver.cpp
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

#include "cuidesignerserver.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHttpHeaders>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkInterface>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTcpServer>

#include <sqlite3.h>

#include <spdlog/spdlog.h>

#include "version.h"

namespace {

const quint16 FIRST_PORT     = 8095;
const quint16 FIRST_LAN_PORT = 8195;
const int PORTS_TO_TRY       = 20;

// Largest project file accepted (a project with images inlined can be large)
const qsizetype MAX_PROJECT = 32 * 1024 * 1024;

QHttpServerResponder::StatusCode
code(int status)
{
  return static_cast<QHttpServerResponder::StatusCode>(status);
}

// A path inside the web files: no "..", no empty or hidden parts
bool
safeRelPath(const QString& p)
{
  if (p.isEmpty() || p.startsWith('/') || p.contains('\\')) {
    return false;
  }
  for (const QString& part : p.split('/')) {
    if (part.isEmpty() || part.startsWith('.')) {
      return false;
    }
  }
  return true;
}

// A path in an app folder made by the designer: as safeRelPath, but
// .gitignore and .github are allowed
bool
appRelPath(const QString& p)
{
  if (p.isEmpty() || p.startsWith('/') || p.contains('\\') || p.contains(':')) {
    return false;
  }
  for (const QString& part : p.split('/')) {
    if (part.isEmpty() || part == "." || part == "..") {
      return false;
    }
  }
  return true;
}

// The folder of an export: a full path of its own (~/ is the home folder)
QString
exportDir(QString dir, const QString& def, QString& error)
{
  dir = dir.trimmed();
  if (dir.isEmpty()) {
    dir = def;
  }
  if (dir.startsWith("~/")) {
    dir = QDir::homePath() + dir.mid(1);
  }
  if (!QDir::isAbsolutePath(dir)) {
    error = "Give the folder as a full path";
    return QString();
  }
  dir = QDir::cleanPath(dir);
  if (dir == QDir::rootPath() || dir == QDir::homePath()) {
    error = "Choose a folder of its own";
    return QString();
  }
  return dir;
}

// Largest app folder accepted from the designer
const qsizetype MAX_APP = 96 * 1024 * 1024;

// The last part of a build log that is kept
const qsizetype MAX_BUILD_LOG = 64 * 1024;

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CUiDesignerServer
//

CUiDesignerServer::CUiDesignerServer(const QString& shareFolder, QObject* parent)
  : QObject(parent)
  , m_shareFolder(shareFolder)
{
  QString base = shareFolder;
  if (!base.endsWith('/')) {
    base += '/';
  }
  base += "uidesigner/";
  m_projectsFolder = base + "projects";
  m_widgetsFolder  = base + "widgets";
  m_sitesFolder    = base + "sites";
  m_snippetsFolder = base + "snippets";
  QDir().mkpath(m_projectsFolder);
  QDir().mkpath(m_snippetsFolder);
  QDir().mkpath(m_widgetsFolder);
  QDir().mkpath(m_sitesFolder);

  // The web files can be taken from a folder while working on them
  QString dev = qEnvironmentVariable("VSCPWORKS_UIDESIGNER_WEB");
  if (!dev.isEmpty() && QFileInfo(dev + "/designer/index.html").exists()) {
    m_webRoot = QDir(dev).absolutePath();
    spdlog::info("UI designer: web files from {}", m_webRoot.toStdString());
  }
  else {
    m_webRoot = ":/uidesigner/web";
  }
}

CUiDesignerServer::~CUiDesignerServer()
{
  stop();
  // An Android build that still runs is stopped with VSCP Works
  if (m_appBuild) {
    m_appBuild->disconnect(this);
    m_appBuild->kill();
    m_appBuild->waitForFinished(3000);
  }
}

///////////////////////////////////////////////////////////////////////////////
// start / stop
//

bool
CUiDesignerServer::start(QString* error)
{
  if (isRunning()) {
    return true;
  }

  m_http = new QHttpServer(this);
  m_http->setMissingHandler(this, [this](const QHttpServerRequest& req, QHttpServerResponder& resp) {
    handleLocal(req, resp);
  });

  m_tcp = new QTcpServer(this);
  bool ok = false;
  for (int i = 0; i < PORTS_TO_TRY && !ok; i++) {
    ok = m_tcp->listen(QHostAddress::LocalHost, FIRST_PORT + i);
  }
  if (!ok) {
    ok = m_tcp->listen(QHostAddress::LocalHost, 0); // any free port
  }
  if (!ok || !m_http->bind(m_tcp)) {
    if (error) {
      *error = tr("Could not open a port for the UI designer: %1").arg(m_tcp->errorString());
    }
    stop();
    return false;
  }
  m_port = m_tcp->serverPort();
  spdlog::info("UI designer: listening on http://127.0.0.1:{}", m_port);
  return true;
}

void
CUiDesignerServer::stop(void)
{
  setLanPreview(false);
  delete m_http;
  m_http = nullptr;
  m_tcp  = nullptr; // owned by the QHttpServer once bound, else by this
  m_port = 0;
}

bool
CUiDesignerServer::isRunning(void) const
{
  return nullptr != m_http && 0 != m_port;
}

QUrl
CUiDesignerServer::designerUrl(void) const
{
  return QUrl(QString("http://127.0.0.1:%1/designer/").arg(m_port));
}

///////////////////////////////////////////////////////////////////////////////
// LAN preview
//

bool
CUiDesignerServer::setLanPreview(bool enable, QString* error)
{
  if (!enable) {
    if (m_lanHttp) {
      spdlog::info("UI designer: preview closed to the network");
    }
    delete m_lanHttp;
    m_lanHttp = nullptr;
    m_lanTcp  = nullptr;
    m_lanPort = 0;
    return true;
  }
  if (m_lanHttp) {
    return true;
  }

  m_lanHttp = new QHttpServer(this);
  m_lanHttp->setMissingHandler(this, [this](const QHttpServerRequest& req, QHttpServerResponder& resp) {
    handleLan(req, resp);
  });
  m_lanTcp = new QTcpServer(m_lanHttp);
  bool ok  = false;
  for (int i = 0; i < PORTS_TO_TRY && !ok; i++) {
    ok = m_lanTcp->listen(QHostAddress::Any, FIRST_LAN_PORT + i);
  }
  if (!ok || !m_lanHttp->bind(m_lanTcp)) {
    if (error) {
      *error = tr("Could not open a port for the network preview: %1").arg(m_lanTcp->errorString());
    }
    delete m_lanHttp;
    m_lanHttp = nullptr;
    m_lanTcp  = nullptr;
    return false;
  }
  m_lanPort = m_lanTcp->serverPort();
  spdlog::info("UI designer: preview open to the network on port {}", m_lanPort);
  return true;
}

bool
CUiDesignerServer::isLanPreview(void) const
{
  return nullptr != m_lanHttp && 0 != m_lanPort;
}

QStringList
CUiDesignerServer::lanUrls(void) const
{
  QStringList list;
  if (!isLanPreview()) {
    return list;
  }
  for (const QHostAddress& a : QNetworkInterface::allAddresses()) {
    if (a.isLoopback() || a.protocol() != QAbstractSocket::IPv4Protocol || a.isLinkLocal()) {
      continue;
    }
    list << QString("http://%1:%2").arg(a.toString()).arg(m_lanPort);
  }
  return list;
}

///////////////////////////////////////////////////////////////////////////////
// Requests
//

void
CUiDesignerServer::handleLan(const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  // The network listener serves the preview pages and nothing else
  const QString path = req.url().path(QUrl::FullyDecoded);
  if (req.method() != QHttpServerRequest::Method::Get || !path.startsWith("/preview/") || !servePreview(path, resp)) {
    sendError(resp, 404, "Not found");
  }
}

void
CUiDesignerServer::handleLocal(const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  const QString path = req.url().path(QUrl::FullyDecoded);

  if (path.startsWith("/api/")) {
    QString why;
    if (!apiAllowed(req, why)) {
      spdlog::warn("UI designer: refused {} {}: {}",
                   req.url().path().toStdString(),
                   req.remoteAddress().toString().toStdString(),
                   why.toStdString());
      sendError(resp, 403, why);
      return;
    }
    handleApi(path.mid(5), req, resp);
    return;
  }

  // Pages only from this computer too
  if (!req.remoteAddress().isLoopback()) {
    sendError(resp, 403, "Not allowed");
    return;
  }

  if (req.method() != QHttpServerRequest::Method::Get && req.method() != QHttpServerRequest::Method::Head) {
    sendError(resp, 405, "Method not allowed");
    return;
  }

  if (path == "/" || path == "/designer") {
    QHttpHeaders h;
    h.append(QHttpHeaders::WellKnownHeader::Location, "/designer/");
    resp.write(h, QHttpServerResponder::StatusCode::Found);
    return;
  }

  if (path.startsWith("/preview/")) {
    if (!servePreview(path, resp)) {
      sendError(resp, 404, "Not found");
    }
    return;
  }

  QString rel = path.mid(1);
  if (rel.endsWith('/')) {
    rel += "index.html";
  }
  if ((rel.startsWith("designer/") || rel.startsWith("site/") || rel.startsWith("mobile/")) && serveFile(rel, resp)) {
    return;
  }
  sendError(resp, 404, "Not found");
}

// The API is for the designer on this computer only
bool
CUiDesignerServer::apiAllowed(const QHttpServerRequest& req, QString& why) const
{
  if (!req.remoteAddress().isLoopback()) {
    why = "Only from this computer";
    return false;
  }

  // The Host must be this server (protects against DNS rebinding)
  const QString host = QString::fromLatin1(req.value("Host")).toLower();
  const QString p    = QString::number(m_port);
  if (host != "127.0.0.1:" + p && host != "localhost:" + p && host != "[::1]:" + p) {
    why = "Wrong host";
    return false;
  }

  // A page of another site may not use it
  const QByteArray origin = req.value("Origin");
  if (!origin.isEmpty()) {
    const QString o = QString::fromLatin1(origin).toLower();
    if (o != "http://127.0.0.1:" + p && o != "http://localhost:" + p && o != "http://[::1]:" + p) {
      why = "Wrong origin";
      return false;
    }
  }

  // Needs a CORS preflight from other origins, which is never answered
  if (req.value("X-VSCP-UI") != "1") {
    why = "Missing X-VSCP-UI header";
    return false;
  }
  return true;
}

void
CUiDesignerServer::handleApi(const QString& path, const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  using M         = QHttpServerRequest::Method;
  const M method  = req.method();
  const QStringList parts = path.split('/');

  // GET info
  if (path == "info" && method == M::Get) {
    sendJson(resp, QJsonDocument(info()));
    return;
  }

  // GET projects
  if (path == "projects" && method == M::Get) {
    QJsonArray arr;
    QDir dir(m_projectsFolder);
    for (const QFileInfo& fi : dir.entryInfoList({ "*.json" }, QDir::Files, QDir::Name | QDir::IgnoreCase)) {
      QJsonObject o;
      o["name"]     = fi.completeBaseName();
      o["modified"] = fi.lastModified().toString(Qt::ISODate);
      o["size"]     = fi.size();
      arr.append(o);
    }
    sendJson(resp, QJsonDocument(arr));
    return;
  }

  // GET, PUT, DELETE projects/<name>
  if (parts.size() == 2 && parts[0] == "projects") {
    const QString name = parts[1];
    if (!validProjectName(name)) {
      sendError(resp, 400, "Invalid project name");
      return;
    }
    if (method == M::Get) {
      QByteArray json;
      QString err;
      if (!readProject(name, json, &err)) {
        sendError(resp, 404, err);
        return;
      }
      QHttpHeaders h;
      h.append(QHttpHeaders::WellKnownHeader::ContentType, "application/json");
      h.append(QHttpHeaders::WellKnownHeader::CacheControl, "no-store");
      resp.write(json, h, QHttpServerResponder::StatusCode::Ok);
      return;
    }
    if (method == M::Put) {
      const QByteArray body = req.body();
      if (body.size() > MAX_PROJECT) {
        sendError(resp, 413, "The project is too large");
        return;
      }
      QJsonParseError pe;
      QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
      if (pe.error != QJsonParseError::NoError || !doc.isObject() || !doc.object()["pages"].isArray()) {
        sendError(resp, 400, "Not a VSCP UI project: " + pe.errorString());
        return;
      }
      QSaveFile f(projectPath(name));
      if (!f.open(QIODevice::WriteOnly) || f.write(body) != body.size() || !f.commit()) {
        sendError(resp, 500, "Could not save: " + f.errorString());
        return;
      }
      QJsonObject o;
      o["ok"] = true;
      sendJson(resp, QJsonDocument(o));
      return;
    }
    if (method == M::Delete) {
      // Kept in a folder of deleted projects, in case
      QString path = projectPath(name);
      if (!QFile::exists(path)) {
        sendError(resp, 404, "No such project");
        return;
      }
      QDir().mkpath(m_projectsFolder + "/deleted");
      QString to = m_projectsFolder + "/deleted/" + name + "-" +
                   QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".json";
      if (!QFile::rename(path, to)) {
        sendError(resp, 500, "Could not delete the project");
        return;
      }
      QJsonObject o;
      o["ok"] = true;
      sendJson(resp, QJsonDocument(o));
      return;
    }
    sendError(resp, 405, "Method not allowed");
    return;
  }

  // GET widgets: the custom widget library
  if (path == "widgets" && method == M::Get) {
    QJsonArray arr;
    QDir dir(m_widgetsFolder);
    for (const QFileInfo& fi : dir.entryInfoList({ "*.js" }, QDir::Files, QDir::Name | QDir::IgnoreCase)) {
      QFile f(fi.absoluteFilePath());
      if (fi.size() > 4 * 1024 * 1024 || !f.open(QIODevice::ReadOnly)) {
        continue;
      }
      QJsonObject o;
      o["file"]   = fi.fileName();
      o["source"] = QString::fromUtf8(f.readAll());
      arr.append(o);
    }
    sendJson(resp, QJsonDocument(arr));
    return;
  }

  // GET vscp/events: classes, types and units
  if (path == "vscp/events" && method == M::Get) {
    QByteArray json = vscpEvents();
    if (json.isEmpty()) {
      sendError(resp, 404, "No VSCP event database");
      return;
    }
    QHttpHeaders h;
    h.append(QHttpHeaders::WellKnownHeader::ContentType, "application/json");
    resp.write(json, h, QHttpServerResponder::StatusCode::Ok);
    return;
  }

  // GET site-files: the runtime files of an exported site
  if (path == "site-files" && method == M::Get) {
    QJsonArray arr;
    for (const QString& f : siteFiles()) {
      arr.append(f);
    }
    sendJson(resp, QJsonDocument(arr));
    return;
  }

  // POST export/<name> {dir}
  if (parts.size() == 2 && parts[0] == "export" && method == M::Post) {
    const QString name = parts[1];
    QByteArray json;
    QString err;
    if (!validProjectName(name) || !readProject(name, json, &err)) {
      sendError(resp, 404, err.isEmpty() ? QString("Invalid project name") : err);
      return;
    }
    QString dir = QJsonDocument::fromJson(req.body()).object()["dir"].toString().trimmed();
    if (dir.isEmpty()) {
      dir = m_sitesFolder + "/" + name;
    }
    if (dir.startsWith("~/")) {
      dir = QDir::homePath() + dir.mid(1);
    }
    if (!QDir::isAbsolutePath(dir)) {
      sendError(resp, 400, "Give the folder as a full path");
      return;
    }
    dir = QDir::cleanPath(dir);
    if (dir == QDir::rootPath() || dir == QDir::homePath()) {
      sendError(resp, 400, "Choose a folder of its own for the web site");
      return;
    }
    if (!QDir().mkpath(dir)) {
      sendError(resp, 500, "Could not make the folder " + dir);
      return;
    }
    int n = 0;
    for (const QString& rel : siteFiles()) {
      QFile in(m_webRoot + "/site/" + rel);
      if (!in.open(QIODevice::ReadOnly)) {
        sendError(resp, 500, "Could not read " + rel);
        return;
      }
      const QString target = dir + "/" + rel;
      QDir().mkpath(QFileInfo(target).absolutePath());
      QSaveFile out(target);
      const QByteArray data = in.readAll();
      if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
        sendError(resp, 500, "Could not write " + target + ": " + out.errorString());
        return;
      }
      n++;
    }
    QSaveFile app(dir + "/app.js");
    const QByteArray js = appJs(json);
    if (!app.open(QIODevice::WriteOnly) || app.write(js) != js.size() || !app.commit()) {
      sendError(resp, 500, "Could not write app.js: " + app.errorString());
      return;
    }
    n++;
    spdlog::info("UI designer: exported {} to {}", name.toStdString(), dir.toStdString());
    QJsonObject o;
    o["dir"]   = dir;
    o["files"] = n;
    sendJson(resp, QJsonDocument(o));
    return;
  }

  // snippets, snippets/<name>: the snippet library
  if (!parts.isEmpty() && parts[0] == "snippets" && parts.size() <= 2) {
    handleSnippets(parts, req, resp);
    return;
  }

  // POST app/<name> {dir, files: [{path, data (base64)}]}: the Android and
  // iOS app the designer made (mobile/appgen.js)
  if (parts.size() == 2 && parts[0] == "app" && method == M::Post) {
    writeApp(parts[1], req, resp);
    return;
  }

  // POST app-build {dir}: build the Android app made in dir
  // GET app-build: how the build goes
  if (path == "app-build") {
    if (method == M::Post) {
      startAppBuild(req, resp);
    }
    else {
      sendJson(resp, QJsonDocument(appBuildState()));
    }
    return;
  }

  // POST lan {enable}
  if (path == "lan" && method == M::Post) {
    bool enable = QJsonDocument::fromJson(req.body()).object()["enable"].toBool();
    QString err;
    if (!setLanPreview(enable, &err)) {
      sendError(resp, 500, err);
      return;
    }
    sendJson(resp, QJsonDocument(info()["lan"].toObject()));
    return;
  }

  sendError(resp, 404, "No such API: " + path);
}

///////////////////////////////////////////////////////////////////////////////
// Files
//

// /preview/<name>/<file>: the saved project with the runtime
bool
CUiDesignerServer::servePreview(const QString& path, QHttpServerResponder& resp)
{
  // "/preview/" + name + "/" + rest
  const QString tail = path.mid(9);
  const int slash    = tail.indexOf('/');
  if (slash < 0) {
    // Without the last slash, relative links would point wrong
    QHttpHeaders h;
    h.append(QHttpHeaders::WellKnownHeader::Location, path + "/");
    resp.write(h, QHttpServerResponder::StatusCode::Found);
    return true;
  }
  const QString name = tail.left(slash);
  QString rest       = tail.mid(slash + 1);
  if (!validProjectName(name)) {
    return false;
  }
  if (rest.isEmpty()) {
    rest = "index.html";
  }
  if (rest == "app.js") {
    QByteArray json;
    if (!readProject(name, json, nullptr)) {
      return false;
    }
    QHttpHeaders h;
    h.append(QHttpHeaders::WellKnownHeader::ContentType, "text/javascript; charset=utf-8");
    h.append(QHttpHeaders::WellKnownHeader::CacheControl, "no-store");
    resp.write(appJs(json), h, QHttpServerResponder::StatusCode::Ok);
    return true;
  }
  return serveFile("site/" + rest, resp);
}

bool
CUiDesignerServer::serveFile(const QString& relPath, QHttpServerResponder& resp)
{
  if (!safeRelPath(relPath)) {
    return false;
  }
  QFile f(m_webRoot + "/" + relPath);
  if (!QFileInfo(f).isFile() || !f.open(QIODevice::ReadOnly)) {
    return false;
  }
  QHttpHeaders h;
  h.append(QHttpHeaders::WellKnownHeader::ContentType, mimeType(relPath));
  // The designer is updated with VSCP Works: never keep old copies
  h.append(QHttpHeaders::WellKnownHeader::CacheControl, "no-cache");
  h.append("X-Content-Type-Options", "nosniff");
  resp.write(f.readAll(), h, QHttpServerResponder::StatusCode::Ok);
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Snippets: widgets or a page to use again (name.vscpsnip.json)
//

void
CUiDesignerServer::handleSnippets(const QStringList& parts, const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  using M           = QHttpServerRequest::Method;
  const auto method = req.method();
  const QString ext = ".vscpsnip.json";

  // GET snippets: name, description and size of each
  if (parts.size() == 1) {
    if (method != M::Get) {
      sendError(resp, 405, "Method not allowed");
      return;
    }
    QJsonArray arr;
    QDir dir(m_snippetsFolder);
    for (const QFileInfo& fi : dir.entryInfoList({ "*" + ext }, QDir::Files, QDir::Name | QDir::IgnoreCase)) {
      QFile f(fi.absoluteFilePath());
      if (fi.size() > MAX_PROJECT || !f.open(QIODevice::ReadOnly)) {
        continue;
      }
      const QJsonObject s = QJsonDocument::fromJson(f.readAll()).object();
      if (s["format"].toString() != "vscp-ui-snippet/1") {
        continue;
      }
      QJsonObject o;
      o["name"]        = fi.fileName().chopped(ext.size());
      o["description"] = s["description"].toString();
      o["widgets"]     = static_cast<int>(s["widgets"].toArray().size());
      o["page"]        = s["page"].isObject();
      arr.append(o);
    }
    sendJson(resp, QJsonDocument(arr));
    return;
  }

  const QString name = parts[1];
  if (!validProjectName(name)) {
    sendError(resp, 400, "Invalid snippet name");
    return;
  }
  const QString path = m_snippetsFolder + "/" + name + ext;

  if (method == M::Get) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
      sendError(resp, 404, "No such snippet");
      return;
    }
    QHttpHeaders h;
    h.append(QHttpHeaders::WellKnownHeader::ContentType, "application/json");
    h.append(QHttpHeaders::WellKnownHeader::CacheControl, "no-store");
    resp.write(f.readAll(), h, QHttpServerResponder::StatusCode::Ok);
    return;
  }
  if (method == M::Put) {
    const QByteArray body = req.body();
    if (body.size() > MAX_PROJECT) {
      sendError(resp, 413, "The snippet is too large");
      return;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject() ||
        doc.object()["format"].toString() != "vscp-ui-snippet/1" || !doc.object()["widgets"].isArray()) {
      sendError(resp, 400, "Not a VSCP UI snippet");
      return;
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(body) != body.size() || !f.commit()) {
      sendError(resp, 500, "Could not save: " + f.errorString());
      return;
    }
    QJsonObject o;
    o["ok"] = true;
    sendJson(resp, QJsonDocument(o));
    return;
  }
  if (method == M::Delete) {
    // Kept in a folder of deleted snippets, in case
    if (!QFile::exists(path)) {
      sendError(resp, 404, "No such snippet");
      return;
    }
    QDir().mkpath(m_snippetsFolder + "/deleted");
    const QString to = m_snippetsFolder + "/deleted/" + name + "-" +
                       QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ext;
    if (!QFile::rename(path, to)) {
      sendError(resp, 500, "Could not delete the snippet");
      return;
    }
    QJsonObject o;
    o["ok"] = true;
    sendJson(resp, QJsonDocument(o));
    return;
  }
  sendError(resp, 405, "Method not allowed");
}

///////////////////////////////////////////////////////////////////////////////
// The Android and iOS app
//

void
CUiDesignerServer::writeApp(const QString& name, const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  if (!validProjectName(name)) {
    sendError(resp, 400, "Invalid project name");
    return;
  }
  const QByteArray body = req.body();
  if (body.size() > MAX_APP * 4 / 3 + 65536) {
    sendError(resp, 413, "The app is too large");
    return;
  }
  QJsonParseError pe;
  const QJsonObject o = QJsonDocument::fromJson(body, &pe).object();
  if (pe.error != QJsonParseError::NoError) {
    sendError(resp, 400, "Not JSON: " + pe.errorString());
    return;
  }
  QString err;
  const QString dir = exportDir(o["dir"].toString(), m_sitesFolder + "/" + name + "-app", err);
  if (dir.isEmpty()) {
    sendError(resp, 400, err);
    return;
  }
  const QJsonArray files = o["files"].toArray();
  if (files.isEmpty() || files.size() > 5000) {
    sendError(resp, 400, "No files, or too many");
    return;
  }
  // All of it is checked before anything is written
  QList<QPair<QString, QByteArray>> list;
  qsizetype total = 0;
  for (const QJsonValue& v : files) {
    const QString rel = v.toObject()["path"].toString();
    if (!appRelPath(rel)) {
      sendError(resp, 400, "Not a path in the app: " + rel);
      return;
    }
    auto dec = QByteArray::fromBase64Encoding(v.toObject()["data"].toString().toLatin1(),
                                              QByteArray::AbortOnBase64DecodingErrors);
    if (!dec) {
      sendError(resp, 400, "Not base64: " + rel);
      return;
    }
    total += dec.decoded.size();
    if (total > MAX_APP) {
      sendError(resp, 413, "The app is too large");
      return;
    }
    list.append({ rel, dec.decoded });
  }
  if (!QDir().mkpath(dir)) {
    sendError(resp, 500, "Could not make the folder " + dir);
    return;
  }
  for (const auto& f : list) {
    const QString target = dir + "/" + f.first;
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly) || out.write(f.second) != f.second.size() || !out.commit()) {
      sendError(resp, 500, "Could not write " + target + ": " + out.errorString());
      return;
    }
  }
  if (!m_appDirs.contains(dir)) {
    m_appDirs << dir;
  }
  spdlog::info("UI designer: made the app of {} in {}", name.toStdString(), dir.toStdString());
  QJsonObject r;
  r["dir"]     = dir;
  r["files"]   = static_cast<int>(list.size());
  r["android"] = androidTools(dir, nullptr, nullptr);
  sendJson(resp, QJsonDocument(r));
}

// Gradle (the project's gradlew, or gradle on the PATH) and the Android SDK
bool
CUiDesignerServer::androidTools(const QString& appDir, QString* gradle, QString* sdk)
{
  QString g;
#ifdef Q_OS_WIN
  const QString wrapper = appDir + "/android/gradlew.bat";
#else
  const QString wrapper = appDir + "/android/gradlew";
#endif
  if (QFileInfo(wrapper).isExecutable()) {
    g = wrapper;
  }
  else {
    g = QStandardPaths::findExecutable("gradle");
  }

  QStringList places;
  const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  places << env.value("ANDROID_HOME") << env.value("ANDROID_SDK_ROOT");
#if defined(Q_OS_MACOS)
  places << QDir::homePath() + "/Library/Android/sdk";
#elif defined(Q_OS_WIN)
  places << env.value("LOCALAPPDATA") + "/Android/Sdk";
#else
  places << QDir::homePath() + "/Android/Sdk";
#endif
  QString s;
  for (const QString& p : places) {
    // An SDK with something to build with (Gradle gets what else it needs)
    if (!p.isEmpty() && (QDir(p + "/platforms").exists() || QDir(p + "/cmdline-tools").exists())) {
      s = p;
      break;
    }
  }
  if (gradle) {
    *gradle = g;
  }
  if (sdk) {
    *sdk = s;
  }
  return !g.isEmpty() && !s.isEmpty();
}

void
CUiDesignerServer::startAppBuild(const QHttpServerRequest& req, QHttpServerResponder& resp)
{
  if (m_appBuild) {
    sendError(resp, 409, "An Android build runs already");
    return;
  }
  QString err;
  const QString dir = exportDir(QJsonDocument::fromJson(req.body()).object()["dir"].toString(), QString(), err);
  // Only a folder the designer made an app in, while VSCP Works runs
  if (dir.isEmpty() || !m_appDirs.contains(dir) || !QFileInfo::exists(dir + "/android/settings.gradle.kts")) {
    sendError(resp, 400, "Make the app first");
    return;
  }
  QString gradle;
  QString sdk;
  if (!androidTools(dir, &gradle, &sdk)) {
    sendError(resp, 400,
              gradle.isEmpty() ? "Gradle is not found: install it, or build in Android Studio"
                               : "The Android SDK is not found: set ANDROID_HOME, or build in Android Studio");
    return;
  }

  m_appBuildLog.clear();
  m_appBuildError.clear();
  m_appBuildOk  = false;
  m_appBuildDir = dir;
  m_appBuild    = new QProcess(this);
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert("ANDROID_HOME", sdk);
  m_appBuild->setProcessEnvironment(env);
  m_appBuild->setWorkingDirectory(dir + "/android");
  m_appBuild->setProcessChannelMode(QProcess::MergedChannels);
  connect(m_appBuild, &QProcess::readyRead, this, [this]() {
    m_appBuildLog += m_appBuild->readAll();
    if (m_appBuildLog.size() > MAX_BUILD_LOG) {
      m_appBuildLog = m_appBuildLog.right(MAX_BUILD_LOG);
    }
  });
  connect(m_appBuild, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      m_appBuildError = "Could not start Gradle: " + m_appBuild->errorString();
      m_appBuild->deleteLater();
      m_appBuild = nullptr;
    }
  });
  connect(m_appBuild, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus st) {
    m_appBuildLog += m_appBuild->readAll();
    if (m_appBuildLog.size() > MAX_BUILD_LOG) {
      m_appBuildLog = m_appBuildLog.right(MAX_BUILD_LOG);
    }
    m_appBuildOk = st == QProcess::NormalExit && exitCode == 0;
    if (!m_appBuildOk) {
      m_appBuildError = "The build failed: see the log";
    }
    spdlog::info("UI designer: Android build in {} {}", m_appBuildDir.toStdString(), m_appBuildOk ? "done" : "failed");
    m_appBuild->deleteLater();
    m_appBuild = nullptr;
  });
  spdlog::info("UI designer: building the Android app in {} with {}", dir.toStdString(), gradle.toStdString());
  m_appBuildLog = QString("%1 assembleDebug (ANDROID_HOME=%2)\n").arg(gradle, sdk).toUtf8();
  m_appBuild->start(gradle, { "--no-daemon", "assembleDebug" });
  sendJson(resp, QJsonDocument(appBuildState()));
}

QJsonObject
CUiDesignerServer::appBuildState(void) const
{
  QJsonObject o;
  o["running"] = m_appBuild != nullptr;
  o["dir"]     = m_appBuildDir;
  o["log"]     = QString::fromUtf8(m_appBuildLog);
  o["ok"]      = m_appBuildOk;
  if (!m_appBuildError.isEmpty()) {
    o["error"] = m_appBuildError;
  }
  const QString apk = m_appBuildDir + "/android/app/build/outputs/apk/debug/app-debug.apk";
  if (m_appBuildOk && QFileInfo::exists(apk)) {
    o["apk"] = apk;
  }
  return o;
}

QStringList
CUiDesignerServer::siteFiles(void) const
{
  QStringList list;
  const QString base = m_webRoot + "/site/";
  QDirIterator it(base, QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    QString p = it.next().mid(base.length());
    if (safeRelPath(p)) {
      list << p;
    }
  }
  list.sort();
  return list;
}

QByteArray
CUiDesignerServer::mimeType(const QString& path)
{
  const QString ext = QFileInfo(path).suffix().toLower();
  if (ext == "html") return "text/html; charset=utf-8";
  if (ext == "js") return "text/javascript; charset=utf-8";
  if (ext == "css") return "text/css; charset=utf-8";
  if (ext == "json") return "application/json";
  if (ext == "svg") return "image/svg+xml";
  if (ext == "png") return "image/png";
  if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
  if (ext == "ico") return "image/x-icon";
  if (ext == "woff2") return "font/woff2";
  return "text/plain; charset=utf-8";
}

///////////////////////////////////////////////////////////////////////////////
// Projects
//

bool
CUiDesignerServer::validProjectName(const QString& name)
{
  static const QRegularExpression re("^[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}$");
  return re.match(name).hasMatch() && !name.contains("..");
}

QString
CUiDesignerServer::projectPath(const QString& name) const
{
  return m_projectsFolder + "/" + name + ".json";
}

bool
CUiDesignerServer::readProject(const QString& name, QByteArray& json, QString* error) const
{
  QFile f(projectPath(name));
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) {
      *error = "No project " + name;
    }
    return false;
  }
  json = f.readAll();
  return true;
}

// app.js of a site: the project, as compact JSON, started by the runtime
QByteArray
CUiDesignerServer::appJs(const QByteArray& projectJson) const
{
  QJsonDocument doc = QJsonDocument::fromJson(projectJson);
  QByteArray out    = "// Made with the VSCP Works UI designer (VSCP Works ";
  out += VSCPWORKS_DISPLAY_VERSION;
  out += ")\nVscpUI.start(";
  out += doc.isObject() ? doc.toJson(QJsonDocument::Compact) : QByteArray("{\"pages\":[]}");
  out += ");\n";
  return out;
}

///////////////////////////////////////////////////////////////////////////////
// VSCP classes, types and units from the event database
//

QByteArray
CUiDesignerServer::vscpEvents(void)
{
  if (!m_eventsCache.isEmpty()) {
    return m_eventsCache;
  }
  QString dbPath = m_shareFolder;
  if (!dbPath.endsWith('/')) {
    dbPath += '/';
  }
  dbPath += "vscp_events.sqlite3";
  if (!QFile::exists(dbPath)) {
    return QByteArray();
  }

  sqlite3* db = nullptr;
  if (SQLITE_OK != sqlite3_open_v2(dbPath.toUtf8().constData(), &db, SQLITE_OPEN_READONLY, nullptr)) {
    spdlog::error("UI designer: could not open {}", dbPath.toStdString());
    sqlite3_close(db);
    return QByteArray();
  }

  auto text = [](sqlite3_stmt* st, int col) {
    const unsigned char* p = sqlite3_column_text(st, col);
    return p ? QString::fromUtf8(reinterpret_cast<const char*>(p)) : QString();
  };

  QJsonArray classes;
  QJsonObject types;
  QJsonObject units;
  sqlite3_stmt* st = nullptr;

  if (SQLITE_OK == sqlite3_prepare_v2(db, "SELECT class, token FROM vscp_class ORDER BY class", -1, &st, nullptr)) {
    while (SQLITE_ROW == sqlite3_step(st)) {
      classes.append(QJsonArray{ sqlite3_column_int(st, 0), text(st, 1) });
    }
  }
  sqlite3_finalize(st);

  if (SQLITE_OK == sqlite3_prepare_v2(db,
                                      "SELECT type, link_to_class, token FROM vscp_type ORDER BY link_to_class, type",
                                      -1,
                                      &st,
                                      nullptr)) {
    while (SQLITE_ROW == sqlite3_step(st)) {
      const QString key = QString::number(sqlite3_column_int(st, 1));
      QJsonArray list   = types[key].toArray();
      QString token     = text(st, 2);
      if (token.startsWith("VSCP_TYPE_")) {
        token = token.mid(10);
      }
      list.append(QJsonArray{ sqlite3_column_int(st, 0), token });
      types[key] = list;
    }
  }
  sqlite3_finalize(st);

  if (SQLITE_OK == sqlite3_prepare_v2(db,
                                      "SELECT link_to_class, link_to_type, nunit, symbolutf8, name FROM vscp_unit "
                                      "ORDER BY link_to_class, link_to_type, nunit",
                                      -1,
                                      &st,
                                      nullptr)) {
    while (SQLITE_ROW == sqlite3_step(st)) {
      const QString key = QString("%1:%2").arg(sqlite3_column_int(st, 0)).arg(sqlite3_column_int(st, 1));
      QJsonArray list   = units[key].toArray();
      list.append(QJsonArray{ sqlite3_column_int(st, 2), text(st, 3), text(st, 4) });
      units[key] = list;
    }
  }
  sqlite3_finalize(st);
  sqlite3_close(db);

  if (classes.isEmpty()) {
    return QByteArray();
  }
  QJsonObject o;
  o["classes"]  = classes;
  o["types"]    = types;
  o["units"]    = units;
  m_eventsCache = QJsonDocument(o).toJson(QJsonDocument::Compact);
  return m_eventsCache;
}

///////////////////////////////////////////////////////////////////////////////
// Replies
//

QJsonObject
CUiDesignerServer::info(void) const
{
  QJsonObject folders;
  folders["projects"] = m_projectsFolder;
  folders["widgets"]  = m_widgetsFolder;
  folders["sites"]    = m_sitesFolder;
  folders["snippets"] = m_snippetsFolder;
  QJsonObject lan;
  lan["enabled"] = isLanPreview();
  lan["urls"]    = QJsonArray::fromStringList(lanUrls());
  QJsonObject o;
  o["version"] = VSCPWORKS_DISPLAY_VERSION;
  o["folders"] = folders;
  o["lan"]     = lan;
  return o;
}

void
CUiDesignerServer::sendJson(QHttpServerResponder& resp, const QJsonDocument& doc, int status)
{
  QHttpHeaders h;
  h.append(QHttpHeaders::WellKnownHeader::ContentType, "application/json");
  h.append(QHttpHeaders::WellKnownHeader::CacheControl, "no-store");
  resp.write(doc.toJson(QJsonDocument::Compact), h, code(status));
}

void
CUiDesignerServer::sendError(QHttpServerResponder& resp, int status, const QString& message)
{
  QJsonObject o;
  o["error"] = message;
  sendJson(resp, QJsonDocument(o), status);
}
