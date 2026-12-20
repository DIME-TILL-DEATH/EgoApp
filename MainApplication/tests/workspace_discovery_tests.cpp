#include "workspacediscovery.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class FakeMountedVolumeProvider final : public UiCoreMountedVolumeProvider
{
public:
    QList<MountedWorkspaceVolume> mountedVolumes() const override { return volumes; }

    QList<MountedWorkspaceVolume> volumes;
};

class RecordingWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
    WorkspaceMarkerInspection inspectWorkspaceMarker(const QString &rootPath) const override
    {
        inspectedRoots.append(QDir::cleanPath(rootPath));
        if (unreadableRoots.contains(QDir::cleanPath(rootPath)))
            return WorkspaceMarkerInspection::Unreadable;
        return UiCoreWorkspaceFileSystem::inspectWorkspaceMarker(rootPath);
    }

    mutable QStringList inspectedRoots;
    QStringList unreadableRoots;
};

class WorkspaceDiscoveryTests final : public QObject
{
    Q_OBJECT

private slots:

    void discoversOnlyRootLevelWorkspaceMarkers()
    {
        QTemporaryDir temporaryRoot;
        QVERIFY(temporaryRoot.isValid());
        const QString candidateRoot = temporaryRoot.filePath(QStringLiteral("candidate"));
        const QString nestedOnlyRoot = temporaryRoot.filePath(QStringLiteral("nested-only"));
        QVERIFY(QDir().mkpath(candidateRoot));
        QVERIFY(QDir().mkpath(QDir(nestedOnlyRoot).filePath(QStringLiteral("subfolder"))));

        QFile marker(QDir(candidateRoot).filePath(QStringLiteral("system.ego")));
        QVERIFY(marker.open(QIODevice::WriteOnly));
        marker.write("workspace marker");
        marker.close();

        QFile nestedMarker(QDir(nestedOnlyRoot).filePath(QStringLiteral("subfolder/system.ego")));
        QVERIFY(nestedMarker.open(QIODevice::WriteOnly));
        nestedMarker.write("not a root marker");
        nestedMarker.close();

        FakeMountedVolumeProvider volumes;
        volumes.volumes = {
            { QStringLiteral("Candidate SD"), candidateRoot, true },
            { QStringLiteral("Nested only"), nestedOnlyRoot, true },
        };
        RecordingWorkspaceFileSystem fileSystem;
        WorkspaceRootDiscovery discovery(volumes, fileSystem);

        const WorkspaceDiscoveryResult result = discovery.discover();

        QCOMPARE(result.completeness, WorkspaceDiscoveryCompleteness::Complete);
        QCOMPARE(result.candidates.size(), 1);
        QCOMPARE(result.candidates.constFirst().displayName, QStringLiteral("Candidate SD"));
        QCOMPARE(QDir::cleanPath(result.candidates.constFirst().rootPath), QDir::cleanPath(candidateRoot));
        QCOMPARE(fileSystem.inspectedRoots,
                 QStringList({ QDir::cleanPath(candidateRoot), QDir::cleanPath(nestedOnlyRoot) }));
        QVERIFY(result.inaccessibleVolumes.isEmpty());
        QVERIFY(result.invalidMarkerVolumes.isEmpty());
    }

    void distinguishesUnreadableVolumesFromReadableVolumesWithoutMarker()
    {
        QTemporaryDir temporaryRoot;
        QVERIFY(temporaryRoot.isValid());
        const QString unreadableRoot = temporaryRoot.filePath(QStringLiteral("unreadable"));
        const QString emptyRoot = temporaryRoot.filePath(QStringLiteral("empty"));
        QVERIFY(QDir().mkpath(unreadableRoot));
        QVERIFY(QDir().mkpath(emptyRoot));

        FakeMountedVolumeProvider volumes;
        volumes.volumes = {
            { QStringLiteral("Unreadable SD"), unreadableRoot, true },
            { QStringLiteral("Empty SD"), emptyRoot, true },
        };
        RecordingWorkspaceFileSystem fileSystem;
        fileSystem.unreadableRoots.append(QDir::cleanPath(unreadableRoot));
        WorkspaceRootDiscovery discovery(volumes, fileSystem);

        const WorkspaceDiscoveryResult result = discovery.discover();

        QCOMPARE(result.completeness, WorkspaceDiscoveryCompleteness::Partial);
        QVERIFY(result.candidates.isEmpty());
        QCOMPARE(result.inaccessibleVolumes, QStringList({ QStringLiteral("Unreadable SD") }));
        QCOMPARE(fileSystem.inspectedRoots.size(), 2);
    }

    void reportsUnavailableWhenEveryMountedVolumeIsUnreadable()
    {
        FakeMountedVolumeProvider volumes;
        volumes.volumes = {
            { QStringLiteral("Locked SD"), QStringLiteral("/locked"), false },
        };
        RecordingWorkspaceFileSystem fileSystem;
        WorkspaceRootDiscovery discovery(volumes, fileSystem);

        const WorkspaceDiscoveryResult result = discovery.discover();

        QCOMPARE(result.completeness, WorkspaceDiscoveryCompleteness::Unavailable);
        QCOMPARE(result.inaccessibleVolumes, QStringList({ QStringLiteral("Locked SD") }));
        QVERIFY(fileSystem.inspectedRoots.isEmpty());
    }

    void rejectsNonFileWorkspaceMarker()
    {
        QTemporaryDir temporaryRoot;
        QVERIFY(temporaryRoot.isValid());
        const QString root = temporaryRoot.filePath(QStringLiteral("invalid"));
        QVERIFY(QDir().mkpath(QDir(root).filePath(QStringLiteral("system.ego"))));

        FakeMountedVolumeProvider volumes;
        volumes.volumes = { { QStringLiteral("Invalid SD"), root, true } };
        RecordingWorkspaceFileSystem fileSystem;
        WorkspaceRootDiscovery discovery(volumes, fileSystem);

        const WorkspaceDiscoveryResult result = discovery.discover();

        QCOMPARE(result.completeness, WorkspaceDiscoveryCompleteness::Complete);
        QVERIFY(result.candidates.isEmpty());
        QCOMPARE(result.invalidMarkerVolumes, QStringList({ QStringLiteral("Invalid SD") }));
    }

    void emptyVolumeListIsACompleteEmptyDiscovery()
    {
        FakeMountedVolumeProvider volumes;
        RecordingWorkspaceFileSystem fileSystem;
        WorkspaceRootDiscovery discovery(volumes, fileSystem);

        const WorkspaceDiscoveryResult result = discovery.discover();

        QCOMPARE(result.completeness, WorkspaceDiscoveryCompleteness::Complete);
        QVERIFY(result.candidates.isEmpty());
        QVERIFY(result.inaccessibleVolumes.isEmpty());
        QVERIFY(result.invalidMarkerVolumes.isEmpty());
        QVERIFY(fileSystem.inspectedRoots.isEmpty());
    }
};

QTEST_GUILESS_MAIN(WorkspaceDiscoveryTests)

#include "workspace_discovery_tests.moc"
