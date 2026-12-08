// Type definitions for CP

import { exists, writeFileSync } from "cap:fs";
import { endsWith, startsWith } from "cap:ascii";
import { AdmZipError, errorDescription, STORED, DEFLATED, SHRUNK, REDUCED1, REDUCED2, REDUCED3, REDUCED4, IMPLODED, ENHANCED_DEFLATED, PKWARE_IMPLODED, BZIP2, LZMA, AES_ENCRYPT, FLG_ENC, FLG_DESC, FLG_EFS, LOCSIG, CENSIG, ENDSIG, END64SIG, ZIP64SIG, LOCHDR, CENHDR, ENDHDR, END64HDR, ZIP64HDR, ID_ZIP64, UNICODE_PATH_EXTRA, EXTENDED_TIMESTAMP_EXTRA, DEFAULT_FILE_PERM, DEFAULT_DIR_PERM, FileAttr, DosDateTime, decodeDosTime, encodeDosTime, defaultDosTimestamp, crc32, canonicalPath, sanitizePath, normalizeEntryName, ensureParentDirs, makeDirRecursive, writeFileTo, readLocalFile, hasTrailingSlash } from "./util.cp";
import { deflateBuffer, inflateBuffer, ZipCryptoKeys, ZipCryptoHeaderInfo, zipCryptoDecrypt, zipCryptoEncrypt, verifyZipCryptoPassword } from "./methods.cp";
import { MainHeader, DataHeader, EntryHeader } from "./headers.cp";
import { ZipEntry } from "./zip_entry.cp";
import { ZipFile, ArchiveStats } from "./zip_file.cp";
import { EntryFilterFn, ExtractOptions, ExtractStats, ExtractedFile, FolderIngestOptions, checkPathSafety, extractEntryToPath, extractAllToPath, extractToMemory, freeExtractedFiles, verifyArchivePaths, ingestLocalFolder, listEntryNames, findEntriesByExtension, findEntriesByPrefix } from "./extract.cp";
export class AdmZipOptions {
    no_sort: bool,
    default_method: u16,
}

export class AddFileOptions {
    comment: &[]u8,
    attr: u16,
    method: u16,
    timestamp: DosDateTime?,
}

export class EntryInfo {
    entry_name: &[]u8,
    is_directory: bool,
    is_encrypted: bool,
    method: u16,
    crc: u32,
    size: u64,
    compressed_size: u64,
    permissions: u16,
    comment: &[]u8,
}

export class AdmZip {
    zip: ZipFile,
    file_path: ([]u8)?,
    default_method: u16,
    fn init(allocator: std.mem.Allocator): !AdmZip;
    fn initWithOptions(allocator: std.mem.Allocator, options: AdmZipOptions): !AdmZip;
    fn initFromBuffer(allocator: std.mem.Allocator, buf: &[]u8): !AdmZip;
    fn initFromFile(allocator: std.mem.Allocator, path: &[]u8): !AdmZip;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn readFile(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, password: (&[]u8)?): !([]u8)?;
    fn readAsText(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, password: (&[]u8)?): ![]u8;
    fn getEntry(_: auto, entry_name: &[]u8): (&mut ZipEntry)?;
    fn getEntryConst(entry_name: &[]u8): (&ZipEntry)?;
    fn getEntries(): &[]ZipEntry;
    fn getEntryCount(): usize;
    fn hasEntry(entry_name: &[]u8): bool;
    fn getEntryInfo(entry_name: &[]u8): EntryInfo?;
    fn getArchiveStats(): ArchiveStats;
    fn addFile(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, content: &[]u8, comment: &[]u8, attr: u16): !void;
    fn addFileWithOptions(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, content: &[]u8, options: AddFileOptions): !void;
    fn addEncryptedFile(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, content: &[]u8, password: &[]u8, seed: u64): !void;
    fn addDirectory(_: auto, allocator: std.mem.Allocator, dir_name: &[]u8): !void;
    fn addLocalFile(_: auto, allocator: std.mem.Allocator, local_path: &[]u8, zip_path: &[]u8, zip_name: &[]u8, comment: &[]u8): !void;
    fn addLocalFolder(_: auto, allocator: std.mem.Allocator, local_dir: &[]u8, zip_path: &[]u8, filter: EntryFilterFn?): !usize;
    fn updateFile(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, content: &[]u8): !void;
    fn deleteFile(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8): bool;
    fn deleteLocation(_: auto, allocator: std.mem.Allocator, prefix: &[]u8): usize;
    fn renameFile(_: auto, allocator: std.mem.Allocator, old_name: &[]u8, new_name: &[]u8): !bool;
    fn copyEntry(_: auto, allocator: std.mem.Allocator, src_name: &[]u8, dst_name: &[]u8, password: (&[]u8)?): !bool;
    fn addZipComment(_: auto, allocator: std.mem.Allocator, comment: &[]u8): !void;
    fn getZipComment(): &[]u8;
    fn addZipEntryComment(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, comment: &[]u8): !bool;
    fn getZipEntryComment(entry_name: &[]u8): &[]u8;
    fn chmod(_: auto, entry_name: &[]u8, perms: u16): bool;
    fn extractEntryTo(_: auto, allocator: std.mem.Allocator, entry_name: &[]u8, target_path: &[]u8, maintain_entry_path: bool, overwrite: bool, password: (&[]u8)?): !bool;
    fn extractAllTo(_: auto, allocator: std.mem.Allocator, target_path: &[]u8, overwrite: bool, password: (&[]u8)?): !ExtractStats;
    fn extractAllToWithOptions(_: auto, allocator: std.mem.Allocator, target_path: &[]u8, options: ExtractOptions): !ExtractStats;
    fn extractAllToMemory(_: auto, allocator: std.mem.Allocator, options: ExtractOptions): ![]ExtractedFile;
    fn testArchive(_: auto, allocator: std.mem.Allocator, password: (&[]u8)?): bool;
    fn toBuffer(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn writeZip(_: auto, allocator: std.mem.Allocator, target_file: (&[]u8)?): !void;
    fn listFiles(allocator: std.mem.Allocator): ![]&[]u8;
    fn findByExtension(allocator: std.mem.Allocator, ext: &[]u8): ![]&[]u8;
    fn findByPrefix(allocator: std.mem.Allocator, prefix: &[]u8): ![]&[]u8;
    fn mergeFrom(_: auto, allocator: std.mem.Allocator, other: &mut AdmZip, overwrite: bool, password: (&[]u8)?): !usize;
    fn hasUnsafePaths(allocator: std.mem.Allocator, target_dir: &[]u8): bool;
}

export fn isZipBuffer(buf: &[]u8): bool;
export fn isZipFile(allocator: std.mem.Allocator, path: &[]u8): bool;
