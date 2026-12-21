// Source: npm/unzipper@0.12.5 (https://github.com/ZJONSSON/node-unzipper, MIT) | Upstream LOC: 1284 -> CP LOC: 1063 (82.8%)
const std = @import("std");
import { readU16LE, readU32LE, writeU16LE, writeU32LE } from "cap:bin";
import { deflateRaw } from "cap:pack";
import { Decrypt, crc32Update, crc32Bytes, encryptZipPayload } from "./decrypt.cp";
import {
    ZIP_LOCAL_FILE_SIG, ZIP_DATA_DESC_SIG, ZIP_CENTRAL_DIR_SIG, ZIP_EOCD_SIG,
    ZIP_ZIP64_EOCD_SIG, ZIP_ZIP64_LOC_SIG, CRX_MAGIC_SIG,
    FLAG_ENCRYPTED, FLAG_DATA_DESCRIPTOR, FLAG_UTF8, METHOD_STORE, METHOD_DEFLATE,
    DosDateTime, parseDateTime, encodeDateTime, Zip64Extra, EntrySizeVars,
    parseExtraField, PullStream, CrxHeader, parseCrxHeader,
    isSafeExtractPath, normalizeSafeEntryPath,
} from "./parse_helpers.cp";
import {
    UnzipperError, EntryType, OpenOptions, CentralDirectoryEntry, CentralDirectory,
    extractEntryData, openBuffer,
} from "./directory.cp";

export { Decrypt, crc32Update, crc32Bytes, encryptZipPayload } from "./decrypt.cp";
export {
    ZIP_LOCAL_FILE_SIG, ZIP_DATA_DESC_SIG, ZIP_CENTRAL_DIR_SIG, ZIP_EOCD_SIG,
    ZIP_ZIP64_EOCD_SIG, ZIP_ZIP64_LOC_SIG, CRX_MAGIC_SIG,
    FLAG_ENCRYPTED, FLAG_DATA_DESCRIPTOR, FLAG_UTF8, METHOD_STORE, METHOD_DEFLATE,
    DosDateTime, parseDateTime, encodeDateTime, Zip64Extra, EntrySizeVars,
    parseExtraField, PullStream, CrxHeader, parseCrxHeader,
    isSafeExtractPath, normalizeSafeEntryPath,
} from "./parse_helpers.cp";
export {
    UnzipperError, EntryType, OpenOptions, CentralDirectoryEntry, CentralDirectory,
    extractEntryData, openBuffer,
} from "./directory.cp";
export {
    ExtractOptions, ExtractedFile, ExtractResult, normalizeEntrySlashes,
    extractToMemory, extractToDir,
} from "./extract.cp";

pub struct ParseOptions {
    pub password: ([]const u8)? = null,
    pub verify_crc: bool = true,
    pub crx: bool = false,
}

pub struct ParsedEntry {
    pub path: []const u8,
    pub entry_type: EntryType,
    pub compression_method: u16,
    pub flags: u16,
    pub crc32: u32,
    pub compressed_size: u64,
    pub uncompressed_size: u64,
    pub last_modified_datetime: DosDateTime,
    pub is_unicode: bool,
    pub content: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.content); }
    }
}

pub struct ParseResult {
    pub entries: std.ArrayList(ParsedEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(allocator);
        }
        _.entries.deinit(allocator);
    }
}

pub fn parse(allocator: std.mem.Allocator, data: []const u8, options: ParseOptions): !ParseResult {
    let result = ParseResult{};
    errdefer result.deinit(allocator);

    let start_off: usize = 0;
    if (options.crx) {
        if (hdr := parseCrxHeader(data)) start_off = hdr.size;
    }
    let ps = PullStream.init(data[start_off..]);

    while (ps.remaining() >= 4) {
        const sig_bytes = ps.peek(4) ?? break;
        const sig = readU32LE(sig_bytes, 0) ?? break;
        if (sig == ZIP_CENTRAL_DIR_SIG || sig == ZIP_EOCD_SIG) break;
        if (sig != ZIP_LOCAL_FILE_SIG) return error.InvalidSignature;

        const local_off = start_off + ps.offset;
        const hdr = ps.pull(30) ?? return error.TruncatedHeader;
        const flags = readU16LE(hdr, 6) ?? return error.TruncatedHeader;
        const method = readU16LE(hdr, 8) ?? return error.TruncatedHeader;
        const mod_time = readU16LE(hdr, 10) ?? return error.TruncatedHeader;
        const mod_date = readU16LE(hdr, 12) ?? return error.TruncatedHeader;
        let crc = readU32LE(hdr, 14) ?? return error.TruncatedHeader;
        const comp_sz_32 = readU32LE(hdr, 18) ?? return error.TruncatedHeader;
        const uncomp_sz_32 = readU32LE(hdr, 22) ?? return error.TruncatedHeader;
        const fname_len = readU16LE(hdr, 26) ?? return error.TruncatedHeader;
        const extra_len = readU16LE(hdr, 28) ?? return error.TruncatedHeader;

        const fname = ps.pull(@intCast(fname_len)) ?? return error.TruncatedHeader;
        const extra_bytes = ps.pull(@intCast(extra_len)) ?? return error.TruncatedHeader;

        let sz_vars = EntrySizeVars{
            uncompressed_size: @as(u64, uncomp_sz_32),
            compressed_size: @as(u64, comp_sz_32),
            offset_to_local_file_header: @as(u64, local_off),
        };
        const extra = parseExtraField(extra_bytes, &sz_vars);
        const entry_path = extra.unicode_path ?? fname;

        const comp_len: usize = @intCast(sz_vars.compressed_size);
        if (!ps.skip(comp_len)) return error.TruncatedEntryData;

        if ((flags & FLAG_DATA_DESCRIPTOR) != 0 && ps.remaining() >= 12) {
            if (peek4 := ps.peek(4)) {
                if ((readU32LE(peek4, 0) ?? 0) == ZIP_DATA_DESC_SIG) {
                    * = ps.skip(4);
                }
            }
            if (dd := ps.pull(12)) {
                crc = readU32LE(dd, 0) ?? crc;
                sz_vars.compressed_size = @as(u64, readU32LE(dd, 4) ?? 0);
                sz_vars.uncompressed_size = @as(u64, readU32LE(dd, 8) ?? 0);
            }
        }

        const content = try extractEntryData(
            allocator,
            data,
            local_off,
            sz_vars.compressed_size,
            sz_vars.uncompressed_size,
            method,
            flags,
            crc,
            mod_time,
            options.password,
            options.verify_crc,
        );
        errdefer { unsafe { allocator.free(content); } }

        const etype = if (sz_vars.uncompressed_size == 0 && entry_path.len > 0 &&
            (entry_path[entry_path.len - 1] == '/' || entry_path[entry_path.len - 1] == '\\'))
            EntryType.Directory
        else
            EntryType.File;

        try result.entries.append(allocator, ParsedEntry{
            path: entry_path,
            entry_type: etype,
            compression_method: method,
            flags: flags,
            crc32: crc,
            compressed_size: sz_vars.compressed_size,
            uncompressed_size: sz_vars.uncompressed_size,
            last_modified_datetime: parseDateTime(mod_date, mod_time),
            is_unicode: (flags & FLAG_UTF8) != 0,
            content: content,
        });
    }
    return result;
}

pub fn parseOne(allocator: std.mem.Allocator, data: []const u8, target_path: []const u8, options: ParseOptions): ![]u8 {
    let dir = try openBuffer(allocator, data, OpenOptions{ crx: options.crx, verify_crc: options.verify_crc });
    defer dir.deinit(allocator);
    if (entry := dir.findByPath(target_path)) {
        return try entry.buffer(allocator, data, options.password, options.verify_crc);
    }
    return error.EntryNotFound;
}

pub struct ZipEntrySpec {
    pub path: []const u8,
    pub content: []const u8,
    pub compress: bool = false,
    pub password: ([]const u8)? = null,
    pub mod_date: u16 = 0x5421,
    pub mod_time: u16 = 0x6000,
}

fn appendU16LE(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), v: u16): !void {
    let tmp: [2]u8 = undefined;
    * = writeU16LE(&tmp, 0, v);
    try buf.appendSlice(allocator, &tmp);
}

fn appendU32LE(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), v: u32): !void {
    let tmp: [4]u8 = undefined;
    * = writeU32LE(&tmp, 0, v);
    try buf.appendSlice(allocator, &tmp);
}

pub fn buildZipBuffer(allocator: std.mem.Allocator, specs: []const ZipEntrySpec): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let cd: std.ArrayList(u8) = .empty;
    defer cd.deinit(allocator);

    let i: usize = 0;
    while (i < specs.len) : (i += 1) {
        const s = specs[i];
        const local_off: u32 = @intCast(out.items.len);
        const crc = crc32Bytes(s.content);
        let method: u16 = METHOD_STORE;
        let flags: u16 = FLAG_UTF8;

        let comp_owned: ([]u8)? = null;
        defer if (co := comp_owned) unsafe { allocator.free(co); }
        let body: []const u8 = s.content;
        if (s.compress && s.content.len > 0) {
            method = METHOD_DEFLATE;
            const cdata = deflateRaw(s.content, 6);
            comp_owned = cdata;
            body = cdata;
        }

        let enc_owned: ([]u8)? = null;
        defer if (eo := enc_owned) unsafe { allocator.free(eo); }
        if (pw := s.password) {
            flags = flags | FLAG_ENCRYPTED;
            const check_byte: u8 = @intCast((crc >> 24) & 0xFF);
            const edata = try encryptZipPayload(allocator, pw, body, check_byte);
            enc_owned = edata;
            body = edata;
        }

        // Local File Header
        try appendU32LE(allocator, &out, ZIP_LOCAL_FILE_SIG);
        try appendU16LE(allocator, &out, 20);
        try appendU16LE(allocator, &out, flags);
        try appendU16LE(allocator, &out, method);
        try appendU16LE(allocator, &out, s.mod_time);
        try appendU16LE(allocator, &out, s.mod_date);
        try appendU32LE(allocator, &out, crc);
        try appendU32LE(allocator, &out, @intCast(body.len));
        try appendU32LE(allocator, &out, @intCast(s.content.len));
        try appendU16LE(allocator, &out, @intCast(s.path.len));
        try appendU16LE(allocator, &out, 0);
        try out.appendSlice(allocator, s.path);
        try out.appendSlice(allocator, body);

        // Central Directory Header
        try appendU32LE(allocator, &cd, ZIP_CENTRAL_DIR_SIG);
        try appendU16LE(allocator, &cd, 20);
        try appendU16LE(allocator, &cd, 20);
        try appendU16LE(allocator, &cd, flags);
        try appendU16LE(allocator, &cd, method);
        try appendU16LE(allocator, &cd, s.mod_time);
        try appendU16LE(allocator, &cd, s.mod_date);
        try appendU32LE(allocator, &cd, crc);
        try appendU32LE(allocator, &cd, @intCast(body.len));
        try appendU32LE(allocator, &cd, @intCast(s.content.len));
        try appendU16LE(allocator, &cd, @intCast(s.path.len));
        try appendU16LE(allocator, &cd, 0);
        try appendU16LE(allocator, &cd, 0);
        try appendU16LE(allocator, &cd, 0);
        try appendU16LE(allocator, &cd, 0);
        try appendU32LE(allocator, &cd, 0);
        try appendU32LE(allocator, &cd, local_off);
        try cd.appendSlice(allocator, s.path);
    }

    const cd_off: u32 = @intCast(out.items.len);
    const cd_sz: u32 = @intCast(cd.items.len);
    try out.appendSlice(allocator, cd.items);

    // EOCD
    try appendU32LE(allocator, &out, ZIP_EOCD_SIG);
    try appendU16LE(allocator, &out, 0);
    try appendU16LE(allocator, &out, 0);
    try appendU16LE(allocator, &out, @intCast(specs.len));
    try appendU16LE(allocator, &out, @intCast(specs.len));
    try appendU32LE(allocator, &out, cd_sz);
    try appendU32LE(allocator, &out, cd_off);
    try appendU16LE(allocator, &out, 0);

    return try out.toOwnedSlice(allocator);
}
