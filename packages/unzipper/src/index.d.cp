// Type definitions for CP

import { readU16LE, readU32LE, writeU16LE, writeU32LE } from "cap:bin";
import { deflateRaw } from "cap:pack";
import { Decrypt, crc32Update, crc32Bytes, encryptZipPayload } from "./decrypt.cp";
import { ZIP_LOCAL_FILE_SIG, ZIP_DATA_DESC_SIG, ZIP_CENTRAL_DIR_SIG, ZIP_EOCD_SIG, ZIP_ZIP64_EOCD_SIG, ZIP_ZIP64_LOC_SIG, CRX_MAGIC_SIG, FLAG_ENCRYPTED, FLAG_DATA_DESCRIPTOR, FLAG_UTF8, METHOD_STORE, METHOD_DEFLATE, DosDateTime, parseDateTime, encodeDateTime, Zip64Extra, EntrySizeVars, parseExtraField, PullStream, CrxHeader, parseCrxHeader, isSafeExtractPath, normalizeSafeEntryPath } from "./parse_helpers.cp";
import { UnzipperError, EntryType, OpenOptions, CentralDirectoryEntry, CentralDirectory, extractEntryData, openBuffer } from "./directory.cp";
export class ParseOptions {
    password: (&[]u8)?,
    verify_crc: bool,
    crx: bool,
}

export class ParsedEntry {
    path: &[]u8,
    entry_type: EntryType,
    compression_method: u16,
    flags: u16,
    crc32: u32,
    compressed_size: u64,
    uncompressed_size: u64,
    last_modified_datetime: DosDateTime,
    is_unicode: bool,
    content: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParseResult {
    entries: std.ArrayList(ParsedEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParseResult;
export fn parseOne(allocator: std.mem.Allocator, data: &[]u8, target_path: &[]u8, options: ParseOptions): ![]u8;
export class ZipEntrySpec {
    path: &[]u8,
    content: &[]u8,
    compress: bool,
    password: (&[]u8)?,
    mod_date: u16,
    mod_time: u16,
}

export fn appendU16LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u16): !void;
export fn appendU32LE(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), v: u32): !void;
export fn buildZipBuffer(allocator: std.mem.Allocator, specs: &[]ZipEntrySpec): ![]u8;
