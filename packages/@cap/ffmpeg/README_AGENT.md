# `@cap/ffmpeg` (Agent Quick Reference)

- **Origin**: `FFmpeg 7.1.1` (`LGPL-2.1-or-later`, `--enable-shared --disable-gpl --disable-nonfree`, ~15 MB stripped `.so` in `prebuilt/linux-x86_64/`).
- **License Notice**: `cap build` / `cap run` automatically emits `[cap license] @cap/ffmpeg (LGPL-2.1-or-later)` when imported.
- **Import**: `import { version, probeFile, extractFrameRgba, encodeFramesRgba, decodeAudioF32, remuxFile, MediaInfo, VideoFrameRgba, AudioPcmF32, FfmpegError } from "@cap/ffmpeg";`
- **Memory**: Call `info.deinit(alloc)`, `frame.deinit(alloc)`, `pcm.deinit(alloc)`.
- **Audio Resampling**: Pass `0` for `target_sample_rate`/`target_channels` in `decodeAudioF32` to keep native parameters, or e.g. `(16000, 1)` for ASR input.
