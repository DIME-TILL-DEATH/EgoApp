#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTranslator>
#include <QLocale>

#include "core.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    app.setOrganizationName("AMT");
    app.setApplicationName("WavConverter");
    Core::migrateLegacySettings();

    QTranslator translator;
    if (QLocale::system().name().startsWith(QStringLiteral("ru"))
        && translator.load(QStringLiteral(":/i18n/WavConverter_ru.qm")))
        app.installTranslator(&translator);

    QQmlApplicationEngine engine;
    Core core;
    engine.rootContext()->setContextProperty("_core", &core);

#ifdef Q_OS_MACOS
    QQuickStyle::setStyle("Basic");
#endif

    engine.addImportPath(":/");
    const QUrl url(QStringLiteral("qrc:/main.qml"));
    QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreated, &app,
            [url](QObject *object, const QUrl &objectUrl)
            {
                if (!object && url == objectUrl)
                    QCoreApplication::exit(-1);
            },
            Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
