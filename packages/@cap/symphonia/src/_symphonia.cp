// @cap/symphonia — Low-level C-ABI declarations for Rust-compiled libcp_symphonia.so
// License: MPL-2.0 (Upstream: pdeljanov/Symphonia)

pub @c {
    fn cp_symphonia_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_symphonia_probe(
        data_ptr: [*]const u8!,
        data_len: usize,
        hint_ext_ptr: [*]const u8!,
        hint_ext_len: usize,
        out_sample_rate: *u32,
        out_channels: *u32,
        out_bits_per_sample: *u32,
        out_n_frames: *u64,
        out_duration_ms: *u64,
        out_codec_ptr: *([*]u8)?,
        out_codec_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_symphonia_decode_f32(
        data_ptr: [*]const u8!,
        data_len: usize,
        hint_ext_ptr: [*]const u8!,
        hint_ext_len: usize,
        out_samples_ptr: *([*]f32)?,
        out_samples_len: *usize,
        out_sample_rate: *u32,
        out_channels: *u32,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_symphonia_decode_i16(
        data_ptr: [*]const u8!,
        data_len: usize,
        hint_ext_ptr: [*]const u8!,
        hint_ext_len: usize,
        out_samples_ptr: *([*]i16)?,
        out_samples_len: *usize,
        out_sample_rate: *u32,
        out_channels: *u32,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_symphonia_decoder_open(
        data_ptr: [*]const u8!,
        data_len: usize,
        hint_ext_ptr: [*]const u8!,
        hint_ext_len: usize,
        out_sample_rate: *u32,
        out_channels: *u32,
        out_n_frames: *u64,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): usize;

    fn cp_symphonia_decoder_open_file(
        path_ptr: [*]const u8!,
        path_len: usize,
        out_sample_rate: *u32,
        out_channels: *u32,
        out_n_frames: *u64,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): usize;

    fn cp_symphonia_decoder_next_f32(
        handle: usize,
        out_samples_ptr: *([*]f32)?,
        out_samples_len: *usize,
        out_eof: *u8,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_symphonia_decoder_seek_ms(
        handle: usize,
        target_ms: u64,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_symphonia_decoder_close(handle: usize);

    fn cp_symphonia_free_u8(ptr: ([*]u8)?, len: usize);
    fn cp_symphonia_free_f32(ptr: ([*]f32)?, len: usize);
    fn cp_symphonia_free_i16(ptr: ([*]i16)?, len: usize);
}
