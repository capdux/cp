# `@cap/edge-tts`

Pure-CP Microsoft Edge Neural TTS WebSocket protocol library (replaces `node-edge-tts` v1.2.12).

- **Zero native/C dependencies**: 100% pure CP, zero `anyopaque`, zero heap leaks.
- **Safe XML & SSML builder**: `escapeXml` and `buildSsml` escape `&`, `<`, `>`, `"`, `'` and emit standard `<speak><voice><prosody>` SSML payloads.
- **Exact Edge TTS WebSocket framing**: `buildSpeechConfigFrame` and `buildSsmlRequestFrame` construct exact CRLF-delimited `Path:speech.config` and `Path:ssml` wire frames.
- **Real `Sec-MS-GEC` SHA-256 authentication token**: `computeSecMsGec` computes the deterministic 64-character uppercase hex SHA-256 over 5-minute rounded Windows FileTime 100ns ticks + trusted client token using `cap:crypto` `sha256Raw`.
- **Zero-copy binary audio frame parser**: `parseBinaryAudioFrame` slices `Path:audio` headers and raw MP3/Opus audio payloads directly from the incoming frame buffer without copying; `isTurnEndFrame` detects `Path:turn.end`.

## Quick Start

```ts
const std = @import("std");
import {
    EdgeTtsConfig,
    buildSsml,
    buildSpeechConfigFrame,
    buildSsmlRequestFrame,
    computeSecMsGec,
    parseBinaryAudioFrame,
    isTurnEndFrame,
} from "@cap/edge-tts";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let cfg = EdgeTtsConfig {};
    let ssml = buildSsml(alloc, "Hello <Edge> & TTS!", cfg)?;
    defer alloc.free(ssml);

    let gec = computeSecMsGec(1735689600, "6A5AA1D4EAFF4E9FB37E23D68491D6F4");
    let cfg_frame = buildSpeechConfigFrame(alloc, cfg.output_format, "2025-01-01T00:00:00.000Z")?;
    defer alloc.free(cfg_frame);

    let req_frame = buildSsmlRequestFrame(alloc, "req-001", "2025-01-01T00:00:00.000Z", ssml)?;
    defer alloc.free(req_frame);
}
```

## API

- `DEFAULT_VOICE`, `DEFAULT_RATE`, `DEFAULT_PITCH`, `DEFAULT_VOLUME`, `DEFAULT_OUTPUT_FORMAT`, `WINDOWS_EPOCH_OFFSET_SEC`
- `EdgeTtsError` — `InvalidVoice | EmptyText | MalformedFrame | OutOfMemory`
- `EdgeTtsConfig` — `voice`, `rate`, `pitch`, `volume`, `output_format`
- `EdgeBinaryFrame` — `header_text`, `path`, `request_id`, `audio_bytes`
- `escapeXml(alloc, text): ([]u8)!`
- `buildSsml(alloc, text, cfg): ([]u8)!`
- `buildSpeechConfigFrame(alloc, output_format, timestamp_iso): ([]u8)!`
- `buildSsmlRequestFrame(alloc, request_id, timestamp_iso, ssml): ([]u8)!`
- `computeSecMsGec(unix_sec, trusted_client_token): [64]u8`
- `parseBinaryAudioFrame(raw): EdgeBinaryFrame!`
- `isTurnEndFrame(text_frame): bool`

## License

MIT (Inspired by [node-edge-tts](https://github.com/schneeegel/node-edge-tts))
