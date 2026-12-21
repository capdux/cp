// Source: npm/adm-zip@0.6.1 (https://github.com/cthackers/adm-zip, MIT) | Upstream LOC: 3526 -> CP LOC: 2870 (81.4%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { exists, writeFileSync } from "cap:fs";
import { endsWith, startsWith } from "cap:ascii";
import {
    AdmZipError, errorDescription,
    STORED, DEFLATED, SHRUNK, REDUCED1, REDUCED2, REDUCED3, REDUCED4, IMPLODED,
    ENHANCED_DEFLATED, PKWARE_IMPLODED, BZIP2, LZMA, AES_ENCRYPT,
    FLG_ENC, FLG_DESC, FLG_EFS,
    LOCSIG, CENSIG, ENDSIG, END64SIG, ZIP64SIG,
    LOCHDR, CENHDR, ENDHDR, END64HDR, ZIP64HDR,
    ID_ZIP64, UNICODE_PATH_EXTRA, EXTENDED_TIMESTAMP_EXTRA,
    DEFAULT_FILE_PERM, DEFAULT_DIR_PERM,
    FileAttr, DosDateTime, decodeDosTime, encodeDosTime, defaultDosTimestamp,
    crc32, canonicalPath, sanitizePath, normalizeEntryName,
    ensureParentDirs, makeDirRecursive, writeFileTo, readLocalFile, hasTrailingSlash,
} from "./util.cp";
export {
    AdmZipError, errorDescription,
    STORED, DEFLATED, SHRUNK, REDUCED1, REDUCED2, REDUCED3, REDUCED4, IMPLODED,
    ENHANCED_DEFLATED, PKWARE_IMPLODED, BZIP2, LZMA, AES_ENCRYPT,
    FLG_ENC, FLG_DESC, FLG_EFS,
    LOCSIG, CENSIG, ENDSIG, END64SIG, ZIP64SIG,
    LOCHDR, CENHDR, ENDHDR, END64HDR, ZIP64HDR,
    ID_ZIP64, UNICODE_PATH_EXTRA, EXTENDED_TIMESTAMP_EXTRA,
    DEFAULT_FILE_PERM, DEFAULT_DIR_PERM,
    FileAttr, DosDateTime, decodeDosTime, encodeDosTime, defaultDosTimestamp,
    crc32, canonicalPath, sanitizePath, normalizeEntryName,
    ensureParentDirs, makeDirRecursive, writeFileTo, readLocalFile, hasTrailingSlash,
} from "./util.cp";
import {
    deflateBuffer, inflateBuffer,
    ZipCryptoKeys, ZipCryptoHeaderInfo,
    zipCryptoDecrypt, zipCryptoEncrypt, verifyZipCryptoPassword,
} from "./methods.cp";
export {
    deflateBuffer, inflateBuffer,
    ZipCryptoKeys, ZipCryptoHeaderInfo,
    zipCryptoDecrypt, zipCryptoEncrypt, verifyZipCryptoPassword,
} from "./methods.cp";
import { MainHeader, DataHeader, EntryHeader } from "./headers.cp";
export { MainHeader, DataHeader, EntryHeader } from "./headers.cp";
import { ZipEntry } from "./zip_entry.cp";
export { ZipEntry } from "./zip_entry.cp";
import { ZipFile, ArchiveStats } from "./zip_file.cp";
export { ZipFile, ArchiveStats } from "./zip_file.cp";
import {
    EntryFilterFn, ExtractOptions, ExtractStats, ExtractedFile, FolderIngestOptions,
    checkPathSafety, extractEntryToPath, extractAllToPath, extractToMemory,
    freeExtractedFiles, verifyArchivePaths, ingestLocalFolder,
    listEntryNames, findEntriesByExtension, findEntriesByPrefix,
} from "./extract.cp";
export {
    EntryFilterFn, ExtractOptions, ExtractStats, ExtractedFile, FolderIngestOptions,
    checkPathSafety, extractEntryToPath, extractAllToPath, extractToMemory,
    freeExtractedFiles, verifyArchivePaths, ingestLocalFolder,
    listEntryNames, findEntriesByExtension, findEntriesByPrefix,
} from "./extract.cp";
export {
    INFOZIP_UNIX_NEW_EXTRA, ExtraFieldSlice, ExtraFieldIterator, ExtraFieldBuilder,
    findExtraField, countExtraFields, removeExtraField, upsertExtraField,
    ExtendedTimestamp, parseExtendedTimestamp, InfoZipUnix, parseInfoZipUnix,
    NtfsTimestamps, parseNtfsExtra, DataDescriptor, parseDataDescriptor,
    serializeDataDescriptor, DiffKind, ArchiveDiffEntry, diffArchives,
    formatUnixPermissions, formatArchiveListing, findEntryByNameIgnoreCase,
} from "./extra_fields.cp";

// ============================================================================
// AdmZip Options & Entry Options
// ============================================================================

pub struct AdmZipOptions {
    pub no_sort: bool = false,
    pub default_method: u16 = DEFLATED,
}

pub struct AddFileOptions {
    pub comment: []const u8 = "",
    pub attr: u16 = 0,
    pub method: u16 = DEFLATED,
    pub timestamp: DosDateTime? = null,
}

pub struct EntryInfo {
    pub entry_name: []const u8,
    pub is_directory: bool,
    pub is_encrypted: bool,
    pub method: u16,
    pub crc: u32,
    pub size: u64,
    pub compressed_size: u64,
    pub permissions: u16,
    pub comment: []const u8,
}

// ============================================================================
// AdmZip (matching adm-zip/adm-zip.js public API)
// ============================================================================

pub struct AdmZip {
    pub zip: ZipFile,
    pub file_path: ([]u8)? = null,
    pub default_method: u16 = DEFLATED,

    pub static fn init(allocator: std.mem.Allocator): !AdmZip {
        return AdmZip{
            zip: try ZipFile.initEmpty(allocator),
            file_path: null,
            default_method: DEFLATED,
        };
    }

    pub static fn initWithOptions(allocator: std.mem.Allocator, options: AdmZipOptions): !AdmZip {
        let zf = try ZipFile.initEmpty(allocator);
        zf.no_sort = options.no_sort;
        return AdmZip{
            zip: zf,
            file_path: null,
            default_method: options.default_method,
        };
    }

    pub static fn initFromBuffer(allocator: std.mem.Allocator, buf: []const u8): !AdmZip {
        return AdmZip{
            zip: try ZipFile.initFromBuffer(allocator, buf),
            file_path: null,
            default_method: DEFLATED,
        };
    }

    pub static fn initFromFile(allocator: std.mem.Allocator, path: []const u8): !AdmZip {
        const raw = try readLocalFile(allocator, path);
        defer { unsafe { allocator.free(raw); } }
        const path_dup = try unsafe { allocator.dupe(u8, path) };
        errdefer { unsafe { allocator.free(path_dup); } }
        return AdmZip{
            zip: try ZipFile.initFromBuffer(allocator, raw),
            file_path: path_dup,
            default_method: DEFLATED,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.zip.deinit(allocator);
        if (fp := _.file_path) {
            unsafe { allocator.free(fp); }
            _.file_path = null;
        }
    }

    // ------------------------------------------------------------------------
    // Entry Reading
    // ------------------------------------------------------------------------

    pub fn readFile(*_, allocator: std.mem.Allocator, entry_name: []const u8, password: ([]const u8)?): !([]u8)? {
        const entry = _.zip.getEntry(entry_name) orelse return null;
        return try entry.getData(allocator, password);
    }

    pub fn readAsText(*_, allocator: std.mem.Allocator, entry_name: []const u8, password: ([]const u8)?): ![]u8 {
        const entry = _.zip.getEntry(entry_name) orelse return try unsafe { allocator.alloc(u8, 0) };
        return try entry.getDataAsText(allocator, password);
    }

    pub fn getEntry(*_, entry_name: []const u8): (*ZipEntry)? {
        return _.zip.getEntry(entry_name);
    }

    pub fn getEntryConst(entry_name: []const u8): (*const ZipEntry)? {
        return _.zip.getEntryConst(entry_name);
    }

    pub fn getEntries(): []const ZipEntry {
        return _.zip.getEntries();
    }

    pub fn getEntryCount(): usize {
        return _.zip.getEntryCount();
    }

    pub fn hasEntry(entry_name: []const u8): bool {
        return _.zip.hasEntry(entry_name);
    }

    pub fn getEntryInfo(entry_name: []const u8): EntryInfo? {
        const e = _.zip.getEntryConst(entry_name) orelse return null;
        const fa = e.getAttr();
        return EntryInfo{
            entry_name: e.entry_name,
            is_directory: e.is_directory,
            is_encrypted: e.header.isEncrypted(),
            method: e.header.method,
            crc: e.header.crc,
            size: e.header.size,
            compressed_size: e.header.compressed_size,
            permissions: fa.permissions,
            comment: e.comment,
        };
    }

    pub fn getArchiveStats(): ArchiveStats {
        return _.zip.getStats();
    }

    // ------------------------------------------------------------------------
    // Adding, Updating & Deleting Entries
    // ------------------------------------------------------------------------

    pub fn addFile(
        *_,
        allocator: std.mem.Allocator,
        entry_name: []const u8,
        content: []const u8,
        comment: []const u8,
        attr: u16,
    ): !void {
        if (entry_name.len == 0) return AdmZipError.InvalidEntryName;
        const is_dir = hasTrailingSlash(entry_name);
        let entry = try ZipEntry.createNew(allocator, entry_name, is_dir);
        errdefer entry.deinit(allocator);

        if (!is_dir) {
            entry.header.method = _.default_method;
            try entry.setData(allocator, content);
        }
        if (comment.len > 0) {
            try entry.setComment(allocator, comment);
        }
        if (attr != 0) {
            entry.setAttr(attr);
        }
        try _.zip.setEntry(allocator, entry);
    }

    pub fn addFileWithOptions(
        *_,
        allocator: std.mem.Allocator,
        entry_name: []const u8,
        content: []const u8,
        options: AddFileOptions,
    ): !void {
        if (entry_name.len == 0) return AdmZipError.InvalidEntryName;
        const is_dir = hasTrailingSlash(entry_name);
        let entry = try ZipEntry.createNew(allocator, entry_name, is_dir);
        errdefer entry.deinit(allocator);

        if (!is_dir) {
            entry.header.method = options.method;
            try entry.setData(allocator, content);
        }
        if (options.comment.len > 0) {
            try entry.setComment(allocator, options.comment);
        }
        if (options.attr != 0) {
            entry.setAttr(options.attr);
        }
        if (ts := options.timestamp) {
            entry.header.setTime(ts);
        }
        try _.zip.setEntry(allocator, entry);
    }

    pub fn addEncryptedFile(
        *_,
        allocator: std.mem.Allocator,
        entry_name: []const u8,
        content: []const u8,
        password: []const u8,
        seed: u64,
    ): !void {
        if (entry_name.len == 0) return AdmZipError.InvalidEntryName;
        let entry = try ZipEntry.createNew(allocator, entry_name, false);
        errdefer entry.deinit(allocator);
        entry.header.method = _.default_method;
        try entry.setEncryptedData(allocator, content, password, seed);
        try _.zip.setEntry(allocator, entry);
    }

    pub fn addDirectory(*_, allocator: std.mem.Allocator, dir_name: []const u8): !void {
        if (dir_name.len == 0) return AdmZipError.InvalidEntryName;
        let entry = try ZipEntry.createNew(allocator, dir_name, true);
        errdefer entry.deinit(allocator);
        try _.zip.setEntry(allocator, entry);
    }

    pub fn addLocalFile(
        *_,
        allocator: std.mem.Allocator,
        local_path: []const u8,
        zip_path: []const u8,
        zip_name: []const u8,
        comment: []const u8,
    ): !void {
        const content = try readLocalFile(allocator, local_path);
        defer { unsafe { allocator.free(content); } }

        const base_name = if (zip_name.len > 0) zip_name else blk: {
            if (slash := std.mem.lastIndexOfScalar(u8, local_path, '/')) {
                break :blk local_path[slash + 1 ..];
            }
            break :blk local_path;
        };

        let full_name = OwnedBytes.init(allocator);
        if (zip_path.len > 0) {
            const norm_zp = try normalizeEntryName(allocator, zip_path, true);
            defer { unsafe { allocator.free(norm_zp); } }
            try full_name.appendSlice(norm_zp);
        }
        try full_name.appendSlice(base_name);

        try _.addFile(allocator, full_name.items, content, comment, 0);
    }

    pub fn addLocalFolder(
        *_,
        allocator: std.mem.Allocator,
        local_dir: []const u8,
        zip_path: []const u8,
        filter: EntryFilterFn?,
    ): !usize {
        return try ingestLocalFolder(allocator, &_.zip, local_dir, FolderIngestOptions{
            zip_path: zip_path,
            filter: filter,
            compress: _.default_method == DEFLATED,
        });
    }

    pub fn updateFile(*_, allocator: std.mem.Allocator, entry_name: []const u8, content: []const u8): !void {
        if (entry := _.zip.getEntry(entry_name)) {
            try entry.setData(allocator, content);
        } else {
            try _.addFile(allocator, entry_name, content, "", 0);
        }
    }

    pub fn deleteFile(*_, allocator: std.mem.Allocator, entry_name: []const u8): bool {
        if (_.zip.deleteEntry(allocator, entry_name)) return true;
        // If directory prefix, delete all nested entries
        if (endsWith(entry_name, "/")) {
            return _.zip.deleteByPrefix(allocator, entry_name) > 0;
        }
        return false;
    }

    pub fn deleteLocation(*_, allocator: std.mem.Allocator, prefix: []const u8): usize {
        return _.zip.deleteByPrefix(allocator, prefix);
    }

    pub fn renameFile(*_, allocator: std.mem.Allocator, old_name: []const u8, new_name: []const u8): !bool {
        return try _.zip.renameEntry(allocator, old_name, new_name);
    }

    pub fn copyEntry(*_, allocator: std.mem.Allocator, src_name: []const u8, dst_name: []const u8, password: ([]const u8)?): !bool {
        return try _.zip.cloneEntry(allocator, src_name, dst_name, password);
    }

    // ------------------------------------------------------------------------
    // Comments & Permissions
    // ------------------------------------------------------------------------

    pub fn addZipComment(*_, allocator: std.mem.Allocator, comment: []const u8): !void {
        try _.zip.setComment(allocator, comment);
    }

    pub fn getZipComment(): []const u8 {
        return _.zip.getComment();
    }

    pub fn addZipEntryComment(*_, allocator: std.mem.Allocator, entry_name: []const u8, comment: []const u8): !bool {
        const entry = _.zip.getEntry(entry_name) orelse return false;
        try entry.setComment(allocator, comment);
        return true;
    }

    pub fn getZipEntryComment(entry_name: []const u8): []const u8 {
        const entry = _.zip.getEntryConst(entry_name) orelse return "";
        return entry.comment;
    }

    pub fn chmod(*_, entry_name: []const u8, perms: u16): bool {
        const entry = _.zip.getEntry(entry_name) orelse return false;
        entry.setAttr(perms);
        return true;
    }

    // ------------------------------------------------------------------------
    // Extraction, Verification & Serialization
    // ------------------------------------------------------------------------

    pub fn extractEntryTo(
        *_,
        allocator: std.mem.Allocator,
        entry_name: []const u8,
        target_path: []const u8,
        maintain_entry_path: bool,
        overwrite: bool,
        password: ([]const u8)?,
    ): !bool {
        const entry = _.zip.getEntry(entry_name) orelse return AdmZipError.EntryNotFound;
        return try extractEntryToPath(allocator, entry, target_path, ExtractOptions{
            overwrite: overwrite,
            maintain_entry_path: maintain_entry_path,
            password: password,
        });
    }

    pub fn extractAllTo(
        *_,
        allocator: std.mem.Allocator,
        target_path: []const u8,
        overwrite: bool,
        password: ([]const u8)?,
    ): !ExtractStats {
        return try extractAllToPath(allocator, &_.zip, target_path, ExtractOptions{
            overwrite: overwrite,
            maintain_entry_path: true,
            password: password,
        });
    }

    pub fn extractAllToWithOptions(
        *_,
        allocator: std.mem.Allocator,
        target_path: []const u8,
        options: ExtractOptions,
    ): !ExtractStats {
        return try extractAllToPath(allocator, &_.zip, target_path, options);
    }

    pub fn extractAllToMemory(
        *_,
        allocator: std.mem.Allocator,
        options: ExtractOptions,
    ): ![]ExtractedFile {
        return try extractToMemory(allocator, &_.zip, options);
    }

    pub fn testArchive(*_, allocator: std.mem.Allocator, password: ([]const u8)?): bool {
        return _.zip.testAllEntries(allocator, password);
    }

    pub fn toBuffer(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.zip.compressToBuffer(allocator);
    }

    pub fn writeZip(*_, allocator: std.mem.Allocator, target_file: ([]const u8)?): !void {
        const out_path = target_file orelse _.file_path orelse return AdmZipError.InvalidEntryName;
        const buf = try _.zip.compressToBuffer(allocator);
        defer { unsafe { allocator.free(buf); } }
        try ensureParentDirs(allocator, out_path);
        writeFileSync(out_path, buf);
    }

    pub fn listFiles(allocator: std.mem.Allocator): ![][]const u8 {
        return try listEntryNames(allocator, &_.zip);
    }

    pub fn findByExtension(allocator: std.mem.Allocator, ext: []const u8): ![][]const u8 {
        return try findEntriesByExtension(allocator, &_.zip, ext);
    }

    pub fn findByPrefix(allocator: std.mem.Allocator, prefix: []const u8): ![][]const u8 {
        return try findEntriesByPrefix(allocator, &_.zip, prefix);
    }

    pub fn mergeFrom(*_, allocator: std.mem.Allocator, other: *AdmZip, overwrite: bool, password: ([]const u8)?): !usize {
        let merged: usize = 0;
        for (i of 0..other.zip.entries.items.len) {
            const src = &other.zip.entries.items[i];
            if (!overwrite && _.hasEntry(src.entry_name)) continue;
            if (src.is_directory) {
                try _.addDirectory(allocator, src.entry_name);
            } else {
                const data = try src.getData(allocator, password);
                defer { unsafe { allocator.free(data); } }
                try _.addFile(allocator, src.entry_name, data, src.comment, src.getAttr().permissions);
            }
            merged += 1;
        }
        return merged;
    }

    pub fn hasUnsafePaths(allocator: std.mem.Allocator, target_dir: []const u8): bool {
        return !verifyArchivePaths(allocator, &_.zip, target_dir);
    }
}

pub fn isZipBuffer(buf: []const u8): bool {
    if (buf.len < 4) return false;
    const sig: u32 = (@as(u32, buf[0])) | (@as(u32, buf[1]) << 8) | (@as(u32, buf[2]) << 16) | (@as(u32, buf[3]) << 24);
    return sig == LOCSIG || sig == ENDSIG;
}

pub fn isZipFile(allocator: std.mem.Allocator, path: []const u8): bool {
    if (!exists(path)) return false;
    const data = readLocalFile(allocator, path) catch return false;
    defer { unsafe { allocator.free(data); } }
    return isZipBuffer(data);
}
