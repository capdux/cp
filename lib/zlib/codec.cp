// Source: bun/src/zlib/zlib.cp -> cp/lib/zlib/codec.cp (Unified Zlib, Gzip & Raw Deflate Codec)

const std = @import("std");
import * as deflate from "cap:deflate";
import { ZlibFormat, ZlibLevel, ZlibOptions, ZlibError, mapDeflateError } from "./types.cp";
import { decompressDeflatePrefix, compressStoredDeflate } from "./deflateStream.cp";

/// Computes IEEE 802.3 CRC-32 checksum.
pub fn crc32(data: []const u8): u32 {
    return deflate.crc32(data);
}

/// Computes RFC 1950 Adler-32 checksum.
pub fn adler32(data: []const u8): u32 {
    return deflate.adler32(data);
}

fn readU16LE(buf: []const u8, pos: usize): u16 {
    return (buf[pos] as u16) | ((buf[pos + 1] as u16) << 8);
}

fn readU32LE(buf: []const u8, pos: usize): u32 {
    return (buf[pos] as u32) |
        ((buf[pos + 1] as u32) << 8) |
        ((buf[pos + 2] as u32) << 16) |
        ((buf[pos + 3] as u32) << 24);
}

fn readU32BE(buf: []const u8, pos: usize): u32 {
    return ((buf[pos] as u32) << 24) |
        ((buf[pos + 1] as u32) << 16) |
        ((buf[pos + 2] as u32) << 8) |
        (buf[pos + 3] as u32);
}

fn appendU16LE(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u16): void ! ZlibError {
    out.append(alloc, (v & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 8) & 0xff) as u8) catch return ZlibError.OutOfMemory;
}

fn appendU32LE(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): void ! ZlibError {
    out.append(alloc, (v & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 8) & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 16) & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 24) & 0xff) as u8) catch return ZlibError.OutOfMemory;
}

fn appendU32BE(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): void ! ZlibError {
    out.append(alloc, ((v >> 24) & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 16) & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, ((v >> 8) & 0xff) as u8) catch return ZlibError.OutOfMemory;
    out.append(alloc, (v & 0xff) as u8) catch return ZlibError.OutOfMemory;
}

const ZLIB_ULTRA_WINDOW_SIZE: usize = 32768;
const ZLIB_ULTRA_CHUNK_SIZE: usize = 65535;
const ZLIB_ULTRA_HASH_SIZE: usize = 32768;
const ZLIB_ULTRA_MIN_MATCH: usize = 3;
const ZLIB_ULTRA_MAX_MATCH: usize = 258;

const ZLIB_LEN_BASE: [29]u16 = [
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
];

const ZLIB_LEN_EXTRA: [29]u5 = [
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
];

const ZLIB_DIST_BASE: [30]u16 = [
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
];

const ZLIB_DIST_EXTRA: [30]u5 = [
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
];

struct ZlibBitWriter {
    alloc: std.mem.Allocator,
    out: std.ArrayList(u8),
    bit_buf: u64,
    bit_count: u6,

    static fn init(alloc: std.mem.Allocator): ZlibBitWriter {
        return ZlibBitWriter{
            alloc: alloc,
            out: std.ArrayList(u8).empty,
            bit_buf: 0,
            bit_count: 0,
        };
    }

    fn deinit(*_) {
        _.out.deinit(_.alloc);
    }

    fn writeBits(*_, value: u32, count: u5): void ! ZlibError {
        if (count == 0) {
            return;
        }
        const mask: u64 = ((1 as u64) << (count as u6)) - 1;
        _.bit_buf |= ((value as u64) & mask) << _.bit_count;
        _.bit_count += (count as u6);
        while (_.bit_count >= 8) {
            _.out.append(_.alloc, (_.bit_buf & 0xff) as u8) catch return ZlibError.OutOfMemory;
            _.bit_buf >>= 8;
            _.bit_count -= 8;
        }
    }

    fn writeReversedBits(*_, value: u32, count: u5): void ! ZlibError {
        let rev: u32 = 0;
        let v = value;
        let i: u5 = 0;
        while (i < count) : (i += 1) {
            rev = (rev << 1) | (v & 1);
            v >>= 1;
        }
        _.writeBits(rev, count)?;
    }

    fn flushBits(*_): void ! ZlibError {
        if (_.bit_count > 0) {
            _.out.append(_.alloc, (_.bit_buf & 0xff) as u8) catch return ZlibError.OutOfMemory;
            _.bit_buf = 0;
            _.bit_count = 0;
        }
    }
}

fn zlibWriteFixedLit(bw: *ZlibBitWriter, sym: u16): void ! ZlibError {
    if (sym <= 143) {
        bw.writeReversedBits(0x30 + (sym as u32), 8)?;
    } else if (sym <= 255) {
        bw.writeReversedBits(0x190 + ((sym - 144) as u32), 9)?;
    } else if (sym <= 279) {
        bw.writeReversedBits((sym - 256) as u32, 7)?;
    } else {
        bw.writeReversedBits(0xc0 + ((sym - 280) as u32), 8)?;
    }
}

fn zlibWriteFixedMatch(bw: *ZlibBitWriter, match_len: usize, dist: usize): void ! ZlibError {
    let l_idx: usize = 0;
    while (l_idx < 28) : (l_idx += 1) {
        const base = ZLIB_LEN_BASE[l_idx] as usize;
        const max_l = base + ((1 as usize) << ZLIB_LEN_EXTRA[l_idx]) - 1;
        if (match_len <= max_l) {
            break;
        }
    }
    zlibWriteFixedLit(bw, (257 + l_idx) as u16)?;
    const l_extra = ZLIB_LEN_EXTRA[l_idx];
    if (l_extra > 0) {
        bw.writeBits((match_len - (ZLIB_LEN_BASE[l_idx] as usize)) as u32, l_extra)?;
    }

    let d_idx: usize = 0;
    while (d_idx < 29) : (d_idx += 1) {
        const base = ZLIB_DIST_BASE[d_idx] as usize;
        const max_d = base + ((1 as usize) << ZLIB_DIST_EXTRA[d_idx]) - 1;
        if (dist <= max_d) {
            break;
        }
    }
    bw.writeReversedBits(d_idx as u32, 5)?;
    const d_extra = ZLIB_DIST_EXTRA[d_idx];
    if (d_extra > 0) {
        bw.writeBits((dist - (ZLIB_DIST_BASE[d_idx] as usize)) as u32, d_extra)?;
    }
}

fn zlibHash3(data: []const u8, pos: usize): usize {
    const v: u32 = (data[pos] as u32) | ((data[pos + 1] as u32) << 8) | ((data[pos + 2] as u32) << 16);
    return ((v *% 2654435761) >> 17) as usize;
}

struct ZlibLzMatch {
    len: usize,
    dist: usize,
}

fn zlibFindBestMatch(
    chunk: []const u8,
    pos: usize,
    head: []const i32,
    prev: []const i32,
    max_chain: usize,
): ZlibLzMatch {
    if (pos + ZLIB_ULTRA_MIN_MATCH > chunk.len) {
        return ZlibLzMatch{ len: 0, dist: 0 };
    }
    const h = zlibHash3(chunk, pos);
    let cand = head[h];
    let best_len: usize = 0;
    let best_dist: usize = 0;
    let max_l = chunk.len - pos;
    if (max_l > ZLIB_ULTRA_MAX_MATCH) {
        max_l = ZLIB_ULTRA_MAX_MATCH;
    }

    let steps: usize = 0;
    while (cand >= 0 && steps < max_chain) : (steps += 1) {
        const cpos = cand as usize;
        if (cpos >= pos) {
            break;
        }
        const dist = pos - cpos;
        if (dist > ZLIB_ULTRA_WINDOW_SIZE) {
            break;
        }
        if (chunk[cpos] == chunk[pos] &&
            chunk[cpos + 1] == chunk[pos + 1] &&
            chunk[cpos + 2] == chunk[pos + 2])
        {
            if (best_len >= ZLIB_ULTRA_MIN_MATCH &&
                best_len < max_l &&
                chunk[cpos + best_len] != chunk[pos + best_len])
            {
                cand = prev[cpos];
                continue;
            }
            let m_len: usize = 3;
            while (m_len < max_l && chunk[cpos + m_len] == chunk[pos + m_len]) : (m_len += 1) {}
            if (m_len > best_len || (m_len == best_len && dist < best_dist)) {
                best_len = m_len;
                best_dist = dist;
                if (best_len == max_l) {
                    break;
                }
            }
        }
        cand = prev[cpos];
    }

    return ZlibLzMatch{ len: best_len, dist: best_dist };
}

fn compressFixedChunkDeep(
    alloc: std.mem.Allocator,
    chunk: []const u8,
    is_final: bool,
    head: []i32,
    prev: []i32,
    max_chain: usize,
    lazy_steps: usize,
): ([]u8) ! ZlibError {
    let bw = ZlibBitWriter.init(alloc);
    errdefer bw.deinit();

    bw.writeBits(if (is_final) 1 else 0, 1)?;
    bw.writeBits(1, 2)?; // BTYPE=01 (Fixed Huffman)

    @memset(head, -1);

    let pos: usize = 0;
    while (pos < chunk.len) {
        const best = zlibFindBestMatch(chunk, pos, head, prev, max_chain);

        if (pos + ZLIB_ULTRA_MIN_MATCH <= chunk.len) {
            const h = zlibHash3(chunk, pos);
            prev[pos] = head[h];
            head[h] = pos as i32;
        }

        // Lazy matching for high-compression static asset levels (level 9..12)
        if (best.len >= ZLIB_ULTRA_MIN_MATCH && lazy_steps >= 1 && pos + 1 + ZLIB_ULTRA_MIN_MATCH <= chunk.len) {
            const next1 = zlibFindBestMatch(chunk, pos + 1, head, prev, max_chain);
            if (next1.len > best.len + 1 || (next1.len == best.len + 1 && next1.dist < best.dist)) {
                zlibWriteFixedLit(&bw, chunk[pos] as u16)?;
                pos += 1;
                continue;
            }
            if (lazy_steps >= 2 && pos + 2 + ZLIB_ULTRA_MIN_MATCH <= chunk.len) {
                const next2 = zlibFindBestMatch(chunk, pos + 2, head, prev, max_chain);
                if (next2.len >= best.len + 3) {
                    zlibWriteFixedLit(&bw, chunk[pos] as u16)?;
                    pos += 1;
                    continue;
                }
            }
        }

        if (best.len >= ZLIB_ULTRA_MIN_MATCH) {
            zlibWriteFixedMatch(&bw, best.len, best.dist)?;
            let skip: usize = 1;
            while (skip < best.len) : (skip += 1) {
                const p = pos + skip;
                if (p + ZLIB_ULTRA_MIN_MATCH <= chunk.len) {
                    const h2 = zlibHash3(chunk, p);
                    prev[p] = head[h2];
                    head[h2] = p as i32;
                }
            }
            pos += best.len;
        } else {
            zlibWriteFixedLit(&bw, chunk[pos] as u16)?;
            pos += 1;
        }
    }

    zlibWriteFixedLit(&bw, 256)?; // EOB
    bw.flushBits()?;
    return bw.out.toOwnedSlice(alloc) catch return ZlibError.OutOfMemory;
}

fn compressDeflateDeep(
    allocator: std.mem.Allocator,
    input: []const u8,
    max_chain: usize,
    lazy_steps: usize,
): ([]u8) ! ZlibError {
    if (input.len == 0) {
        let out = allocator.alloc(u8, 2) catch return ZlibError.OutOfMemory;
        out[0] = 0x03;
        out[1] = 0x00;
        return out;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const head = allocator.alloc(i32, ZLIB_ULTRA_HASH_SIZE) catch return ZlibError.OutOfMemory;
    defer allocator.free(head);
    const prev_len = if (input.len < ZLIB_ULTRA_CHUNK_SIZE) input.len else ZLIB_ULTRA_CHUNK_SIZE;
    const prev = allocator.alloc(i32, prev_len) catch return ZlibError.OutOfMemory;
    defer allocator.free(prev);

    let offset: usize = 0;
    while (offset < input.len) {
        let end = offset + ZLIB_ULTRA_CHUNK_SIZE;
        if (end > input.len) {
            end = input.len;
        }
        const chunk = input[offset..end];
        const is_final = (end == input.len);

        const fixed_buf = compressFixedChunkDeep(
            allocator,
            chunk,
            is_final,
            head,
            prev[0..chunk.len],
            max_chain,
            lazy_steps,
        )?;
        defer allocator.free(fixed_buf);

        if (fixed_buf.len <= 5 + chunk.len) {
            out.appendSlice(allocator, fixed_buf) catch return ZlibError.OutOfMemory;
        } else {
            const hdr_byte: u8 = if (is_final) 0x01 else 0x00;
            out.append(allocator, hdr_byte) catch return ZlibError.OutOfMemory;
            const len16 = chunk.len as u16;
            const nlen16 = len16 ^ 0xffff;
            appendU16LE(allocator, &out, len16)?;
            appendU16LE(allocator, &out, nlen16)?;
            out.appendSlice(allocator, chunk) catch return ZlibError.OutOfMemory;
        }
        offset = end;
    }

    return out.toOwnedSlice(allocator) catch return ZlibError.OutOfMemory;
}

fn compressRawPayload(allocator: std.mem.Allocator, input: []const u8, level: ZlibLevel): ([]u8) ! ZlibError {
    if (level == ZlibLevel.None) {
        return compressStoredDeflate(allocator, input);
    }
    if (level == ZlibLevel.Ultra) {
        return compressDeflateDeep(allocator, input, 512, 2);
    }
    if (level == ZlibLevel.Best) {
        return compressDeflateDeep(allocator, input, 128, 1);
    }
    return deflate.compressDeflate(allocator, input) catch |e| return mapDeflateError(e);
}

/// Detects container format (`Gzip` vs `Zlib` vs `RawDeflate`) from magic bytes.
pub fn detectFormat(data: []const u8): ZlibFormat ! ZlibError {
    if (data.len >= 2 && data[0] == 0x1f && data[1] == 0x8b) {
        return ZlibFormat.Gzip;
    }
    if (data.len >= 2 && (data[0] & 0x0f) == 0x08 && (data[0] >> 4) <= 7) {
        const cmf_flg: u16 = ((data[0] as u16) << 8) | (data[1] as u16);
        if ((cmf_flg % 31) == 0) {
            return ZlibFormat.Zlib;
        }
    }
    if (data.len == 0) {
        return ZlibError.UnexpectedEof;
    }
    return ZlibFormat.RawDeflate;
}

/// Compresses `input` into raw RFC 1951 DEFLATE stream.
pub fn compressRawDeflate(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return compressRawPayload(allocator, input, options.level);
}

/// Decompresses a raw RFC 1951 DEFLATE stream with `options.max_output_bytes` guard.
pub fn decompressRawDeflate(allocator: std.mem.Allocator, compressed: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return deflate.decompressDeflateWithMaxSize(allocator, compressed, options.max_output_bytes) catch |e| return mapDeflateError(e);
}

/// Compresses `input` into an RFC 1950 ZLIB container.
pub fn compressZlib(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    const raw = compressRawPayload(allocator, input, options.level) ?;
    defer allocator.free(raw);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    const cmf: u8 = 0x78;
    const flevel: u8 = switch (options.level) {
        ZlibLevel.None => 0,
        ZlibLevel.Fast => 1,
        ZlibLevel.Default => 2,
        ZlibLevel.Best => 3,
        ZlibLevel.Ultra => 3,
    };
    const base_hdr: u16 = ((cmf as u16) << 8) | ((flevel as u16) << 6);
    const fcheck: u8 = ((31 - (base_hdr % 31)) % 31) as u8;
    const flg: u8 = (flevel << 6) | fcheck;

    out.append(allocator, cmf) catch return ZlibError.OutOfMemory;
    out.append(allocator, flg) catch return ZlibError.OutOfMemory;
    out.appendSlice(allocator, raw) catch return ZlibError.OutOfMemory;
    appendU32BE(allocator, &out, adler32(input)) ?;

    return out.toOwnedSlice(allocator) catch return ZlibError.OutOfMemory;
}

/// Decompresses an RFC 1950 ZLIB container with header, Adler-32, and `max_output_bytes` validation.
pub fn decompressZlib(allocator: std.mem.Allocator, zlib_bytes: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    if (zlib_bytes.len < 6) {
        return ZlibError.UnexpectedEof;
    }
    const cmf = zlib_bytes[0];
    const flg = zlib_bytes[1];
    if ((cmf & 0x0f) != 8 || (cmf >> 4) > 7) {
        return ZlibError.InvalidHeader;
    }
    const check_val: u16 = ((cmf as u16) << 8) | (flg as u16);
    if ((check_val % 31) != 0) {
        return ZlibError.InvalidHeader;
    }
    // Preset dictionary (FDICT) is not supported.
    if ((flg & 0x20) != 0) {
        return ZlibError.InvalidHeader;
    }

    const payload = zlib_bytes[2 .. zlib_bytes.len - 4];
    const out = deflate.decompressDeflateWithMaxSize(allocator, payload, options.max_output_bytes) catch |e| return mapDeflateError(e);

    const expected_adler = readU32BE(zlib_bytes, zlib_bytes.len - 4);
    const actual_adler = adler32(out);
    if (actual_adler != expected_adler) {
        allocator.free(out);
        return ZlibError.ChecksumMismatch;
    }

    return out;
}

/// Compresses `input` into an RFC 1952 GZIP container with optional `FNAME`, `FCOMMENT`, and `FHCRC`.
pub fn compressGzip(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    const raw = compressRawPayload(allocator, input, options.level) ?;
    defer allocator.free(raw);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let flg: u8 = 0;
    if (options.gzip_filename != null) {
        flg |= 0x08;
    }
    if (options.gzip_comment != null) {
        flg |= 0x10;
    }
    if (options.gzip_fhcrc) {
        flg |= 0x02;
    }

    const xfl: u8 = switch (options.level) {
        ZlibLevel.Best => 2,
        ZlibLevel.Ultra => 2,
        ZlibLevel.Fast => 4,
        else => 0,
    };

    out.append(allocator, 0x1f) catch return ZlibError.OutOfMemory;
    out.append(allocator, 0x8b) catch return ZlibError.OutOfMemory;
    out.append(allocator, 0x08) catch return ZlibError.OutOfMemory;
    out.append(allocator, flg) catch return ZlibError.OutOfMemory;
    appendU32LE(allocator, &out, options.gzip_mtime) ?;
    out.append(allocator, xfl) catch return ZlibError.OutOfMemory;
    out.append(allocator, options.gzip_os) catch return ZlibError.OutOfMemory;

    if (fname := options.gzip_filename) {
        out.appendSlice(allocator, fname) catch return ZlibError.OutOfMemory;
        out.append(allocator, 0) catch return ZlibError.OutOfMemory;
    }
    if (comment := options.gzip_comment) {
        out.appendSlice(allocator, comment) catch return ZlibError.OutOfMemory;
        out.append(allocator, 0) catch return ZlibError.OutOfMemory;
    }
    if (options.gzip_fhcrc) {
        const hcrc = (crc32(out.items) & 0xffff) as u16;
        appendU16LE(allocator, &out, hcrc) ?;
    }

    out.appendSlice(allocator, raw) catch return ZlibError.OutOfMemory;
    appendU32LE(allocator, &out, crc32(input)) ?;
    appendU32LE(allocator, &out, (input.len & 0xffffffff) as u32) ?;

    return out.toOwnedSlice(allocator) catch return ZlibError.OutOfMemory;
}

/// Decompresses an RFC 1952 GZIP stream (including multi-member concatenated streams),
/// validating `FEXTRA`, `FNAME`, `FCOMMENT`, `FHCRC`, `CRC32`, `ISIZE`, and `max_output_bytes`.
pub fn decompressGzip(allocator: std.mem.Allocator, gz_bytes: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    if (gz_bytes.len < 10) {
        return ZlibError.UnexpectedEof;
    }

    let total_out = std.ArrayList(u8).empty;
    errdefer total_out.deinit(allocator);

    let offset: usize = 0;
    while (offset < gz_bytes.len) {
        if (offset + 10 > gz_bytes.len) {
            return ZlibError.UnexpectedEof;
        }
        if (gz_bytes[offset] != 0x1f || gz_bytes[offset + 1] != 0x8b || gz_bytes[offset + 2] != 0x08) {
            return ZlibError.InvalidHeader;
        }
        const flg = gz_bytes[offset + 3];
        if ((flg & 0xe0) != 0) {
            return ZlibError.InvalidHeader;
        }

        let pos: usize = offset + 10;

        // FEXTRA (bit 2)
        if ((flg & 0x04) != 0) {
            if (pos + 2 > gz_bytes.len) {
                return ZlibError.UnexpectedEof;
            }
            const xlen = readU16LE(gz_bytes, pos) as usize;
            pos += 2;
            if (pos + xlen > gz_bytes.len) {
                return ZlibError.UnexpectedEof;
            }
            pos += xlen;
        }

        // FNAME (bit 3)
        if ((flg & 0x08) != 0) {
            while (pos < gz_bytes.len && gz_bytes[pos] != 0) {
                pos += 1;
            }
            if (pos >= gz_bytes.len) {
                return ZlibError.UnexpectedEof;
            }
            pos += 1;
        }

        // FCOMMENT (bit 4)
        if ((flg & 0x10) != 0) {
            while (pos < gz_bytes.len && gz_bytes[pos] != 0) {
                pos += 1;
            }
            if (pos >= gz_bytes.len) {
                return ZlibError.UnexpectedEof;
            }
            pos += 1;
        }

        // FHCRC (bit 1)
        if ((flg & 0x02) != 0) {
            if (pos + 2 > gz_bytes.len) {
                return ZlibError.UnexpectedEof;
            }
            const expected_hcrc = readU16LE(gz_bytes, pos);
            const actual_hcrc = (crc32(gz_bytes[offset..pos]) & 0xffff) as u16;
            if (actual_hcrc != expected_hcrc) {
                return ZlibError.ChecksumMismatch;
            }
            pos += 2;
        }

        if (pos + 8 > gz_bytes.len) {
            return ZlibError.UnexpectedEof;
        }

        const remaining_budget = if (options.max_output_bytes > total_out.items.len)
            options.max_output_bytes - total_out.items.len
        else
            0;

        const member_res = decompressDeflatePrefix(allocator, gz_bytes[pos..], remaining_budget) ?;
        defer allocator.free(member_res.data);

        const trailer_pos = pos + member_res.bytes_consumed;
        if (trailer_pos + 8 > gz_bytes.len) {
            return ZlibError.UnexpectedEof;
        }

        const expected_crc = readU32LE(gz_bytes, trailer_pos);
        const expected_isize = readU32LE(gz_bytes, trailer_pos + 4);
        const actual_crc = crc32(member_res.data);
        const actual_isize = (member_res.data.len & 0xffffffff) as u32;

        if (actual_crc != expected_crc || actual_isize != expected_isize) {
            return ZlibError.ChecksumMismatch;
        }

        total_out.appendSlice(allocator, member_res.data) catch return ZlibError.OutOfMemory;
        offset = trailer_pos + 8;
    }

    return total_out.toOwnedSlice(allocator) catch return ZlibError.OutOfMemory;
}

/// Unified compression entry point supporting `RawDeflate`, `Zlib`, and `Gzip`.
pub fn compress(
    allocator: std.mem.Allocator,
    input: []const u8,
    format: ZlibFormat,
    options: ZlibOptions,
): ([]u8) ! ZlibError {
    return switch (format) {
        ZlibFormat.RawDeflate => compressRawDeflate(allocator, input, options),
        ZlibFormat.Zlib => compressZlib(allocator, input, options),
        ZlibFormat.Gzip => compressGzip(allocator, input, options),
        ZlibFormat.AutoDetect => compressZlib(allocator, input, options),
    };
}

/// Unified decompression entry point supporting `RawDeflate`, `Zlib`, `Gzip`, and `AutoDetect`.
pub fn decompress(
    allocator: std.mem.Allocator,
    input: []const u8,
    format: ZlibFormat,
    options: ZlibOptions,
): ([]u8) ! ZlibError {
    const resolved = switch (format) {
        ZlibFormat.AutoDetect => detectFormat(input) ?,
        else => format,
    };
    return switch (resolved) {
        ZlibFormat.RawDeflate => decompressRawDeflate(allocator, input, options),
        ZlibFormat.Zlib => decompressZlib(allocator, input, options),
        ZlibFormat.Gzip => decompressGzip(allocator, input, options),
        ZlibFormat.AutoDetect => ZlibError.InvalidFormat,
    };
}

/// Convenience sync wrapper: compress into GZIP (RFC 1952).
pub fn gzipSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return compressGzip(allocator, input, options);
}

/// Compresses `input` into an RFC 1952 GZIP container at an explicit numeric `level` in `0..12`.
/// - `level == 0`: uncompressed DEFLATE stored blocks (`XFL = 0`)
/// - `level == 1..3`: fast compression (`XFL = 4`)
/// - `level == 4..8`: default compression (`XFL = 0`)
/// - `level == 9..11`: best compression (`XFL = 2`, deep LZ77 + 1-step lazy match)
/// - `level == 12`: libdeflate-style ultra static asset compression (`XFL = 2`, 512-step hash chain + 2-step lazy match)
/// Returns `ZlibError.InvalidLevel` if `level > 12`.
pub fn gzipCompressLevel(allocator: std.mem.Allocator, input: []const u8, level: u8): ([]u8) ! ZlibError {
    if (level > 12) {
        return ZlibError.InvalidLevel;
    }
    const preset: ZlibLevel = if (level == 0)
        ZlibLevel.None
    else if (level <= 3)
        ZlibLevel.Fast
    else if (level <= 8)
        ZlibLevel.Default
    else if (level <= 11)
        ZlibLevel.Best
    else
        ZlibLevel.Ultra;
    return compressGzip(allocator, input, ZlibOptions{ .level = preset });
}

/// Convenience sync wrapper: decompress GZIP (RFC 1952).
pub fn gunzipSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return decompressGzip(allocator, input, options);
}

/// Convenience sync wrapper: compress into ZLIB (RFC 1950).
pub fn deflateSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return compressZlib(allocator, input, options);
}

/// Convenience sync wrapper: decompress ZLIB (RFC 1950).
pub fn inflateSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return decompressZlib(allocator, input, options);
}

/// Convenience sync wrapper: compress into Raw DEFLATE (RFC 1951).
pub fn deflateRawSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return compressRawDeflate(allocator, input, options);
}

/// Convenience sync wrapper: decompress Raw DEFLATE (RFC 1951).
pub fn inflateRawSync(allocator: std.mem.Allocator, input: []const u8, options: ZlibOptions): ([]u8) ! ZlibError {
    return decompressRawDeflate(allocator, input, options);
}
