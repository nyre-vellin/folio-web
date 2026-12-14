#pragma once

#include <QMainWindow>
#include <QString>

class FolioNativeBridge;
class FolioSchemeHandler;
class QCloseEvent;
class QWebChannel;
class QWebEngineDownloadRequest;
class QWebEngineProfile;
class QWebEngineView;

class DesktopMainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit DesktopMainWindow(const QString& webDistDir, QWidget* parent = nullptr);
    ~DesktopMainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void applyWindowBackdrop(bool isDark);
    void handleDownloadRequested(QWebEngineDownloadRequest* download);

private:
    static bool detectSystemDarkMode();
    void injectWebChannelBootstrap(QWebEngineProfile* profile);
    void restoreWindowState();
    void saveWindowState() const;

    QWebEngineProfile* m_profile = nullptr;
    FolioSchemeHandler* m_schemeHandler = nullptr;
    QWebEngineView* m_webView = nullptr;
    QWebChannel* m_webChannel = nullptr;
    FolioNativeBridge* m_nativeBridge = nullptr;
    bool m_allowCloseAfterFlush = false;
};
