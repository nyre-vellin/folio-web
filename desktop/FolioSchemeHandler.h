#pragma once

#include <QByteArray>
#include <QString>
#include <QWebEngineUrlSchemeHandler>

class FolioSchemeHandler final : public QWebEngineUrlSchemeHandler
{
    Q_OBJECT

public:
    static constexpr const char* kSchemeName = "folio";
    static constexpr const char* kHostName = "app";

    explicit FolioSchemeHandler(const QString& webDistDir, QObject* parent = nullptr);

    void requestStarted(QWebEngineUrlRequestJob* job) override;

    static void registerScheme();
    static QString resolveWebDistDir(const QString& appDirPath);

private:
    static QByteArray mimeTypeForPath(const QString& filePath);
    QString resolveSafeFilePath(const QString& requestPath) const;

    QString m_canonicalDistDir;
};
