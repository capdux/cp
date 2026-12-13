# `@cap/ffmpeg`

Slimmed **FFmpeg 7.1.1** (`LGPL-2.1-or-later`) shared libraries (`libavformat`, `libavcodec`, `libavfilter`, `libswscale`, `libswresample`, `libavutil` + `libcp_ffmpeg.so`, ~15 MB total, stripped) with safe RAII CP bindings.

## License Notice

> **LGPL-2.1-or-later** (`--enable-shared --disable-gpl --disable-nonfree`).
> Dynamically linked; when redistributing applications using `@cap/ffmpeg`, retain `LICENSE` (LGPL-2.1) and preserve the ability to replace the `libav*.so` shared libraries. `cap build` / `cap run` automatically prints a `[cap license]` reminder whenever this package is linked.

## Quick Start

```ts
const std = @import("std");
import { version, probeFile, extractFrameRgba, encodeFramesRgba, decodeAudioF32, remuxFile } from "@cap/ffmpeg";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let info = try probeFile(alloc, "input.mp4");
    defer info.deinit(alloc);

    let frame = try extractFrameRgba(alloc, "input.mp4", 1000);
    defer frame.deinit(alloc);

    let pcm = try decodeAudioF32(alloc, "input.mp4", 16000, 1);
    defer pcm.deinit(alloc);

    try remuxFile(alloc, "input.mp4", "output.mkv");
}
```

## API

- `version(): []const u8`
- `probeFile(alloc, path): MediaInfo!`
- `extractFrameRgba(alloc, path, target_ms): VideoFrameRgba!`
- `encodeFramesRgba(alloc, out_path, width, height, fps, rgba_frames, num_frames): void!`
- `decodeAudioF32(alloc, path, target_sample_rate, target_channels): AudioPcmF32!`
- `remuxFile(alloc, in_path, out_path): void!`
