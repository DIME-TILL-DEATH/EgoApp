# Audio playback lifecycle

## Architecture

- SoundCore is the QML-facing playback facade. It validates source model/index requests, resolves workspace-rooted media paths, rejects corrupted playlists and missing/non-file tracks, and exposes playback state/metadata.
- SoundPlayer coordinates decoder streams, AudioMixer, and the audio-output abstraction.
- DecodeStream decodes one source per playback session and spools PCM to a temporary file.
- AudioMixer mixes PCM from zero, one, or two streams without depending on a physical audio device.
- The production output adapter wraps QAudioSink; tests inject a fake AudioOutput.

## Lifecycle rules

- Each DecodeStream owns one decoder session and invalidates it before retiring the decoder. Successful completion and failure are distinct terminal outcomes.
- The decoder and its source QFile are observed through QPointer across deferred QObject deletion; the PCM spool is owned through RAII and removed when the stream closes.
- PCM spool growth is capped at one hour per track at 44.1 kHz, stereo, signed 16-bit (about 606 MiB).
- Decoder starvation while a source is still decoding is not end-of-stream. Playback completes only after active decoders finish, buffered PCM drains, and the output queue drains.
- AudioMixer has no audio-device dependency. Seeking across active streams is transactional; failed seeks restore previous stream positions.
- SoundCore clears selected-track metadata after natural completion or terminal decoder/output errors.

## Verification boundary

Qt Test covers mixer behavior, DecodeStream lifecycle/seek behavior, SoundPlayer state transitions, and SoundCore integration without physical audio output. Production QAudioSink behavior, real device output, codecs, and platform-specific playback still require runtime validation.

## Selection-aware playback

- SoundCore owns playback target identity. A playlist target is identified by its playlist model, persistent song index, and linked workspace paths; an SD audio target is identified by its source model and resolved absolute file path.
- PlayPause toggles pause/resume only when the requested identity matches the active target. A different song or WAV file starts a new playback session.
- Selection in either editor changes only the current target; it never starts or toggles playback. Playback starts or pauses only after an explicit user command through Space or a PlayerPanel control.
- Folders and non-WAV files do not start SD playback. Tab switches playlist/audio-tree context; Up/Down and Space are routed only while focus belongs to one of these navigation views.
- The focused navigation delegate has a distinct outline in addition to the persistent selected-row highlight, so keyboard focus is distinguishable from selection.

## Error presentation

SoundCore playback errors are presented once by the application window. PlayerPanel instances are reusable playback controls and do not own error dialogs; this avoids duplicate dialogs when both editor panels are instantiated together.
