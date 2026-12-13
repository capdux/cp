// @cap/ffmpeg — Low-level C-ABI declarations for libcp_ffmpeg.so (LGPL-2.1-or-later FFmpeg 7.1.1)

pub @c {
    fn cp_ffmpeg_version(out_ptr: *([*]const u8)?, out_len: *usize);
    fn cp_ffmpeg_free(ptr: usize);

    fn cp_ffmpeg_probe_file(
        path: [*:0]const u8,
        out_duration_ms: *i64,
        out_bit_rate: *i64,
        out_nb_streams: *u32,
        out_video_width: *i32,
        out_video_height: *i32,
        out_video_codec: [*]u8,
        out_video_codec_cap: usize,
        out_audio_sample_rate: *i32,
        out_audio_channels: *i32,
        out_audio_codec: [*]u8,
        out_audio_codec_cap: usize,
        out_err: [*]u8,
        out_err_cap: usize
    ): i32;

    fn cp_ffmpeg_extract_frame_rgba(
        path: [*:0]const u8,
        target_ms: i64,
        out_width: *i32,
        out_height: *i32,
        out_rgba_ptr: *([*]u8)?,
        out_rgba_len: *usize,
        out_err: [*]u8,
        out_err_cap: usize
    ): i32;

    fn cp_ffmpeg_encode_frames_rgba(
        out_path: [*:0]const u8,
        width: i32,
        height: i32,
        fps: i32,
        rgba_frames: [*]const u8!,
        num_frames: u32,
        out_err: [*]u8,
        out_err_cap: usize
    ): i32;

    fn cp_ffmpeg_decode_audio_f32(
        path: [*:0]const u8,
        target_sample_rate: i32,
        target_channels: i32,
        out_sample_rate: *i32,
        out_channels: *i32,
        out_samples_ptr: *([*]f32)?,
        out_samples_len: *usize,
        out_err: [*]u8,
        out_err_cap: usize
    ): i32;

    fn cp_ffmpeg_remux_file(
        in_path: [*:0]const u8,
        out_path: [*:0]const u8,
        out_err: [*]u8,
        out_err_cap: usize
    ): i32;
}
