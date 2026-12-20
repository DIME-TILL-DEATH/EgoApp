#pragma once

#include "uicoredependencies.h"

namespace TestSupport
{
class FakeWorkspaceAccess final : public UiCoreWorkspaceAccess
{
public:
    // Access operations and their configured results.
    bool requiresPersistentAccess() const override { return required; }
    WorkspaceAccessResult restoreBookmark(const QByteArray &bookmark) override
    {
        ++restoreCalls;
        lastRestoredBookmark = bookmark;
        return restoreResult;
    }
    WorkspaceAccessResult requestFolderAccess(const QString &suggestedPath) override
    {
        ++requestCalls;
        lastSuggestedPath = suggestedPath;
        return requestResult;
    }
    void commitPendingAccess() override { ++commitCalls; }
    void discardPendingAccess() override { ++discardCalls; }
    void releaseCurrentAccess() override { ++releaseCalls; }

    // Configurable outcomes and captured call state.
    bool required { true };
    WorkspaceAccessResult restoreResult;
    WorkspaceAccessResult requestResult;
    int restoreCalls { 0 };
    int requestCalls { 0 };
    int commitCalls { 0 };
    int discardCalls { 0 };
    int releaseCalls { 0 };
    QByteArray lastRestoredBookmark;
    QString lastSuggestedPath;
};
} // namespace TestSupport
