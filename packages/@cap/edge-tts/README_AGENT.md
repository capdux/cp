# `@cap/edge-tts` (Agent Quick Reference)

- **Origin**: Replaces `node-edge-tts@1.2.12` (`MIT`); 100% pure CP, zero C/FFI deps, zero `anyopaque`.
- **Import**: `import { DEFAULT_VOICE, DEFAULT_RATE, DEFAULT_PITCH, DEFAULT_VOLUME, DEFAULT_OUTPUT_FORMAT, WINDOWS_EPOCH_OFFSET_SEC, EdgeTtsError, EdgeTtsConfig, EdgeBinaryFrame, escapeXml, buildSsml, buildSpeechConfigFrame, buildSsmlRequestFrame, computeSecMsGec, parseBinaryAudioFrame, isTurnEndFrame } from "@cap/edge-tts";`
- **SSML**: `EdgeTtsConfig` defaults (`zh-CN-XiaoxiaoNeural`, `+0%`, `+0Hz`, `+0%`, `audio-24khz-48kbitrate-mono-mp3`); `escapeXml(alloc, text): ([]u8)!`; `buildSsml(alloc, text, cfg): ([]u8)!` (rejects empty text / invalid voice).
- **Wire Frames**: `buildSpeechConfigFrame(alloc, output_format, timestamp_iso): ([]u8)!` (`Path:speech.config`); `buildSsmlRequestFrame(alloc, request_id, timestamp_iso, ssml): ([]u8)!` (`Path:ssml`).
- **Auth & Binary Parsing**: `computeSecMsGec(unix_sec, trusted_client_token): [64]u8` (zero-heap, 5-min rounded Windows FileTime 100ns ticks + token -> uppercase SHA-256 via `cap:crypto` `sha256Raw`); `parseBinaryAudioFrame(raw): EdgeBinaryFrame!` (zero-copy 2-byte BE header_len + `Path:audio` + raw audio slice); `isTurnEndFrame(text_frame): bool` (`Path:turn.end`). Caller frees returned `[]u8` slices.
