const std = @import("std");
import { readU16LE, readU32LE, readU64LE, indexOfBytes } from "cap:bin";
import { isSafeZipEntryPath, sanitizeZipEntryPath } from "cap:pack";

pub const ZIP_LOCAL_FILE_SIG: u32 = 0x04034B50;
pub const ZIP_DATA_DESC_SIG: u32 = 0x08074B50;
pub const ZIP_CENTRAL_DIR_SIG: u32 = 0x02014B50;
pub const ZIP_EOCD_SIG: u32 = 0x06054B50;
pub const ZIP_ZIP64_EOCD_SIG: u32 = 0x06064B50;
pub const ZIP_ZIP64_LOC_SIG: u32 = 0x07064B50;
pub const CRX_MAGIC_SIG: u32 = 0x34327243;

pub const FLAG_ENCRYPTED: u16 = 0x0001;
pub const FLAG_DATA_DESCRIPTOR: u16 = 0x0008;
pub const FLAG_UTF8: u16 = 0x0800;

pub const METHOD_STORE: u16 = 0;
pub const METHOD_DEFLATE: u16 = 8;

pub struct DosDateTime {
    pub year: u16,
    pub month: u8,
    pub day: u8,
    pub hours: u8,
    pub minutes: u8,
    pub seconds: u8,
}

pub fn parseDateTime(date: u16, time: u16): DosDateTime {
    const day: u8 = @intCast(date & 0x1F);
    const month: u8 = @intCast((date >> 5) & 0x0F);
    const year: u16 = @intCast(((date >> 9) & 0x7F) + 1980);
    const seconds: u8 = if (time != 0) @intCast((time & 0x1F) * 2) else 0;
    const minutes: u8 = if (time != 0) @intCast((time >> 5) & 0x3F) else 0;
    const hours: u8 = if (time != 0) @intCast((time >> 11) & 0x1F) else 0;
    return DosDateTime{
        year: year,
        month: month,
        day: day,
        hours: hours,
        minutes: minutes,
        seconds: seconds,
    };
}

pub fn encodeDateTime(dt: DosDateTime): struct { date: u16, time: u16 } {
    const y: u16 = if (dt.year >= 1980) dt.year - 1980 else 0;
    const date: u16 = ((y & 0x7F) << 9) | ((@as(u16, dt.month) & 0x0F) << 5) | (@as(u16, dt.day) & 0x1F);
    const time: u16 = ((@as(u16, dt.hours) & 0x1F) << 11) | ((@as(u16, dt.minutes) & 0x3F) << 5) | ((@as(u16, dt.seconds / 2)) & 0x1F);
    return .{ date: date, time: time };
}

pub struct Zip64Extra {
    pub found: bool = false,
    pub uncompressed_size: u64? = null,
    pub compressed_size: u64? = null,
    pub offset_to_local_file_header: u64? = null,
    pub disk_number: u32? = null,
    pub unicode_path: ([]const u8)? = null,
    pub mtime_unix: u32? = null,
}

pub struct EntrySizeVars {
    pub uncompressed_size: u64,
    pub compressed_size: u64,
    pub offset_to_local_file_header: u64,
}

pub fn parseExtraField(extra_field: []const u8, vars: *EntrySizeVars): Zip64Extra {
    let out = Zip64Extra{};
    let pos: usize = 0;
    while (pos + 4 <= extra_field.len) {
        const sig = readU16LE(extra_field, pos) ?? break;
        const part_size: usize = @intCast(readU16LE(extra_field, pos + 2) ?? break);
        const body_start = pos + 4;
        if (body_start + part_size > extra_field.len) break;
        const body = extra_field[body_start .. body_start + part_size];

        if (sig == 0x0001 && !out.found) {
            out.found = true;
            let off: usize = 0;
            if (vars.uncompressed_size == 0xFFFFFFFF && off + 8 <= body.len) {
                if (v := readU64LE(body, off)) {
                    out.uncompressed_size = v;
                    vars.uncompressed_size = v;
                    off += 8;
                }
            }
            if (vars.compressed_size == 0xFFFFFFFF && off + 8 <= body.len) {
                if (v := readU64LE(body, off)) {
                    out.compressed_size = v;
                    vars.compressed_size = v;
                    off += 8;
                }
            }
            if (vars.offset_to_local_file_header == 0xFFFFFFFF && off + 8 <= body.len) {
                if (v := readU64LE(body, off)) {
                    out.offset_to_local_file_header = v;
                    vars.offset_to_local_file_header = v;
                    off += 8;
                }
            }
            if (off + 4 <= body.len) {
                out.disk_number = readU32LE(body, off);
            }
        } else if (sig == 0x7075 && body.len > 5) {
            // Info-ZIP Unicode Path Extra Field (version:1 + crc32:4 + utf8_name)
            if (body[0] == 1) out.unicode_path = body[5..];
        } else if (sig == 0x5455 && body.len >= 5) {
            // Extended Timestamp Extra Field (flags:1 + mtime:4)
            if ((body[0] & 1) != 0) out.mtime_unix = readU32LE(body, 1);
        }
        pos = body_start + part_size;
    }
    return out;
}

pub struct PullStream {
    pub data: []const u8,
    pub offset: usize = 0,
    pub last_match: usize = 0,

    pub static fn init(data: []const u8): PullStream {
        return PullStream{ data: data, offset: 0, last_match: 0 };
    }

    pub fn remaining(): usize {
        if (_.offset >= _.data.len) return 0;
        return _.data.len - _.offset;
    }

    pub fn isEof(): bool {
        return _.offset >= _.data.len;
    }

    pub fn peek(n: usize): ([]const u8)? {
        if (_.offset + n > _.data.len) return null;
        return _.data[_.offset .. _.offset + n];
    }

    pub fn pull(*_, n: usize): ([]const u8)? {
        if (_.offset + n > _.data.len) return null;
        const slice = _.data[_.offset .. _.offset + n];
        _.offset += n;
        return slice;
    }

    pub fn pullUntil(*_, pattern: []const u8, include_pattern: bool): ([]const u8)? {
        if (pattern.len == 0) return _.data[_.offset.._.offset];
        const found = indexOfBytes(_.data, pattern, _.offset) ?? return null;
        const start = _.offset;
        _.last_match = found;
        _.offset = if (include_pattern) found + pattern.len else found;
        return _.data[start..found];
    }

    pub fn skip(*_, n: usize): bool {
        if (_.offset + n > _.data.len) return false;
        _.offset += n;
        return true;
    }

    pub fn pullU16LE(*_): u16? {
        const s = _.pull(2) ?? return null;
        return readU16LE(s, 0);
    }

    pub fn pullU32LE(*_): u32? {
        const s = _.pull(4) ?? return null;
        return readU32LE(s, 0);
    }

    pub fn pullU64LE(*_): u64? {
        const s = _.pull(8) ?? return null;
        return readU64LE(s, 0);
    }
}

pub struct CrxHeader {
    pub version: u32,
    pub pub_key_length: u32,
    pub signature_length: u32,
    pub public_key: []const u8,
    pub signature: []const u8,
    pub size: usize,
}

pub fn parseCrxHeader(data: []const u8): CrxHeader? {
    if (data.len < 16) return null;
    const sig = readU32LE(data, 0) ?? return null;
    if (sig != CRX_MAGIC_SIG) return null;
    const version = readU32LE(data, 4) ?? return null;
    const pk_len = readU32LE(data, 8) ?? return null;
    const sig_len = readU32LE(data, 12) ?? return null;
    const total: usize = 16 + @as(usize, pk_len) + @as(usize, sig_len);
    if (total > data.len) return null;
    return CrxHeader{
        version: version,
        pub_key_length: pk_len,
        signature_length: sig_len,
        public_key: data[16 .. 16 + pk_len],
        signature: data[16 + pk_len .. total],
        size: total,
    };
}

pub fn isSafeExtractPath(entry_path: []const u8): bool {
    if (entry_path.len == 0) return false;
    return isSafeZipEntryPath(entry_path);
}

pub fn normalizeSafeEntryPath(entry_path: []const u8): ([]const u8)? {
    return sanitizeZipEntryPath(entry_path);
}
