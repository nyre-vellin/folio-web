#include "DesktopMainWindow.h"
#include "FolioSchemeHandler.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>

int main(int argc, char* argv[])
{
    // Must register custom folio:// URL scheme BEFORE creating QApplication.
    FolioSchemeHandler::registerScheme();

    // Crisp fractional HiDPI scaling on Fedora KDE Plasma 6 (Wayland & X11).
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough
    );

    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("FolioPKM"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("foliopkm.local"));
    QCoreApplication::setApplicationName(QStringLiteral("Folio"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("folio"));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app_icon.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Folio — Offline-first 1:1 Notion workspace for Fedora KDE (C++20 & Qt 6)")
    );
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption distOption(
        QStringList{QStringLiteral("d"), QStringLiteral("dist")},
        QStringLiteral("Override path to built web bundle directory (dist/)."),
        QStringLiteral("directory")
    );
    parser.addOption(distOption);
    parser.process(app);

    QString webDistDir = parser.value(distOption).trimmed();
    if (webDistDir.isEmpty()) {
        webDistDir = FolioSchemeHandler::resolveWebDistDir(QCoreApplication::applicationDirPath());
    }

    DesktopMainWindow window(webDistDir);
    window.show();

    return app.exec();
}
