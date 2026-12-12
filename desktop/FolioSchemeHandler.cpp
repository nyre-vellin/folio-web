#include "FolioSchemeHandler.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QStringList>
#include <QUrl>
#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>

FolioSchemeHandler::FolioSchemeHandler(const QString& webDistDir, QObject* parent)
    : QWebEngineUrlSchemeHandler(parent)
{
    const QFileInfo info(webDistDir);
    if (info.exists() && info.isDir()) {
        m_canonicalDistDir = info.canonicalFilePath();
    }
}

void FolioSchemeHandler::registerScheme()
{
    QWebEngineUrlScheme scheme(QByteArray(kSchemeName));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setDefaultPort(QWebEngineUrlScheme::PortUnspecified);
    scheme.setFlags(
        QWebEngineUrlScheme::SecureScheme
        | QWebEngineUrlScheme::LocalAccessAllowed
        | QWebEngineUrlScheme::CorsEnabled
        | QWebEngineUrlScheme::FetchApiAllowed
    );
    QWebEngineUrlScheme::registerScheme(scheme);
}

QString FolioSchemeHandler::resolveWebDistDir(const QString& appDirPath)
{
    const QString envOverride = qEnvironmentVariable("FOLIO_WEB_DIST_DIR").trimmed();
    if (!envOverride.isEmpty() && QFileInfo::exists(envOverride + QStringLiteral("/index.html"))) {
        return QFileInfo(envOverride).canonicalFilePath();
    }

    const QStringList candidates = {
        // Installed on Fedora (/usr/share/folio/web or ~/.local/share/folio/web)
        QDir(appDirPath).cleanPath(appDirPath + QStringLiteral("/../share/folio/web")),
        // Portable bundle next to binary
        QDir(appDirPath).cleanPath(appDirPath + QStringLiteral("/web")),
        // In-tree build directory (e.g. ./build/folio -> ../dist)
        QDir(appDirPath).cleanPath(appDirPath + QStringLiteral("/../dist")),
        // Multi-config build directory (e.g. ./build/Release/folio -> ../../dist)
        QDir(appDirPath).cleanPath(appDirPath + QStringLiteral("/../../dist")),
        // Current working directory fallback
        QDir::current().filePath(QStringLiteral("dist")),
    };

    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate + QStringLiteral("/index.html"))) {
            return QFileInfo(candidate).canonicalFilePath();
        }
    }

    return {};
}

QByteArray FolioSchemeHandler::mimeTypeForPath(const QString& filePath)
{
    const QString lower = filePath.toLower();
    if (lower.endsWith(QStringLiteral(".html")) || lower.endsWith(QStringLiteral(".htm"))) {
        return QByteArrayLiteral("text/html");
    }
    if (lower.endsWith(QStringLiteral(".js")) || lower.endsWith(QStringLiteral(".mjs"))) {
        return QByteArrayLiteral("application/javascript");
    }
    if (lower.endsWith(QStringLiteral(".css"))) {
        return QByteArrayLiteral("text/css");
    }
    if (lower.endsWith(QStringLiteral(".svg"))) {
        return QByteArrayLiteral("image/svg+xml");
    }
    if (lower.endsWith(QStringLiteral(".woff2"))) {
        return QByteArrayLiteral("font/woff2");
    }
    if (lower.endsWith(QStringLiteral(".woff"))) {
        return QByteArrayLiteral("font/woff");
    }
    if (lower.endsWith(QStringLiteral(".png"))) {
        return QByteArrayLiteral("image/png");
    }
    if (lower.endsWith(QStringLiteral(".jpg")) || lower.endsWith(QStringLiteral(".jpeg"))) {
        return QByteArrayLiteral("image/jpeg");
    }
    if (lower.endsWith(QStringLiteral(".webp"))) {
        return QByteArrayLiteral("image/webp");
    }
    if (lower.endsWith(QStringLiteral(".json")) || lower.endsWith(QStringLiteral(".webmanifest"))) {
        return QByteArrayLiteral("application/json");
    }
    if (lower.endsWith(QStringLiteral(".wasm"))) {
        return QByteArrayLiteral("application/wasm");
    }

    static const QMimeDatabase mimeDb;
    const QMimeType mime = mimeDb.mimeTypeForFile(filePath);
    if (mime.isValid()) {
        return mime.name().toUtf8();
    }
    return QByteArrayLiteral("application/octet-stream");
}

QString FolioSchemeHandler::resolveSafeFilePath(const QString& requestPath) const
{
    if (m_canonicalDistDir.isEmpty()) {
        return {};
    }

    QString relative = requestPath;
    while (relative.startsWith(QLatin1Char('/'))) {
        relative.remove(0, 1);
    }
    if (relative.isEmpty()) {
        relative = QStringLiteral("index.html");
    }

    // Reject path traversal sequences up front.
    if (relative.contains(QStringLiteral("..")) || relative.contains(QLatin1Char('\\'))) {
        return {};
    }

    const QString rawCandidate = m_canonicalDistDir + QLatin1Char('/') + relative;
    QFileInfo candidateInfo(rawCandidate);

    // SPA fallback for extensionless client routes.
    if ((!candidateInfo.exists() || candidateInfo.isDir()) && !relative.contains(QLatin1Char('.'))) {
        candidateInfo.setFile(m_canonicalDistDir + QStringLiteral("/index.html"));
    }

    if (!candidateInfo.exists() || !candidateInfo.isFile()) {
        return {};
    }

    const QString canonicalFile = candidateInfo.canonicalFilePath();
    const QString prefix = m_canonicalDistDir.endsWith(QLatin1Char('/'))
        ? m_canonicalDistDir
        : (m_canonicalDistDir + QLatin1Char('/'));

    if (!canonicalFile.startsWith(prefix)) {
        return {};
    }
    return canonicalFile;
}

void FolioSchemeHandler::requestStarted(QWebEngineUrlRequestJob* job)
{
    if (!job) {
        return;
    }

    const QUrl url = job->requestUrl();
    if (url.host() != QLatin1String(kHostName)) {
        job->fail(QWebEngineUrlRequestJob::UrlInvalid);
        return;
    }

    if (m_canonicalDistDir.isEmpty()) {
        auto* buf = new QBuffer(job);
        buf->setData(QByteArrayLiteral(
            "<!doctype html><html><body style=\"font-family:sans-serif;padding:40px;color:#37352F\">"
            "<h2>Folio web bundle not found</h2>"
            "<p>Run <code>npm run build</code> in the project root to build <code>dist/</code>, "
            "then relaunch Folio.</p></body></html>"));
        buf->open(QIODevice::ReadOnly);
        job->reply(QByteArrayLiteral("text/html"), buf);
        return;
    }

    const QString filePath = resolveSafeFilePath(url.path());
    if (filePath.isEmpty()) {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }

    auto* file = new QFile(filePath, job);
    if (!file->open(QIODevice::ReadOnly)) {
        file->deleteLater();
        job->fail(QWebEngineUrlRequestJob::RequestFailed);
        return;
    }

    job->reply(mimeTypeForPath(filePath), file);
}
