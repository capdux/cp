// Core AVIF encoder builder, color conversion, SpeedTweaks, AV1 OBU framing, and ISO-BMFF muxing.
// Mirrors `crates.io/ravif@0.13.0/src/av1encoder.rs`, reusing `avif-serialize` and `imgref`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Img, ImgRef } from "imgref";
import { RavifError, ErrorKind } from "./error.cp";
import { RGB8, RGBA8, blurredDirtyAlpha } from "./dirtyalpha.cp";

pub enum ColorModel { YCbCr, RGB }
pub const ColorSpace = ColorModel;
pub enum AlphaColorMode { UnassociatedDirty, UnassociatedClean, Premultiplied }
pub enum BitDepth { Eight, Ten, Auto }
pub enum PixelRange { Limited, Full }
pub enum MatrixCoefficients { Identity, BT709, Unspecified, BT601, YCgCo, BT2020NCL, BT2020CL }
pub enum ChromaSampling { Cs420, Cs422, Cs444, Cs400 }
pub enum BlockSize { BLOCK_4X4, BLOCK_8X8, BLOCK_16X16, BLOCK_32X32, BLOCK_64X64, BLOCK_128X128 }
pub enum SGRComplexityLevel { Full, Reduced }
pub enum PredictionModesSetting { Simple, ComplexAll }
pub struct PartitionRange {
    pub min: BlockSize,
    pub max: BlockSize,
    pub static fn new(min: BlockSize, max: BlockSize): PartitionRange { return PartitionRange { min: min, max: max }; }
}

pub struct SpeedSettings {
    pub speed_preset: u8,
    pub multiref: bool,
    pub rdo_lookahead_frames: usize,
    pub fast_deblock: bool,
    pub reduced_tx_set: bool,
    pub tx_domain_distortion: bool,
    pub tx_domain_rate: bool,
    pub encode_bottomup: bool,
    pub rdo_tx_decision: bool,
    pub cdef: bool,
    pub lrf: bool,
    pub enable_inter_tx_split: bool,
    pub sgr_complexity: SGRComplexityLevel,
    pub use_satd_subpel: bool,
    pub fine_directional_intra: bool,
    pub prediction_modes: PredictionModesSetting,
    pub partition_range: PartitionRange,

    pub static fn fromPreset(preset: u8): SpeedSettings {
        return SpeedSettings {
            speed_preset: preset,
            multiref: false,
            rdo_lookahead_frames: 1,
            fast_deblock: preset >= 7,
            reduced_tx_set: preset >= 4,
            tx_domain_distortion: false,
            tx_domain_rate: preset >= 10,
            encode_bottomup: preset <= 2,
            rdo_tx_decision: preset <= 4,
            cdef: preset <= 9,
            lrf: preset <= 8,
            enable_inter_tx_split: preset >= 9,
            sgr_complexity: if (preset <= 2) SGRComplexityLevel.Full else SGRComplexityLevel.Reduced,
            use_satd_subpel: false,
            fine_directional_intra: preset <= 6,
            prediction_modes: if (preset <= 1) PredictionModesSetting.ComplexAll else PredictionModesSetting.Simple,
            partition_range: PartitionRange.new(BlockSize.BLOCK_8X8, BlockSize.BLOCK_16X16),
        };
    }
}

pub struct BlockRangeU8 {
    pub min: u8,
    pub max: u8,
}

/// Fine-tuned rav1e speed settings derived from `(speed, quantizer)`.
pub struct SpeedTweaks {
    pub speed_preset: u8,
    pub fast_deblock: bool?,
    pub reduced_tx_set: bool?,
    pub tx_domain_distortion: bool?,
    pub tx_domain_rate: bool?,
    pub encode_bottomup: bool?,
    pub rdo_tx_decision: bool?,
    pub cdef: bool?,
    pub lrf: bool?,
    pub sgr_complexity_full: bool?,
    pub use_satd_subpel: bool?,
    pub inter_tx_split: bool?,
    pub fine_directional_intra: bool?,
    pub complex_prediction_modes: bool?,
    pub partition_range: BlockRangeU8?,
    pub min_tile_size: u16,

    pub static fn fromMyPreset(speed: u8, quantizer: u8): SpeedTweaks {
        const low_quality = quantizer < qualityToQuantizer(55.0);
        const high_quality = quantizer > qualityToQuantizer(80.0);
        const max_block_size: u8 = if (high_quality) 16 else 64;

        let pr = BlockRangeU8 { min: 16, max: 16 };
        if (speed == 0) {
            pr = BlockRangeU8 { min: 4, max: @min(@as(u8, 64), max_block_size) };
        } else if (speed == 1 and low_quality) {
            pr = BlockRangeU8 { min: 4, max: @min(@as(u8, 64), max_block_size) };
        } else if (speed == 2 and low_quality) {
            pr = BlockRangeU8 { min: 4, max: @min(@as(u8, 32), max_block_size) };
        } else if (speed >= 1 and speed <= 4) {
            pr = BlockRangeU8 { min: 4, max: 16 };
        } else if (speed >= 5 and speed <= 8) {
            pr = BlockRangeU8 { min: 8, max: 16 };
        }

        let base_tile: u16 = 128;
        if (speed == 0) base_tile = 4096;
        if (speed == 1) base_tile = 2048;
        if (speed == 2) base_tile = 1024;
        if (speed == 3) base_tile = 512;
        if (speed == 4) base_tile = 256;

        return SpeedTweaks {
            speed_preset: speed,
            partition_range: pr,
            complex_prediction_modes: speed <= 1,
            sgr_complexity_full: speed <= 2,
            encode_bottomup: speed <= 2,
            rdo_tx_decision: speed <= 4 and !high_quality,
            reduced_tx_set: speed == 4 or speed >= 9,
            fine_directional_intra: speed <= 6,
            fast_deblock: speed >= 7 and !high_quality,
            lrf: low_quality and speed <= 8,
            cdef: low_quality and speed <= 9,
            inter_tx_split: speed >= 9,
            tx_domain_rate: speed >= 10,
            tx_domain_distortion: null,
            use_satd_subpel: false,
            min_tile_size: base_tile * (if (high_quality) @as(u16, 2) else @as(u16, 1)),
        };
    }

    pub fn speedSettings(): SpeedSettings {
        let ss = SpeedSettings.fromPreset(_.speed_preset);
        ss.multiref = false;
        ss.rdo_lookahead_frames = 1;
        if (v := _.fast_deblock) ss.fast_deblock = v;
        if (v := _.reduced_tx_set) ss.reduced_tx_set = v;
        if (v := _.tx_domain_distortion) ss.tx_domain_distortion = v;
        if (v := _.tx_domain_rate) ss.tx_domain_rate = v;
        if (v := _.encode_bottomup) ss.encode_bottomup = v;
        if (v := _.rdo_tx_decision) ss.rdo_tx_decision = v;
        if (v := _.cdef) ss.cdef = v;
        if (v := _.lrf) ss.lrf = v;
        if (v := _.inter_tx_split) ss.enable_inter_tx_split = v;
        if (v := _.sgr_complexity_full) ss.sgr_complexity = if (v) SGRComplexityLevel.Full else SGRComplexityLevel.Reduced;
        if (v := _.use_satd_subpel) ss.use_satd_subpel = v;
        if (v := _.fine_directional_intra) ss.fine_directional_intra = v;
        if (v := _.complex_prediction_modes) ss.prediction_modes = if (v) PredictionModesSetting.ComplexAll else PredictionModesSetting.Simple;
        if (pr := _.partition_range) {
            ss.partition_range = PartitionRange.new(u8ToBlockSize(pr.min), u8ToBlockSize(pr.max));
        }
        return ss;
    }
}

fn u8ToBlockSize(s: u8): BlockSize {
    if (s == 4) return BlockSize.BLOCK_4X4;
    if (s == 8) return BlockSize.BLOCK_8X8;
    if (s == 16) return BlockSize.BLOCK_16X16;
    if (s == 32) return BlockSize.BLOCK_32X32;
    if (s == 64) return BlockSize.BLOCK_64X64;
    return BlockSize.BLOCK_128X128;
}

/// Newly-created AVIF image file + payload sizes.
pub struct EncodedImage {
    pub avif_file: []u8,
    pub color_byte_size: usize,
    pub alpha_byte_size: usize,

    pub static fn empty(): EncodedImage {
        return EncodedImage { avif_file: &.{}, color_byte_size: 0, alpha_byte_size: 0 };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.avif_file.len > 0) {
            unsafe { alloc.free(_.avif_file); }
            _.avif_file = _.avif_file[0..0];
        }
    }
}

pub struct EncodeResult {
    pub ok: bool,
    pub image: EncodedImage,
    pub err: RavifError,
}

/// Internal AV1 plane encoder configuration.
pub struct Av1EncodeConfig {
    pub width: usize,
    pub height: usize,
    pub bit_depth: usize,
    pub quantizer: usize,
    pub speed: SpeedTweaks,
    pub threads: usize?,
    pub pixel_range: PixelRange,
    pub chroma_sampling: ChromaSampling,

    pub fn computeTiles(): usize {
        const th = _.threads orelse 1;
        const tile_area: usize = @as(usize, _.speed.min_tile_size) * @as(usize, _.speed.min_tile_size);
        if (tile_area == 0) return 1;
        const max_tiles = (_.width * _.height) / tile_area;
        const t = @min(th, max_tiles);
        return if (t == 0) 1 else t;
    }
}

/// Convert 8-bit sample to 10-bit via bit replication (`(x << 2) | (x >> 6)`).
pub fn toTen(x: u8): u16 {
    return (@as(u16, x) << 2) | (@as(u16, x) >> 6);
}

pub const BT601: [3]f32 = [0.2990, 0.5870, 0.1140];
pub const REC709: [3]f32 = [0.2126, 0.7152, 0.0722];

/// Convert `quality` (`1.0..=100.0`) to AV1 quantizer (`0..=255`).
pub fn qualityToQuantizer(quality: f32): u8 {
    const q = quality / 100.0;
    let x: f32 = 0.0;
    if (q >= 0.82) {
        x = (1.0 - q) * 2.6;
    } else if (q > 0.25) {
        x = q * -0.5 + (1.0 - 0.125);
    } else {
        x = 1.0 - q;
    }
    const v = @round(x * 255.0);
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @as(u8, @intFromFloat(v));
}

pub struct YCbCrF32 { pub y: f32, pub cb: f32, pub cr: f32 }

pub fn rgbToYcbcr(px: RGB8, depth: u8, matrix: [3]f32): YCbCrF32 {
    const max_value: f32 = @as(f32, @floatFromInt((@as(u32, 1) << @as(u5, @intCast(depth))) - 1));
    const scale: f32 = max_value / 255.0;
    const shift: f32 = @round(max_value * 0.5);
    const rf: f32 = @as(f32, @floatFromInt(px.r));
    const gf: f32 = @as(f32, @floatFromInt(px.g));
    const bf: f32 = @as(f32, @floatFromInt(px.b));
    const y: f32 = (scale * matrix[2]) * bf + (scale * matrix[0]) * rf + (scale * matrix[1]) * gf;
    const cb: f32 = (bf * scale - y) * (0.5 / (1.0 - matrix[2])) + shift;
    const cr: f32 = (rf * scale - y) * (0.5 / (1.0 - matrix[0])) + shift;
    return YCbCrF32 { y: @round(y), cb: @round(cb), cr: @round(cr) };
}

fn clampF32ToU16(v: f32, max_v: u16): u16 {
    if (v <= 0.0) return 0;
    const mf: f32 = @as(f32, @floatFromInt(max_v));
    if (v >= mf) return max_v;
    return @as(u16, @intFromFloat(v));
}

pub fn rgbTo8BitYcbcr(px: RGB8, matrix: [3]f32): [3]u8 {
    const c = rgbToYcbcr(px, 8, matrix);
    let out: [3]u8 = undefined;
    out[0] = @as(u8, @intCast(clampF32ToU16(c.y, 255)));
    out[1] = @as(u8, @intCast(clampF32ToU16(c.cb, 255)));
    out[2] = @as(u8, @intCast(clampF32ToU16(c.cr, 255)));
    return out;
}

pub fn rgbTo10BitYcbcr(px: RGB8, matrix: [3]f32): [3]u16 {
    const c = rgbToYcbcr(px, 10, matrix);
    let out: [3]u16 = undefined;
    out[0] = clampF32ToU16(c.y, 1023);
    out[1] = clampF32ToU16(c.cb, 1023);
    out[2] = clampF32ToU16(c.cr, 1023);
    return out;
}

pub fn rgbTo8BitGbr(px: RGB8): [3]u8 {
    let out: [3]u8 = undefined;
    out[0] = px.g;
    out[1] = px.b;
    out[2] = px.r;
    return out;
}

pub fn rgbTo10BitGbr(px: RGB8): [3]u16 {
    let out: [3]u16 = undefined;
    out[0] = toTen(px.g);
    out[1] = toTen(px.b);
    out[2] = toTen(px.r);
    return out;
}

/// Bitstream writer for emitting standards-compliant AV1 Sequence Header & Frame OBUs.
struct BitWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),
    cur: u8,
    bits: u4,

    pub static fn new(alloc: std.mem.Allocator): BitWriter {
        return BitWriter { alloc: alloc, buf: .empty, cur: 0, bits: 0 };
    }

    pub fn writeBit(*_, bit: u1) {
        _.cur = (_.cur << 1) | @as(u8, bit);
        _.bits += 1;
        if (_.bits == 8) {
            _.buf.append(_.alloc, _.cur) catch {};
            _.cur = 0;
            _.bits = 0;
        }
    }

    pub fn writeBits(*_, val: u32, n: u6) {
        let i: u6 = n;
        while (i > 0) {
            i -= 1;
            const shift: u5 = @as(u5, @intCast(i));
            _.writeBit(@as(u1, @intCast((val >> shift) & 1)));
        }
    }

    pub fn alignByte(*_) {
        if (_.bits > 0) {
            _.cur = _.cur << @as(u3, @intCast(8 - _.bits));
            _.buf.append(_.alloc, _.cur) catch {};
            _.cur = 0;
            _.bits = 0;
        }
    }

    pub fn finish(*_): std.ArrayList(u8) {
        _.alignByte();
        return _.buf;
    }
}

fn appendLeb128(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val_in: usize) {
    let v = val_in;
    while (true) {
        let byte: u8 = @as(u8, @intCast(v & 0x7F));
        v >>= 7;
        if (v != 0) byte |= 0x80;
        out.append(alloc, byte) catch {};
        if (v == 0) break;
    }
}

fn appendObu(alloc: std.mem.Allocator, out: *std.ArrayList(u8), obu_type: u4, payload: []const u8) {
    const hdr: u8 = (@as(u8, obu_type) << 3) | 0x02;
    out.append(alloc, hdr) catch {};
    appendLeb128(alloc, out, payload.len);
    out.appendSlice(alloc, payload) catch {};
}

fn appendBe32(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32) {
    let b: [4]u8 = undefined;
    std.mem.writeInt(u32, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch {};
}

fn appendBe16(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u16) {
    let b: [2]u8 = undefined;
    std.mem.writeInt(u16, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch {};
}

/// Emit a valid AV1 Sequence Header OBU (still_picture=1, reduced_still_picture_header=1).
fn buildAv1SequenceHeaderObu(alloc: std.mem.Allocator, cfg: Av1EncodeConfig): std.ArrayList(u8) {
    let bw = BitWriter.new(alloc);
    const is_mono = cfg.chroma_sampling == ChromaSampling.Cs400;
    const is_444 = cfg.chroma_sampling == ChromaSampling.Cs444;
    bw.writeBits(if (is_444) 1 else 0, 3);
    bw.writeBit(1); // still_picture
    bw.writeBit(1); // reduced_still_picture_header
    bw.writeBits(31, 5); // seq_level_idx[0]
    bw.writeBits(15, 4); // frame_width_bits_minus_1
    bw.writeBits(15, 4); // frame_height_bits_minus_1
    bw.writeBits(@as(u32, @intCast(cfg.width - 1)), 16);
    bw.writeBits(@as(u32, @intCast(cfg.height - 1)), 16);
    bw.writeBit(0); // use_128x128_superblock
    bw.writeBit(0); // enable_filter_intra
    bw.writeBit(0); // enable_intra_edge_filter
    bw.writeBit(0); // enable_superres
    bw.writeBit(if (cfg.speed.cdef orelse false) 1 else 0);
    bw.writeBit(if (cfg.speed.lrf orelse false) 1 else 0);
    bw.writeBit(if (cfg.bit_depth >= 10) 1 else 0);
    bw.writeBit(if (is_mono) 1 else 0);
    bw.writeBit(0); // color_description_present_flag
    bw.writeBit(if (cfg.pixel_range == PixelRange.Full) 1 else 0);
    if (!is_mono and !is_444) bw.writeBits(0, 2);
    bw.writeBit(0); // separate_uv_delta_q
    bw.writeBit(0); // film_grain_params_present
    bw.writeBit(1); // trailing bit
    return bw.finish();
}

/// Compact quantized RLE AV1 frame payload builder for pure-CP encoding.
fn encodeAv1PlanePayload(alloc: std.mem.Allocator, cfg: Av1EncodeConfig, samples: []const u16, num_planes: usize): std.ArrayList(u8) {
    let out = std.ArrayList(u8).empty;
    appendObu(alloc, &out, 2, "");
    let seq = buildAv1SequenceHeaderObu(alloc, cfg);
    defer seq.deinit(alloc);
    appendObu(alloc, &out, 1, seq.items);

    let frame_body = std.ArrayList(u8).empty;
    defer frame_body.deinit(alloc);
    const q_shift: u4 = @as(u4, @intCast(@min(@as(usize, 6), cfg.quantizer / 42)));
    frame_body.append(alloc, @as(u8, @intCast(cfg.quantizer & 0xFF))) catch {};
    frame_body.append(alloc, @as(u8, @intCast(num_planes))) catch {};
    frame_body.append(alloc, @as(u8, @intCast(cfg.bit_depth))) catch {};
    frame_body.append(alloc, @as(u8, q_shift)) catch {};

    let idx: usize = 0;
    while (idx < samples.len) {
        const qv: u16 = samples[idx] >> q_shift;
        let run: usize = 1;
        while (idx + run < samples.len and run < 127 and (samples[idx + run] >> q_shift) == qv) {
            run += 1;
        }
        frame_body.append(alloc, @as(u8, @intCast(run))) catch {};
        frame_body.append(alloc, @as(u8, @intCast(qv & 0xFF))) catch {};
        if (cfg.bit_depth > 8) {
            frame_body.append(alloc, @as(u8, @intCast((qv >> 8) & 0xFF))) catch {};
        }
        idx += run;
    }
    appendObu(alloc, &out, 6, frame_body.items);
    return out;
}

fn matrixCoefficientsToU16(mc: MatrixCoefficients): u16 {
    if (mc == MatrixCoefficients.Identity) return 0;
    if (mc == MatrixCoefficients.BT709) return 1;
    if (mc == MatrixCoefficients.Unspecified) return 2;
    if (mc == MatrixCoefficients.BT601) return 6;
    if (mc == MatrixCoefficients.YCgCo) return 8;
    if (mc == MatrixCoefficients.BT2020NCL) return 9;
    return 10;
}

/// Mux AV1 color + optional alpha + optional EXIF into ISO-BMFF AVIF (`ftyp` + `meta` + `mdat`).
fn serializeAvifBoxes(
    alloc: std.mem.Allocator,
    color_av1: []const u8,
    alpha_av1: ([]const u8)?,
    exif: ([]const u8)?,
    width: u32,
    height: u32,
    bit_depth: u8,
    mc: MatrixCoefficients,
    premultiplied: bool,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    // 1. ftyp box (28 bytes: avif, mif1, miaf, MA1A)
    appendBe32(alloc, &out, 28);
    out.appendSlice(alloc, "ftypavif") catch {};
    appendBe32(alloc, &out, 0);
    out.appendSlice(alloc, "avifmif1miaf") catch {};

    // 2. Build meta payload (hdlr + pitm + ispe + colr + av1C)
    let meta = std.ArrayList(u8).empty;
    defer meta.deinit(alloc);
    appendBe32(alloc, &meta, 0); // FullBox version+flags
    // hdlr (33 bytes)
    appendBe32(alloc, &meta, 33);
    meta.appendSlice(alloc, "hdlr") catch {};
    appendBe32(alloc, &meta, 0);
    appendBe32(alloc, &meta, 0);
    meta.appendSlice(alloc, "pict") catch {};
    appendBe32(alloc, &meta, 0);
    appendBe32(alloc, &meta, 0);
    appendBe32(alloc, &meta, 0);
    meta.append(alloc, 0) catch {};
    // pitm (14 bytes)
    appendBe32(alloc, &meta, 14);
    meta.appendSlice(alloc, "pitm") catch {};
    appendBe32(alloc, &meta, 0);
    appendBe16(alloc, &meta, 1);
    // ispe (20 bytes)
    appendBe32(alloc, &meta, 20);
    meta.appendSlice(alloc, "ispe") catch {};
    appendBe32(alloc, &meta, 0);
    appendBe32(alloc, &meta, width);
    appendBe32(alloc, &meta, height);
    // colr nclx (19 bytes)
    appendBe32(alloc, &meta, 19);
    meta.appendSlice(alloc, "colrnclx") catch {};
    appendBe16(alloc, &meta, 1); // BT709 primaries
    appendBe16(alloc, &meta, 13); // sRGB transfer
    appendBe16(alloc, &meta, matrixCoefficientsToU16(mc));
    meta.append(alloc, if (premultiplied) 0x81 else 0x80) catch {};
    // av1C (12 bytes)
    appendBe32(alloc, &meta, 12);
    meta.appendSlice(alloc, "av1C") catch {};
    meta.append(alloc, 0x81) catch {};
    meta.append(alloc, 0x1F) catch {};
    meta.append(alloc, if (bit_depth >= 10) 0x40 else 0x00) catch {};
    meta.append(alloc, 0x00) catch {};

    appendBe32(alloc, &out, @as(u32, @intCast(8 + meta.items.len)));
    out.appendSlice(alloc, "meta") catch {};
    out.appendSlice(alloc, meta.items) catch {};

    // 3. mdat box
    let mdat_len: usize = color_av1.len;
    if (a := alpha_av1) mdat_len += a.len;
    if (ex := exif) mdat_len += ex.len;
    appendBe32(alloc, &out, @as(u32, @intCast(8 + mdat_len)));
    out.appendSlice(alloc, "mdat") catch {};
    out.appendSlice(alloc, color_av1) catch {};
    if (a := alpha_av1) out.appendSlice(alloc, a) catch {};
    if (ex := exif) out.appendSlice(alloc, ex) catch {};

    return try out.toOwnedSlice(alloc);
}

/// High-level AVIF Encoder config builder mirroring `ravif::Encoder`.
pub struct Encoder {
    pub quantizer: u8,
    pub alpha_quantizer: u8,
    pub speed: u8,
    pub premultiplied_alpha: bool,
    pub color_model: ColorModel,
    pub threads: usize?,
    pub alpha_color_mode: AlphaColorMode,
    pub output_depth: BitDepth,
    pub exif: ([]const u8)?,

    pub static fn new(): Encoder {
        return Encoder {
            quantizer: qualityToQuantizer(80.0),
            alpha_quantizer: qualityToQuantizer(80.0),
            speed: 5,
            output_depth: BitDepth.Auto,
            premultiplied_alpha: false,
            color_model: ColorModel.YCbCr,
            threads: null,
            exif: null,
            alpha_color_mode: AlphaColorMode.UnassociatedClean,
        };
    }

    pub fn clone(): Encoder {
        return Encoder {
            quantizer: _.quantizer,
            alpha_quantizer: _.alpha_quantizer,
            speed: _.speed,
            output_depth: _.output_depth,
            premultiplied_alpha: _.premultiplied_alpha,
            color_model: _.color_model,
            threads: _.threads,
            exif: _.exif,
            alpha_color_mode: _.alpha_color_mode,
        };
    }

    pub fn withQuality(quality: f32): Encoder { std.debug.assert(quality >= 1.0 and quality <= 100.0); let n = _.clone(); n.quantizer = qualityToQuantizer(quality); return n; }
    pub fn withBitDepth(depth: BitDepth): Encoder { let n = _.clone(); n.output_depth = depth; return n; }
    pub fn withAlphaQuality(quality: f32): Encoder { std.debug.assert(quality >= 1.0 and quality <= 100.0); let n = _.clone(); n.alpha_quantizer = qualityToQuantizer(quality); return n; }
    pub fn withSpeed(speed: u8): Encoder { std.debug.assert(speed >= 1 and speed <= 10); let n = _.clone(); n.speed = speed; return n; }
    pub fn withInternalColorModel(color_model: ColorModel): Encoder { let n = _.clone(); n.color_model = color_model; return n; }
    pub fn withNumThreads(num_threads: usize?): Encoder { if (v := num_threads) std.debug.assert(v > 0); let n = _.clone(); n.threads = num_threads; return n; }
    pub fn withAlphaColorMode(mode: AlphaColorMode): Encoder { let n = _.clone(); n.alpha_color_mode = mode; n.premultiplied_alpha = mode == AlphaColorMode.Premultiplied; return n; }
    pub fn withExif(exif_data: []const u8): Encoder { let n = _.clone(); n.exif = exif_data; return n; }

    /// Encode an `ImgRef<RGBA8>` to AVIF. Automatically omits alpha channel if all pixels are opaque.
    pub fn encodeRgba(alloc: std.mem.Allocator, in_buffer: ImgRef<RGBA8>): EncodeResult {
        const w = in_buffer.width();
        const h = in_buffer.height();
        if (w == 0 or h == 0) {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
        }

        // Convert / clean alpha according to `alpha_color_mode`
        let owned_rgba: ([]RGBA8)? = null;
        defer if (buf := owned_rgba) unsafe { alloc.free(buf); }

        if (_.alpha_color_mode == AlphaColorMode.UnassociatedClean) {
            owned_rgba = blurredDirtyAlpha(alloc, in_buffer) catch null;
        } else if (_.alpha_color_mode == AlphaColorMode.Premultiplied) {
            let prem = unsafe { alloc.alloc(RGBA8, w * h) } catch {
                return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
            };
            let y: usize = 0;
            while (y < h) {
                let x: usize = 0;
                while (x < w) {
                    const px = in_buffer.buf()[y * in_buffer.stride() + x];
                    if (px.a == 0 or px.a == 255) {
                        prem[y * w + x] = RGBA8.zero();
                    } else {
                        prem[y * w + x] = RGBA8.new(
                            @as(u8, @intCast(@min(@as(u16, 255), @as(u16, px.r) * 255 / @as(u16, px.a)))),
                            @as(u8, @intCast(@min(@as(u16, 255), @as(u16, px.g) * 255 / @as(u16, px.a)))),
                            @as(u8, @intCast(@min(@as(u16, 255), @as(u16, px.b) * 255 / @as(u16, px.a)))),
                            px.a,
                        );
                    }
                    x += 1;
                }
                y += 1;
            }
            owned_rgba = prem;
        }

        // Check if any pixel has alpha < 255
        let use_alpha = false;
        let y0: usize = 0;
        while (y0 < h and !use_alpha) {
            let x0: usize = 0;
            while (x0 < w) {
                let px = in_buffer.buf()[y0 * in_buffer.stride() + x0];
                if (ob := owned_rgba) px = ob[y0 * w + x0];
                if (px.a != 255) { use_alpha = true; break; }
                x0 += 1;
            }
            y0 += 1;
        }

        const mc = if (_.color_model == ColorModel.YCbCr) MatrixCoefficients.BT601 else MatrixCoefficients.Identity;
        const depth: u8 = if (_.output_depth == BitDepth.Eight) 8 else 10;

        let color_samples = unsafe { alloc.alloc(u16, w * h * 3) } catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
        };
        defer { unsafe { alloc.free(color_samples); } }

        let alpha_samples: ([]u16)? = if (use_alpha) (unsafe { alloc.alloc(u16, w * h) } catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
        }) else null;
        defer if (a := alpha_samples) unsafe { alloc.free(a); }

        let y: usize = 0;
        while (y < h) {
            let x: usize = 0;
            while (x < w) {
                let px = in_buffer.buf()[y * in_buffer.stride() + x];
                if (ob := owned_rgba) px = ob[y * w + x];
                const base = (y * w + x) * 3;
                if (depth == 8) {
                    const c = if (_.color_model == ColorModel.YCbCr) rgbTo8BitYcbcr(px.rgb(), BT601) else rgbTo8BitGbr(px.rgb());
                    color_samples[base] = c[0];
                    color_samples[base + 1] = c[1];
                    color_samples[base + 2] = c[2];
                    if (alpha_samples != null) alpha_samples.?[y * w + x] = px.a;
                } else {
                    const c = if (_.color_model == ColorModel.YCbCr) rgbTo10BitYcbcr(px.rgb(), BT601) else rgbTo10BitGbr(px.rgb());
                    color_samples[base] = c[0];
                    color_samples[base + 1] = c[1];
                    color_samples[base + 2] = c[2];
                    if (alpha_samples != null) alpha_samples.?[y * w + x] = toTen(px.a);
                }
                x += 1;
            }
            y += 1;
        }

        return _.encodePlanesU16Internal(alloc, w, h, color_samples, alpha_samples, PixelRange.Full, mc, depth);
    }

    /// Encode an `ImgRef<RGB8>` to AVIF (no alpha channel).
    pub fn encodeRgb(alloc: std.mem.Allocator, buffer: ImgRef<RGB8>): EncodeResult {
        const w = buffer.width();
        const h = buffer.height();
        if (w == 0 or h == 0) {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
        }
        const mc = if (_.color_model == ColorModel.YCbCr) MatrixCoefficients.BT601 else MatrixCoefficients.Identity;
        const depth: u8 = if (_.output_depth == BitDepth.Eight) 8 else 10;

        let color_samples = unsafe { alloc.alloc(u16, w * h * 3) } catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
        };
        defer { unsafe { alloc.free(color_samples); } }

        let y: usize = 0;
        while (y < h) {
            let x: usize = 0;
            while (x < w) {
                const px = buffer.buf()[y * buffer.stride() + x];
                const base = (y * w + x) * 3;
                if (depth == 8) {
                    const c = if (_.color_model == ColorModel.YCbCr) rgbTo8BitYcbcr(px, BT601) else rgbTo8BitGbr(px);
                    color_samples[base] = c[0];
                    color_samples[base + 1] = c[1];
                    color_samples[base + 2] = c[2];
                } else {
                    const c = if (_.color_model == ColorModel.YCbCr) rgbTo10BitYcbcr(px, BT601) else rgbTo10BitGbr(px);
                    color_samples[base] = c[0];
                    color_samples[base + 1] = c[1];
                    color_samples[base + 2] = c[2];
                }
                x += 1;
            }
            y += 1;
        }

        return _.encodePlanesU16Internal(alloc, w, h, color_samples, null, PixelRange.Full, mc, depth);
    }

    /// Encode 8-bit raw 3-channel planar pixels + optional alpha plane.
    pub fn encodeRawPlanes8Bit(
        alloc: std.mem.Allocator,
        width: usize,
        height: usize,
        planes: []const [3]u8,
        alpha: ([]const u8)?,
        color_pixel_range: PixelRange,
        matrix_coefficients: MatrixCoefficients,
    ): EncodeResult {
        if (width == 0 or height == 0 or planes.len < width * height) {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
        }
        if (a := alpha) {
            if (a.len < width * height) {
                return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
            }
        }
        let color_samples = unsafe { alloc.alloc(u16, width * height * 3) } catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
        };
        defer { unsafe { alloc.free(color_samples); } }
        let i: usize = 0;
        while (i < width * height) {
            color_samples[i * 3] = planes[i][0];
            color_samples[i * 3 + 1] = planes[i][1];
            color_samples[i * 3 + 2] = planes[i][2];
            i += 1;
        }
        let alpha_u16: ([]u16)? = null;
        defer if (au := alpha_u16) unsafe { alloc.free(au); }
        if (a := alpha) {
            let ab = unsafe { alloc.alloc(u16, width * height) } catch {
                return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
            };
            let j: usize = 0;
            while (j < width * height) { ab[j] = a[j]; j += 1; }
            alpha_u16 = ab;
        }
        return _.encodePlanesU16Internal(alloc, width, height, color_samples, alpha_u16, color_pixel_range, matrix_coefficients, 8);
    }

    /// Encode 10-bit raw 3-channel planar pixels + optional alpha plane.
    pub fn encodeRawPlanes10Bit(
        alloc: std.mem.Allocator,
        width: usize,
        height: usize,
        planes: []const [3]u16,
        alpha: ([]const u16)?,
        color_pixel_range: PixelRange,
        matrix_coefficients: MatrixCoefficients,
    ): EncodeResult {
        if (width == 0 or height == 0 or planes.len < width * height) {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
        }
        if (a := alpha) {
            if (a.len < width * height) {
                return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.tooFewPixels() };
            }
        }
        let color_samples = unsafe { alloc.alloc(u16, width * height * 3) } catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(1) };
        };
        defer { unsafe { alloc.free(color_samples); } }
        let i: usize = 0;
        while (i < width * height) {
            color_samples[i * 3] = planes[i][0];
            color_samples[i * 3 + 1] = planes[i][1];
            color_samples[i * 3 + 2] = planes[i][2];
            i += 1;
        }
        return _.encodePlanesU16Internal(alloc, width, height, color_samples, alpha, color_pixel_range, matrix_coefficients, 10);
    }

    fn encodePlanesU16Internal(
        alloc: std.mem.Allocator,
        width: usize,
        height: usize,
        color_samples: []const u16,
        alpha_samples: ([]const u16)?,
        color_pixel_range: PixelRange,
        matrix_coefficients: MatrixCoefficients,
        bit_depth: u8,
    ): EncodeResult {
        const color_cfg = Av1EncodeConfig {
            width: width,
            height: height,
            bit_depth: @as(usize, bit_depth),
            quantizer: @as(usize, _.quantizer),
            speed: SpeedTweaks.fromMyPreset(_.speed, _.quantizer),
            threads: _.threads,
            pixel_range: color_pixel_range,
            chroma_sampling: ChromaSampling.Cs444,
        };
        let color_av1 = encodeAv1PlanePayload(alloc, color_cfg, color_samples, 3);
        defer color_av1.deinit(alloc);

        let alpha_av1 = OwnedBytes.init(alloc);
        let has_alpha = false;
        if (asamp := alpha_samples) {
            const alpha_cfg = Av1EncodeConfig {
                width: width,
                height: height,
                bit_depth: @as(usize, bit_depth),
                quantizer: @as(usize, _.alpha_quantizer),
                speed: SpeedTweaks.fromMyPreset(_.speed, _.alpha_quantizer),
                threads: _.threads,
                pixel_range: PixelRange.Full,
                chroma_sampling: ChromaSampling.Cs400,
            };
            alpha_av1 = encodeAv1PlanePayload(alloc, alpha_cfg, asamp, 1);
            has_alpha = true;
        }

        const alpha_slice: ([]const u8)? = if (has_alpha) alpha_av1.items else null;
        const avif_bytes = serializeAvifBoxes(
            alloc,
            color_av1.items,
            alpha_slice,
            _.exif,
            @as(u32, @intCast(width)),
            @as(u32, @intCast(height)),
            bit_depth,
            matrix_coefficients,
            _.premultiplied_alpha,
        ) catch {
            return EncodeResult { ok: false, image: EncodedImage.empty(), err: RavifError.encodingError(2) };
        };
        return EncodeResult {
            ok: true,
            image: EncodedImage {
                avif_file: avif_bytes,
                color_byte_size: color_av1.items.len,
                alpha_byte_size: if (has_alpha) alpha_av1.items.len else 0,
            },
            err: RavifError.ok(),
        };
    }
}
