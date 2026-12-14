#include "DesktopMainWindow.h"

#include "FolioNativeBridge.h"
#include "FolioSchemeHandler.h"

#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QPalette>
#include <QPointer>
#include <QSettings>
#include <QShortcut>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTimer>
#include <QUrl>
#include <QWebChannel>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace {

class ExternalLinkRedirectPage final : public QWebEnginePage
{
public:
    explicit ExternalLinkRedirectPage(QWebEngineProfile* profile, QObject* parent = nullptr)
        : QWebEnginePage(profile, parent)
    {
    }

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override
    {
        Q_UNUSED(type);
        Q_UNUSED(isMainFrame);
        if (url.scheme() == QLatin1String("http")
            || url.scheme() == QLatin1String("https")
            || url.scheme() == QLatin1String("mailto")) {
            QDesktopServices::openUrl(url);
        }
        deleteLater();
        return false;
    }
};

class FolioWebPage final : public QWebEnginePage
{
public:
    explicit FolioWebPage(QWebEngineProfile* profile, QObject* parent = nullptr)
        : QWebEnginePage(profile, parent)
    {
    }

protected:
    bool acceptNavigationRequest(const QUrl& url, NavigationType type, bool isMainFrame) override
    {
        Q_UNUSED(type);
        if (url.scheme() == QLatin1String(FolioSchemeHandler::kSchemeName)) {
            return url.host() == QLatin1String(FolioSchemeHandler::kHostName);
        }
        if (url.scheme() == QLatin1String("data")
            || url.scheme() == QLatin1String("blob")
            || url.scheme() == QLatin1String("about")) {
            return true;
        }

        if (isMainFrame
            && (url.scheme() == QLatin1String("http")
                || url.scheme() == QLatin1String("https")
                || url.scheme() == QLatin1String("mailto"))) {
            QDesktopServices::openUrl(url);
            return false;
        }

        return false;
    }

    QWebEnginePage* createWindow(WebWindowType type) override
    {
        Q_UNUSED(type);
        return new ExternalLinkRedirectPage(profile(), this);
    }
};

} // namespace

DesktopMainWindow::DesktopMainWindow(const QString& webDistDir, QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Folio"));
    setMinimumSize(760, 520);

    // 1. Persistent local-only WebEngine profile under ~/.local/share/FolioPKM/Folio/webengine
    const QString profileRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("webengine"));
    QDir().mkpath(profileRoot);

    m_profile = new QWebEngineProfile(QStringLiteral("FolioOfflineProfile"), this);
    m_profile->setPersistentStoragePath(profileRoot + QStringLiteral("/storage"));
    m_profile->setCachePath(profileRoot + QStringLiteral("/cache"));
    m_profile->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
    m_profile->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);

    // 2. Register custom offline folio://app/ scheme handler
    m_schemeHandler = new FolioSchemeHandler(webDistDir, this);
    m_profile->installUrlSchemeHandler(QByteArray(FolioSchemeHandler::kSchemeName), m_schemeHandler);

    connect(
        m_profile,
        &QWebEngineProfile::downloadRequested,
        this,
        &DesktopMainWindow::handleDownloadRequested
    );

    // 3. Configure WebEngine settings for offline desktop ergonomics
    if (auto* settings = m_profile->settings()) {
        settings->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
        settings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
        settings->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, true);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        settings->setAttribute(QWebEngineSettings::JavascriptCanPaste, true);
#endif
        settings->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, true);
        settings->setAttribute(QWebEngineSettings::FocusOnNavigationEnabled, true);
        settings->setAttribute(QWebEngineSettings::PluginsEnabled, false);
        settings->setAttribute(QWebEngineSettings::PdfViewerEnabled, false);
    }

    // 4. Inject QWebChannel + window.__folioNativeReady bootstrap before app scripts execute
    injectWebChannelBootstrap(m_profile);

    // 5. Create WebEngineView + Page + Native C++ QWebChannel Bridge
    m_webView = new QWebEngineView(this);
    auto* page = new FolioWebPage(m_profile, m_webView);
    m_webView->setPage(page);

    m_nativeBridge = new FolioNativeBridge(this, this);
    m_webChannel = new QWebChannel(page);
    m_webChannel->registerObject(QStringLiteral("folioNative"), m_nativeBridge);
    page->setWebChannel(m_webChannel);

    connect(
        m_nativeBridge,
        &FolioNativeBridge::themeChangeRequested,
        this,
        &DesktopMainWindow::applyWindowBackdrop
    );

    connect(page, &QWebEnginePage::titleChanged, this, [this](const QString& title) {
        setWindowTitle(title.isEmpty() ? QStringLiteral("Folio") : title);
    });

    // Live KDE Plasma 6 Breeze Light/Dark sync
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (auto* hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme scheme) {
            const bool dark = (scheme == Qt::ColorScheme::Dark);
            emit m_nativeBridge->systemThemeChanged(dark);
        });
    }
#endif

    // Match initial backdrop to KDE system theme to prevent white flash on launch
    applyWindowBackdrop(detectSystemDarkMode());

    setCentralWidget(m_webView);

    // Native desktop shortcuts: F11 fullscreen, Ctrl+Q quit
    auto* fullscreenShortcut = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(fullscreenShortcut, &QShortcut::activated, this, [this]() {
        if (isFullScreen()) {
            showNormal();
        } else {
            showFullScreen();
        }
    });

    auto* quitShortcut = new QShortcut(QKeySequence::Quit, this);
    connect(quitShortcut, &QShortcut::activated, this, &QWidget::close);

    restoreWindowState();

    m_webView->setUrl(QUrl(QStringLiteral("folio://app/")));
}

DesktopMainWindow::~DesktopMainWindow() = default;

bool DesktopMainWindow::detectSystemDarkMode()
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

void DesktopMainWindow::applyWindowBackdrop(bool isDark)
{
    const QColor bg = isDark ? QColor(0x19, 0x19, 0x19) : QColor(0xFF, 0xFF, 0xFF);
    if (m_webView && m_webView->page()) {
        m_webView->page()->setBackgroundColor(bg);
    }
    QPalette pal = palette();
    pal.setColor(QPalette::Window, bg);
    setPalette(pal);
    setAutoFillBackground(true);
}

void DesktopMainWindow::injectWebChannelBootstrap(QWebEngineProfile* profile)
{
    QFile qwcFile(QStringLiteral(":/qtwebchannel/qwebchannel.js"));
    QString qwcSource;
    if (qwcFile.open(QIODevice::ReadOnly)) {
        qwcSource = QString::fromUtf8(qwcFile.readAll());
    }

    const QString bootstrapSource = qwcSource + QStringLiteral(R"JS(
;(function () {
  var hasTransport = Boolean(
    window.folioNative ||
    (typeof QWebChannel !== 'undefined' && window.qt && window.qt.webChannelTransport)
  );
  if (!hasTransport) {
    window.__folioNativeReady = Promise.resolve(null);
    return;
  }
  window.__FOLIO_QT_DESKTOP__ = true;
  window.__folioNativeReady = new Promise(function (resolve) {
    if (window.folioNative) {
      resolve(window.folioNative);
      return;
    }
    if (typeof QWebChannel !== 'undefined' && window.qt && window.qt.webChannelTransport) {
      new QWebChannel(window.qt.webChannelTransport, function (channel) {
        window.folioNative = channel.objects.folioNative;
        resolve(window.folioNative);
      });
    } else {
      resolve(null);
    }
  });
})();
)JS");

    QWebEngineScript script;
    script.setName(QStringLiteral("folio-native-bridge"));
    script.setSourceCode(bootstrapSource);
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(false);
    profile->scripts()->insert(script);
}

void DesktopMainWindow::handleDownloadRequested(QWebEngineDownloadRequest* download)
{
    if (!download) {
        return;
    }

    const QString suggested = download->downloadFileName().isEmpty()
        ? QStringLiteral("folio-export.json")
        : download->downloadFileName();

    const QString defaultPath = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
        .filePath(suggested);

    const QString targetPath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Save Exported File"),
        defaultPath
    );

    if (targetPath.isEmpty()) {
        download->cancel();
        return;
    }

    const QFileInfo fi(targetPath);
    download->setDownloadDirectory(fi.absolutePath());
    download->setDownloadFileName(fi.fileName());
    download->accept();
}

void DesktopMainWindow::restoreWindowState()
{
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("desktop/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    } else {
        resize(1320, 860);
    }
}

void DesktopMainWindow::saveWindowState() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("desktop/geometry"), saveGeometry());
}

void DesktopMainWindow::closeEvent(QCloseEvent* event)
{
    saveWindowState();
    if (!m_allowCloseAfterFlush && m_webView && m_webView->page()) {
        m_allowCloseAfterFlush = true;
        event->ignore();
        QPointer<DesktopMainWindow> guard(this);
        m_webView->page()->runJavaScript(
            QStringLiteral("window.__folioFlushPersistence && window.__folioFlushPersistence()"),
            [guard](const QVariant&) {
                if (!guard) {
                    return;
                }
                QTimer::singleShot(120, guard.data(), &QWidget::close);
            }
        );
        return;
    }
    QMainWindow::closeEvent(event);
}
