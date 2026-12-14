#pragma once

#include <QObject>
#include <QString>

class QWidget;

class FolioNativeBridge final : public QObject
{
    Q_OBJECT

public:
    explicit FolioNativeBridge(QWidget* dialogParent, QObject* parent = nullptr);

    Q_INVOKABLE QString getPlatformInfo() const;
    Q_INVOKABLE QString getWorkspaceDir() const;
    Q_INVOKABLE QString loadWorkspaceJson() const;
    Q_INVOKABLE bool saveWorkspaceJson(const QString& json);

    Q_INVOKABLE QString saveAssetBase64(
        const QString& assetId,
        const QString& mimeType,
        const QString& base64Data
    );
    Q_INVOKABLE QString loadAssetDataUrl(const QString& assetId) const;
    Q_INVOKABLE bool deleteAsset(const QString& assetId);

    Q_INVOKABLE QString chooseSyncFolder();
    Q_INVOKABLE QString getSavedSyncFolder() const;
    Q_INVOKABLE bool mirrorMarkdownFiles(
        const QString& folderPath,
        const QString& filesJson,
        const QString& workspaceSnapshotJson
    );

    Q_INVOKABLE bool exportTextFile(
        const QString& suggestedName,
        const QString& content,
        const QString& filter
    );

    Q_INVOKABLE void notifyThemeChanged(bool isDark);

signals:
    void themeChangeRequested(bool isDark);
    void systemThemeChanged(bool isDark);

private:
    static QString sanitizeAssetId(const QString& rawId);
    static QString sanitizeRelativeFilename(const QString& rawName);
    static QString extensionForMime(const QString& mimeType);
    static QString mimeForExtension(const QString& ext);
    static bool writeFileAtomically(const QString& absolutePath, const QByteArray& bytes);

    QString ensureWorkspaceDir() const;
    QString ensureAssetsDir() const;

    QWidget* m_dialogParent = nullptr;
};
