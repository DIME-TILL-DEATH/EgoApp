#include <QQuickItem>
#include <QQuickView>
#include <QTest>
#include <QUrl>

#include <memory>

class PlaylistKeyboardNavigationTests : public QObject
{
    Q_OBJECT

private:
    static bool isWithin(QQuickItem *item, QQuickItem *ancestor)
    {
        for (auto *current = item; current; current = current->parentItem())
        {
            if (current == ancestor)
                return true;
        }
        return false;
    }

    std::unique_ptr<QQuickView> createView(QObject **listView)
    {
        auto view = std::make_unique<QQuickView>();
        view->setSource(QUrl::fromLocalFile(QStringLiteral(PLAYLIST_KEYBOARD_NAVIGATION_TEST_QML)));
        if (view->status() != QQuickView::Ready)
            return {};

        QObject *list = view->rootObject()->findChild<QObject *>(QStringLiteral("songList"));
        if (!list)
            return {};

        *listView = list;
        view->show();
        view->requestActivate();
        // The offscreen platform does not guarantee native window exposure.
        // Request activation and verify focus through the Qt Quick scene.
        QTest::qWait(50);
        if (!view->isVisible())
            return {};
        return view;
    }

private slots:

    void startsWithoutSelectionAndNavigatesInBothDirections()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);
        QTRY_VERIFY(view->activeFocusItem() == qobject_cast<QQuickItem *>(list));
        QCOMPARE(list->property("currentIndex").toInt(), -1);

        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(list->property("currentIndex").toInt(), 0);

        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(list->property("currentIndex").toInt(), 1);

        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 0);

        list->setProperty("currentIndex", -1);
        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 2);
    }

    void arrowKeysAreNotCapturedWhenAnotherControlHasFocus()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);

        auto *otherControl =
                qobject_cast<QQuickItem *>(view->rootObject()->findChild<QObject *>(QStringLiteral("otherControl")));
        QVERIFY(otherControl);
        otherControl->forceActiveFocus();
        QTRY_VERIFY(view->activeFocusItem() == otherControl);

        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(list->property("currentIndex").toInt(), -1);
    }

    void changingSelectionDoesNotRequestPlayback()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);

        QObject *playlist = view->rootObject()->findChild<QObject *>(QStringLiteral("playlistTarget"));
        QVERIFY(playlist);

        list->setProperty("currentIndex", 0);
        QCOMPARE(playlist->property("toggleCount").toInt(), 0);

        list->setProperty("currentIndex", 1);
        QCOMPARE(playlist->property("toggleCount").toInt(), 0);

        QTest::keyClick(view.get(), Qt::Key_Space);
        QCOMPARE(playlist->property("toggleCount").toInt(), 1);
    }

    void navigationControllerRoutesKeysToTheActiveContext()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);
        QTRY_VERIFY(view->activeFocusItem() == qobject_cast<QQuickItem *>(list));
        QObject *controller = view->rootObject()->findChild<QObject *>(QStringLiteral("navigationController"));
        QObject *playlist = view->rootObject()->findChild<QObject *>(QStringLiteral("playlistTarget"));
        QObject *tree = view->rootObject()->findChild<QObject *>(QStringLiteral("audioTreeTarget"));
        QVERIFY(controller);
        QVERIFY(playlist);
        QVERIFY(tree);
        QCOMPARE(controller->property("activeContext").toInt(), 0);
        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(playlist->property("lastDelta").toInt(), 1);
        QCOMPARE(list->property("currentIndex").toInt(), 0);
        QCOMPARE(playlist->property("toggleCount").toInt(), 0);
        QTest::keyClick(view.get(), Qt::Key_Tab);
        QCOMPARE(controller->property("activeContext").toInt(), 1);
        QCOMPARE(tree->property("focusCount").toInt(), 1);
        QTRY_VERIFY(view->activeFocusItem() == qobject_cast<QQuickItem *>(tree));
        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(tree->property("lastDelta").toInt(), -1);
        QTest::keyClick(view.get(), Qt::Key_Space);
        QCOMPARE(tree->property("toggleCount").toInt(), 1);
        QCOMPARE(playlist->property("toggleCount").toInt(), 0);
        QTest::keyClick(view.get(), Qt::Key_Tab);
        QCOMPARE(controller->property("activeContext").toInt(), 0);
        QCOMPARE(playlist->property("focusCount").toInt(), 1);
        QTRY_VERIFY(isWithin(view->activeFocusItem(), qobject_cast<QQuickItem *>(list)));
    }

    void navigationControllerLeavesUnrelatedKeysUnhandled()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);
        QObject *controller = view->rootObject()->findChild<QObject *>(QStringLiteral("navigationController"));
        QVERIFY(controller);
        QVariant handled;
        QVERIFY(QMetaObject::invokeMethod(controller, "handleKey", Q_RETURN_ARG(QVariant, handled),
                                          Q_ARG(QVariant, QVariant(int(Qt::Key_A)))));
        QVERIFY(!handled.toBool());
    }

    void navigationStopsAtPlaylistBoundaries()
    {
        QObject *list = nullptr;
        auto view = createView(&list);
        QVERIFY(view);
        QTRY_VERIFY(view->activeFocusItem() == qobject_cast<QQuickItem *>(list));

        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 2);
        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 1);
        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 0);
        QTest::keyClick(view.get(), Qt::Key_Up);
        QCOMPARE(list->property("currentIndex").toInt(), 0);

        QTest::keyClick(view.get(), Qt::Key_Down);
        QTest::keyClick(view.get(), Qt::Key_Down);
        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(list->property("currentIndex").toInt(), 2);
    }
};

QTEST_MAIN(PlaylistKeyboardNavigationTests)
#include "playlist_keyboard_navigation_tests.moc"
