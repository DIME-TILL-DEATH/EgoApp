#include <QQuickItem>
#include <QQuickView>
#include <QTest>
#include <QUrl>

#include <memory>

class PlaylistKeyboardNavigationTests : public QObject
{
    Q_OBJECT

private:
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
        // The offscreen platform used by CI does not guarantee an exposed
        // native window. Visibility and active-focus assertions below are
        // the relevant conditions for synthetic Qt Quick key events.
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

        auto *otherControl = qobject_cast<QQuickItem *>(
            view->rootObject()->findChild<QObject *>(QStringLiteral("otherControl")));
        QVERIFY(otherControl);
        otherControl->forceActiveFocus();
        QTRY_VERIFY(view->activeFocusItem() == otherControl);

        QTest::keyClick(view.get(), Qt::Key_Down);
        QCOMPARE(list->property("currentIndex").toInt(), -1);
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
