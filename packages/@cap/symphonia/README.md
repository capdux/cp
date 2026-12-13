# `@cap/symphonia`

Lightweight native Rust **Symphonia** (`v0.5.5`, MPL-2.0) audio demuxer & decoder bindings for CP.

Supports probing, one-shot PCM decoding (`f32` / `i16`), and streaming packet-by-packet decoding with millisecond seeking across **MP3 / MP2 / MP1, AAC, FLAC, Vorbis, ALAC, PCM, ADPCM** and containers **MP4 / M4A, MKV / WebM, OGG, WAV, AIFF, CAF** — backed by a compact ~2.0 MB prebuilt `libcp_symphonia.so` with zero C dependencies.

## Quick Start

```ts
const std = @import("std");
import { probe, decodeF32, decodeI16, AudioDecoder } from "@cap/symphonia";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let info = try probe(alloc, audio_bytes, "mp3");
    defer info.deinit(alloc);

    let pcm = try decodeF32(alloc, audio_bytes, "mp3");
    defer pcm.deinit(alloc);
    std.debug.print("sr={} ch={} frames={}\n", .{ pcm.sample_rate, pcm.channels, pcm.frameCount() });

    let decoder = try AudioDecoder.openFile("track.flac");
    defer decoder.deinit();
    try decoder.seekMs(10_000);
    while (true) {
        let maybe_chunk = try decoder.nextFrameF32(alloc);
        if (chunk := maybe_chunk) {
            defer alloc.free(chunk);
            // process interleaved f32 PCM chunk
        } else {
            break;
        }
    }
}
```

## API

- `version(): []const u8`
- `probe(alloc, data, hint_ext): AudioInfo!`
- `decodeF32(alloc, data, hint_ext): DecodedAudioF32!`
- `decodeI16(alloc, data, hint_ext): DecodedAudioI16!`
- `AudioDecoder.openBytes(data, hint_ext): AudioDecoder!`
- `AudioDecoder.openFile(path): AudioDecoder!`
- `AudioDecoder.nextFrameF32(alloc): ([]f32)?!`
- `AudioDecoder.seekMs(target_ms): void!`
- `AudioDecoder.deinit()`

## License

MPL-2.0 (Upstream: [pdeljanov/Symphonia](https://github.com/pdeljanov/Symphonia))
