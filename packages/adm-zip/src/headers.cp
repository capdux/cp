const std = @import("std");
import {
    AdmZipError,
    ENDHDR, ENDSIG, ENDSUB, ENDTOT, ENDSIZ, ENDOFF, ENDCOM,
    END64HDR, END64SIG, END64OFF, ZIP64SIG, ZIP64HDR, ZIP64SUB, ZIP64TOT, ZIP64SIZB, ZIP64OFF,
    CENHDR, CENSIG, CENVEM, CENVER, CENFLG, CENHOW, CENTIM, CENCRC, CENSIZ, CENLEN, CENNAM, CENEXT, CENCOM, CENDSK, CENATT, CENATX, CENOFF,
    LOCHDR, LOCSIG, LOCVER, LOCFLG, LOCHOW, LOCTIM, LOCCRC, LOCSIZ, LOCLEN, LOCNAM, LOCEXT,
    FLG_ENC, FLG_DESC, FLG_EFS, STORED, DEFLATED,
    EF_ZIP64_OR_32, EF_ZIP64_OR_16, ID_ZIP64, UNICODE_PATH_EXTRA, EXTENDED_TIMESTAMP_EXTRA,
    readU16LE, readU32LE, readU64LE, writeU16LE, writeU32LE,
    DosDateTime, decodeDosTime, encodeDosTime, defaultDosTimestamp,
} from "./util.cp";

// ============================================================================
// MainHeader (End of Central Directory + ZIP64 support)
// ============================================================================

pub struct MainHeader {
    pub volume_entries: u64 = 0,
    pub total_entries: u64 = 0,
    pub size: u64 = 0,
    pub offset: u64 = 0,
    pub comment_length: u16 = 0,
    pub is_zip64: bool = false,

    pub static fn init(): MainHeader {
        return MainHeader{};
    }

    pub fn mainHeaderSize(): usize {
        return ENDHDR + @as(usize, _.comment_length);
    }

    pub fn loadFromBinary(*_, data: []const u8, eocd_pos: usize): !void {
        if (eocd_pos + ENDHDR > data.len) return AdmZipError.InvalidEndHeader;
        if (readU32LE(data, eocd_pos) != ENDSIG) return AdmZipError.InvalidEndHeader;

        const vol16 = readU16LE(data, eocd_pos + ENDSUB);
        const tot16 = readU16LE(data, eocd_pos + ENDTOT);
        const siz32 = readU32LE(data, eocd_pos + ENDSIZ);
        const off32 = readU32LE(data, eocd_pos + ENDOFF);
        _.comment_length = readU16LE(data, eocd_pos + ENDCOM);

        _.volume_entries = vol16;
        _.total_entries = tot16;
        _.size = siz32;
        _.offset = off32;
        _.is_zip64 = false;

        // Check for ZIP64 End of Central Directory Locator right before EOCD
        if (vol16 == EF_ZIP64_OR_16 || tot16 == EF_ZIP64_OR_16 || siz32 == EF_ZIP64_OR_32 || off32 == EF_ZIP64_OR_32) {
            if (eocd_pos >= END64HDR) {
                const loc_pos = eocd_pos - END64HDR;
                if (readU32LE(data, loc_pos) == END64SIG) {
                    const z64_off: usize = @intCast(readU64LE(data, loc_pos + END64OFF));
                    if (z64_off + ZIP64HDR <= data.len && readU32LE(data, z64_off) == ZIP64SIG) {
                        _.volume_entries = readU64LE(data, z64_off + ZIP64SUB);
                        _.total_entries = readU64LE(data, z64_off + ZIP64TOT);
                        _.size = readU64LE(data, z64_off + ZIP64SIZB);
                        _.offset = readU64LE(data, z64_off + ZIP64OFF);
                        _.is_zip64 = true;
                    }
                }
            }
        }
    }

    pub fn toBinary(allocator: std.mem.Allocator): ![]u8 {
        let buf = try unsafe { allocator.alloc(u8, ENDHDR) };
        @memset(buf, 0);
        writeU32LE(buf, 0, ENDSIG);
        writeU16LE(buf, 4, 0);
        writeU16LE(buf, 6, 0);
        const vol16: u16 = if (_.volume_entries > 0xffff) 0xffff else @truncate(_.volume_entries);
        const tot16: u16 = if (_.total_entries > 0xffff) 0xffff else @truncate(_.total_entries);
        const siz32: u32 = if (_.size > 0xffffffff) 0xffffffff else @truncate(_.size);
        const off32: u32 = if (_.offset > 0xffffffff) 0xffffffff else @truncate(_.offset);
        writeU16LE(buf, ENDSUB, vol16);
        writeU16LE(buf, ENDTOT, tot16);
        writeU32LE(buf, ENDSIZ, siz32);
        writeU32LE(buf, ENDOFF, off32);
        writeU16LE(buf, ENDCOM, _.comment_length);
        return buf;
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "MainHeader(entries={d}, total={d}, size={d}, offset={d}, comment_len={d}, zip64={})",
            .{ _.volume_entries, _.total_entries, _.size, _.offset, _.comment_length, _.is_zip64 },
        );
    }
}

// ============================================================================
// DataHeader (Local File Header)
// ============================================================================

pub struct DataHeader {
    pub version: u16 = 20,
    pub flags: u16 = 0,
    pub method: u16 = STORED,
    pub time: u32 = 0,
    pub crc: u32 = 0,
    pub compressed_size: u32 = 0,
    pub size: u32 = 0,
    pub fname_len: u16 = 0,
    pub extra_len: u16 = 0,
    pub loaded: bool = false,
}

// ============================================================================
// EntryHeader (Central Directory Header + Local Header + Extra Field Parser)
// ============================================================================

pub struct EntryHeader {
    pub made: u16 = 20,
    pub version: u16 = 20,
    pub flags: u16 = 0,
    pub method: u16 = STORED,
    pub time: u32 = 0,
    pub crc: u32 = 0,
    pub compressed_size: u64 = 0,
    pub size: u64 = 0,
    pub fname_len: u16 = 0,
    pub extra_len: u16 = 0,
    pub com_len: u16 = 0,
    pub disk_start: u16 = 0,
    pub inattr: u16 = 0,
    pub attr: u32 = 0,
    pub offset: u64 = 0,
    pub changed: bool = false,
    pub data_header: DataHeader = DataHeader{},
    pub unicode_path: ([]const u8)? = null,
    pub mtime_unix: i64? = null,

    pub static fn init(): EntryHeader {
        return EntryHeader{
            made: (3 << 8) | 20, // Unix + PKZIP 2.0
            version: 20,
            flags: FLG_EFS,
            method: DEFLATED,
            time: defaultDosTimestamp(),
        };
    }

    pub fn isEncrypted(): bool {
        return (_.flags & FLG_ENC) != 0;
    }

    pub fn hasDataDescriptor(): bool {
        return (_.flags & FLG_DESC) != 0;
    }

    pub fn isUtf8(): bool {
        return (_.flags & FLG_EFS) != 0;
    }

    pub fn getTime(): DosDateTime {
        return decodeDosTime(_.time);
    }

    pub fn setTime(*_, dt: DosDateTime) {
        _.time = encodeDosTime(dt);
        _.changed = true;
    }

    pub fn entryHeaderSize(): usize {
        return CENHDR + @as(usize, _.fname_len) + @as(usize, _.extra_len) + @as(usize, _.com_len);
    }

    pub fn realDataOffset(): usize {
        const l_fname = if (_.data_header.loaded) _.data_header.fname_len else _.fname_len;
        const l_extra = if (_.data_header.loaded) _.data_header.extra_len else _.extra_len;
        return @as(usize, @intCast(_.offset)) + LOCHDR + @as(usize, l_fname) + @as(usize, l_extra);
    }

    pub fn loadFromBinary(*_, data: []const u8, pos: usize): !void {
        if (pos + CENHDR > data.len) return AdmZipError.InvalidCentralHeader;
        if (readU32LE(data, pos) != CENSIG) return AdmZipError.InvalidCentralHeader;

        _.made = readU16LE(data, pos + CENVEM);
        _.version = readU16LE(data, pos + CENVER);
        _.flags = readU16LE(data, pos + CENFLG);
        _.method = readU16LE(data, pos + CENHOW);
        _.time = readU32LE(data, pos + CENTIM);
        _.crc = readU32LE(data, pos + CENCRC);
        _.compressed_size = readU32LE(data, pos + CENSIZ);
        _.size = readU32LE(data, pos + CENLEN);
        _.fname_len = readU16LE(data, pos + CENNAM);
        _.extra_len = readU16LE(data, pos + CENEXT);
        _.com_len = readU16LE(data, pos + CENCOM);
        _.disk_start = readU16LE(data, pos + CENDSK);
        _.inattr = readU16LE(data, pos + CENATT);
        _.attr = readU32LE(data, pos + CENATX);
        _.offset = readU32LE(data, pos + CENOFF);
        _.changed = false;
    }

    pub fn loadDataHeaderFromBinary(*_, data: []const u8): !void {
        const off: usize = @intCast(_.offset);
        if (off + LOCHDR > data.len) return AdmZipError.InvalidLocalHeader;
        if (readU32LE(data, off) != LOCSIG) return AdmZipError.InvalidLocalHeader;

        _.data_header = DataHeader{
            version: readU16LE(data, off + LOCVER),
            flags: readU16LE(data, off + LOCFLG),
            method: readU16LE(data, off + LOCHOW),
            time: readU32LE(data, off + LOCTIM),
            crc: readU32LE(data, off + LOCCRC),
            compressed_size: readU32LE(data, off + LOCSIZ),
            size: readU32LE(data, off + LOCLEN),
            fname_len: readU16LE(data, off + LOCNAM),
            extra_len: readU16LE(data, off + LOCEXT),
            loaded: true,
        };
    }

    pub fn parseExtraField(*_, extra: []const u8) {
        let pos: usize = 0;
        while (pos + 4 <= extra.len) {
            const field_id = readU16LE(extra, pos);
            const field_size = readU16LE(extra, pos + 2);
            pos += 4;
            if (pos + field_size > extra.len) break;
            const payload = extra[pos .. pos + field_size];
            if (field_id == ID_ZIP64) {
                let zp: usize = 0;
                if (_.size == EF_ZIP64_OR_32 && zp + 8 <= payload.len) {
                    _.size = readU64LE(payload, zp);
                    zp += 8;
                }
                if (_.compressed_size == EF_ZIP64_OR_32 && zp + 8 <= payload.len) {
                    _.compressed_size = readU64LE(payload, zp);
                    zp += 8;
                }
                if (_.offset == EF_ZIP64_OR_32 && zp + 8 <= payload.len) {
                    _.offset = readU64LE(payload, zp);
                    zp += 8;
                }
                if (_.disk_start == EF_ZIP64_OR_16 && zp + 4 <= payload.len) {
                    _.disk_start = @truncate(readU32LE(payload, zp));
                }
            } else if (field_id == UNICODE_PATH_EXTRA && payload.len > 5) {
                // Version (1 byte) + NameCRC32 (4 bytes) + UTF-8 path
                if (payload[0] == 1) {
                    _.unicode_path = payload[5..];
                }
            } else if (field_id == EXTENDED_TIMESTAMP_EXTRA && payload.len >= 5) {
                // Flags (1 byte): bit 0 = mtime present (4 bytes)
                if ((payload[0] & 0x01) != 0) {
                    _.mtime_unix = @as(i64, readU32LE(payload, 1));
                }
            }
            pos += field_size;
        }
    }

    pub fn dataHeaderToBinary(allocator: std.mem.Allocator): ![]u8 {
        let buf = try unsafe { allocator.alloc(u8, LOCHDR) };
        @memset(buf, 0);
        writeU32LE(buf, 0, LOCSIG);
        writeU16LE(buf, LOCVER, _.version);
        writeU16LE(buf, LOCFLG, _.flags);
        writeU16LE(buf, LOCHOW, _.method);
        writeU32LE(buf, LOCTIM, _.time);
        writeU32LE(buf, LOCCRC, _.crc);
        const cs: u32 = if (_.compressed_size > 0xffffffff) 0xffffffff else @truncate(_.compressed_size);
        const us: u32 = if (_.size > 0xffffffff) 0xffffffff else @truncate(_.size);
        writeU32LE(buf, LOCSIZ, cs);
        writeU32LE(buf, LOCLEN, us);
        writeU16LE(buf, LOCNAM, _.fname_len);
        writeU16LE(buf, LOCEXT, _.extra_len);
        return buf;
    }

    pub fn entryHeaderToBinary(allocator: std.mem.Allocator): ![]u8 {
        let buf = try unsafe { allocator.alloc(u8, CENHDR) };
        @memset(buf, 0);
        writeU32LE(buf, 0, CENSIG);
        writeU16LE(buf, CENVEM, _.made);
        writeU16LE(buf, CENVER, _.version);
        writeU16LE(buf, CENFLG, _.flags);
        writeU16LE(buf, CENHOW, _.method);
        writeU32LE(buf, CENTIM, _.time);
        writeU32LE(buf, CENCRC, _.crc);
        const cs: u32 = if (_.compressed_size > 0xffffffff) 0xffffffff else @truncate(_.compressed_size);
        const us: u32 = if (_.size > 0xffffffff) 0xffffffff else @truncate(_.size);
        const off: u32 = if (_.offset > 0xffffffff) 0xffffffff else @truncate(_.offset);
        writeU32LE(buf, CENSIZ, cs);
        writeU32LE(buf, CENLEN, us);
        writeU16LE(buf, CENNAM, _.fname_len);
        writeU16LE(buf, CENEXT, _.extra_len);
        writeU16LE(buf, CENCOM, _.com_len);
        writeU16LE(buf, CENDSK, _.disk_start);
        writeU16LE(buf, CENATT, _.inattr);
        writeU32LE(buf, CENATX, _.attr);
        writeU32LE(buf, CENOFF, off);
        return buf;
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "EntryHeader(method={d}, crc=0x{x:0>8}, size={d}, compressed={d}, offset={d}, flags=0x{x:0>4})",
            .{ _.method, _.crc, _.size, _.compressed_size, _.offset, _.flags },
        );
    }
}
