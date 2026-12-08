const std = @import("std");
import {
    AdmZipError,
    ID_ZIP64, ID_NTFS, ID_UNIX, UNICODE_PATH_EXTRA, EXTENDED_TIMESTAMP_EXTRA,
    EXTSIG, EXTHDR,
    readU16LE, readU32LE, readU64LE, writeU16LE, writeU32LE, writeU64LE,
    crc32, FileAttr, decodeDosTime,
} from "./util.cp";
import { ZipEntry } from "./zip_entry.cp";
import { ZipFile } from "./zip_file.cp";

// ============================================================================
// ZIP Extra Field Codec (ZIP64, Unicode Path 0x7075, Extended Timestamp 0x5455,
// NTFS 0x000A, Info-ZIP Unix 0x7875)
// ============================================================================

pub const INFOZIP_UNIX_NEW_EXTRA: u16 = 0x7875;

pub struct ExtraFieldSlice {
    pub id: u16,
    pub data: []const u8,
}

pub struct ExtraFieldIterator {
    pub buf: []const u8,
    pub pos: usize = 0,

    pub static fn init(buf: []const u8): ExtraFieldIterator {
        return ExtraFieldIterator{ buf: buf, pos: 0 };
    }

    pub fn next(*_): ExtraFieldSlice? {
        if (_.pos + 4 > _.buf.len) return null;
        const id = readU16LE(_.buf, _.pos);
        const size: usize = @intCast(readU16LE(_.buf, _.pos + 2));
        _.pos += 4;
        if (_.pos + size > _.buf.len) {
            _.pos = _.buf.len;
            return null;
        }
        const slice = _.buf[_.pos .. _.pos + size];
        _.pos += size;
        return ExtraFieldSlice{ id: id, data: slice };
    }
}

pub fn findExtraField(extra: []const u8, target_id: u16): ([]const u8)? {
    let it = ExtraFieldIterator.init(extra);
    while (blk := it.next()) {
        if (blk.id == target_id) return blk.data;
    }
    return null;
}

pub fn countExtraFields(extra: []const u8): usize {
    let it = ExtraFieldIterator.init(extra);
    let count: usize = 0;
    while (blk := it.next()) {
        * = blk;
        count += 1;
    }
    return count;
}

pub struct ExtraFieldBuilder {
    pub buf: std.ArrayList(u8) = .empty,

    pub static fn init(): ExtraFieldBuilder {
        return ExtraFieldBuilder{ buf: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buf.deinit(allocator);
    }

    pub fn appendField(*_, allocator: std.mem.Allocator, id: u16, payload: []const u8): !void {
        if (payload.len > 0xffff) return AdmZipError.BufferTooShort;
        let hdr: [4]u8 = undefined;
        writeU16LE(&hdr, 0, id);
        writeU16LE(&hdr, 2, @intCast(payload.len));
        try _.buf.appendSlice(allocator, &hdr);
        if (payload.len > 0) try _.buf.appendSlice(allocator, payload);
    }

    pub fn appendZip64(*_, allocator: std.mem.Allocator, uncompressed_size: u64, compressed_size: u64, offset: u64): !void {
        let payload: [24]u8 = undefined;
        writeU64LE(&payload, 0, uncompressed_size);
        writeU64LE(&payload, 8, compressed_size);
        writeU64LE(&payload, 16, offset);
        try _.appendField(allocator, ID_ZIP64, &payload);
    }

    pub fn appendUnicodePath(*_, allocator: std.mem.Allocator, raw_header_name: []const u8, utf8_name: []const u8): !void {
        const name_crc = crc32(raw_header_name);
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(allocator);
        try payload.append(allocator, 1); // version = 1
        let crc_buf: [4]u8 = undefined;
        writeU32LE(&crc_buf, 0, name_crc);
        try payload.appendSlice(allocator, &crc_buf);
        try payload.appendSlice(allocator, utf8_name);
        try _.appendField(allocator, UNICODE_PATH_EXTRA, payload.items);
    }

    pub fn appendExtendedTimestamp(*_, allocator: std.mem.Allocator, mtime: u32, atime: u32?, ctime: u32?): !void {
        let flags: u8 = 0x01;
        if (atime != null) flags |= 0x02;
        if (ctime != null) flags |= 0x04;
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(allocator);
        try payload.append(allocator, flags);
        let tmp: [4]u8 = undefined;
        writeU32LE(&tmp, 0, mtime);
        try payload.appendSlice(allocator, &tmp);
        if (a := atime) {
            writeU32LE(&tmp, 0, a);
            try payload.appendSlice(allocator, &tmp);
        }
        if (c := ctime) {
            writeU32LE(&tmp, 0, c);
            try payload.appendSlice(allocator, &tmp);
        }
        try _.appendField(allocator, EXTENDED_TIMESTAMP_EXTRA, payload.items);
    }

    pub fn appendInfoZipUnix(*_, allocator: std.mem.Allocator, uid: u32, gid: u32): !void {
        let payload: [11]u8 = undefined;
        payload[0] = 1; // version
        payload[1] = 4; // uid size
        writeU32LE(&payload, 2, uid);
        payload[6] = 4; // gid size
        writeU32LE(&payload, 7, gid);
        try _.appendField(allocator, INFOZIP_UNIX_NEW_EXTRA, &payload);
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(allocator);
    }
}

pub fn removeExtraField(allocator: std.mem.Allocator, extra: []const u8, target_id: u16): ![]u8 {
    let builder = ExtraFieldBuilder.init();
    errdefer builder.deinit(allocator);
    let it = ExtraFieldIterator.init(extra);
    while (blk := it.next()) {
        if (blk.id != target_id) {
            try builder.appendField(allocator, blk.id, blk.data);
        }
    }
    return try builder.toOwnedSlice(allocator);
}

pub fn upsertExtraField(allocator: std.mem.Allocator, extra: []const u8, target_id: u16, payload: []const u8): ![]u8 {
    let builder = ExtraFieldBuilder.init();
    errdefer builder.deinit(allocator);
    let it = ExtraFieldIterator.init(extra);
    let replaced = false;
    while (blk := it.next()) {
        if (blk.id == target_id) {
            try builder.appendField(allocator, target_id, payload);
            replaced = true;
        } else {
            try builder.appendField(allocator, blk.id, blk.data);
        }
    }
    if (!replaced) {
        try builder.appendField(allocator, target_id, payload);
    }
    return try builder.toOwnedSlice(allocator);
}

// ============================================================================
// Extended Timestamp & Info-ZIP Unix Decoders
// ============================================================================

pub struct ExtendedTimestamp {
    pub mtime: u32? = null,
    pub atime: u32? = null,
    pub ctime: u32? = null,
}

pub fn parseExtendedTimestamp(payload: []const u8): ExtendedTimestamp? {
    if (payload.len < 1) return null;
    const flags = payload[0];
    let pos: usize = 1;
    let res = ExtendedTimestamp{};
    if ((flags & 0x01) != 0 && pos + 4 <= payload.len) {
        res.mtime = readU32LE(payload, pos);
        pos += 4;
    }
    if ((flags & 0x02) != 0 && pos + 4 <= payload.len) {
        res.atime = readU32LE(payload, pos);
        pos += 4;
    }
    if ((flags & 0x04) != 0 && pos + 4 <= payload.len) {
        res.ctime = readU32LE(payload, pos);
    }
    return res;
}

pub struct InfoZipUnix {
    pub uid: u32 = 0,
    pub gid: u32 = 0,
}

pub fn parseInfoZipUnix(payload: []const u8): InfoZipUnix? {
    if (payload.len < 3 || payload[0] != 1) return null;
    const uid_len: usize = @intCast(payload[1]);
    if (2 + uid_len + 1 > payload.len) return null;
    let uid: u32 = 0;
    for (i of 0..uid_len) {
        if (i < 4) uid |= @as(u32, payload[2 + i]) << @as(u5, @intCast(i * 8));
    }
    const gid_off = 2 + uid_len;
    const gid_len: usize = @intCast(payload[gid_off]);
    if (gid_off + 1 + gid_len > payload.len) return null;
    let gid: u32 = 0;
    let gi: usize = 0;
    while (gi < gid_len) {
        if (gi < 4) gid |= @as(u32, payload[gid_off + 1 + gi]) << @as(u5, @intCast(gi * 8));
        gi += 1;
    }
    return InfoZipUnix{ uid: uid, gid: gid };
}

pub struct NtfsTimestamps {
    pub mtime_100ns: u64 = 0,
    pub atime_100ns: u64 = 0,
    pub ctime_100ns: u64 = 0,
}

pub fn parseNtfsExtra(payload: []const u8): NtfsTimestamps? {
    if (payload.len < 32) return null;
    // 4 bytes reserved, then tag (2) + size (2) + 3x8-byte timestamps
    let pos: usize = 4;
    while (pos + 4 <= payload.len) {
        const tag = readU16LE(payload, pos);
        const sz: usize = @intCast(readU16LE(payload, pos + 2));
        pos += 4;
        if (pos + sz > payload.len) break;
        if (tag == 0x0001 && sz >= 24) {
            return NtfsTimestamps{
                mtime_100ns: readU64LE(payload, pos),
                atime_100ns: readU64LE(payload, pos + 8),
                ctime_100ns: readU64LE(payload, pos + 16),
            };
        }
        pos += sz;
    }
    return null;
}

// ============================================================================
// Data Descriptor (Streaming ZIP 0x08074b50)
// ============================================================================

pub struct DataDescriptor {
    pub crc: u32 = 0,
    pub compressed_size: u32 = 0,
    pub uncompressed_size: u32 = 0,
}

pub fn parseDataDescriptor(buf: []const u8, offset: usize): DataDescriptor? {
    if (offset + EXTHDR > buf.len) return null;
    if (readU32LE(buf, offset) != EXTSIG) return null;
    return DataDescriptor{
        crc: readU32LE(buf, offset + 4),
        compressed_size: readU32LE(buf, offset + 8),
        uncompressed_size: readU32LE(buf, offset + 12),
    };
}

pub fn serializeDataDescriptor(desc: DataDescriptor): [EXTHDR]u8 {
    let out: [EXTHDR]u8 = undefined;
    writeU32LE(&out, 0, EXTSIG);
    writeU32LE(&out, 4, desc.crc);
    writeU32LE(&out, 8, desc.compressed_size);
    writeU32LE(&out, 12, desc.uncompressed_size);
    return out;
}

// ============================================================================
// Archive Diff & Human-Readable Listing (unzip -l style)
// ============================================================================

pub enum DiffKind {
    added,
    removed,
    modified,
    unchanged,
}

pub struct ArchiveDiffEntry {
    pub entry_name: []const u8,
    pub kind: DiffKind,
    pub old_size: u64 = 0,
    pub new_size: u64 = 0,
    pub old_crc: u32 = 0,
    pub new_crc: u32 = 0,
}

pub fn diffArchives(allocator: std.mem.Allocator, left: *const ZipFile, right: *const ZipFile): ![]ArchiveDiffEntry {
    let out: std.ArrayList(ArchiveDiffEntry) = .empty;
    errdefer out.deinit(allocator);

    for (le of left.entries.items) {
        if (re := right.getEntryConst(le.entry_name)) {
            const changed = le.header.crc != re.header.crc || le.header.size != re.header.size;
            try out.append(allocator, ArchiveDiffEntry{
                entry_name: le.entry_name,
                kind: if (changed) .modified else .unchanged,
                old_size: le.header.size,
                new_size: re.header.size,
                old_crc: le.header.crc,
                new_crc: re.header.crc,
            });
        } else {
            try out.append(allocator, ArchiveDiffEntry{
                entry_name: le.entry_name,
                kind: .removed,
                old_size: le.header.size,
                old_crc: le.header.crc,
            });
        }
    }

    for (re of right.entries.items) {
        if (!left.hasEntry(re.entry_name)) {
            try out.append(allocator, ArchiveDiffEntry{
                entry_name: re.entry_name,
                kind: .added,
                new_size: re.header.size,
                new_crc: re.header.crc,
            });
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn formatUnixPermissions(attr: FileAttr): [10]u8 {
    let s: [10]u8 = undefined;
    s[0] = if (attr.directory) 'd' else (if (attr.symlink) 'l' else '-');
    const p = attr.permissions;
    s[1] = if ((p & 0o400) != 0) 'r' else '-';
    s[2] = if ((p & 0o200) != 0) 'w' else '-';
    s[3] = if ((p & 0o100) != 0) 'x' else '-';
    s[4] = if ((p & 0o040) != 0) 'r' else '-';
    s[5] = if ((p & 0o020) != 0) 'w' else '-';
    s[6] = if ((p & 0o010) != 0) 'x' else '-';
    s[7] = if ((p & 0o004) != 0) 'r' else '-';
    s[8] = if ((p & 0o002) != 0) 'w' else '-';
    s[9] = if ((p & 0o001) != 0) 'x' else '-';
    return s;
}

pub fn formatArchiveListing(allocator: std.mem.Allocator, zf: *const ZipFile): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "Mode       Size       CRC32    Date       Time  Name\n");
    try out.appendSlice(allocator, "---------- ---------- -------- ---------- ----- ----\n");
    for (e of zf.entries.items) {
        const perm = formatUnixPermissions(e.getAttr());
        const dt = decodeDosTime(e.header.time);
        const line = try std.fmt.allocPrint(
            allocator,
            "{s} {d:>10} {x:0>8} {d:0>4}-{d:0>2}-{d:0>2} {d:0>2}:{d:0>2} {s}\n",
            .{ &perm, e.header.size, e.header.crc, dt.year, dt.month, dt.day, dt.hour, dt.minute, e.entry_name },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn findEntryByNameIgnoreCase(zf: *const ZipFile, name: []const u8): (*const ZipEntry)? {
    for (i of 0..zf.entries.items.len) {
        if (std.ascii.eqlIgnoreCase(zf.entries.items[i].entry_name, name)) {
            return &zf.entries.items[i];
        }
    }
    return null;
}
