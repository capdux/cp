// Pure CP port of jsPDF 4.2.1 full GIF87a/GIF89a multi-frame decoder (GifReader, GCE, interlace, palette, RGBA blit).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { JsPdfError } from "./types.cp";
import { decodeGifLzw } from "./images.cp";

/// Individual GIF image frame metadata.
pub struct GifFrameInfo {
    x: u16,
    y: u16,
    width: u16,
    height: u16,
    has_local_palette: bool,
    local_palette_offset: usize,
    local_palette_size: usize,
    interlaced: bool,
    transparent_index: u8? = null,
    disposal: u8 = 0,
    delay_cs: u16 = 0,
    data_offset: usize,
    min_code_size: u8,
}

/// Complete GIF87a/GIF89a container parser and RGBA frame decoder (ported from jsPDF `GifReader`).
pub struct GifReader {
    buf: []const u8,
    width: u16,
    height: u16,
    has_global_palette: bool,
    global_palette_offset: usize,
    global_palette_size: usize,
    bg_color_index: u8,
    frames: ManagedVec<GifFrameInfo>,

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): !GifReader {
        if (data.len < 13) return JsPdfError.InvalidImage;
        if (!std.mem.eql(u8, data[0..6], "GIF87a") and !std.mem.eql(u8, data[0..6], "GIF89a")) {
            return JsPdfError.InvalidImage;
        }
        const width: u16 = @as(u16, data[6]) | (@as(u16, data[7]) << 8);
        const height: u16 = @as(u16, data[8]) | (@as(u16, data[9]) << 8);
        const packed_flags = data[10];
        const has_gct = (packed_flags & 0x80) != 0;
        const gct_size: usize = if (has_gct) (@as(usize, 1) << @as(u6, @intCast((packed_flags & 0x07) + 1))) else 0;
        const bg_idx = data[11];

        let reader = GifReader{
            .buf = data,
            .width = width,
            .height = height,
            .has_global_palette = has_gct,
            .global_palette_offset = 13,
            .global_palette_size = gct_size,
            .bg_color_index = bg_idx,
            .frames = ManagedVec<GifFrameInfo>.init(alloc),
        };
        errdefer reader.deinit(alloc);

        let pos: usize = 13 + gct_size * 3;
        if (pos > data.len) return JsPdfError.CorruptImageData;

        let cur_transparent: u8? = null;
        let cur_disposal: u8 = 0;
        let cur_delay: u16 = 0;

        while (pos < data.len) {
            const block_id = data[pos];
            pos += 1;
            if (block_id == 0x3B) {
                break; // Trailer
            } else if (block_id == 0x21) {
                // Extension block
                if (pos >= data.len) break;
                const label = data[pos];
                pos += 1;
                if (label == 0xF9) {
                    // Graphic Control Extension
                    if (pos + 5 > data.len) return JsPdfError.CorruptImageData;
                    const block_size = data[pos];
                    if (block_size >= 4) {
                        const gce_packed = data[pos + 1];
                        cur_disposal = (gce_packed >> 2) & 0x07;
                        cur_delay = @as(u16, data[pos + 2]) | (@as(u16, data[pos + 3]) << 8);
                        if ((gce_packed & 0x01) != 0) {
                            cur_transparent = data[pos + 4];
                        } else {
                            cur_transparent = null;
                        }
                    }
                    pos += 1 + @as(usize, block_size);
                    if (pos < data.len and data[pos] == 0) pos += 1;
                } else {
                    // Skip extension sub-blocks
                    while (pos < data.len) {
                        const sub_len = data[pos];
                        pos += 1;
                        if (sub_len == 0) break;
                        pos += sub_len;
                    }
                }
            } else if (block_id == 0x2C) {
                // Image Descriptor
                if (pos + 9 > data.len) return JsPdfError.CorruptImageData;
                const fx: u16 = @as(u16, data[pos]) | (@as(u16, data[pos + 1]) << 8);
                const fy: u16 = @as(u16, data[pos + 2]) | (@as(u16, data[pos + 3]) << 8);
                const fw: u16 = @as(u16, data[pos + 4]) | (@as(u16, data[pos + 5]) << 8);
                const fh: u16 = @as(u16, data[pos + 6]) | (@as(u16, data[pos + 7]) << 8);
                const img_packed = data[pos + 8];
                pos += 9;

                const has_lct = (img_packed & 0x80) != 0;
                const interlaced = (img_packed & 0x40) != 0;
                const lct_size: usize = if (has_lct) (@as(usize, 1) << @as(u6, @intCast((img_packed & 0x07) + 1))) else 0;
                const lct_off = pos;
                pos += lct_size * 3;
                if (pos >= data.len) return JsPdfError.CorruptImageData;

                const min_code_size = data[pos];
                pos += 1;
                const data_off = pos;

                // Advance past image data sub-blocks
                while (pos < data.len) {
                    const sub_len = data[pos];
                    pos += 1;
                    if (sub_len == 0) break;
                    pos += sub_len;
                }

                try reader.frames.push(.{
                    .x = fx,
                    .y = fy,
                    .width = fw,
                    .height = fh,
                    .has_local_palette = has_lct,
                    .local_palette_offset = lct_off,
                    .local_palette_size = lct_size,
                    .interlaced = interlaced,
                    .transparent_index = cur_transparent,
                    .disposal = cur_disposal,
                    .delay_cs = cur_delay,
                    .data_offset = data_off,
                    .min_code_size = min_code_size,
                });

                cur_transparent = null;
                cur_disposal = 0;
                cur_delay = 0;
            } else {
                break;
            }
        }
        return reader;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.frames.deinit();
    }

    pub fn numFrames(): usize {
        return _.frames.items.len;
    }

    /// Decode frame `frame_idx` into a newly allocated RGBA buffer of size `width * height * 4`.
    pub fn decodeFrameRgba(alloc: std.mem.Allocator, frame_idx: usize): ![]u8 {
        if (frame_idx >= _.frames.items.len) return JsPdfError.InvalidArgument;
        const frame = _.frames.items[frame_idx];

        // Gather LZW sub-blocks into contiguous stream
        let lzw_stream = OwnedBytes.init(alloc);
        let pos = frame.data_offset;
        while (pos < _.buf.len) {
            const sub_len = _.buf[pos];
            pos += 1;
            if (sub_len == 0) break;
            if (pos + sub_len > _.buf.len) return JsPdfError.CorruptImageData;
            try lzw_stream.appendSlice(_.buf[pos .. pos + sub_len]);
            pos += sub_len;
        }

        const pixel_count = @as(usize, frame.width) * @as(usize, frame.height);
        const indices = try decodeGifLzw(alloc, lzw_stream.items, frame.min_code_size, pixel_count);
        defer { unsafe { alloc.free(indices); } }

        const pal_off = if (frame.has_local_palette) frame.local_palette_offset else _.global_palette_offset;
        const pal_size = if (frame.has_local_palette) frame.local_palette_size else _.global_palette_size;

        const total_rgba = @as(usize, _.width) * @as(usize, _.height) * 4;
        let rgba = try unsafe { alloc.alloc(u8, total_rgba) };
        @memset(rgba, 0);

        const interlace_starts: [4]usize = [ 0, 4, 2, 1 ];
        const interlace_steps: [4]usize = [ 8, 8, 4, 2 ];

        let src_row: usize = 0;
        if (frame.interlaced) {
            let pass: usize = 0;
            while (pass < 4) {
                let fy: usize = interlace_starts[pass];
                while (fy < frame.height and src_row < frame.height) {
                    _.blitGifRow(rgba, indices, frame, src_row, fy, pal_off, pal_size);
                    src_row += 1;
                    fy += interlace_steps[pass];
                }
                pass += 1;
            }
        } else {
            let fy: usize = 0;
            while (fy < frame.height) {
                _.blitGifRow(rgba, indices, frame, fy, fy, pal_off, pal_size);
                fy += 1;
            }
        }
        return rgba;
    }

    fn blitGifRow(
        rgba: []u8,
        indices: []const u8,
        frame: GifFrameInfo,
        src_y: usize,
        dst_local_y: usize,
        pal_off: usize,
        pal_size: usize,
    ) {
        const dst_y = @as(usize, frame.y) + dst_local_y;
        if (dst_y >= _.height) return;
        let fx: usize = 0;
        while (fx < frame.width) {
            const dst_x = @as(usize, frame.x) + fx;
            if (dst_x < _.width) {
                const c_idx = indices[src_y * frame.width + fx];
                let is_trans = false;
                if (ti := frame.transparent_index) {
                    if (ti == c_idx) is_trans = true;
                }
                if (!is_trans and c_idx < pal_size) {
                    const po = pal_off + @as(usize, c_idx) * 3;
                    const dp = (dst_y * _.width + dst_x) * 4;
                    rgba[dp] = _.buf[po];
                    rgba[dp + 1] = _.buf[po + 1];
                    rgba[dp + 2] = _.buf[po + 2];
                    rgba[dp + 3] = 255;
                }
            }
            fx += 1;
        }
    }
}
