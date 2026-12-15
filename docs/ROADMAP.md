# Roadmap

This document lists approved work that has not yet been implemented. Completed work is intentionally not repeated here; its implementation and review history remain available in Git commits and pull requests.

## Approved upcoming work

### Media import display-compatibility warnings

When files are added to the workspace through Add or drag-and-drop, reuse the existing device-display filename filter to identify names that the device screen cannot render. Show a warning dialog listing affected files, but still copy supported media to the SD workspace. Separately validate the filenames against the EgoGIG filesystem constraints; distinguish filesystem-invalid names from display-only limitations. For Cyrillic display limitations, explain that Cyrillic fonts are supported only by future firmware versions newer than 1.05.xx; this firmware version is planned, not currently released.

