#include <QCoreApplication>

// Qt lupdate's C++ parser does not parse Objective-C++ sources.
// Keep the UiCore strings used by workspaceaccess_mac.mm visible to lupdate here.
// The runtime call sites in workspaceaccess_mac.mm also use QT_TRANSLATE_NOOP.
namespace
{
[[maybe_unused]] const char *const workspaceAccessMessages[] = {
    QT_TRANSLATE_NOOP("UiCore", "No workspace bookmark is saved."),
    QT_TRANSLATE_NOOP("UiCore", "The saved workspace bookmark can't be resolved."),
    QT_TRANSLATE_NOOP("UiCore", "macOS denied access to the saved workspace."),
    QT_TRANSLATE_NOOP("UiCore", "The stale workspace bookmark can't be refreshed."),
    QT_TRANSLATE_NOOP("UiCore", "Select the folder that represents the root of your EgoGIG SD card."),
    QT_TRANSLATE_NOOP("UiCore", "Can't create a persistent workspace bookmark."),
    QT_TRANSLATE_NOOP("UiCore", "macOS denied access to the selected workspace."),
};
}
