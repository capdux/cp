// DWA/DWAA/DWAB channel classification rules and ITU-R BT.709 color-space conversion (RGB <-> Y'CbCr).
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/channel_rules.rs` and `channel_layout.rs`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { ChannelDescription, ChannelList, SampleType } from "../../meta/attribute.cp";

/// Compression scheme assigned to each channel by DWA classification rules.
pub enum DwaCompressionScheme: u8 {
    /// Lossless zlib fallback for unrecognized or unsupported channels (e.g. U32, F32 non-RGB).
    unknown = 0,
    /// Lossy 8x8 DCT + quantization + Huffman/zlib (used for RGB/Y/RY/BY half/float channels).
    lossy_dct = 1,
    /// Lossless RLE + zlib (used for Alpha `A` channel).
    rle = 2,
}

/// Role of a channel within a DWA color-space conversion (CSC) triplet.
pub enum CscChannelRole: u8 {
    none = 0,
    red = 1,
    green = 2,
    blue = 3,
}

/// Resolved DWA rule for a single channel in a header's `ChannelList`.
pub struct DwaChannelPlan {
    pub channel_index: usize,
    pub scheme: DwaCompressionScheme,
    pub csc_role: CscChannelRole,
    pub csc_group: i32, // -1 if not part of an RGB CSC triplet
    pub perceptual: bool, // true -> apply nonlinear transfer curve before DCT
}

/// Split a channel name like `"diffuse.R"` into `(prefix, suffix)` -> `("diffuse", "R")`.
/// For `"R"`, returns `("", "R")`.
pub struct ChannelNameParts {
    pub prefix: []const u8,
    pub suffix: []const u8,
}

pub fn splitChannelSuffix(name: []const u8): ChannelNameParts {
    let i: usize = name.len;
    while (i > 0) {
        i -= 1;
        if (name[i] == '.') {
            return ChannelNameParts {
                prefix: name[0..i],
                suffix: name[i + 1 ..],
            };
        }
    }
    return ChannelNameParts {
        prefix: "",
        suffix: name,
    };
}

/// Classify a single channel according to OpenEXR DWA default rules.
pub fn classifyChannel(ch: ChannelDescription): DwaCompressionScheme {
    const parts = splitChannelSuffix(ch.name.slice());
    const s = parts.suffix;

    // Alpha channel uses RLE + zlib
    if (std.mem.eql(u8, s, "A") || std.mem.eql(u8, s, "a") || std.mem.eql(u8, s, "alpha")) {
        return .rle;
    }

    // Color / luminance channels of HALF or FLOAT type use LOSSY_DCT
    if (ch.sample_type == .f16 || ch.sample_type == .f32) {
        if (std.mem.eql(u8, s, "R") || std.mem.eql(u8, s, "r") || std.mem.eql(u8, s, "red") ||
            std.mem.eql(u8, s, "G") || std.mem.eql(u8, s, "g") || std.mem.eql(u8, s, "green") ||
            std.mem.eql(u8, s, "B") || std.mem.eql(u8, s, "b") || std.mem.eql(u8, s, "blue") ||
            std.mem.eql(u8, s, "Y") || std.mem.eql(u8, s, "y") ||
            std.mem.eql(u8, s, "RY") || std.mem.eql(u8, s, "BY"))
        {
            return .lossy_dct;
        }
    }

    return .unknown;
}

/// Determine CSC role from a channel suffix (`R`/`r`/`red`, `G`/`g`/`green`, `B`/`b`/`blue`).
pub fn cscRoleFromSuffix(suffix: []const u8): CscChannelRole {
    if (std.mem.eql(u8, suffix, "R") || std.mem.eql(u8, suffix, "r") || std.mem.eql(u8, suffix, "red")) {
        return .red;
    }
    if (std.mem.eql(u8, suffix, "G") || std.mem.eql(u8, suffix, "g") || std.mem.eql(u8, suffix, "green")) {
        return .green;
    }
    if (std.mem.eql(u8, suffix, "B") || std.mem.eql(u8, suffix, "b") || std.mem.eql(u8, suffix, "blue")) {
        return .blue;
    }
    return .none;
}

/// Build DWA per-channel plans and group matching `(R, G, B)` channels with identical layer prefix
/// and sample type into CSC 709 triplets.
pub fn buildChannelPlans(
    allocator: std.mem.Allocator,
    channels: ChannelList,
): ([]DwaChannelPlan) ! ExrError {
    let plans = unsafe { allocator.alloc(DwaChannelPlan, channels.list.len) } catch return ExrError.OutOfMemory;

    let i: usize = 0;
    while (i < channels.list.len) : (i += 1) {
        const ch = channels.list[i];
        const scheme = classifyChannel(ch);
        const parts = splitChannelSuffix(ch.name.slice());
        const role = if (scheme == .lossy_dct) cscRoleFromSuffix(parts.suffix) else CscChannelRole.none;
        plans[i] = DwaChannelPlan {
            channel_index: i,
            scheme: scheme,
            csc_role: role,
            csc_group: -1,
            perceptual: scheme == .lossy_dct,
        };
    }

    // Group complete (R, G, B) triplets sharing the same prefix and sampling
    let next_group: i32 = 0;
    i = 0;
    while (i < plans.len) : (i += 1) {
        if (plans[i].csc_role != .red || plans[i].csc_group >= 0) continue;
        const r_ch = channels.list[i];
        const r_parts = splitChannelSuffix(r_ch.name.slice());

        let g_idx: usize? = null;
        let b_idx: usize? = null;
        let j: usize = 0;
        while (j < plans.len) : (j += 1) {
            if (plans[j].csc_group >= 0) continue;
            const c_ch = channels.list[j];
            if (!c_ch.sampling.eql(r_ch.sampling)) continue;
            const c_parts = splitChannelSuffix(c_ch.name.slice());
            if (!std.mem.eql(u8, c_parts.prefix, r_parts.prefix)) continue;

            if (plans[j].csc_role == .green && g_idx == null) g_idx = j;
            if (plans[j].csc_role == .blue && b_idx == null) b_idx = j;
        }

        if (gi := g_idx) {
            if (bi := b_idx) {
                plans[i].csc_group = next_group;
                plans[gi].csc_group = next_group;
                plans[bi].csc_group = next_group;
                next_group += 1;
            }
        }
    }

    return plans;
}

/// Forward ITU-R BT.709 color-space conversion: linear/nonlinear `(R, G, B)` -> `(Y', Cb, Cr)`.
/// Matches OpenEXR `csc709Forward64`.
pub fn csc709Forward(r: *f32, g: *f32, b: *f32) {
    const rv = r.*;
    const gv = g.*;
    const bv = b.*;

    const y = 0.2126 * rv + 0.7152 * gv + 0.0722 * bv;
    const cb = -0.114572106 * rv - 0.385427894 * gv + 0.5 * bv;
    const cr = 0.5 * rv - 0.454152908 * gv - 0.045847092 * bv;

    r.* = y;
    g.* = cb;
    b.* = cr;
}

/// Inverse ITU-R BT.709 color-space conversion: `(Y', Cb, Cr)` -> `(R, G, B)`.
/// Matches OpenEXR `csc709Inverse64`.
pub fn csc709Inverse(y: *f32, cb: *f32, cr: *f32) {
    const yv = y.*;
    const cbv = cb.*;
    const crv = cr.*;

    const r = yv + 1.5747 * crv;
    const g = yv - 0.1873 * cbv - 0.4682 * crv;
    const b = yv + 1.8556 * cbv;

    y.* = r;
    cb.* = g;
    cr.* = b;
}

/// Apply forward CSC 709 over an entire 8x8 block (64 pixels).
pub fn csc709Forward64(r: *[64]f32, g: *[64]f32, b: *[64]f32) {
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        csc709Forward(&r[i], &g[i], &b[i]);
    }
}

/// Apply inverse CSC 709 over an entire 8x8 block (64 pixels).
pub fn csc709Inverse64(y: *[64]f32, cb: *[64]f32, cr: *[64]f32) {
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        csc709Inverse(&y[i], &cb[i], &cr[i]);
    }
}
