# Audio playback lifecycle

## Architecture

- SoundCore is the QML-facing playback facade. It validates source model/index requests, resolves workspace-rooted media paths, rejects corrupted playlists and missing/non-file tracks, and exposes playback state/metadata. Library playback has a distinct target identity, song label, duration/position properties, pause/resume matching, source-switch cleanup, and independent persisted track-1/track-2 gain, channel-enable, and mute controls.
- SoundPlayer coordinates decoder streams, AudioMixer, and the audio-output abstraction. Its source state includes a distinct `PlayLibrary` identity with independent two-track gain, channel routing, and mute settings. SoundCore exposes Library target identity, song label, duration/position, pause/resume matching, source-switch cleanup, and persisted controls; the SONGS manager presents the Library player and independent track controls.
- DecodeStream decodes one source per playback session and spools PCM to a temporary file.
- AudioMixer mixes PCM from zero, one, or two streams without depending on a physical audio device.
- The production output adapter wraps QAudioSink and observes QMediaDevices::audioOutputsChanged; tests inject a fake AudioOutput.
- AudioOutput exposes availability independently from sink state, separating temporary device loss from a genuine sink failure.

## Track monitoring

Each of the two tracks in Playlist and Library playback independently supports Stereo and Dual Mono. Stereo retains the existing per-track shared gain, mute and output-channel enables. Dual Mono treats the two source channels as independent mono signals, each with its own gain and mute, and sends their identical mix to both output channels. Each mono signal has a fixed 0.5 gain factor for per-track summing headroom; the final mix of both tracks retains signed 16-bit saturation. MEDIA routing is unchanged.

SoundCore persists each source and track's mode, mono gains and mutes separately from its stereo settings in the existing QSettings storage. Stereo is the default, with mono gains initially unity and mono mutes off. SoundPlayer selects the applicable configuration for its current source without extending the playback lifecycle state enum. AudioMixer applies the configuration under its existing mutex; changing it does not restart decoding, change playback position, or modify WAV or .ego files.

The shared `TrackVolumeControl` composes existing `VolumeControl` instances for either track in both editors. Stereo occupies one fader column and Dual Mono occupies two, with a mode menu and independent mute controls. In Dual Mono the output-channel checkboxes are not applicable. The editor minimum widths are derived from the control layouts, the current fader widths and the editor insets. The Interface → Audio monitoring submenu in both main menu implementations reads and changes the same SoundCore mode properties; it has no separate settings state.

## Lifecycle rules

- Each DecodeStream owns one decoder session and invalidates it before retiring the decoder. Successful completion and failure are distinct terminal outcomes.
- The decoder and its source QFile are observed through QPointer across deferred QObject deletion; the PCM spool is owned through RAII and removed when the stream closes.
- PCM spool growth is capped at one hour per track at 44.1 kHz, stereo, signed 16-bit (about 606 MiB).
- Decoder starvation while a source is still decoding is not end-of-stream. Playback completes only after active decoders finish, buffered PCM drains, and the output queue drains.
- AudioMixer has no audio-device dependency. Seeking across active streams is transactional; failed seeks restore previous stream positions.
- SoundCore clears selected-track metadata after natural completion or terminal decoder/output errors.
- On a default-output change or disconnection, QAudioSinkOutput retires the old sink and creates a sink for the new default when available. It creates no sink while the output list is empty.
- SoundPlayer retains decoder streams, mixer, selected target, and playback state while output is unavailable. The UI reports this waiting state as paused; playback resumes automatically when an output returns.
- On device loss, SoundPlayer snapshots the mixer cursor and seeks back to it before restarting on a replacement output. The cursor is PCM handed to the output, not an acoustic measurement of the last sample heard; hardware buffering can cause a small forward discrepancy.
- Explicit user pause remains in effect across device changes. A real sink error while an output remains available remains terminal.

## Verification boundary

Qt Test covers mixer behavior, DecodeStream lifecycle/seek behavior, SoundPlayer transitions including no-device wait and disconnect/reconnect, and SoundCore integration without physical audio output. These tests simulate availability transitions; OS notification timing, real QAudioSink recreation, hardware buffering, codecs, and platform-specific playback still require runtime validation.

## Playlist playback request flow

`SoundCore::playEgo()` keeps playback-state mutation separate from request validation. A focused resolver validates the playlist model/index, corruption state, linked-track presence, workspace-rooted paths, and regular-file existence, then returns the resolved paths and display names as one request value. Only a fully resolved request may replace the active playback selection or reset progress metadata. A rejected request emits its validation error and leaves the current playback session and selection intact.

## Selection-aware playback

- SoundCore owns playback target identity. A playlist target is identified by its playlist model, persistent song index, and linked workspace paths; an SD audio target is identified by its source model and resolved absolute file path; a Library target is identified by the Library-relative `.ego` path and its resolved track paths.
- PlayPause toggles pause/resume only when the requested identity matches the active target. A different song or WAV file starts a new playback session.
- Selection in any editor changes only the current target; it never starts or toggles playback. Playback starts or pauses only after an explicit user command through Space or a PlayerPanel control. When multiple Library songs are selected, the first song in visible/model order is played.
- Folders and non-WAV files do not start SD playback. Tab switches playlist/audio-tree context; Up/Down and Space are routed only while focus belongs to one of these navigation views. The audio-tree context delegates to whichever persistent MEDIA/SONGS manager is active.
- The focused navigation delegate has a distinct outline in addition to the persistent selected-row highlight, so keyboard focus is distinguishable from selection.

## Error presentation

SoundCore playback errors are presented once by the application window. PlayerPanel instances are reusable playback controls and do not own error dialogs; this avoids duplicate dialogs when both editor panels are instantiated together.
