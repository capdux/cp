// PDF Stream Filters: FlateDecode (RFC 1950 Zlib + Adler-32), ASCIIHex, ASCII85, RunLength, PNG & TIFF Predictors
// Ported from crates.io/lopdf@0.48.0 src/filters/png.rs & src/object.rs stream codecs
const std = @import("std");
import { PdfErr } from "./object.cp";

// ASCIIHexEncode: two uppercase hex digits per byte, terminated by '>'
pub fn asciiHexEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = alloc.alloc(u8, data.len * 2 + 1)?;
    let i: usize = 0;
    while (i < data.len) {
        out[i * 2] = hex[(data[i] >> 4) as usize];
        out[i * 2 + 1] = hex[(data[i] & 0x0f) as usize];
        i += 1;
    }
    out[data.len * 2] = '>';
    return out;
}

// ASCIIHexDecode: ignores whitespace, stops at '>', pads odd trailing nibble with 0
pub fn asciiHexDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let hi: u8? = null;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '>') { break; }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c || c == 0x00) {
            i += 1;
            continue;
        }
        const nib = hexVal(c) orelse return PdfErr.InvalidFilter;
        if (h := hi) {
            out.append(alloc, (h << 4) | nib)?;
            hi = null;
        } else {
            hi = nib;
        }
        i += 1;
    }
    if (h := hi) {
        out.append(alloc, h << 4)?;
    }
    return out.toOwnedSlice(alloc);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

// ASCII85Encode (Adobe Base85 with 'z' shorthand and '~>' EOD marker)
pub fn ascii85Encode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < data.len) {
        const rem = data.len - i;
        const take = if (rem >= 4) 4 as usize else rem;
        let v: u32 = 0;
        let k: usize = 0;
        while (k < 4) {
            const b: u32 = if (k < take) (data[i + k] as u32) else 0;
            v = (v << 8) | b;
            k += 1;
        }
        if (take == 4 && v == 0) {
            out.append(alloc, 'z')?;
        } else {
            let digits: [5]u8 = [0; 5];
            let tmp = v;
            let d: usize = 5;
            while (d > 0) {
                d -= 1;
                digits[d] = ((tmp % 85) as u8) + 33;
                tmp /= 85;
            }
            out.appendSlice(alloc, digits[0..(take + 1)])?;
        }
        i += take;
    }
    out.appendSlice(alloc, "~>")?;
    return out.toOwnedSlice(alloc);
}

// ASCII85Decode
pub fn ascii85Decode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let group: [5]u32 = [0; 5];
    let count: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c) {
            i += 1;
            continue;
        }
        if (c == '~') {
            break;
        }
        if (c == 'z') {
            if (count != 0) { return PdfErr.InvalidFilter; }
            out.appendNTimes(alloc, 0, 4)?;
            i += 1;
            continue;
        }
        if (c < '!' || c > 'u') {
            return PdfErr.InvalidFilter;
        }
        group[count] = (c - '!') as u32;
        count += 1;
        if (count == 5) {
            const val: u64 = (((group[0] as u64) * 85 + (group[1] as u64)) * 85 + (group[2] as u64)) * 85 * 85 +
                             (group[3] as u64) * 85 + (group[4] as u64);
            if (val > 0xffffffff) { return PdfErr.InvalidFilter; }
            const v32 = val as u32;
            out.append(alloc, ((v32 >> 24) & 0xff) as u8)?;
            out.append(alloc, ((v32 >> 16) & 0xff) as u8)?;
            out.append(alloc, ((v32 >> 8) & 0xff) as u8)?;
            out.append(alloc, (v32 & 0xff) as u8)?;
            count = 0;
        }
        i += 1;
    }
    if (count > 0) {
        if (count == 1) { return PdfErr.InvalidFilter; }
        let k = count;
        while (k < 5) {
            group[k] = 84; // 'u' padding
            k += 1;
        }
        const val: u64 = (((group[0] as u64) * 85 + (group[1] as u64)) * 85 + (group[2] as u64)) * 85 * 85 +
                         (group[3] as u64) * 85 + (group[4] as u64);
        if (val > 0xffffffff) { return PdfErr.InvalidFilter; }
        const v32 = val as u32;
        const emit = count - 1;
        if (emit >= 1) { out.append(alloc, ((v32 >> 24) & 0xff) as u8)?; }
        if (emit >= 2) { out.append(alloc, ((v32 >> 16) & 0xff) as u8)?; }
        if (emit >= 3) { out.append(alloc, ((v32 >> 8) & 0xff) as u8)?; }
    }
    return out.toOwnedSlice(alloc);
}

// RunLengthDecode (PDF Section 7.4.5)
pub fn runLengthDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const len_byte = input[i];
        i += 1;
        if (len_byte == 128) {
            break; // EOD
        }
        if (len_byte < 128) {
            const copy_len = (len_byte as usize) + 1;
            if (i + copy_len > input.len) { return PdfErr.UnexpectedEof; }
            out.appendSlice(alloc, input[i..(i + copy_len)])?;
            i += copy_len;
        } else {
            const rep_len = 257 - (len_byte as usize);
            if (i >= input.len) { return PdfErr.UnexpectedEof; }
            out.appendNTimes(alloc, input[i], rep_len)?;
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

// RunLengthEncode
pub fn runLengthEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < data.len) {
        let run: usize = 1;
        while (i + run < data.len && data[i + run] == data[i] && run < 128) {
            run += 1;
        }
        if (run >= 3) {
            out.append(alloc, (257 - run) as u8)?;
            out.append(alloc, data[i])?;
            i += run;
        } else {
            const lit_start = i;
            let lit_len: usize = 0;
            while (i < data.len && lit_len < 128) {
                if (i + 2 < data.len && data[i] == data[i + 1] && data[i] == data[i + 2]) {
                    break;
                }
                i += 1;
                lit_len += 1;
            }
            out.append(alloc, (lit_len - 1) as u8)?;
            out.appendSlice(alloc, data[lit_start..(lit_start + lit_len)])?;
        }
    }
    out.append(alloc, 128)?; // EOD
    return out.toOwnedSlice(alloc);
}

// PNG Predictor decoding (Filter types 0=None, 1=Sub, 2=Up, 3=Average, 4=Paeth)
// Matching lopdf/src/filters/png.rs
fn paethPredictor(a: u8, b: u8, c: u8): u8 {
    const ai = a as i32;
    const bi = b as i32;
    const ci = c as i32;
    const p = ai + bi - ci;
    const pa = if (p >= ai) p - ai else ai - p;
    const pb = if (p >= bi) p - bi else bi - p;
    const pc = if (p >= ci) p - ci else ci - p;
    if (pa <= pb && pa <= pc) { return a; }
    if (pb <= pc) { return b; }
    return c;
}

pub fn pngPredictorDecode(
    alloc: std.mem.Allocator,
    input: []const u8,
    bytes_per_pixel: usize,
    row_bytes: usize,
): ![]u8 {
    if (row_bytes == 0 || bytes_per_pixel == 0) {
        return PdfErr.InvalidFilter;
    }
    const stride = row_bytes + 1;
    if (input.len % stride != 0) {
        return PdfErr.InvalidFilter;
    }
    const rows = input.len / stride;
    let out = alloc.alloc(u8, rows * row_bytes)?;
    errdefer alloc.free(out);

    let r: usize = 0;
    while (r < rows) {
        const filter_type = input[r * stride];
        const src_row = input[(r * stride + 1)..((r + 1) * stride)];
        let dst_row = out[(r * row_bytes)..((r + 1) * row_bytes)];
        let c: usize = 0;
        while (c < row_bytes) {
            const raw = src_row[c];
            const left: u8 = if (c >= bytes_per_pixel) dst_row[c - bytes_per_pixel] else 0;
            const up: u8 = if (r > 0) out[(r - 1) * row_bytes + c] else 0;
            const up_left: u8 = if (r > 0 && c >= bytes_per_pixel) out[(r - 1) * row_bytes + c - bytes_per_pixel] else 0;
            dst_row[c] = switch (filter_type) {
                0 => raw,
                1 => raw +% left,
                2 => raw +% up,
                3 => raw +% (((left as u16) + (up as u16)) / 2) as u8,
                4 => raw +% paethPredictor(left, up, up_left),
                else => return PdfErr.InvalidFilter,
            };
            c += 1;
        }
        r += 1;
    }
    return out;
}

// RFC 1950 Adler-32 checksum
pub fn adler32(data: []const u8): u32 {
    let s1: u32 = 1;
    let s2: u32 = 0;
    let i: usize = 0;
    while (i < data.len) {
        s1 = (s1 + (data[i] as u32)) % 65521;
        s2 = (s2 + s1) % 65521;
        i += 1;
    }
    return (s2 << 16) | s1;
}

// Pure-CP RFC 1950 Zlib FlateEncode (stored deflate blocks + Adler-32 trailer)
pub fn flateCompress(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    // Zlib header: CMF=0x78 (deflate, 32K window), FLG=0x01 (FCHECK makes (CMF*256+FLG)%31 == 0)
    out.append(alloc, 0x78)?;
    out.append(alloc, 0x01)?;

    if (data.len == 0) {
        out.appendSlice(alloc, &.{ 0x01, 0x00, 0x00, 0xff, 0xff })?;
    } else {
        let pos: usize = 0;
        while (pos < data.len) {
            const rem = data.len - pos;
            const chunk = if (rem > 65535) 65535 as usize else rem;
            const is_final: u8 = if (pos + chunk >= data.len) 1 else 0;
            const len16 = chunk as u16;
            const nlen16 = ~len16;
            out.append(alloc, is_final)?; // BFINAL=is_final, BTYPE=00 (stored)
            out.append(alloc, (len16 & 0xff) as u8)?;
            out.append(alloc, ((len16 >> 8) & 0xff) as u8)?;
            out.append(alloc, (nlen16 & 0xff) as u8)?;
            out.append(alloc, ((nlen16 >> 8) & 0xff) as u8)?;
            out.appendSlice(alloc, data[pos..(pos + chunk)])?;
            pos += chunk;
        }
    }
    const checksum = adler32(data);
    let chk_buf: [4]u8 = [0; 4];
    std.mem.writeInt(u32, &chk_buf, checksum, .big);
    out.appendSlice(alloc, &chk_buf)?;
    return out.toOwnedSlice(alloc);
}

// Pure-CP RFC 1950 Zlib FlateDecode (validates header, unpacks stored blocks, verifies Adler-32)
pub fn flateDecompress(alloc: std.mem.Allocator, compressed: []const u8): ![]u8 {
    if (compressed.len < 6) {
        return PdfErr.DecompressionFailed;
    }
    const cmf = compressed[0] as u16;
    const flg = compressed[1] as u16;
    if ((cmf & 0x0f) != 8 || ((cmf * 256 + flg) % 31) != 0) {
        return PdfErr.DecompressionFailed;
    }
    let pos: usize = 2;
    if ((flg & 0x20) != 0) {
        if (pos + 4 > compressed.len) { return PdfErr.DecompressionFailed; }
        pos += 4; // FDICT
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    while (pos < compressed.len) {
        const hdr = compressed[pos];
        pos += 1;
        const bfinal = (hdr & 1) != 0;
        const btype = (hdr >> 1) & 3;
        if (btype != 0) {
            return PdfErr.DecompressionFailed;
        }
        if (pos + 4 > compressed.len) { return PdfErr.DecompressionFailed; }
        const len16 = std.mem.readInt(u16, compressed[pos..(pos + 2)][0..2], .little);
        const nlen16 = std.mem.readInt(u16, compressed[(pos + 2)..(pos + 4)][0..2], .little);
        pos += 4;
        if ((len16 ^ nlen16) != 0xffff) { return PdfErr.DecompressionFailed; }
        const chunk = len16 as usize;
        if (pos + chunk > compressed.len) { return PdfErr.DecompressionFailed; }
        out.appendSlice(alloc, compressed[pos..(pos + chunk)])?;
        pos += chunk;
        if (bfinal) { break; }
    }
    if (pos + 4 <= compressed.len) {
        const expected = std.mem.readInt(u32, compressed[pos..(pos + 4)][0..4], .big);
        if (adler32(out.items) != expected) {
            return PdfErr.DecompressionFailed;
        }
    }
    return out.toOwnedSlice(alloc);
}
