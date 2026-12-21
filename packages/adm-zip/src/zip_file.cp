const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import {
    AdmZipError,
    ENDHDR, ENDSIG, END64HDR, END64SIG, ZIP64HDR, ZIP64SIG,
    ZIP64SIZE, ZIP64VEM, ZIP64VER, ZIP64DSK, ZIP64DSKDIR, ZIP64SUB, ZIP64TOT, ZIP64SIZB, ZIP64OFF,
    END64START, END64OFF, END64NUMDISKS,
    readU32LE, writeU16LE, writeU32LE, writeU64LE,
    normalizeEntryName,
} from "./util.cp";
import { MainHeader, EntryHeader } from "./headers.cp";
import { ZipEntry } from "./zip_entry.cp";

// ============================================================================
// Archive Statistics
// ============================================================================

pub struct ArchiveStats {
    pub entry_count: usize = 0,
    pub file_count: usize = 0,
    pub dir_count: usize = 0,
    pub encrypted_count: usize = 0,
    pub total_uncompressed: u64 = 0,
    pub total_compressed: u64 = 0,

    pub fn compressionRatio(): f64 {
        if (_.total_uncompressed == 0) return 0.0;
        const comp: f64 = @floatFromInt(_.total_compressed);
        const uncomp: f64 = @floatFromInt(_.total_uncompressed);
        return 1.0 - (comp / uncomp);
    }
}

// ============================================================================
// ZipFile (matching adm-zip/zipFile.js)
// ============================================================================

pub struct ZipFile {
    pub main_header: MainHeader = MainHeader.init(),
    pub entries: std.ArrayList(ZipEntry) = .empty,
    pub entry_index: std.StringHashMap(usize),
    pub comment: []u8,
    pub raw_buffer: ([]u8)? = null,
    pub no_sort: bool = false,

    pub static fn initEmpty(allocator: std.mem.Allocator): !ZipFile {
        return ZipFile{
            main_header: MainHeader.init(),
            entries: .empty,
            entry_index: std.StringHashMap(usize).init(allocator),
            comment: try unsafe { allocator.alloc(u8, 0) },
            raw_buffer: null,
            no_sort: false,
        };
    }

    pub static fn initFromBuffer(allocator: std.mem.Allocator, input: []const u8): !ZipFile {
        if (input.len == 0) return AdmZipError.EmptyBuffer;
        if (input.len < ENDHDR) return AdmZipError.InvalidFormat;

        const owned_buf = try unsafe { allocator.dupe(u8, input) };
        errdefer { unsafe { allocator.free(owned_buf); } }

        let zf = ZipFile{
            main_header: MainHeader.init(),
            entries: .empty,
            entry_index: std.StringHashMap(usize).init(allocator),
            comment: try unsafe { allocator.alloc(u8, 0) },
            raw_buffer: owned_buf,
            no_sort: false,
        };
        errdefer zf.deinit(allocator);

        try zf.readMainHeader(allocator, owned_buf);
        try zf.readEntries(allocator, owned_buf);
        return zf;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entry_index.deinit();
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(allocator);
        }
        _.entries.deinit(allocator);
        unsafe { allocator.free(_.comment); }
        if (rb := _.raw_buffer) {
            unsafe { allocator.free(rb); }
            _.raw_buffer = null;
        }
    }

    static fn locateEndHeader(buf: []const u8): usize? {
        if (buf.len < ENDHDR) return null;
        const max_comment: usize = 65535;
        const min_pos: usize = if (buf.len > ENDHDR + max_comment) buf.len - ENDHDR - max_comment else 0;
        let pos: usize = buf.len - ENDHDR;
        while (true) {
            if (readU32LE(buf, pos) == ENDSIG) {
                const com_len: usize = @as(usize, buf[pos + 20]) | (@as(usize, buf[pos + 21]) << 8);
                if (pos + ENDHDR + com_len == buf.len) {
                    return pos;
                }
            }
            if (pos == min_pos) break;
            pos -= 1;
        }
        return null;
    }

    fn readMainHeader(*_, allocator: std.mem.Allocator, buf: []const u8): !void {
        const eocd_pos = ZipFile.locateEndHeader(buf) orelse return AdmZipError.InvalidFormat;
        try _.main_header.loadFromBinary(buf, eocd_pos);
        const com_start = eocd_pos + ENDHDR;
        const com_len: usize = @intCast(_.main_header.comment_length);
        if (com_len > 0 && com_start + com_len <= buf.len) {
            const new_com = try unsafe { allocator.dupe(u8, buf[com_start .. com_start + com_len]) };
            unsafe { allocator.free(_.comment); }
            _.comment = new_com;
        }
    }

    fn readEntries(*_, allocator: std.mem.Allocator, buf: []const u8): !void {
        let pos: usize = @intCast(_.main_header.offset);
        const count: usize = @intCast(_.main_header.total_entries);
        for (i of 0..count) {
            * = i;
            if (pos + 46 > buf.len) return AdmZipError.InvalidCentralHeader;
            let hdr = EntryHeader.init();
            try hdr.loadFromBinary(buf, pos);
            const entry = try ZipEntry.fromCentralDir(allocator, buf, pos, &hdr);
            const next_pos = pos + hdr.entryHeaderSize();
            const idx = _.entries.items.len;
            try _.entries.append(allocator, entry);
            try _.entry_index.put(_.entries.items[idx].entry_name, idx);
            pos = next_pos;
        }
    }

    fn rebuildIndex(*_): !void {
        _.entry_index.clearRetainingCapacity();
        for (i of 0.._.entries.items.len) {
            try _.entry_index.put(_.entries.items[i].entry_name, @intCast(i));
        }
    }

    pub fn getEntryIndex(name: []const u8): usize? {
        if (idx := _.entry_index.get(name)) return idx;
        for (i of 0.._.entries.items.len) {
            if (strEq(_.entries.items[i].entry_name, name)) return @intCast(i);
        }
        return null;
    }

    pub fn hasEntry(name: []const u8): bool {
        return _.getEntryIndex(name) != null;
    }

    pub fn getEntry(*_, name: []const u8): (*ZipEntry)? {
        if (idx := _.getEntryIndex(name)) {
            return &_.entries.items[idx];
        }
        return null;
    }

    pub fn getEntryConst(name: []const u8): (*const ZipEntry)? {
        if (idx := _.getEntryIndex(name)) {
            const items = _.entries.items;
            return &items[idx];
        }
        return null;
    }

    pub fn getEntries(): []const ZipEntry {
        return _.entries.items;
    }

    pub fn getEntryCount(): usize {
        return _.entries.items.len;
    }

    pub fn setEntry(*_, allocator: std.mem.Allocator, entry: ZipEntry): !void {
        if (idx := _.getEntryIndex(entry.entry_name)) {
            _.entries.items[idx].deinit(allocator);
            _.entries.items[idx] = entry;
            try _.rebuildIndex();
        } else {
            const new_idx = _.entries.items.len;
            try _.entries.append(allocator, entry);
            try _.entry_index.put(_.entries.items[new_idx].entry_name, new_idx);
        }
    }

    pub fn deleteEntry(*_, allocator: std.mem.Allocator, name: []const u8): bool {
        const idx = _.getEntryIndex(name) orelse return false;
        let removed = _.entries.orderedRemove(idx);
        removed.deinit(allocator);
        _.rebuildIndex() catch {};
        return true;
    }

    pub fn deleteByPrefix(*_, allocator: std.mem.Allocator, prefix: []const u8): usize {
        let deleted: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (startsWith(_.entries.items[i].entry_name, prefix)) {
                let removed = _.entries.orderedRemove(i);
                removed.deinit(allocator);
                deleted += 1;
            } else {
                i += 1;
            }
        }
        if (deleted > 0) _.rebuildIndex() catch {};
        return deleted;
    }

    pub fn renameEntry(*_, allocator: std.mem.Allocator, old_name: []const u8, new_name: []const u8): !bool {
        const idx = _.getEntryIndex(old_name) orelse return false;
        const is_dir = _.entries.items[idx].is_directory;
        const norm = try normalizeEntryName(allocator, new_name, is_dir);
        unsafe { allocator.free(_.entries.items[idx].entry_name); }
        _.entries.items[idx].entry_name = norm;
        _.entries.items[idx].header.fname_len = @intCast(norm.len);
        _.entries.items[idx].header.changed = true;
        try _.rebuildIndex();
        return true;
    }

    pub fn cloneEntry(*_, allocator: std.mem.Allocator, src_name: []const u8, dst_name: []const u8, password: ([]const u8)?): !bool {
        const idx = _.getEntryIndex(src_name) orelse return false;
        const is_dir = _.entries.items[idx].is_directory;
        let cloned = try ZipEntry.createNew(allocator, dst_name, is_dir);
        errdefer cloned.deinit(allocator);
        cloned.header.method = _.entries.items[idx].header.method;
        cloned.header.attr = _.entries.items[idx].header.attr;
        cloned.header.time = _.entries.items[idx].header.time;
        if (_.entries.items[idx].comment.len > 0) {
            try cloned.setComment(allocator, _.entries.items[idx].comment);
        }
        if (!is_dir) {
            const plain = try _.entries.items[idx].getData(allocator, password);
            defer { unsafe { allocator.free(plain); } }
            try cloned.setData(allocator, plain);
        }
        try _.setEntry(allocator, cloned);
        return true;
    }

    pub fn setComment(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        unsafe { allocator.free(_.comment); }
        _.comment = dup;
        _.main_header.comment_length = @intCast(dup.len);
    }

    pub fn getComment(): []const u8 {
        return _.comment;
    }

    pub fn sortEntries(*_) {
        if (_.no_sort || _.entries.items.len <= 1) return;
        let i: usize = 1;
        while (i < _.entries.items.len) {
            const key = _.entries.items[i];
            let j: usize = i;
            while (j > 0 && std.mem.order(u8, _.entries.items[j - 1].entry_name, key.entry_name) == .gt) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = key;
            i += 1;
        }
        _.rebuildIndex() catch {};
    }

    pub fn getStats(): ArchiveStats {
        let stats = ArchiveStats{};
        stats.entry_count = _.entries.items.len;
        for (e of _.entries.items) {
            if (e.is_directory) {
                stats.dir_count += 1;
            } else {
                stats.file_count += 1;
            }
            if (e.header.isEncrypted()) {
                stats.encrypted_count += 1;
            }
            stats.total_uncompressed += e.header.size;
            stats.total_compressed += e.header.compressed_size;
        }
        return stats;
    }

    pub fn testAllEntries(*_, allocator: std.mem.Allocator, password: ([]const u8)?): bool {
        for (i of 0.._.entries.items.len) {
            if (!_.entries.items[i].testIntegrity(allocator, password)) return false;
        }
        return true;
    }

    static fn writeZip64EndRecords(
        allocator: std.mem.Allocator,
        out: *std.ArrayList(u8),
        entry_count: u64,
        cd_size: u64,
        cd_offset: u64,
    ): !void {
        const z64_offset: u64 = @intCast(out.items.len);
        let z64_rec = try unsafe { allocator.alloc(u8, ZIP64HDR) };
        defer { unsafe { allocator.free(z64_rec); } }
        @memset(z64_rec, 0);
        writeU32LE(z64_rec, 0, ZIP64SIG);
        writeU64LE(z64_rec, ZIP64SIZE, ZIP64HDR - 12);
        writeU16LE(z64_rec, ZIP64VEM, (3 << 8) | 45);
        writeU16LE(z64_rec, ZIP64VER, 45);
        writeU32LE(z64_rec, ZIP64DSK, 0);
        writeU32LE(z64_rec, ZIP64DSKDIR, 0);
        writeU64LE(z64_rec, ZIP64SUB, entry_count);
        writeU64LE(z64_rec, ZIP64TOT, entry_count);
        writeU64LE(z64_rec, ZIP64SIZB, cd_size);
        writeU64LE(z64_rec, ZIP64OFF, cd_offset);
        try out.appendSlice(allocator, z64_rec);

        let loc = try unsafe { allocator.alloc(u8, END64HDR) };
        defer { unsafe { allocator.free(loc); } }
        @memset(loc, 0);
        writeU32LE(loc, 0, END64SIG);
        writeU32LE(loc, END64START, 0);
        writeU64LE(loc, END64OFF, z64_offset);
        writeU32LE(loc, END64NUMDISKS, 1);
        try out.appendSlice(allocator, loc);
    }

    pub fn compressToBuffer(*_, allocator: std.mem.Allocator): ![]u8 {
        if (!_.no_sort) _.sortEntries();

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        // 1. Write Local File Headers + compressed payloads
        for (i of 0.._.entries.items.len) {
            const payload = try _.entries.items[i].prepareCompressed(allocator);
            _.entries.items[i].header.offset = @intCast(out.items.len);
            const loc_hdr = try _.entries.items[i].packLocalHeader(allocator);
            defer { unsafe { allocator.free(loc_hdr); } }
            try out.appendSlice(allocator, loc_hdr);
            if (payload.len > 0) {
                try out.appendSlice(allocator, payload);
            }
        }

        // 2. Write Central Directory Headers
        const cd_offset: u64 = @intCast(out.items.len);
        for (i of 0.._.entries.items.len) {
            const cen_hdr = try _.entries.items[i].packCentralHeader(allocator);
            defer { unsafe { allocator.free(cen_hdr); } }
            try out.appendSlice(allocator, cen_hdr);
        }
        const cd_size: u64 = @as(u64, @intCast(out.items.len)) - cd_offset;
        const entry_count: u64 = @intCast(_.entries.items.len);

        // 3. Optional ZIP64 EOCD + Locator when limits exceeded
        const needs_zip64 = entry_count >= 0xffff || cd_size >= 0xffffffff || cd_offset >= 0xffffffff;
        if (needs_zip64) {
            try ZipFile.writeZip64EndRecords(allocator, &out, entry_count, cd_size, cd_offset);
        }

        // 4. Write standard EOCD + archive comment
        _.main_header.volume_entries = entry_count;
        _.main_header.total_entries = entry_count;
        _.main_header.size = cd_size;
        _.main_header.offset = cd_offset;
        _.main_header.comment_length = @intCast(_.comment.len);
        _.main_header.is_zip64 = needs_zip64;

        const eocd = try _.main_header.toBinary(allocator);
        defer { unsafe { allocator.free(eocd); } }
        try out.appendSlice(allocator, eocd);
        if (_.comment.len > 0) {
            try out.appendSlice(allocator, _.comment);
        }

        return try out.toOwnedSlice(allocator);
    }
}
