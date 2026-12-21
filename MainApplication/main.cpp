#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QString>

int main(int argc, char *argv[])
{
    // Qt Labs Platform falls back to Qt Widgets for menus on Windows.
    // Use Fusion there as well as in Qt Quick Controls so both consume the
    // same system palette. Native macOS menus remain native.
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);

    app.setOrganizationName("AMT electronics");
    app.setOrganizationDomain("amtelectronics.com");
    app.setApplicationName("EgoGig");
    app.setApplicationVersion(QStringLiteral(EGOGIG_APP_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/EgoGig-App.ico")));

    QQuickStyle::setStyle("Fusion");

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));

    QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app, []() { QCoreApplication::exit(-1); },
            Qt::QueuedConnection);
    engine.loadFromModule("EgoApp", "Main");

    return app.exec();
}
