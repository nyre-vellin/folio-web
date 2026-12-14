#include "FolioNativeBridge.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QSysInfo>
#include <QUuid>
#include <QWidget>

namespace {

constexpr const char* kSyncFolderKey = "native/syncFolderPath";
constexpr const char* kWorkspaceFileName = "workspace.json";
constexpr const char* kSyncManifestFileName = ".folio-sync-manifest.json";

bool detectNativeSystemDarkMode()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (const auto* hints = QGuiApplication::styleHints()) {
        if (hints->colorScheme() == Qt::ColorScheme::Dark) {
            return true;
        }
        if (hints->colorScheme() == Qt::ColorScheme::Light) {
            return false;
        }
    }
#endif
    const QColor windowBg = QApplication::palette().color(QPalette::Window);
    return windowBg.lightness() < 128;
}

} // namespace

FolioNativeBridge::FolioNativeBridge(QWidget* dialogParent, QObject* parent)
    : QObject(parent)
    , m_dialogParent(dialogParent)
{
}

QString FolioNativeBridge::sanitizeAssetId(const QString& rawId)
{
    QString cleaned = rawId.trimmed();
    cleaned.remove(QRegularExpression(QStringLiteral("[^a-zA-Z0-9_-]")));
    if (cleaned.isEmpty()) {
        cleaned = QStringLiteral("asset_") + QUuid::createUuid().toString(QUuid::Id128);
    }
    return cleaned.left(96);
}

QString FolioNativeBridge::sanitizeRelativeFilename(const QString& rawName)
{
    QString cleaned = QFileInfo(rawName).fileName().trimmed();
    cleaned.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]")), QStringLiteral("_"));
    cleaned.remove(QStringLiteral(".."));
    if (cleaned.isEmpty() || cleaned == QStringLiteral(".") || cleaned == QStringLiteral("..")) {
        cleaned = QStringLiteral("Untitled.md");
    }
    return cleaned.left(180);
}

QString FolioNativeBridge::extensionForMime(const QString& mimeType)
{
    const QString lower = mimeType.toLower();
    if (lower.contains(QStringLiteral("png"))) return QStringLiteral("png");
    if (lower.contains(QStringLiteral("jpeg")) || lower.contains(QStringLiteral("jpg"))) return QStringLiteral("jpg");
    if (lower.contains(QStringLiteral("webp"))) return QStringLiteral("webp");
    if (lower.contains(QStringLiteral("gif"))) return QStringLiteral("gif");
    if (lower.contains(QStringLiteral("svg"))) return QStringLiteral("svg");
    if (lower.contains(QStringLiteral("avif"))) return QStringLiteral("avif");
    return QStringLiteral("bin");
}

QString FolioNativeBridge::mimeForExtension(const QString& ext)
{
    const QString lower = ext.toLower();
    if (lower == QStringLiteral("png")) return QStringLiteral("image/png");
    if (lower == QStringLiteral("jpg") || lower == QStringLiteral("jpeg")) return QStringLiteral("image/jpeg");
    if (lower == QStringLiteral("webp")) return QStringLiteral("image/webp");
    if (lower == QStringLiteral("gif")) return QStringLiteral("image/gif");
    if (lower == QStringLiteral("svg")) return QStringLiteral("image/svg+xml");
    if (lower == QStringLiteral("avif")) return QStringLiteral("image/avif");
    return QStringLiteral("application/octet-stream");
}

bool FolioNativeBridge::writeFileAtomically(const QString& absolutePath, const QByteArray& bytes)
{
    QSaveFile file(absolutePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

QString FolioNativeBridge::ensureWorkspaceDir() const
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString dirPath = QDir(base).filePath(QStringLiteral("workspace"));
    QDir().mkpath(dirPath);
    return dirPath;
}

QString FolioNativeBridge::ensureAssetsDir() const
{
    const QString dirPath = QDir(ensureWorkspaceDir()).filePath(QStringLiteral("assets"));
    QDir().mkpath(dirPath);
    return dirPath;
}

QString FolioNativeBridge::getPlatformInfo() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("runtime"), QStringLiteral("qt6-webengine"));
    obj.insert(QStringLiteral("appVersion"), QCoreApplication::applicationVersion());
    obj.insert(QStringLiteral("os"), QSysInfo::prettyProductName());
    obj.insert(QStringLiteral("desktop"), qEnvironmentVariable("XDG_CURRENT_DESKTOP", QStringLiteral("Linux")));
    obj.insert(QStringLiteral("workspaceDir"), ensureWorkspaceDir());
    obj.insert(QStringLiteral("syncFolder"), getSavedSyncFolder());
    obj.insert(QStringLiteral("systemDark"), detectNativeSystemDarkMode());
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QString FolioNativeBridge::getWorkspaceDir() const
{
    return ensureWorkspaceDir();
}

QString FolioNativeBridge::loadWorkspaceJson() const
{
    const QString filePath = QDir(ensureWorkspaceDir()).filePath(QString::fromLatin1(kWorkspaceFileName));
    QFile file(filePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

bool FolioNativeBridge::saveWorkspaceJson(const QString& json)
{
    if (json.isEmpty()) {
        return false;
    }
    const QString filePath = QDir(ensureWorkspaceDir()).filePath(QString::fromLatin1(kWorkspaceFileName));
    return writeFileAtomically(filePath, json.toUtf8());
}

QString FolioNativeBridge::saveAssetBase64(
    const QString& assetId,
    const QString& mimeType,
    const QString& base64Data
)
{
    const QString safeId = sanitizeAssetId(assetId);
    const QString ext = extensionForMime(mimeType);
    const QByteArray binary = QByteArray::fromBase64(base64Data.toLatin1());
    if (binary.isEmpty()) {
        return {};
    }

    const QString targetPath = QDir(ensureAssetsDir()).filePath(safeId + QLatin1Char('.') + ext);
    if (!writeFileAtomically(targetPath, binary)) {
        return {};
    }
    return QStringLiteral("folio-asset://") + safeId;
}

QString FolioNativeBridge::loadAssetDataUrl(const QString& assetId) const
{
    const QString safeId = sanitizeAssetId(assetId);
    const QDir assetsDir(ensureAssetsDir());
    const QStringList matches = assetsDir.entryList(
        QStringList{safeId + QStringLiteral(".*")},
        QDir::Files | QDir::Readable
    );
    if (matches.isEmpty()) {
        return {};
    }

    const QString filePath = assetsDir.filePath(matches.first());
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    const QString mime = mimeForExtension(QFileInfo(filePath).suffix());
    const QByteArray b64 = file.readAll().toBase64();
    return QStringLiteral("data:") + mime + QStringLiteral(";base64,") + QString::fromLatin1(b64);
}

bool FolioNativeBridge::deleteAsset(const QString& assetId)
{
    const QString safeId = sanitizeAssetId(assetId);
    const QDir assetsDir(ensureAssetsDir());
    const QStringList matches = assetsDir.entryList(
        QStringList{safeId + QStringLiteral(".*")},
        QDir::Files
    );
    bool removedAny = false;
    for (const QString& match : matches) {
        if (QFile::remove(assetsDir.filePath(match))) {
            removedAny = true;
        }
    }
    return removedAny;
}

QString FolioNativeBridge::chooseSyncFolder()
{
    const QString startDir = getSavedSyncFolder().isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
        : getSavedSyncFolder();

    const QString selected = QFileDialog::getExistingDirectory(
        m_dialogParent,
        QStringLiteral("Choose Local Folder for Folio Markdown Mirror"),
        startDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );
    if (selected.isEmpty()) {
        return {};
    }

    QSettings settings;
    settings.setValue(QString::fromLatin1(kSyncFolderKey), selected);
    return selected;
}

QString FolioNativeBridge::getSavedSyncFolder() const
{
    const QString saved = QSettings().value(QString::fromLatin1(kSyncFolderKey)).toString().trimmed();
    if (!saved.isEmpty() && QFileInfo(saved).isDir()) {
        return saved;
    }
    return {};
}

bool FolioNativeBridge::mirrorMarkdownFiles(
    const QString& folderPath,
    const QString& filesJson,
    const QString& workspaceSnapshotJson
)
{
    const QFileInfo folderInfo(folderPath);
    if (folderPath.isEmpty() || !folderInfo.exists() || !folderInfo.isDir()) {
        return false;
    }

    const QString canonicalRoot = folderInfo.canonicalFilePath();
    const QDir rootDir(canonicalRoot);

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(filesJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }

    QStringList previousFiles;
    const QString manifestPath = rootDir.filePath(QString::fromLatin1(kSyncManifestFileName));
    QFile manifestIn(manifestPath);
    if (manifestIn.exists() && manifestIn.open(QIODevice::ReadOnly)) {
        const QJsonDocument prevDoc = QJsonDocument::fromJson(manifestIn.readAll());
        if (prevDoc.isObject()) {
            const QJsonArray arr = prevDoc.object().value(QStringLiteral("files")).toArray();
            for (const QJsonValue& v : arr) {
                if (v.isString()) {
                    previousFiles.append(v.toString());
                }
            }
        }
    }

    bool allOk = true;
    if (!workspaceSnapshotJson.isEmpty()) {
        const QString snapPath = rootDir.filePath(QStringLiteral(".folio-workspace.json"));
        if (!writeFileAtomically(snapPath, workspaceSnapshotJson.toUtf8())) {
            allOk = false;
        }
    }

    QSet<QString> nextFiles;
    QJsonArray nextManifestArray;
    const QJsonObject filesObj = doc.object();
    for (auto it = filesObj.constBegin(); it != filesObj.constEnd(); ++it) {
        const QString safeName = sanitizeRelativeFilename(it.key());
        const QString targetPath = rootDir.filePath(safeName);
        if (!writeFileAtomically(targetPath, it.value().toString().toUtf8())) {
            allOk = false;
        } else {
            nextFiles.insert(safeName);
            nextManifestArray.append(safeName);
        }
    }

    QJsonObject nextManifestObj;
    nextManifestObj.insert(QStringLiteral("files"), nextManifestArray);
    if (!writeFileAtomically(manifestPath, QJsonDocument(nextManifestObj).toJson(QJsonDocument::Indented))) {
        allOk = false;
    }

    if (allOk) {
        for (const QString& oldName : previousFiles) {
            const QString safeOld = sanitizeRelativeFilename(oldName);
            if (!nextFiles.contains(safeOld)
                && safeOld != QLatin1String(".folio-workspace.json")
                && safeOld != QLatin1String(kSyncManifestFileName)
                && safeOld.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) {
                QFile::remove(rootDir.filePath(safeOld));
            }
        }
    }

    return allOk;
}

bool FolioNativeBridge::exportTextFile(
    const QString& suggestedName,
    const QString& content,
    const QString& filter
)
{
    const QString safeName = sanitizeRelativeFilename(suggestedName);
    const QString defaultPath = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(safeName);

    const QString chosen = QFileDialog::getSaveFileName(
        m_dialogParent,
        QStringLiteral("Export File"),
        defaultPath,
        filter.isEmpty() ? QStringLiteral("All Files (*)") : filter
    );
    if (chosen.isEmpty()) {
        return false;
    }

    return writeFileAtomically(chosen, content.toUtf8());
}

void FolioNativeBridge::notifyThemeChanged(bool isDark)
{
    emit themeChangeRequested(isDark);
}
