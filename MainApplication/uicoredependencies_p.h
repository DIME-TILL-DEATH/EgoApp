#ifndef UICOREDEPENDENCIES_P_H
#define UICOREDEPENDENCIES_P_H

#include "uicoredependencies.h"
#include "settings/settingsstore.h"

#include <memory>

// These functions are private composition glue for UiCore's default constructor.
// The dependency interfaces are seams for tests: tests should inject fakes directly
// and must not use these functions. This is not a general-purpose runtime factory API.
namespace UiCoreDefaultAdapters
{
std::unique_ptr<UiCoreSettingsStore> createSettingsStore();
std::unique_ptr<UiCoreWorkspaceFileSystem> createWorkspaceFileSystem();
}

#endif // UICOREDEPENDENCIES_P_H
