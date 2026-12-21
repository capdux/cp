// OpenEXR DWAA (32-scanline) and DWAB (256-scanline) lossy compression and decompression.
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/mod.rs` and `chunk_header.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ExrError, usizeToI32, u64ToUsize } from "../../error.cp";
import { Vec2Usize, F16, f16BitsToF32, f32ToF16Bits, modP, minUsize } from "../../math.cp";
import { SliceReader, BufferWriter } from "../../io.cp";
import { ChannelList, IntegerBounds, SampleType } from "../../meta/attribute.cp";
import { packRleTokens, unpackRleTokens } from "../rle.cp";
import { compressZlibRaw, decompressZlibRaw } from "../zip.cp";
import { compress as huffmanCompress, decompress as huffmanDecompress } from "../piz/huffman.cp";
import {
    DwaCompressionScheme,
    CscChannelRole,
    DwaChannelPlan,
    buildChannelPlans,
    csc709Forward64,
    csc709Inverse64,
} from "./channel_rules.cp";
import { forward8x8, inverse8x8, toZigZag, fromZigZag } from "./dct.cp";
import {
    dwaToNonlinear,
    dwaToLinear,
    QUANT_TABLE_Y,
    QUANT_TABLE_CBCR,
    quantizeHalf,
    encodeAcBlock,
    decodeAcBlock,
    encodeDcDeltas,
    decodeDcDeltas,
} from "./lossy_dct.cp";

/// Entropy coder used for the DWA AC coefficient section.
pub enum AcCompression: u64 {
    static_huffman = 0,
    deflate = 1,
}

/// Fixed 11-counter (88-byte) header at the beginning of every OpenEXR DWA chunk.
pub struct DwaHeader {
    pub version: u64,
    pub unknown_uncompressed_size: usize,
    pub unknown_compressed_size: usize,
    pub ac_compressed_size: usize,
    pub dc_compressed_size: usize,
    pub rle_compressed_size: usize,
    pub rle_uncompressed_size: usize,
    pub rle_raw_size: usize,
    pub ac_count: usize,
    pub dc_count: usize,
    pub ac_compression: AcCompression,

    pub static fn parse(reader: *SliceReader): DwaHeader ! ExrError {
        const version = reader.readU64Le() catch return ExrError.InvalidDwaData;
        const unk_unc = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const unk_cmp = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const ac_cmp = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const dc_cmp = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const rle_cmp = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const rle_unc = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const rle_raw = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const ac_cnt = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const dc_cnt = parseCounter(reader) catch return ExrError.InvalidDwaData;
        const ac_mode_raw = reader.readU64Le() catch return ExrError.InvalidDwaData;

        const ac_mode: AcCompression = switch (ac_mode_raw) {
            0 => AcCompression.static_huffman,
            1 => AcCompression.deflate,
            else => return ExrError.InvalidDwaData,
        };

        return DwaHeader {
            version: version,
            unknown_uncompressed_size: unk_unc,
            unknown_compressed_size: unk_cmp,
            ac_compressed_size: ac_cmp,
            dc_compressed_size: dc_cmp,
            rle_compressed_size: rle_cmp,
            rle_uncompressed_size: rle_unc,
            rle_raw_size: rle_raw,
            ac_count: ac_cnt,
            dc_count: dc_cnt,
            ac_compression: ac_mode,
        };
    }

    pub fn write(writer: *BufferWriter): void ! ExrError {
        writer.writeU64Le(_.version) catch |e| return e;
        writer.writeU64Le(_.unknown_uncompressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.unknown_compressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.ac_compressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.dc_compressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.rle_compressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.rle_uncompressed_size as u64) catch |e| return e;
        writer.writeU64Le(_.rle_raw_size as u64) catch |e| return e;
        writer.writeU64Le(_.ac_count as u64) catch |e| return e;
        writer.writeU64Le(_.dc_count as u64) catch |e| return e;
        return writer.writeU64Le(@intFromEnum(_.ac_compression));
    }
}

fn parseCounter(reader: *SliceReader): usize ! ExrError {
    const v = reader.readU64Le() catch return ExrError.InvalidDwaData;
    if (v > (std.math.maxInt(i64) as u64)) return ExrError.InvalidDwaData;
    return u64ToUsize(v);
}

struct DwaChannelBuffer {
    pub plan: DwaChannelPlan,
    pub sample_type: SampleType,
    pub resolution: Vec2Usize,
    pub y_sampling: usize,
    pub start_byte: usize,
    pub cursor_byte: usize,
}

/// Compress native-endian pixel bytes using OpenEXR DWAA / DWAB.
pub fn compress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    uncompressed_ne: []const u8,
    rectangle: IntegerBounds,
    compression_level: f32,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    const plans = buildChannelPlans(allocator, channels) catch |e| return e;
    defer { unsafe { allocator.free(plans); } }

    let ch_bufs = unsafe { allocator.alloc(DwaChannelBuffer, channels.list.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(ch_bufs); } }

    let total_planar: usize = 0;
    let ci: usize = 0;
    while (ci < channels.list.len) : (ci += 1) {
        const ch = channels.list[ci];
        const res = ch.subsampledSize(rectangle.size);
        const bytes = res.area() * ch.sample_type.bytesPerSample();
        ch_bufs[ci] = DwaChannelBuffer {
            plan: plans[ci],
            sample_type: ch.sample_type,
            resolution: res,
            y_sampling: ch.sampling.y,
            start_byte: total_planar,
            cursor_byte: total_planar,
        };
        total_planar += bytes;
    }

    let planar = unsafe { allocator.alloc(u8, total_planar) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(planar); } }

    // De-interleave scanlines into planar channel buffers
    const end_pt = rectangle.end() catch |e| return e;
    let read_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        ci = 0;
        while (ci < ch_bufs.len) : (ci += 1) {
            const sy = usizeToI32(ch_bufs[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const row_bytes = ch_bufs[ci].resolution.x * ch_bufs[ci].sample_type.bytesPerSample();
            if (read_pos + row_bytes > uncompressed_ne.len) return ExrError.Invalid;
            @memcpy(planar[ch_bufs[ci].cursor_byte .. ch_bufs[ci].cursor_byte + row_bytes], uncompressed_ne[read_pos .. read_pos + row_bytes]);
            read_pos += row_bytes;
            ch_bufs[ci].cursor_byte += row_bytes;
        }
    }

    let unknown_raw = OwnedBytes.init(allocator);
    let rle_raw = OwnedBytes.init(allocator);
    let dc_coeffs = std.ArrayListUnmanaged(u16).empty;
    defer dc_coeffs.deinit(allocator);
    let ac_coeffs = std.ArrayListUnmanaged(u16).empty;
    defer ac_coeffs.deinit(allocator);

    const base_tol: f32 = if (compression_level > 0.0) compression_level / 100000.0 else 0.0;

    // Encode each channel according to its DWA scheme
    let handled = unsafe { allocator.alloc(bool, ch_bufs.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(handled); } }
    @memset(handled, false);

    ci = 0;
    while (ci < ch_bufs.len) : (ci += 1) {
        if (handled[ci]) continue;
        const cb = ch_bufs[ci];
        const ch_len = cb.resolution.area() * cb.sample_type.bytesPerSample();
        const ch_slice = planar[cb.start_byte .. cb.start_byte + ch_len];

        switch (cb.plan.scheme) {
            .unknown => {
                unknown_raw.appendSlice(ch_slice) catch return ExrError.OutOfMemory;
                handled[ci] = true;
            },
            .rle => {
                rle_raw.appendSlice(ch_slice) catch return ExrError.OutOfMemory;
                handled[ci] = true;
            },
            .lossy_dct => {
                // Check if part of an RGB CSC triplet
                if (cb.plan.csc_group >= 0) {
                    const grp = cb.plan.csc_group;
                    let r_i: usize = ci;
                    let g_i: usize = ci;
                    let b_i: usize = ci;
                    let k: usize = 0;
                    while (k < ch_bufs.len) : (k += 1) {
                        if (ch_bufs[k].plan.csc_group == grp) {
                            if (ch_bufs[k].plan.csc_role == .red) r_i = k;
                            if (ch_bufs[k].plan.csc_role == .green) g_i = k;
                            if (ch_bufs[k].plan.csc_role == .blue) b_i = k;
                            handled[k] = true;
                        }
                    }
                    encodeDctTriplet(
                        allocator,
                        planar,
                        ch_bufs[r_i],
                        ch_bufs[g_i],
                        ch_bufs[b_i],
                        base_tol,
                        &dc_coeffs,
                        &ac_coeffs,
                    ) catch |e| return e;
                } else {
                    encodeDctSingle(
                        allocator,
                        ch_slice,
                        cb.sample_type,
                        cb.resolution,
                        base_tol,
                        &dc_coeffs,
                        &ac_coeffs,
                    ) catch |e| return e;
                    handled[ci] = true;
                }
            },
        }
    }

    // Compress each section
    const unk_cmp = if (unknown_raw.items.len > 0)
        compressZlibRaw(allocator, unknown_raw.items) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(unk_cmp); } }

    const rle_packed = if (rle_raw.items.len > 0)
        packRleTokens(allocator, rle_raw.items) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(rle_packed); } }

    const rle_cmp = if (rle_packed.len > 0)
        compressZlibRaw(allocator, rle_packed) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(rle_cmp); } }

    // DC section: delta-encode then zlib-compress little-endian bytes
    encodeDcDeltas(dc_coeffs.items);
    let dc_raw = unsafe { allocator.alloc(u8, dc_coeffs.items.len * 2) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(dc_raw); } }
    let di: usize = 0;
    while (di < dc_coeffs.items.len) : (di += 1) {
        std.mem.writeInt(u16, dc_raw[di * 2 .. di * 2 + 2][0..2], dc_coeffs.items[di], .little);
    }
    const dc_cmp = if (dc_raw.len > 0)
        compressZlibRaw(allocator, dc_raw) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(dc_cmp); } }

    // AC section: Huffman compress u16 symbols
    const ac_cmp = if (ac_coeffs.items.len > 0)
        huffmanCompress(allocator, ac_coeffs.items) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(ac_cmp); } }

    const hdr = DwaHeader {
        version: 2,
        unknown_uncompressed_size: unknown_raw.items.len,
        unknown_compressed_size: unk_cmp.len,
        ac_compressed_size: ac_cmp.len,
        dc_compressed_size: dc_cmp.len,
        rle_compressed_size: rle_cmp.len,
        rle_uncompressed_size: rle_packed.len,
        rle_raw_size: rle_raw.items.len,
        ac_count: ac_coeffs.items.len,
        dc_count: dc_coeffs.items.len,
        ac_compression: .static_huffman,
    };

    let writer = BufferWriter.init(allocator);
    errdefer writer.deinit();
    hdr.write(&writer) catch |e| return e;
    writer.writeSlice(unk_cmp) catch |e| return e;
    writer.writeSlice(ac_cmp) catch |e| return e;
    writer.writeSlice(dc_cmp) catch |e| return e;
    writer.writeSlice(rle_cmp) catch |e| return e;

    return writer.toOwnedSlice();
}

/// Decompress OpenEXR DWAA / DWAB bytes back into native-endian pixel bytes.
pub fn decompress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    compressed_le: []const u8,
    rectangle: IntegerBounds,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    if (expected_byte_size == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    let reader = SliceReader.init(compressed_le);
    const hdr = DwaHeader.parse(&reader) catch |e| return e;
    if (hdr.version != 2) return ExrError.InvalidDwaData;

    const unk_cmp = reader.readSlice(hdr.unknown_compressed_size) catch return ExrError.InvalidDwaData;
    const ac_cmp = reader.readSlice(hdr.ac_compressed_size) catch return ExrError.InvalidDwaData;
    const dc_cmp = reader.readSlice(hdr.dc_compressed_size) catch return ExrError.InvalidDwaData;
    const rle_cmp = reader.readSlice(hdr.rle_compressed_size) catch return ExrError.InvalidDwaData;

    if (pedantic && reader.remaining() != 0) return ExrError.InvalidDwaData;

    // Decompress UNKNOWN section
    const unk_raw = if (hdr.unknown_compressed_size > 0)
        decompressZlibRaw(allocator, unk_cmp) catch |e| return e
    else
        unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(unk_raw); } }
    if (unk_raw.len != hdr.unknown_uncompressed_size) return ExrError.InvalidDwaData;

    // Decompress AC section
    const ac_coeffs = if (hdr.ac_count > 0) blk: {
        if (hdr.ac_compression == .static_huffman) {
            break :blk huffmanDecompress(allocator, ac_cmp, hdr.ac_count) catch |e| return e;
        } else {
            const ac_bytes = decompressZlibRaw(allocator, ac_cmp) catch |e| return e;
            defer { unsafe { allocator.free(ac_bytes); } }
            if (ac_bytes.len != hdr.ac_count * 2) return ExrError.InvalidDwaData;
            let vals = unsafe { allocator.alloc(u16, hdr.ac_count) } catch return ExrError.OutOfMemory;
            let k: usize = 0;
            while (k < hdr.ac_count) : (k += 1) {
                vals[k] = std.mem.readInt(u16, ac_bytes[k * 2 .. k * 2 + 2][0..2], .little);
            }
            break :blk vals;
        }
    } else unsafe { allocator.alloc(u16, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(ac_coeffs); } }

    // Decompress DC section
    let dc_coeffs = unsafe { allocator.alloc(u16, hdr.dc_count) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(dc_coeffs); } }
    if (hdr.dc_count > 0) {
        const dc_bytes = decompressZlibRaw(allocator, dc_cmp) catch |e| return e;
        defer { unsafe { allocator.free(dc_bytes); } }
        if (dc_bytes.len != hdr.dc_count * 2) return ExrError.InvalidDwaData;
        let k: usize = 0;
        while (k < hdr.dc_count) : (k += 1) {
            dc_coeffs[k] = std.mem.readInt(u16, dc_bytes[k * 2 .. k * 2 + 2][0..2], .little);
        }
        decodeDcDeltas(dc_coeffs);
    }

    // Decompress RLE section
    const rle_raw = if (hdr.rle_raw_size > 0) blk: {
        const rle_packed = decompressZlibRaw(allocator, rle_cmp) catch |e| return e;
        defer { unsafe { allocator.free(rle_packed); } }
        break :blk unpackRleTokens(allocator, rle_packed, hdr.rle_raw_size, pedantic) catch |e| return e;
    } else unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(rle_raw); } }

    // Prepare planar output buffers
    const plans = buildChannelPlans(allocator, channels) catch |e| return e;
    defer { unsafe { allocator.free(plans); } }

    let ch_bufs = unsafe { allocator.alloc(DwaChannelBuffer, channels.list.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(ch_bufs); } }

    let total_planar: usize = 0;
    let ci: usize = 0;
    while (ci < channels.list.len) : (ci += 1) {
        const ch = channels.list[ci];
        const res = ch.subsampledSize(rectangle.size);
        const bytes = res.area() * ch.sample_type.bytesPerSample();
        ch_bufs[ci] = DwaChannelBuffer {
            plan: plans[ci],
            sample_type: ch.sample_type,
            resolution: res,
            y_sampling: ch.sampling.y,
            start_byte: total_planar,
            cursor_byte: total_planar,
        };
        total_planar += bytes;
    }

    let planar = unsafe { allocator.alloc(u8, total_planar) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(planar); } }
    @memset(planar, 0);

    let handled = unsafe { allocator.alloc(bool, ch_bufs.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(handled); } }
    @memset(handled, false);

    let unk_cursor: usize = 0;
    let rle_cursor: usize = 0;
    let dc_cursor: usize = 0;
    let ac_cursor: usize = 0;

    ci = 0;
    while (ci < ch_bufs.len) : (ci += 1) {
        if (handled[ci]) continue;
        const cb = ch_bufs[ci];
        const ch_len = cb.resolution.area() * cb.sample_type.bytesPerSample();
        let ch_dst = planar[cb.start_byte .. cb.start_byte + ch_len];

        switch (cb.plan.scheme) {
            .unknown => {
                if (unk_cursor + ch_len > unk_raw.len) return ExrError.InvalidDwaData;
                @memcpy(ch_dst, unk_raw[unk_cursor .. unk_cursor + ch_len]);
                unk_cursor += ch_len;
                handled[ci] = true;
            },
            .rle => {
                if (rle_cursor + ch_len > rle_raw.len) return ExrError.InvalidDwaData;
                @memcpy(ch_dst, rle_raw[rle_cursor .. rle_cursor + ch_len]);
                rle_cursor += ch_len;
                handled[ci] = true;
            },
            .lossy_dct => {
                if (cb.plan.csc_group >= 0) {
                    const grp = cb.plan.csc_group;
                    let r_i: usize = ci;
                    let g_i: usize = ci;
                    let b_i: usize = ci;
                    let k: usize = 0;
                    while (k < ch_bufs.len) : (k += 1) {
                        if (ch_bufs[k].plan.csc_group == grp) {
                            if (ch_bufs[k].plan.csc_role == .red) r_i = k;
                            if (ch_bufs[k].plan.csc_role == .green) g_i = k;
                            if (ch_bufs[k].plan.csc_role == .blue) b_i = k;
                            handled[k] = true;
                        }
                    }
                    decodeDctTriplet(
                        planar,
                        ch_bufs[r_i],
                        ch_bufs[g_i],
                        ch_bufs[b_i],
                        dc_coeffs,
                        &dc_cursor,
                        ac_coeffs,
                        &ac_cursor,
                    ) catch |e| return e;
                } else {
                    decodeDctSingle(
                        ch_dst,
                        cb.sample_type,
                        cb.resolution,
                        dc_coeffs,
                        &dc_cursor,
                        ac_coeffs,
                        &ac_cursor,
                    ) catch |e| return e;
                    handled[ci] = true;
                }
            },
        }
    }

    // Re-interleave planar channels back into scanline order
    let out = unsafe { allocator.alloc(u8, expected_byte_size) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    const end_pt = rectangle.end() catch |e| return e;
    let write_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        ci = 0;
        while (ci < ch_bufs.len) : (ci += 1) {
            const sy = usizeToI32(ch_bufs[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const row_bytes = ch_bufs[ci].resolution.x * ch_bufs[ci].sample_type.bytesPerSample();
            if (write_pos + row_bytes > out.len) return ExrError.DecompressedSizeMismatch;
            @memcpy(out[write_pos .. write_pos + row_bytes], planar[ch_bufs[ci].cursor_byte .. ch_bufs[ci].cursor_byte + row_bytes]);
            write_pos += row_bytes;
            ch_bufs[ci].cursor_byte += row_bytes;
        }
    }

    if (write_pos != expected_byte_size) return ExrError.DecompressedSizeMismatch;
    return out;
}

fn readSampleAsNonlinearF32(ch_bytes: []const u8, sample_type: SampleType, pixel_idx: usize): f32 {
    if (sample_type == .f16) {
        const raw = std.mem.readInt(u16, ch_bytes[pixel_idx * 2 .. pixel_idx * 2 + 2][0..2], .little);
        return dwaToNonlinear(F16.fromBits(raw)).toF32();
    } else {
        const raw = std.mem.readInt(u32, ch_bytes[pixel_idx * 4 .. pixel_idx * 4 + 4][0..4], .little);
        const fv: f32 = @bitCast(raw);
        return dwaToNonlinear(F16.fromF32(fv)).toF32();
    }
}

fn writeNonlinearF32AsSample(ch_bytes: []u8, sample_type: SampleType, pixel_idx: usize, val: f32) {
    const lin = dwaToLinear(F16.fromF32(val));
    if (sample_type == .f16) {
        std.mem.writeInt(u16, ch_bytes[pixel_idx * 2 .. pixel_idx * 2 + 2][0..2], lin.bits, .little);
    } else {
        const bits: u32 = @bitCast(lin.toF32());
        std.mem.writeInt(u32, ch_bytes[pixel_idx * 4 .. pixel_idx * 4 + 4][0..4], bits, .little);
    }
}

fn encodeOneDctBlock(
    allocator: std.mem.Allocator,
    block_in: [64]f32,
    quant_table: [64]f32,
    base_tol: f32,
    dc_out: *std.ArrayListUnmanaged(u16),
    ac_out: *std.ArrayListUnmanaged(u16),
): void ! ExrError {
    let block = block_in;
    forward8x8(&block);
    const zz = toZigZag(block);
    const dc_bits = f32ToF16Bits(zz[0]);
    dc_out.append(allocator, dc_bits) catch return ExrError.OutOfMemory;

    let ac_bits: [63]u16 = [0; 63];
    let i: usize = 0;
    while (i < 63) : (i += 1) {
        const tol = base_tol * quant_table[i + 1];
        ac_bits[i] = quantizeHalf(zz[i + 1], tol);
    }
    return encodeAcBlock(allocator, &ac_bits, ac_out);
}

fn decodeOneDctBlock(
    dc_in: []const u16,
    dc_cursor: *usize,
    ac_in: []const u16,
    ac_cursor: *usize,
): ([64]f32) ! ExrError {
    if (dc_cursor.* >= dc_in.len) return ExrError.InvalidDwaData;
    const dc_bits = dc_in[dc_cursor.*];
    dc_cursor.* += 1;

    let ac_bits: [63]u16 = [0; 63];
    decodeAcBlock(ac_in, ac_cursor, &ac_bits) catch |e| return e;

    let zz: [64]f32 = [0.0; 64];
    zz[0] = f16BitsToF32(dc_bits);
    let i: usize = 0;
    while (i < 63) : (i += 1) {
        zz[i + 1] = f16BitsToF32(ac_bits[i]);
    }
    let block = fromZigZag(zz);
    inverse8x8(&block);
    return block;
}

fn encodeDctSingle(
    allocator: std.mem.Allocator,
    ch_bytes: []const u8,
    sample_type: SampleType,
    res: Vec2Usize,
    base_tol: f32,
    dc_out: *std.ArrayListUnmanaged(u16),
    ac_out: *std.ArrayListUnmanaged(u16),
): void ! ExrError {
    let by: usize = 0;
    while (by < res.y) : (by += 8) {
        let bx: usize = 0;
        while (bx < res.x) : (bx += 8) {
            let block: [64]f32 = [0.0; 64];
            let dy: usize = 0;
            while (dy < 8) : (dy += 1) {
                const sy = minUsize(by + dy, res.y - 1);
                let dx: usize = 0;
                while (dx < 8) : (dx += 1) {
                    const sx = minUsize(bx + dx, res.x - 1);
                    block[dy * 8 + dx] = readSampleAsNonlinearF32(ch_bytes, sample_type, sy * res.x + sx);
                }
            }
            encodeOneDctBlock(allocator, block, QUANT_TABLE_Y, base_tol, dc_out, ac_out) catch |e| return e;
        }
    }
}

fn decodeDctSingle(
    ch_dst: []u8,
    sample_type: SampleType,
    res: Vec2Usize,
    dc_in: []const u16,
    dc_cursor: *usize,
    ac_in: []const u16,
    ac_cursor: *usize,
): void ! ExrError {
    let by: usize = 0;
    while (by < res.y) : (by += 8) {
        let bx: usize = 0;
        while (bx < res.x) : (bx += 8) {
            const block = decodeOneDctBlock(dc_in, dc_cursor, ac_in, ac_cursor) catch |e| return e;
            const max_dy = minUsize(8, res.y - by);
            const max_dx = minUsize(8, res.x - bx);
            let dy: usize = 0;
            while (dy < max_dy) : (dy += 1) {
                let dx: usize = 0;
                while (dx < max_dx) : (dx += 1) {
                    writeNonlinearF32AsSample(ch_dst, sample_type, (by + dy) * res.x + (bx + dx), block[dy * 8 + dx]);
                }
            }
        }
    }
}

fn encodeDctTriplet(
    allocator: std.mem.Allocator,
    planar: []const u8,
    r_buf: DwaChannelBuffer,
    g_buf: DwaChannelBuffer,
    b_buf: DwaChannelBuffer,
    base_tol: f32,
    dc_out: *std.ArrayListUnmanaged(u16),
    ac_out: *std.ArrayListUnmanaged(u16),
): void ! ExrError {
    const res = r_buf.resolution;
    const r_slice = planar[r_buf.start_byte .. r_buf.start_byte + res.area() * r_buf.sample_type.bytesPerSample()];
    const g_slice = planar[g_buf.start_byte .. g_buf.start_byte + res.area() * g_buf.sample_type.bytesPerSample()];
    const b_slice = planar[b_buf.start_byte .. b_buf.start_byte + res.area() * b_buf.sample_type.bytesPerSample()];

    let by: usize = 0;
    while (by < res.y) : (by += 8) {
        let bx: usize = 0;
        while (bx < res.x) : (bx += 8) {
            let rb: [64]f32 = [0.0; 64];
            let gb: [64]f32 = [0.0; 64];
            let bb: [64]f32 = [0.0; 64];

            let dy: usize = 0;
            while (dy < 8) : (dy += 1) {
                const sy = minUsize(by + dy, res.y - 1);
                let dx: usize = 0;
                while (dx < 8) : (dx += 1) {
                    const sx = minUsize(bx + dx, res.x - 1);
                    const p = sy * res.x + sx;
                    rb[dy * 8 + dx] = readSampleAsNonlinearF32(r_slice, r_buf.sample_type, p);
                    gb[dy * 8 + dx] = readSampleAsNonlinearF32(g_slice, g_buf.sample_type, p);
                    bb[dy * 8 + dx] = readSampleAsNonlinearF32(b_slice, b_buf.sample_type, p);
                }
            }

            csc709Forward64(&rb, &gb, &bb);
            encodeOneDctBlock(allocator, rb, QUANT_TABLE_Y, base_tol, dc_out, ac_out) catch |e| return e;
            encodeOneDctBlock(allocator, gb, QUANT_TABLE_CBCR, base_tol, dc_out, ac_out) catch |e| return e;
            encodeOneDctBlock(allocator, bb, QUANT_TABLE_CBCR, base_tol, dc_out, ac_out) catch |e| return e;
        }
    }
}

fn decodeDctTriplet(
    planar: []u8,
    r_buf: DwaChannelBuffer,
    g_buf: DwaChannelBuffer,
    b_buf: DwaChannelBuffer,
    dc_in: []const u16,
    dc_cursor: *usize,
    ac_in: []const u16,
    ac_cursor: *usize,
): void ! ExrError {
    const res = r_buf.resolution;
    let r_dst = planar[r_buf.start_byte .. r_buf.start_byte + res.area() * r_buf.sample_type.bytesPerSample()];
    let g_dst = planar[g_buf.start_byte .. g_buf.start_byte + res.area() * g_buf.sample_type.bytesPerSample()];
    let b_dst = planar[b_buf.start_byte .. b_buf.start_byte + res.area() * b_buf.sample_type.bytesPerSample()];

    let by: usize = 0;
    while (by < res.y) : (by += 8) {
        let bx: usize = 0;
        while (bx < res.x) : (bx += 8) {
            let yb = decodeOneDctBlock(dc_in, dc_cursor, ac_in, ac_cursor) catch |e| return e;
            let cbb = decodeOneDctBlock(dc_in, dc_cursor, ac_in, ac_cursor) catch |e| return e;
            let crb = decodeOneDctBlock(dc_in, dc_cursor, ac_in, ac_cursor) catch |e| return e;

            csc709Inverse64(&yb, &cbb, &crb);

            const max_dy = minUsize(8, res.y - by);
            const max_dx = minUsize(8, res.x - bx);
            let dy: usize = 0;
            while (dy < max_dy) : (dy += 1) {
                let dx: usize = 0;
                while (dx < max_dx) : (dx += 1) {
                    const p = (by + dy) * res.x + (bx + dx);
                    writeNonlinearF32AsSample(r_dst, r_buf.sample_type, p, yb[dy * 8 + dx]);
                    writeNonlinearF32AsSample(g_dst, g_buf.sample_type, p, cbb[dy * 8 + dx]);
                    writeNonlinearF32AsSample(b_dst, b_buf.sample_type, p, crb[dy * 8 + dx]);
                }
            }
        }
    }
}
