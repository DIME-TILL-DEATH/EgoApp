#include "uicoredependencies.h"

#if !defined(Q_OS_MACOS)
std::unique_ptr<UiCoreWorkspaceAccess> createPlatformWorkspaceAccess()
{
    return {};
}
#endif
