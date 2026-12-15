# Roadmap

This document lists approved work that has not yet been implemented. Completed work is intentionally not repeated here; its implementation and review history remain available in Git commits and pull requests.

## Approved upcoming work

### Media import display-compatibility warnings

When files are added to the workspace through Add or drag-and-drop, reuse the existing device-display filename filter to identify names that the device screen cannot render. Show a warning dialog listing affected files, but still copy supported media to the SD workspace. Separately validate the filenames against the EgoGIG filesystem constraints; distinguish filesystem-invalid names from display-only limitations. For Cyrillic display limitations, explain that Cyrillic fonts are supported only by future firmware versions newer than 1.05.xx; this firmware version is planned, not currently released.

### Reusable .ego song library

Add backend support for storing already generated .ego song records under a workspace-level LIBRARY/ directory, organized into user-named subfolders. The library stores reusable copies of songs; every transfer is a copy, never a move:

- Playlist to library: copy the selected, already generated .ego record into a chosen library subfolder using a user-provided filename (not the playlist's numeric record name). Leave the source playlist record and its .ego file unchanged.
- Library to playlist: copy a selected library record into a chosen playlist position. Assign the destination record the playlist's numeric filename according to the existing numbering rules. Leave the library file and its user-defined name unchanged.
- Preserve source data on all failures, reject unintended overwrites, and validate the copied .ego record before reporting success.
- Implement and test the backend first. Discuss and implement the frontend only after the backend contract is complete.

The library must not become a second playlist format: stored records retain the existing .ego serialization and workspace-rooted media-path contract.
