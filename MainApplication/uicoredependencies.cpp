#include "uicoredependencies_p.h"
#include "settings/qtsettingsstore.h"

namespace
{
class QtWorkspaceFileSystem final : public UiCoreWorkspaceFileSystem
{
public:
};
}

namespace UiCoreDefaultAdapters
{
std::unique_ptr<UiCoreSettingsStore> createSettingsStore()
{
    return std::make_unique<QtSettingsStore>();
}

std::unique_ptr<UiCoreWorkspaceFileSystem> createWorkspaceFileSystem()
{
    return std::make_unique<QtWorkspaceFileSystem>();
}
}
