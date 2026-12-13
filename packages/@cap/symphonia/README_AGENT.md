# `@cap/symphonia` (Agent Quick Reference)

- **Origin**: `crates.io/symphonia@0.5.5` (MPL-2.0), Class B Native Rust `cdylib` (`prebuilt/linux-x86_64/libcp_symphonia.so`, ~2.0 MB, zero C deps).
- **Capabilities**: Demux + decode MP3/AAC/FLAC/Vorbis/ALAC/PCM/ADPCM in MP4/M4A/MKV/WebM/OGG/WAV/AIFF/CAF into interleaved `f32` or `i16` PCM. Audio decoding only (no encoding, no video).
- **Import**: `import { version, probe, decodeF32, decodeI16, AudioDecoder, AudioInfo, DecodedAudioF32, DecodedAudioI16, SymphoniaError } from "@cap/symphonia";`
- **Memory**: Call `info.deinit(alloc)`, `pcm.deinit(alloc)`, `decoder.deinit()`, and `alloc.free(chunk)` for chunks returned by `decoder.nextFrameF32(alloc)`.
- **Hint**: Pass `hint_ext` like `"mp3"`, `"wav"`, `"flac"`, `"ogg"`, `"m4a"` or `""` for auto-probe.
