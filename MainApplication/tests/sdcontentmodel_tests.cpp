    void sdContentTreeShowsDeviceWavAndMidiFiles()
    {
        QTemporaryDir workspace;
        QVERIFY(workspace.isValid());
        const QString songsPath = QDir(workspace.path()).filePath(QStringLiteral("SONGS"));
        QVERIFY(QDir().mkpath(songsPath));
        const QString wavPath = QDir(songsPath).filePath(QStringLiteral("track.wav"));
        const QString midiPath = QDir(songsPath).filePath(QStringLiteral("track.mid"));
        const QString mp3Path = QDir(songsPath).filePath(QStringLiteral("track.mp3"));
        for (const QString &path : { wavPath, midiPath, mp3Path })
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write("media"), qint64(5));
        }
        SdContentModel model;
        model.setWorkspace(QDir(workspace.path()));
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, wavPath).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(proxyIndexForPath(model, midiPath).isValid(), 5000);
        QVERIFY(QFileInfo::exists(mp3Path));
        QVERIFY(!proxyIndexForPath(model, mp3Path).isValid());
    }

    void addContentUsesParentDirectoryWhenAFileIsSelected()
    {