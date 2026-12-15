# Reusable song library

The workspace-level `LIBRARY/` directory stores reusable copies of existing generated `.ego` song records. It is separate from `PLAYLIST/`; records keep the existing two-line UTF-8 serialization and workspace-rooted media paths.

## Backend contract

- Library folders are relative to `LIBRARY/`; nested folders are supported.
- Library filenames are user-defined and must end in `.ego`. They are not playlist record numbers.
- Playlist to library copies the selected numbered record into the chosen library folder. The source playlist file is never removed or changed; legacy numeric filenames with leading zeroes are resolved by their parsed record number and copied byte-for-byte.
- Library to playlist copies a validated library record at the requested row. The destination filename is selected using the playlist's existing insertion numbering rules; the library file is never removed or renamed.
- Both source and destination paths are checked for traversal, symbolic-link components, and control characters. Library paths cannot escape the workspace.
- Existing library filenames are never overwritten. Invalid source records and invalid playlists are rejected before writes.
- Playlist insertion uses the existing transactional `PlaylistStorage::saveChanges()` operation, including backup and rollback of the affected numbered suffix.
- A successful copy is followed by a read-back validation. This is a backend-only feature; no frontend behavior is implied.

This is an ordinary filesystem transaction, not crash/power-loss atomicity. A failed operation never intentionally deletes its source.
