const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    AdmZipError,
    STORED, DEFLATED, FLG_ENC, FLG_EFS,
    FileAttr, DEFAULT_FILE_PERM, DEFAULT_DIR_PERM,
    crc32, hasTrailingSlash, normalizeEntryName,
} from "./util.cp";
import { EntryHeader } from "./headers.cp";
import {
    deflateBuffer,
    inflateBuffer,
    zipCryptoDecrypt,
    zipCryptoEncrypt,
    ZipCryptoHeaderInfo,
} from "./methods.cp";

// ============================================================================
// ZipEntry (matching adm-zip/zipEntry.js)
// ============================================================================

pub struct ZipEntry {
    pub entry_name: []u8,
    pub extra: []u8,
    pub comment: []u8,
    pub is_directory: bool = false,
    pub header: EntryHeader = EntryHeader.init(),
    pub uncompressed_data: ([]u8)? = null,
    pub compressed_data: ([]u8)? = null,
    pub raw_archive: ([]const u8)? = null,
    pub has_uncompressed: bool = false,
    pub has_compressed: bool = false,

    pub static fn createNew(allocator: std.mem.Allocator, name: []const u8, is_dir: bool): !ZipEntry {
        const norm = try normalizeEntryName(allocator, name, is_dir);
        errdefer { unsafe { allocator.free(norm); } }
        const dir_flag = is_dir || hasTrailingSlash(norm);
        let hdr = EntryHeader.init();
        hdr.fname_len = @intCast(norm.len);
        hdr.flags = FLG_EFS;
        if (dir_flag) {
            hdr.method = STORED;
            hdr.attr = FileAttr.forDirectory(DEFAULT_DIR_PERM).external_attr;
        } else {
            hdr.method = DEFLATED;
            hdr.attr = FileAttr.forFile(DEFAULT_FILE_PERM).external_attr;
        }
        return ZipEntry{
            entry_name: norm,
            extra: try unsafe { allocator.alloc(u8, 0) },
            comment: try unsafe { allocator.alloc(u8, 0) },
            is_directory: dir_flag,
            header: hdr,
            uncompressed_data: null,
            compressed_data: null,
            raw_archive: null,
            has_uncompressed: false,
            has_compressed: false,
        };
    }

    pub static fn fromCentralDir(
        allocator: std.mem.Allocator,
        archive_buf: []const u8,
        cen_pos: usize,
        header: *EntryHeader,
    ): !ZipEntry {
        const name_start = cen_pos + 46;
        const name_end = name_start + @as(usize, header.fname_len);
        const extra_end = name_end + @as(usize, header.extra_len);
        const com_end = extra_end + @as(usize, header.com_len);
        if (com_end > archive_buf.len) return AdmZipError.InvalidCentralHeader;

        const raw_name = archive_buf[name_start..name_end];
        const raw_extra = archive_buf[name_end..extra_end];
        const raw_comment = archive_buf[extra_end..com_end];

        if (raw_extra.len > 0) {
            header.parseExtraField(raw_extra);
        }

        const chosen_name = header.unicode_path orelse raw_name;
        const name_dup = try unsafe { allocator.dupe(u8, chosen_name) };
        errdefer { unsafe { allocator.free(name_dup); } }
        const extra_dup = try unsafe { allocator.dupe(u8, raw_extra) };
        errdefer { unsafe { allocator.free(extra_dup); } }
        const comment_dup = try unsafe { allocator.dupe(u8, raw_comment) };
        errdefer { unsafe { allocator.free(comment_dup); } }

        const attr_info = FileAttr.fromExternalAttr(header.attr, hasTrailingSlash(name_dup));
        return ZipEntry{
            entry_name: name_dup,
            extra: extra_dup,
            comment: comment_dup,
            is_directory: hasTrailingSlash(name_dup) || attr_info.isDirectory(),
            header: header.*,
            uncompressed_data: null,
            compressed_data: null,
            raw_archive: archive_buf,
            has_uncompressed: false,
            has_compressed: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.entry_name); }
        unsafe { allocator.free(_.extra); }
        unsafe { allocator.free(_.comment); }
        if (u := _.uncompressed_data) unsafe { allocator.free(u); }
        if (c := _.compressed_data) unsafe { allocator.free(c); }
        _.uncompressed_data = null;
        _.compressed_data = null;
        _.has_uncompressed = false;
        _.has_compressed = false;
    }

    pub fn getName(): []const u8 {
        if (_.entry_name.len == 0) return "";
        let trimmed = _.entry_name;
        if (trimmed[trimmed.len - 1] == '/') {
            trimmed = trimmed[0 .. trimmed.len - 1];
        }
        if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
            return trimmed[slash + 1 ..];
        }
        return trimmed;
    }

    pub fn getAttr(): FileAttr {
        return FileAttr.fromExternalAttr(_.header.attr, _.is_directory);
    }

    pub fn setAttr(*_, perms: u16) {
        if (_.is_directory) {
            _.header.attr = FileAttr.forDirectory(perms).external_attr;
        } else {
            _.header.attr = FileAttr.forFile(perms).external_attr;
        }
        _.header.changed = true;
    }

    pub fn setComment(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        unsafe { allocator.free(_.comment); }
        _.comment = dup;
        _.header.com_len = @intCast(dup.len);
        _.header.changed = true;
    }

    pub fn setExtra(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, data) };
        unsafe { allocator.free(_.extra); }
        _.extra = dup;
        _.header.extra_len = @intCast(dup.len);
        _.header.changed = true;
    }

    pub fn setData(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, data) };
        if (old_u := _.uncompressed_data) unsafe { allocator.free(old_u); }
        if (old_c := _.compressed_data) unsafe { allocator.free(old_c); }
        _.uncompressed_data = dup;
        _.compressed_data = null;
        _.has_uncompressed = true;
        _.has_compressed = false;
        _.header.size = dup.len;
        _.header.crc = crc32(dup);
        _.header.flags = _.header.flags & ~FLG_ENC;
        _.header.changed = true;
    }

    pub fn setEncryptedData(*_, allocator: std.mem.Allocator, plain: []const u8, password: []const u8, seed: u64): !void {
        try _.setData(allocator, plain);
        const raw_compressed = if (_.header.method == DEFLATED && plain.len > 0)
            try deflateBuffer(allocator, plain)
        else
            try unsafe { allocator.dupe(u8, plain) };
        defer { unsafe { allocator.free(raw_compressed); } }

        if (_.header.method == DEFLATED && plain.len == 0) {
            _.header.method = STORED;
        }
        _.header.flags = _.header.flags | FLG_ENC;
        const info = ZipCryptoHeaderInfo{
            crc: _.header.crc,
            time: _.header.time,
            flags: _.header.flags,
        };
        const enc = try zipCryptoEncrypt(allocator, raw_compressed, info, password, seed);
        if (old_c := _.compressed_data) unsafe { allocator.free(old_c); }
        _.compressed_data = enc;
        _.has_compressed = true;
        _.header.compressed_size = enc.len;
        _.header.changed = true;
    }

    pub fn getCompressedDataFromZip(*_): ![]const u8 {
        if (c := _.compressed_data) return c;
        const archive = _.raw_archive orelse return "";
        if (!_.header.data_header.loaded) {
            try _.header.loadDataHeaderFromBinary(archive);
        }
        const data_offset = _.header.realDataOffset();
        const comp_len: usize = @intCast(_.header.compressed_size);
        if (data_offset + comp_len > archive.len) return AdmZipError.BufferTooShort;
        return archive[data_offset .. data_offset + comp_len];
    }

    pub fn getData(*_, allocator: std.mem.Allocator, password: ([]const u8)?): ![]u8 {
        if (_.is_directory) return try unsafe { allocator.alloc(u8, 0) };
        if (_.has_uncompressed && !_.header.isEncrypted()) {
            if (u := _.uncompressed_data) return try unsafe { allocator.dupe(u8, u) };
        }
        let raw_comp = try _.getCompressedDataFromZip();
        let decrypted_owned: ([]u8)? = null;
        defer {
            if (d := decrypted_owned) unsafe { allocator.free(d); }
        }
        if (_.header.isEncrypted()) {
            const pass = password orelse return AdmZipError.WrongPassword;
            const info = ZipCryptoHeaderInfo{
                crc: _.header.crc,
                time: _.header.time,
                flags: _.header.flags,
            };
            const dec_buf = try zipCryptoDecrypt(allocator, raw_comp, info, pass);
            decrypted_owned = dec_buf;
            raw_comp = dec_buf;
        }

        const plain = switch (_.header.method) {
            STORED => try unsafe { allocator.dupe(u8, raw_comp) },
            DEFLATED => try inflateBuffer(allocator, raw_comp),
            else => return AdmZipError.UnsupportedMethod,
        };
        errdefer { unsafe { allocator.free(plain); } }

        const actual_crc = crc32(plain);
        if (_.header.crc != 0 && actual_crc != _.header.crc) {
            return AdmZipError.CrcMismatch;
        }
        return plain;
    }

    pub fn getDataAsText(*_, allocator: std.mem.Allocator, password: ([]const u8)?): ![]u8 {
        return try _.getData(allocator, password);
    }

    pub fn prepareCompressed(*_, allocator: std.mem.Allocator): ![]const u8 {
        if (_.is_directory) {
            _.header.method = STORED;
            _.header.size = 0;
            _.header.compressed_size = 0;
            _.header.crc = 0;
            return "";
        }
        if (_.has_compressed) {
            if (c := _.compressed_data) return c;
        }
        if (_.has_uncompressed) {
            const plain = _.uncompressed_data orelse "";
            _.header.size = plain.len;
            _.header.crc = crc32(plain);
            if (_.header.method == DEFLATED && plain.len > 0) {
                const deflated = try deflateBuffer(allocator, plain);
                if (deflated.len < plain.len) {
                    _.compressed_data = deflated;
                    _.has_compressed = true;
                    _.header.compressed_size = deflated.len;
                    return deflated;
                }
                unsafe { allocator.free(deflated); }
                _.header.method = STORED;
            }
            const stored = try unsafe { allocator.dupe(u8, plain) };
            _.compressed_data = stored;
            _.has_compressed = true;
            _.header.compressed_size = stored.len;
            return stored;
        }
        return try _.getCompressedDataFromZip();
    }

    pub fn testIntegrity(*_, allocator: std.mem.Allocator, password: ([]const u8)?): bool {
        if (_.is_directory) return true;
        const data = _.getData(allocator, password) catch return false;
        unsafe { allocator.free(data); }
        return true;
    }

    pub fn packLocalHeader(*_, allocator: std.mem.Allocator): ![]u8 {
        _.header.fname_len = @intCast(_.entry_name.len);
        _.header.extra_len = @intCast(_.extra.len);
        const base = try _.header.dataHeaderToBinary(allocator);
        defer { unsafe { allocator.free(base); } }
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(base);
        try out.appendSlice(_.entry_name);
        try out.appendSlice(_.extra);
        return try out.toOwnedSlice();
    }

    pub fn packCentralHeader(*_, allocator: std.mem.Allocator): ![]u8 {
        _.header.fname_len = @intCast(_.entry_name.len);
        _.header.extra_len = @intCast(_.extra.len);
        _.header.com_len = @intCast(_.comment.len);
        const base = try _.header.entryHeaderToBinary(allocator);
        defer { unsafe { allocator.free(base); } }
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(base);
        try out.appendSlice(_.entry_name);
        try out.appendSlice(_.extra);
        try out.appendSlice(_.comment);
        return try out.toOwnedSlice();
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "ZipEntry(name=\"{s}\", dir={}, size={d}, compressed={d}, method={d}, crc=0x{x:0>8})",
            .{ _.entry_name, _.is_directory, _.header.size, _.header.compressed_size, _.header.method, _.header.crc },
        );
    }
}
