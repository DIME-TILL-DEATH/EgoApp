#include "uicoredependencies.h"

#include <Cocoa/Cocoa.h>

#include <QCoreApplication>
#include <QFileInfo>

namespace
{
QString translated(const char *source)
{
    return QCoreApplication::translate("UiCore", source);
}

NSString *nativeString(const QString &value)
{
    const QByteArray utf8 = value.toUtf8();
    return [NSString stringWithUTF8String:utf8.constData()];
}

QString errorMessage(NSError *error, const QString &fallback)
{
    if (!error)
        return fallback;
    return QString::fromUtf8(error.localizedDescription.UTF8String);
}

class MacWorkspaceAccess final : public UiCoreWorkspaceAccess
{
public:
    ~MacWorkspaceAccess() override { releaseCurrentAccess(); }

    bool requiresPersistentAccess() const override
    {
        NSDictionary *info = NSBundle.mainBundle.infoDictionary;
        return [info[@"EgoGIGDistribution"] isEqualToString:@"AppStore"];
    }

    WorkspaceAccessResult restoreBookmark(const QByteArray &bookmark) override
    {
        @autoreleasepool
        {
            if (bookmark.isEmpty())
            {
                return { WorkspaceAccessOutcome::Unavailable, {}, {}, false,
                         translated(QT_TRANSLATE_NOOP("UiCore", "No workspace bookmark is saved.")) };
            }

            NSData *data = [NSData dataWithBytes:bookmark.constData() length:static_cast<NSUInteger>(bookmark.size())];
            NSError *error = nil;
            BOOL stale = NO;
            NSURL *url = [NSURL URLByResolvingBookmarkData:data
                                                   options:NSURLBookmarkResolutionWithSecurityScope
                                             relativeToURL:nil
                                       bookmarkDataIsStale:&stale
                                                     error:&error];
            if (!url)
                return { WorkspaceAccessOutcome::Unavailable, {}, {}, stale != NO,
                         errorMessage(error, translated(QT_TRANSLATE_NOOP("UiCore", "The saved workspace bookmark can't be resolved."))) };

            if (![url startAccessingSecurityScopedResource])
                return { WorkspaceAccessOutcome::Unavailable, {}, {}, stale != NO,
                         translated(QT_TRANSLATE_NOOP("UiCore", "macOS denied access to the saved workspace.")) };

            NSData *resolvedBookmark = data;
            if (stale)
            {
                resolvedBookmark = [url bookmarkDataWithOptions:NSURLBookmarkCreationWithSecurityScope
                                  includingResourceValuesForKeys:nil
                                                   relativeToURL:nil
                                                           error:&error];
                if (!resolvedBookmark)
                {
                    [url stopAccessingSecurityScopedResource];
                    return { WorkspaceAccessOutcome::Unavailable, {}, {}, true,
                             errorMessage(error, translated(QT_TRANSLATE_NOOP("UiCore", "The stale workspace bookmark can't be refreshed."))) };
                }
            }

            replacePendingUrl(url);
            const QByteArray refreshed(static_cast<const char *>(resolvedBookmark.bytes),
                                       static_cast<qsizetype>(resolvedBookmark.length));
            return { WorkspaceAccessOutcome::Granted, QString::fromUtf8(url.path.UTF8String), refreshed, stale != NO, {} };
        }
    }

    WorkspaceAccessResult requestFolderAccess(const QString &suggestedPath) override
    {
        @autoreleasepool
        {
            NSOpenPanel *panel = [[NSOpenPanel alloc] init];
            panel.canChooseFiles = NO;
            panel.canChooseDirectories = YES;
            panel.allowsMultipleSelection = NO;
            panel.canCreateDirectories = NO;
            panel.prompt = @"Select Workspace";
            panel.message = nativeString(translated(QT_TRANSLATE_NOOP("UiCore", "Select the folder that represents the root of your EgoGIG SD card.")));

            const QFileInfo suggested(suggestedPath);
            if (!suggestedPath.isEmpty() && suggested.exists() && suggested.isDir())
            {
                // Start in the parent so the candidate itself can be selected
                // and explicitly confirmed in the native panel.
                const QByteArray parentUtf8 = suggested.dir().absolutePath().toUtf8();
                NSString *parentString = [NSString stringWithUTF8String:parentUtf8.constData()];
                panel.directoryURL = [NSURL fileURLWithPath:parentString isDirectory:YES];
            }

            const NSModalResponse response = [panel runModal];
            NSURL *url = response == NSModalResponseOK ? [panel.URL retain] : nil;
            [panel release];

            if (!url)
                return { WorkspaceAccessOutcome::Cancelled, {}, {}, false, {} };

            NSError *error = nil;
            NSData *bookmark = [url bookmarkDataWithOptions:NSURLBookmarkCreationWithSecurityScope
                              includingResourceValuesForKeys:nil
                                               relativeToURL:nil
                                                       error:&error];
            if (!bookmark)
            {
                [url release];
                return { WorkspaceAccessOutcome::Failed, {}, {}, false,
                         errorMessage(error, translated(QT_TRANSLATE_NOOP("UiCore", "Can't create a persistent workspace bookmark."))) };
            }

            if (![url startAccessingSecurityScopedResource])
            {
                [url release];
                return { WorkspaceAccessOutcome::Unavailable, {}, {}, false,
                         translated(QT_TRANSLATE_NOOP("UiCore", "macOS denied access to the selected workspace.")) };
            }

            replacePendingUrl(url);
            const QByteArray bookmarkBytes(static_cast<const char *>(bookmark.bytes),
                                           static_cast<qsizetype>(bookmark.length));
            const QString selectedPath = QString::fromUtf8(url.path.UTF8String);
            [url release];
            return { WorkspaceAccessOutcome::Granted, selectedPath, bookmarkBytes, false, {} };
        }
    }

    void commitPendingAccess() override
    {
        if (!m_pendingUrl)
            return;
        stopAndRelease(m_currentUrl);
        m_currentUrl = m_pendingUrl;
        m_pendingUrl = nil;
    }

    void discardPendingAccess() override { stopAndRelease(m_pendingUrl); }

    void releaseCurrentAccess() override
    {
        stopAndRelease(m_pendingUrl);
        stopAndRelease(m_currentUrl);
    }

private:
    NSURL *m_currentUrl { nil };
    NSURL *m_pendingUrl { nil };

    void replacePendingUrl(NSURL *url)
    {
        stopAndRelease(m_pendingUrl);
        m_pendingUrl = [url retain];
    }

    static void stopAndRelease(NSURL *&url)
    {
        if (!url)
            return;
        [url stopAccessingSecurityScopedResource];
        [url release];
        url = nil;
    }
};
} // namespace

std::unique_ptr<UiCoreWorkspaceAccess> createPlatformWorkspaceAccess()
{
    return std::make_unique<MacWorkspaceAccess>();
}
