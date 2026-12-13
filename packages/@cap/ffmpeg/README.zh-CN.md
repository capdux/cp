# `@cap/ffmpeg`

无损瘦身版 **FFmpeg 7.1.1**（纯 **LGPL-2.1-or-later**）动态库集合（`libavformat`、`libavcodec`、`libavfilter`、`libswscale`、`libswresample`、`libavutil` + `libcp_ffmpeg.so`，全量仅 ~15 MB，已 `strip`）及安全 RAII CP 封装。

## 许可证提示

> 本包以 `--enable-shared --disable-gpl --disable-nonfree` 构建，采用 **LGPL-2.1-or-later** 协议动态链接，无 GPL 传染。对外分发时请保留 `LICENSE`（LGPL-2.1 声明）并允许用户替换对应的 `libav*.so` 动态库。执行 `cap build` / `cap run` 时会自动输出 `[cap license]` 合规提示。

## 快速上手

```ts
const std = @import("std");
import { probeFile, extractFrameRgba, decodeAudioF32, remuxFile } from "@cap/ffmpeg";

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

## 核心 API

- `version(): []const u8` — 返回 FFmpeg 版本号（`7.1.1`）
- `probeFile(alloc, path): MediaInfo!` — 探测容器时长、码率、视频/音频流参数与编解码器
- `extractFrameRgba(alloc, path, target_ms): VideoFrameRgba!` — 抽取指定毫秒视频帧并经 `swscale` 转为 RGBA
- `encodeFramesRgba(alloc, out_path, width, height, fps, rgba_frames, num_frames): void!` — 将 RGBA 帧序列编码封装为视频文件
- `decodeAudioF32(alloc, path, target_sample_rate, target_channels): AudioPcmF32!` — 解码音频并经 `swresample` 重采样为交错 `f32` PCM
- `remuxFile(alloc, in_path, out_path): void!` — 零重编码无损转封装
