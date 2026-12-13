# `@cap/symphonia`

基于原生 Rust **Symphonia**（`v0.5.5`，MPL-2.0）封装的极轻量 CP 音频解复用与解码库。

内置约 2.0 MB 预编译 `libcp_symphonia.so`（零 C 依赖），支持 **MP3 / MP2 / MP1、AAC、FLAC、Vorbis、ALAC、PCM、ADPCM** 编解码器与 **MP4 / M4A、MKV / WebM、OGG、WAV、AIFF、CAF** 容器，提供元数据探测、一次性 `f32`/`i16` PCM 解码以及带毫秒级 Seek 的流式解码器。

## 快速上手

```ts
const std = @import("std");
import { probe, decodeF32, AudioDecoder } from "@cap/symphonia";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let info = try probe(alloc, audio_bytes, "mp3");
    defer info.deinit(alloc);

    let pcm = try decodeF32(alloc, audio_bytes, "mp3");
    defer pcm.deinit(alloc);
    std.debug.print("采样率={} 声道={} 总帧数={}\n", .{ pcm.sample_rate, pcm.channels, pcm.frameCount() });

    let decoder = try AudioDecoder.openFile("track.flac");
    defer decoder.deinit();
    try decoder.seekMs(10_000);
    while (true) {
        let maybe_chunk = try decoder.nextFrameF32(alloc);
        if (chunk := maybe_chunk) {
            defer alloc.free(chunk);
            // 处理交错 f32 PCM 样本块
        } else {
            break;
        }
    }
}
```

## 核心 API

- `version(): []const u8` — 返回底层 Symphonia 版本字符串
- `probe(alloc, data, hint_ext): AudioInfo!` — 探测采样率、声道数、位深、总帧数、时长(ms)与编解码器名
- `decodeF32(alloc, data, hint_ext): DecodedAudioF32!` — 一次性解码为交错 `f32` PCM (`[-1.0, 1.0]`)
- `decodeI16(alloc, data, hint_ext): DecodedAudioI16!` — 一次性解码为交错 `i16` PCM
- `AudioDecoder.openBytes(data, hint_ext)` / `AudioDecoder.openFile(path)` — 创建 RAII 流式解码器
- `AudioDecoder.nextFrameF32(alloc)` / `AudioDecoder.seekMs(target_ms)` / `AudioDecoder.deinit()`

## 许可证

MPL-2.0（上游项目：[pdeljanov/Symphonia](https://github.com/pdeljanov/Symphonia)）
