// POSIX ustar TAR header encoder/decoder, checksum verification, and safe path extraction guard.
// Ported from npm@12.2.3 (node-tar, lib/utils/tar.js).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    PathStr,
    isAsciiDigit,
} from "./types.cp";

pub const TAR_BLOCK_SIZE: usize = 512;

pub enum TarEntryType {
    regular_file,
    hard_link,
    sym_link,
    directory,
    pax_header,
    other,
}

pub fn tarTypeFlag(t: TarEntryType): u8 {
    return switch (t) {
        .regular_file => '0',
        .hard_link => '1',
        .sym_link => '2',
        .directory => '5',
        .pax_header => 'x',
        .other => '0',
    };
}

pub fn parseTarTypeFlag(flag: u8): TarEntryType {
    return switch (flag) {
        '0', 0 => .regular_file,
        '1' => .hard_link,
        '2' => .sym_link,
        '5' => .directory,
        'x', 'g' => .pax_header,
        else => .other,
    };
}

pub struct TarHeader {
    pub name: PathStr = PathStr{},
    pub mode: u32 = 0o644,
    pub uid: u32 = 0,
    pub gid: u32 = 0,
    pub size: u64 = 0,
    pub mtime: u64 = 0,
    pub entry_type: TarEntryType = .regular_file,
    pub linkname: PathStr = PathStr{},
    pub uname: SmallStr = SmallStr{},
    pub gname: SmallStr = SmallStr{},
    pub checksum: u32 = 0,
    pub valid: bool = false,
}

/// Encodes an unsigned integer into a NUL-terminated octal ASCII field of `buf.len` bytes.
pub fn encodeOctal(val: u64, buf: []u8) {
    if (buf.len == 0) return;
    let i: usize = 0;
    while (i < buf.len) {
        buf[i] = '0';
        i += 1;
    }
    buf[buf.len - 1] = 0;
    let v = val;
    let pos: usize = if (buf.len >= 2) buf.len - 2 else 0;
    while (v > 0) {
        buf[pos] = @as(u8, @intCast(v & 7)) + '0';
        v >>= 3;
        if (pos == 0) break;
        pos -= 1;
    }
}

/// Decodes an ASCII octal field (trimming leading/trailing spaces and NUL bytes).
pub fn decodeOctal(field: []const u8): u64? {
    let i: usize = 0;
    while (i < field.len and (field[i] == ' ' or field[i] == 0)) i += 1;
    let acc: u64 = 0;
    let saw_digit = false;
    while (i < field.len and field[i] != 0 and field[i] != ' ') {
        if (field[i] < '0' or field[i] > '7') return null;
        acc = (acc << 3) | @as(u64, field[i] - '0');
        saw_digit = true;
        i += 1;
    }
    return if (saw_digit) acc else 0;
}

/// Computes the standard POSIX ustar unsigned byte checksum (treating bytes 148..156 as ASCII spaces).
pub fn computeTarChecksum(block: *const [TAR_BLOCK_SIZE]u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < TAR_BLOCK_SIZE) {
        if (i >= 148 and i < 156) {
            sum += ' ';
        } else {
            sum += block.*[i];
        }
        i += 1;
    }
    return sum;
}

/// Builds a valid 512-byte POSIX ustar header block for a tarball entry.
pub fn buildUstarHeader(hdr: TarHeader, out: *[TAR_BLOCK_SIZE]u8): bool {
    @memset(out, 0);
    const name = hdr.name.slice();
    if (name.len == 0 or name.len > 100) return false;
    @memcpy(out[0..name.len], name);

    encodeOctal(hdr.mode, out[100..108]);
    encodeOctal(hdr.uid, out[108..116]);
    encodeOctal(hdr.gid, out[116..124]);
    encodeOctal(hdr.size, out[124..136]);
    encodeOctal(hdr.mtime, out[136..148]);

    // Placeholder spaces for checksum field
    @memset(out[148..156], ' ');
    out[156] = tarTypeFlag(hdr.entry_type);

    const link = hdr.linkname.slice();
    if (link.len > 0 and link.len <= 100) {
        @memcpy(out[157 .. 157 + link.len], link);
    }

    // ustar magic + version "00"
    @memcpy(out[257..263], "ustar\x00");
    @memcpy(out[263..265], "00");

    const uname = hdr.uname.slice();
    if (uname.len > 0 and uname.len <= 32) {
        @memcpy(out[265 .. 265 + uname.len], uname);
    }
    const gname = hdr.gname.slice();
    if (gname.len > 0 and gname.len <= 32) {
        @memcpy(out[297 .. 297 + gname.len], gname);
    }

    const csum = computeTarChecksum(out);
    encodeOctal(csum, out[148..155]);
    out[155] = ' ';
    return true;
}

fn readCString(field: []const u8): []const u8 {
    let len: usize = 0;
    while (len < field.len and field[len] != 0) len += 1;
    return field[0..len];
}

/// Parses and checksum-verifies a 512-byte POSIX ustar header block.
pub fn parseUstarHeader(block: *const [TAR_BLOCK_SIZE]u8): TarHeader {
    let hdr = TarHeader{};
    const stored = decodeOctal(block[148..156]) orelse return hdr;
    const computed = computeTarChecksum(block);
    if (stored != computed) return hdr;

    const name_part = readCString(block[0..100]);
    const prefix_part = readCString(block[345..500]);
    if (prefix_part.len > 0) {
        hdr.name.set(prefix_part);
        hdr.name.appendByte('/');
        hdr.name.append(name_part);
    } else {
        hdr.name.set(name_part);
    }

    hdr.mode = @intCast(decodeOctal(block[100..108]) orelse 0o644);
    hdr.uid = @intCast(decodeOctal(block[108..116]) orelse 0);
    hdr.gid = @intCast(decodeOctal(block[116..124]) orelse 0);
    hdr.size = decodeOctal(block[124..136]) orelse 0;
    hdr.mtime = decodeOctal(block[136..148]) orelse 0;
    hdr.entry_type = parseTarTypeFlag(block[156]);
    hdr.linkname.set(readCString(block[157..257]));
    hdr.uname.set(readCString(block[265..297]));
    hdr.gname.set(readCString(block[297..329]));
    hdr.checksum = computed;
    hdr.valid = !hdr.name.isEmpty();
    return hdr;
}

/// Returns the padded byte count (multiple of 512) occupied by a tar entry's payload.
pub fn tarPaddedSize(raw_size: u64): u64 {
    const rem = raw_size % TAR_BLOCK_SIZE;
    if (rem == 0) return raw_size;
    return raw_size + (TAR_BLOCK_SIZE - rem);
}

/// Validates that a tar entry path is safe to extract (blocks absolute paths, `..` traversal, NUL bytes, and drive letters).
pub fn isSafeTarExtractPath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/' or path[0] == '\\') return false;
    if (path.len >= 2 and path[1] == ':') return false;

    let start: usize = 0;
    while (start <= path.len) {
        let end = start;
        while (end < path.len and path[end] != '/' and path[end] != '\\') {
            if (path[end] == 0) return false;
            end += 1;
        }
        const seg = path[start..end];
        if (std.mem.eql(u8, seg, "..")) return false;
        if (end == path.len) break;
        start = end + 1;
    }
    return true;
}

/// Strips leading `package/` prefix from npm tarball paths (`package/index.js` -> `index.js`).
pub fn stripTarPackagePrefix(path: []const u8): []const u8 {
    if (std.mem.startsWith(u8, path, "package/")) return path[8..];
    if (std.mem.startsWith(u8, path, "./package/")) return path[10..];
    return path;
}
