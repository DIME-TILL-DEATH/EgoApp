#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTranslator>
#include <QLocale>

#include "core.h"

int main(int argc, char *argv[])
{
    QApplication::setStyle("Fusion");
    QApplication app(argc, argv);

    app.setOrganizationName("AMT");
    app.setApplicationName("WavConverter");
    Core::migrateLegacySettings();

    QTranslator translator;
    if (QLocale::system().name().startsWith(QStringLiteral("ru"))
        && translator.load(QStringLiteral(":/i18n/WavConverter_ru.qm")))
        app.installTranslator(&translator);

    QQuickStyle::setStyle("Fusion");

    QQmlApplicationEngine engine;
    Core core;
    engine.rootContext()->setContextProperty("_core", &core);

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
