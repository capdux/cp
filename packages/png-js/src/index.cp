// Source: npm/png-js@3.0.0 (https://github.com/devongovett/png.js, MIT) | Upstream LOC: 584 -> CP LOC: 696 (119.2%)
// Pure CP migration of devongovett/png.js@3.0.0 — PNG & APNG decoder.
// Reuses cap:zlib for RFC 1950 zlib/deflate decompression and IEEE 802.3 CRC-32 validation.

const std = @import("std");
import { decompressZlib, crc32 } from "cap:deflate";

pub const PNG_SIGNATURE: [8]u8 = [0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A];

pub const APNG_DISPOSE_OP_NONE: u8 = 0;
pub const APNG_DISPOSE_OP_BACKGROUND: u8 = 1;
pub const APNG_DISPOSE_OP_PREVIOUS: u8 = 2;
pub const APNG_BLEND_OP_SOURCE: u8 = 0;
pub const APNG_BLEND_OP_OVER: u8 = 1;

pub err PngJsError {
    InvalidSignature,
    CorruptPng,
    InvalidChunkCrc,
    InvalidHeader,
    InvalidFilter,
    DecompressionFailed,
    UnsupportedColorType,
    NoAnimation,
    FrameOutOfRange,
    OutOfMemory,
}

pub enum ColorSpace: u8 {
    DeviceGray = 1,
    DeviceRGB = 3,
}

pub struct TextEntry {
    key: []u8,
    value: []u8,
}

pub struct RgbKey {
    r: u16,
    g: u16,
    b: u16,
}

pub struct Transparency {
    indexed: ([]u8)? = null,
    grayscale: u16? = null,
    rgb: RgbKey? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (idx := _.indexed) {
            unsafe { alloc.free(idx); }
            _.indexed = null;
        }
    }
}

pub struct ApngFrame {
    width: u32 = 0,
    height: u32 = 0,
    x_offset: u32 = 0,
    y_offset: u32 = 0,
    delay_ms: f64 = 0.0,
    dispose_op: u8 = APNG_DISPOSE_OP_NONE,
    blend_op: u8 = APNG_BLEND_OP_SOURCE,
    data: std.ArrayList(u8) = std.ArrayList(u8).empty,
    image_data: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        if (img := _.image_data) {
            unsafe { alloc.free(img); }
            _.image_data = null;
        }
    }
}

pub struct Animation {
    num_frames: u32 = 0,
    num_plays: u32 = 0,
    infinite_loop: bool = false,
    frames: std.ArrayList(ApngFrame) = std.ArrayList(ApngFrame).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.frames.items.len) _.frames.items[i].deinit(alloc);
        _.frames.deinit(alloc);
    }
}

pub struct ImageSurface {
    width: u32,
    height: u32,
    data: []u8,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, width: u32, height: u32): ImageSurface ! PngJsError {
        const total = @as(usize, width) * @as(usize, height) * 4;
        let buf = unsafe { alloc.alloc(u8, total) } catch return PngJsError.OutOfMemory;
        @memset(buf, 0);
        return ImageSurface{ .width = width, .height = height, .data = buf, .alloc = alloc };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.data); }
    }

    pub fn clearRect(*_, x: u32, y: u32, w: u32, h: u32) {
        const x_end: usize = @min(@as(usize, x) + @as(usize, w), @as(usize, _.width));
        const y_end: usize = @min(@as(usize, y) + @as(usize, h), @as(usize, _.height));
        let row: usize = @as(usize, y);
        while (row < y_end) {
            const base = (row * @as(usize, _.width) + @as(usize, x)) * 4;
            if (x_end > @as(usize, x)) @memset(_.data[base .. base + (x_end - @as(usize, x)) * 4], 0);
            row += 1;
        }
    }

    pub fn putImageData(*_, src: []const u8, src_w: u32, src_h: u32, dx: u32, dy: u32) {
        let row: u32 = 0;
        while (row < src_h) {
            const dst_y = dy + row;
            if (dst_y < _.height) {
                let col: u32 = 0;
                while (col < src_w) {
                    const dst_x = dx + col;
                    if (dst_x < _.width) {
                        const s_off = (@as(usize, row) * @as(usize, src_w) + @as(usize, col)) * 4;
                        const d_off = (@as(usize, dst_y) * @as(usize, _.width) + @as(usize, dst_x)) * 4;
                        @memcpy(_.data[d_off .. d_off + 4], src[s_off .. s_off + 4]);
                    }
                    col += 1;
                }
            }
            row += 1;
        }
    }

    pub fn blendImageOver(*_, src: []const u8, src_w: u32, src_h: u32, dx: u32, dy: u32) {
        let row: u32 = 0;
        while (row < src_h) {
            const dst_y = dy + row;
            if (dst_y < _.height) {
                let col: u32 = 0;
                while (col < src_w) {
                    const dst_x = dx + col;
                    if (dst_x < _.width) {
                        const s_off = (@as(usize, row) * @as(usize, src_w) + @as(usize, col)) * 4;
                        const d_off = (@as(usize, dst_y) * @as(usize, _.width) + @as(usize, dst_x)) * 4;
                        const sa: u32 = src[s_off + 3];
                        if (sa == 255) {
                            @memcpy(_.data[d_off .. d_off + 4], src[s_off .. s_off + 4]);
                        } else if (sa > 0) {
                            const da: u32 = _.data[d_off + 3];
                            const inv_sa: u32 = 255 - sa;
                            const out_a: u32 = sa + ((da * inv_sa) / 255);
                            if (out_a == 0) {
                                @memset(_.data[d_off .. d_off + 4], 0);
                            } else {
                                let ch: usize = 0;
                                while (ch < 3) {
                                    const s_v: u32 = src[s_off + ch];
                                    const d_v: u32 = _.data[d_off + ch];
                                    _.data[d_off + ch] = @intCast((s_v * sa + ((d_v * da * inv_sa) / 255)) / out_a);
                                    ch += 1;
                                }
                                _.data[d_off + 3] = @intCast(out_a);
                            }
                        }
                    }
                    col += 1;
                }
            }
            row += 1;
        }
    }
}

pub struct ParseOptions {
    verify_crc: bool = false,
}

pub struct PNG {
    alloc: std.mem.Allocator,
    data: []const u8,
    pos: usize = 8,
    width: u32 = 0,
    height: u32 = 0,
    bits: u8 = 0,
    color_type: u8 = 0,
    compression_method: u8 = 0,
    filter_method: u8 = 0,
    interlace_method: u8 = 0,
    colors: u8 = 0,
    has_alpha_channel: bool = false,
    pixel_bitlength: u16 = 0,
    color_space: ColorSpace = ColorSpace.DeviceRGB,
    palette: std.ArrayList(u8) = std.ArrayList(u8).empty,
    decoded_palette: ([]u8)? = null,
    img_data: std.ArrayList(u8) = std.ArrayList(u8).empty,
    transparency: Transparency = Transparency{},
    animation: Animation? = null,
    text: std.ArrayList(TextEntry) = std.ArrayList(TextEntry).empty,

    pub static fn init(alloc: std.mem.Allocator, data: []const u8): PNG ! PngJsError {
        return PNG.initWithOptions(alloc, data, ParseOptions{});
    }

    pub static fn initWithOptions(alloc: std.mem.Allocator, data: []const u8, opts: ParseOptions): PNG ! PngJsError {
        if (data.len < 8 or !std.mem.eql(u8, data[0..8], &PNG_SIGNATURE)) {
            return PngJsError.InvalidSignature;
        }
        let png = PNG{ .alloc = alloc, .data = data, .pos = 8 };
        errdefer png.deinit();

        let current_frame: ApngFrame? = null;
        errdefer {
            if (*f := current_frame) f.deinit(alloc);
        }
        let saw_ihdr = false;

        while (true) {
            const chunk_start = png.pos;
            if (png.pos + 8 > png.data.len) return PngJsError.CorruptPng;

            let chunk_size: usize = @intCast(png.readUInt32());
            const section = png.data[png.pos .. png.pos + 4];
            png.pos += 4;
            if (chunk_size > png.data.len - png.pos - 4) return PngJsError.CorruptPng;

            if (opts.verify_crc) {
                const crc_input = png.data[png.pos - 4 .. png.pos + chunk_size];
                if (crc32(crc_input) != readU32BE(png.data, png.pos + chunk_size)) {
                    return PngJsError.InvalidChunkCrc;
                }
            }

            if (std.mem.eql(u8, section, "IHDR")) {
                if (chunk_size < 13) return PngJsError.InvalidHeader;
                png.width = png.readUInt32();
                png.height = png.readUInt32();
                png.bits = png.readByte();
                png.color_type = png.readByte();
                png.compression_method = png.readByte();
                png.filter_method = png.readByte();
                png.interlace_method = png.readByte();
                if (chunk_size > 13) png.pos += chunk_size - 13;
                saw_ihdr = true;
            } else if (std.mem.eql(u8, section, "acTL")) {
                if (chunk_size < 8) return PngJsError.CorruptPng;
                const num_frames = png.readUInt32();
                const num_plays = png.readUInt32();
                if (chunk_size > 8) png.pos += chunk_size - 8;
                png.animation = Animation{ .num_frames = num_frames, .num_plays = num_plays, .infinite_loop = num_plays == 0 };
            } else if (std.mem.eql(u8, section, "PLTE")) {
                const slice = png.data[png.pos .. png.pos + chunk_size];
                png.pos += chunk_size;
                png.palette.appendSlice(alloc, slice) catch return PngJsError.OutOfMemory;
            } else if (std.mem.eql(u8, section, "fcTL")) {
                if (chunk_size < 26) return PngJsError.CorruptPng;
                if (f := current_frame) {
                    if (*anim := png.animation) {
                        anim.frames.append(alloc, f) catch return PngJsError.OutOfMemory;
                    } else {
                        let tmp = f;
                        tmp.deinit(alloc);
                    }
                    current_frame = null;
                }
                png.pos += 4; // skip sequence number
                const fw = png.readUInt32();
                const fh = png.readUInt32();
                const fx = png.readUInt32();
                const fy = png.readUInt32();
                const delay_num = png.readUInt16();
                const raw_den = png.readUInt16();
                const delay_den: u16 = if (raw_den == 0) 100 else raw_den;
                const dispose_op = png.readByte();
                const blend_op = png.readByte();
                if (chunk_size > 26) png.pos += chunk_size - 26;
                current_frame = ApngFrame{
                    .width = fw, .height = fh, .x_offset = fx, .y_offset = fy,
                    .delay_ms = (1000.0 * @as(f64, @floatFromInt(delay_num))) / @as(f64, @floatFromInt(delay_den)),
                    .dispose_op = dispose_op, .blend_op = blend_op,
                };
            } else if (std.mem.eql(u8, section, "IDAT") or std.mem.eql(u8, section, "fdAT")) {
                if (std.mem.eql(u8, section, "fdAT")) {
                    if (chunk_size < 4) return PngJsError.CorruptPng;
                    png.pos += 4;
                    chunk_size -= 4;
                }
                const payload = png.data[png.pos .. png.pos + chunk_size];
                png.pos += chunk_size;
                if (*f := current_frame) {
                    f.data.appendSlice(alloc, payload) catch return PngJsError.OutOfMemory;
                } else {
                    png.img_data.appendSlice(alloc, payload) catch return PngJsError.OutOfMemory;
                }
            } else if (std.mem.eql(u8, section, "tRNS")) {
                const payload = png.data[png.pos .. png.pos + chunk_size];
                png.pos += chunk_size;
                png.transparency.deinit(alloc);
                png.transparency = Transparency{};
                if (png.color_type == 3) {
                    const out_len = @max(chunk_size, 255);
                    let idx_buf = unsafe { alloc.alloc(u8, out_len) } catch return PngJsError.OutOfMemory;
                    @memcpy(idx_buf[0..chunk_size], payload);
                    if (out_len > chunk_size) @memset(idx_buf[chunk_size..out_len], 255);
                    png.transparency.indexed = idx_buf;
                } else if (png.color_type == 0) {
                    if (chunk_size >= 2) {
                        png.transparency.grayscale = (@as(u16, payload[0]) << 8) | @as(u16, payload[1]);
                    } else if (chunk_size == 1) {
                        png.transparency.grayscale = payload[0];
                    }
                } else if (png.color_type == 2 and chunk_size >= 6) {
                    png.transparency.rgb = RgbKey{
                        .r = (@as(u16, payload[0]) << 8) | @as(u16, payload[1]),
                        .g = (@as(u16, payload[2]) << 8) | @as(u16, payload[3]),
                        .b = (@as(u16, payload[4]) << 8) | @as(u16, payload[5]),
                    };
                }
            } else if (std.mem.eql(u8, section, "tEXt")) {
                const payload = png.data[png.pos .. png.pos + chunk_size];
                png.pos += chunk_size;
                if (nul_idx := std.mem.indexOfScalar(u8, payload, 0)) {
                    const key = unsafe { alloc.dupe(u8, payload[0..nul_idx]) } catch return PngJsError.OutOfMemory;
                    const val = unsafe { alloc.dupe(u8, payload[nul_idx + 1 ..]) } catch {
                        unsafe { alloc.free(key); }
                        return PngJsError.OutOfMemory;
                    };
                    png.text.append(alloc, TextEntry{ .key = key, .value = val }) catch {
                        unsafe { alloc.free(key); }
                        unsafe { alloc.free(val); }
                        return PngJsError.OutOfMemory;
                    };
                }
            } else if (std.mem.eql(u8, section, "IEND")) {
                if (!saw_ihdr) return PngJsError.InvalidHeader;
                if (f := current_frame) {
                    if (*anim := png.animation) {
                        anim.frames.append(alloc, f) catch return PngJsError.OutOfMemory;
                    } else {
                        let tmp = f;
                        tmp.deinit(alloc);
                    }
                    current_frame = null;
                }
                if (png.color_type == 0 or png.color_type == 3 or png.color_type == 4) {
                    png.colors = 1;
                } else if (png.color_type == 2 or png.color_type == 6) {
                    png.colors = 3;
                } else {
                    return PngJsError.UnsupportedColorType;
                }
                png.has_alpha_channel = png.color_type == 4 or png.color_type == 6;
                const channels: u16 = @as(u16, png.colors) + (if (png.has_alpha_channel) @as(u16, 1) else @as(u16, 0));
                png.pixel_bitlength = @as(u16, png.bits) * channels;
                png.color_space = if (png.colors == 1) ColorSpace.DeviceGray else ColorSpace.DeviceRGB;
                return png;
            } else {
                png.pos += chunk_size;
            }

            png.pos += 4; // Skip CRC
            if (png.pos <= chunk_start or png.pos > png.data.len) return PngJsError.CorruptPng;
        }
    }

    pub fn deinit(*_) {
        _.palette.deinit(_.alloc);
        if (dp := _.decoded_palette) { unsafe { _.alloc.free(dp); } _.decoded_palette = null; }
        _.img_data.deinit(_.alloc);
        _.transparency.deinit(_.alloc);
        if (*anim := _.animation) { anim.deinit(_.alloc); _.animation = null; }
        for (i of 0.._.text.items.len) { unsafe { _.alloc.free(_.text.items[i].key); } unsafe { _.alloc.free(_.text.items[i].value); } }
        _.text.deinit(_.alloc);
    }

    pub fn getText(key: []const u8): ([]const u8)? {
        for (i of 0.._.text.items.len) {
            if (std.mem.eql(u8, _.text.items[i].key, key)) return _.text.items[i].value;
        }
        return null;
    }

    fn readByte(*_): u8 { const b = _.data[_.pos]; _.pos += 1; return b; }
    fn readUInt32(*_): u32 { const v = readU32BE(_.data, _.pos); _.pos += 4; return v; }
    fn readUInt16(*_): u16 { const v: u16 = (@as(u16, _.data[_.pos]) << 8) | @as(u16, _.data[_.pos + 1]); _.pos += 2; return v; }

    pub fn decodePixels(custom_data: ([]const u8)?): ([]u8) ! PngJsError {
        return _.decodePixelsForSize(custom_data, _.width, _.height);
    }

    pub fn decodePixelsForSize(custom_data: ([]const u8)?, target_w: u32, target_h: u32): ([]u8) ! PngJsError {
        const src = custom_data orelse _.img_data.items;
        if (src.len == 0) return unsafe { _.alloc.alloc(u8, 0) } catch return PngJsError.OutOfMemory;

        const raw = decompressZlib(_.alloc, src) catch return PngJsError.DecompressionFailed;
        defer { unsafe { _.alloc.free(raw); } }

        const bpp: usize = @max(@as(usize, 1), @as(usize, _.pixel_bitlength) / 8);
        const total_bytes = @as(usize, target_w) * @as(usize, target_h) * bpp;
        let pixels = unsafe { _.alloc.alloc(u8, total_bytes) } catch return PngJsError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(pixels); } }
        @memset(pixels, 0);

        let pos: usize = 0;
        if (_.interlace_method == 1) {
            const x0s: [7]u32 = [0, 4, 0, 2, 0, 1, 0];
            const y0s: [7]u32 = [0, 0, 4, 0, 2, 0, 1];
            const dxs: [7]u32 = [8, 8, 4, 4, 2, 2, 1];
            const dys: [7]u32 = [8, 8, 8, 4, 4, 2, 2];
            for (p of 0..7) {
                try unfilterPass(_.alloc, raw, &pos, pixels, target_w, target_h, bpp, _.pixel_bitlength, x0s[p], y0s[p], dxs[p], dys[p], false);
            }
        } else {
            try unfilterPass(_.alloc, raw, &pos, pixels, target_w, target_h, bpp, _.pixel_bitlength, 0, 0, 1, 1, true);
        }
        return pixels;
    }

    pub fn decodePalette(): ([]u8) ! PngJsError {
        const pal = _.palette.items;
        let ret = unsafe { _.alloc.alloc(u8, (pal.len / 3) * 4) } catch return PngJsError.OutOfMemory;
        let pos: usize = 0;
        let c: usize = 0;
        let i: usize = 0;
        while (i + 2 < pal.len) {
            ret[pos] = pal[i];
            ret[pos + 1] = pal[i + 1];
            ret[pos + 2] = pal[i + 2];
            let alpha_val: u8 = 255;
            if (trns := _.transparency.indexed) {
                if (c < trns.len) alpha_val = trns[c];
            }
            ret[pos + 3] = alpha_val;
            pos += 4;
            c += 1;
            i += 3;
        }
        return ret;
    }

    pub fn copyToImageData(*_, out_rgba: []u8, pixels: []const u8): void ! PngJsError {
        let colors = _.colors;
        let alpha = _.has_alpha_channel;
        let pal_opt: ([]const u8)? = null;

        if (_.palette.items.len > 0) {
            if (_.decoded_palette == null) _.decoded_palette = try _.decodePalette();
            pal_opt = _.decoded_palette;
            colors = 4;
            alpha = true;
        }

        const total = out_rgba.len;
        let i: usize = 0;
        let j: usize = 0;
        const is_16bit = _.bits == 16;

        if (pal := pal_opt) {
            let px_idx: usize = 0;
            while (i + 3 < total and px_idx < pixels.len) {
                const k = @as(usize, pixels[px_idx]) * 4;
                if (k + 3 < pal.len) {
                    @memcpy(out_rgba[i .. i + 4], pal[k .. k + 4]);
                } else {
                    out_rgba[i] = 0;
                    out_rgba[i + 1] = 0;
                    out_rgba[i + 2] = 0;
                    out_rgba[i + 3] = 255;
                }
                i += 4;
                px_idx += 1;
            }
        } else if (colors == 1) {
            const step: usize = if (is_16bit) 2 else 1;
            while (i + 3 < total and j < pixels.len) {
                const v = pixels[j];
                const raw_sample: u16 = if (is_16bit and j + 1 < pixels.len)
                    ((@as(u16, pixels[j]) << 8) | @as(u16, pixels[j + 1]))
                else
                    @as(u16, v);
                j += step;
                out_rgba[i] = v;
                out_rgba[i + 1] = v;
                out_rgba[i + 2] = v;
                if (alpha and j < pixels.len) {
                    out_rgba[i + 3] = pixels[j];
                    j += step;
                } else if (tg := _.transparency.grayscale) {
                    out_rgba[i + 3] = if (raw_sample == tg) 0 else 255;
                } else {
                    out_rgba[i + 3] = 255;
                }
                i += 4;
            }
        } else {
            const step: usize = if (is_16bit) 2 else 1;
            while (i + 3 < total and j + step * 2 < pixels.len) {
                const r = pixels[j];
                const r16: u16 = if (is_16bit) ((@as(u16, pixels[j]) << 8) | @as(u16, pixels[j + 1])) else @as(u16, r);
                j += step;
                const g = pixels[j];
                const g16: u16 = if (is_16bit) ((@as(u16, pixels[j]) << 8) | @as(u16, pixels[j + 1])) else @as(u16, g);
                j += step;
                const b = pixels[j];
                const b16: u16 = if (is_16bit) ((@as(u16, pixels[j]) << 8) | @as(u16, pixels[j + 1])) else @as(u16, b);
                j += step;
                out_rgba[i] = r;
                out_rgba[i + 1] = g;
                out_rgba[i + 2] = b;
                if (alpha and j < pixels.len) {
                    out_rgba[i + 3] = pixels[j];
                    j += step;
                } else if (trgb := _.transparency.rgb) {
                    out_rgba[i + 3] = if (r16 == trgb.r and g16 == trgb.g and b16 == trgb.b) 0 else 255;
                } else {
                    out_rgba[i + 3] = 255;
                }
                i += 4;
            }
        }
    }

    pub fn decode(*_): ([]u8) ! PngJsError {
        const total = @as(usize, _.width) * @as(usize, _.height) * 4;
        let ret = unsafe { _.alloc.alloc(u8, total) } catch return PngJsError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(ret); } }
        const pixels = try _.decodePixels(null);
        defer { unsafe { _.alloc.free(pixels); } }
        try _.copyToImageData(ret, pixels);
        return ret;
    }

    pub fn decodeFrames(*_): void ! PngJsError {
        if (*anim := _.animation) {
            for (i of 0..anim.frames.items.len) {
                let f = &anim.frames.items[i];
                const total = @as(usize, f.width) * @as(usize, f.height) * 4;
                let frame_rgba = unsafe { _.alloc.alloc(u8, total) } catch return PngJsError.OutOfMemory;
                errdefer { unsafe { _.alloc.free(frame_rgba); } }
                const pixels = try _.decodePixelsForSize(f.data.items, f.width, f.height);
                defer { unsafe { _.alloc.free(pixels); } }
                try _.copyToImageData(frame_rgba, pixels);
                if (old := f.image_data) unsafe { _.alloc.free(old); }
                f.image_data = frame_rgba;
            }
        } else {
            return PngJsError.NoAnimation;
        }
    }

    pub fn renderFrame(*_, surface: *ImageSurface, frame_number: usize): void ! PngJsError {
        if (*anim := _.animation) {
            if (frame_number >= anim.frames.items.len) return PngJsError.FrameOutOfRange;
            const frame = &anim.frames.items[frame_number];
            if (frame_number == 0) {
                surface.clearRect(0, 0, _.width, _.height);
            } else {
                const prev = &anim.frames.items[frame_number - 1];
                if (prev.dispose_op == APNG_DISPOSE_OP_BACKGROUND) {
                    surface.clearRect(prev.x_offset, prev.y_offset, prev.width, prev.height);
                } else if (prev.dispose_op == APNG_DISPOSE_OP_PREVIOUS) {
                    if (pimg := prev.image_data) {
                        surface.putImageData(pimg, prev.width, prev.height, prev.x_offset, prev.y_offset);
                    }
                }
            }
            if (frame.blend_op == APNG_BLEND_OP_SOURCE) {
                surface.clearRect(frame.x_offset, frame.y_offset, frame.width, frame.height);
                if (fimg := frame.image_data) {
                    surface.putImageData(fimg, frame.width, frame.height, frame.x_offset, frame.y_offset);
                }
            } else if (fimg := frame.image_data) {
                surface.blendImageOver(fimg, frame.width, frame.height, frame.x_offset, frame.y_offset);
            }
        } else {
            return PngJsError.NoAnimation;
        }
    }
}

pub fn decodeBuffer(alloc: std.mem.Allocator, data: []const u8): ([]u8) ! PngJsError {
    let png = try PNG.init(alloc, data);
    defer png.deinit();
    return png.decode();
}

fn readU32BE(buf: []const u8, pos: usize): u32 {
    return (@as(u32, buf[pos]) << 24) | (@as(u32, buf[pos + 1]) << 16) |
        (@as(u32, buf[pos + 2]) << 8) | @as(u32, buf[pos + 3]);
}

fn paethPredictor(a: u8, b: u8, c: u8): u8 {
    const ia: i32 = @as(i32, a);
    const ib: i32 = @as(i32, b);
    const ic: i32 = @as(i32, c);
    const p: i32 = ia + ib - ic;
    const pa = @abs(p - ia);
    const pb = @abs(p - ib);
    const pc = @abs(p - ic);
    return if (pa <= pb and pa <= pc) a else if (pb <= pc) b else c;
}

fn unfilterPass(
    alloc: std.mem.Allocator,
    raw: []const u8,
    pos_ptr: *usize,
    pixels: []u8,
    width: u32,
    height: u32,
    bpp: usize,
    pixel_bitlength: u16,
    x0: u32,
    y0: u32,
    dx: u32,
    dy: u32,
    single_pass: bool,
): void ! PngJsError {
    if (x0 >= width or y0 >= height) return;
    const w: usize = @intCast((width - x0 + dx - 1) / dx);
    const h: usize = @intCast((height - y0 + dy - 1) / dy);
    if (w == 0 or h == 0) return;

    const raw_scanline_len: usize = (w * @as(usize, pixel_bitlength) + 7) / 8;
    const out_scanline_len: usize = w * bpp;

    let prev_row = unsafe { alloc.alloc(u8, raw_scanline_len) } catch return PngJsError.OutOfMemory;
    defer { unsafe { alloc.free(prev_row); } }
    @memset(prev_row, 0);

    let cur_row = unsafe { alloc.alloc(u8, raw_scanline_len) } catch return PngJsError.OutOfMemory;
    defer { unsafe { alloc.free(cur_row); } }

    let row: usize = 0;
    while (row < h and pos_ptr.* < raw.len) {
        const filter_type = raw[pos_ptr.*];
        pos_ptr.* += 1;
        if (pos_ptr.* + raw_scanline_len > raw.len) return PngJsError.CorruptPng;

        if (filter_type == 0) {
            @memcpy(cur_row, raw[pos_ptr.* .. pos_ptr.* + raw_scanline_len]);
            pos_ptr.* += raw_scanline_len;
        } else if (filter_type <= 4) {
            let i: usize = 0;
            while (i < raw_scanline_len) {
                const byte = raw[pos_ptr.*];
                pos_ptr.* += 1;
                const left: u8 = if (i < bpp) 0 else cur_row[i - bpp];
                const upper: u8 = if (row == 0) 0 else prev_row[i];
                if (filter_type == 1) {
                    cur_row[i] = byte +% left;
                } else if (filter_type == 2) {
                    cur_row[i] = byte +% upper;
                } else if (filter_type == 3) {
                    cur_row[i] = byte +% @as(u8, @intCast((@as(u16, left) + @as(u16, upper)) >> 1));
                } else {
                    const ul: u8 = if (row == 0 or i < bpp) 0 else prev_row[i - bpp];
                    cur_row[i] = byte +% paethPredictor(left, upper, ul);
                }
                i += 1;
            }
        } else {
            return PngJsError.InvalidFilter;
        }

        if (pixel_bitlength < 8) {
            const bits: u4 = @intCast(pixel_bitlength);
            const mask: u8 = (@as(u8, 1) << bits) - 1;
            const ppb: usize = 8 / @as(usize, pixel_bitlength);
            let col: usize = 0;
            while (col < w) {
                const shift: u3 = @intCast(8 - @as(usize, pixel_bitlength) * ((col % ppb) + 1));
                const dst_x = @as(usize, x0) + col * @as(usize, dx);
                const dst_y = @as(usize, y0) + row * @as(usize, dy);
                pixels[dst_y * @as(usize, width) + dst_x] = (cur_row[col / ppb] >> shift) & mask;
                col += 1;
            }
        } else if (single_pass) {
            const dst_off = row * out_scanline_len;
            @memcpy(pixels[dst_off .. dst_off + out_scanline_len], cur_row[0..out_scanline_len]);
        } else {
            let col: usize = 0;
            while (col < w) {
                const dst_x = @as(usize, x0) + col * @as(usize, dx);
                const dst_y = @as(usize, y0) + row * @as(usize, dy);
                const dst_off = (dst_y * @as(usize, width) + dst_x) * bpp;
                @memcpy(pixels[dst_off .. dst_off + bpp], cur_row[col * bpp .. col * bpp + bpp]);
                col += 1;
            }
        }
        @memcpy(prev_row, cur_row);
        row += 1;
    }
}
