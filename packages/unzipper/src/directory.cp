const std = @import("std");
import { readU16LE, readU32LE, readU64LE } from "cap:bin";
import { findEocdOffsetSimd, inflateRaw, copyStoredSimd } from "cap:pack";
import { Decrypt, crc32Bytes } from "./decrypt.cp";
import {
    ZIP_LOCAL_FILE_SIG, ZIP_CENTRAL_DIR_SIG, ZIP_EOCD_SIG,
    ZIP_ZIP64_EOCD_SIG, ZIP_ZIP64_LOC_SIG,
    FLAG_ENCRYPTED, FLAG_DATA_DESCRIPTOR, FLAG_UTF8,
    METHOD_STORE, METHOD_DEFLATE,
    DosDateTime, parseDateTime, Zip64Extra, EntrySizeVars, parseExtraField,
    PullStream, CrxHeader, parseCrxHeader,
} from "./parse_helpers.cp";

pub err UnzipperError {
    InvalidArchive,
    InvalidSignature,
    InvalidZip64Locator,
    InvalidZip64Record,
    TruncatedHeader,
    TruncatedEntryData,
    UnsupportedCompressionMethod,
    MissingPassword,
    BadPassword,
    CrcMismatch,
    EntryNotFound,
    UnsafePath,
}

pub enum EntryType {
    File,
    Directory,
    SymbolicLink,
}

pub struct OpenOptions {
    pub crx: bool = false,
    pub verify_crc: bool = true,
}

pub struct CentralDirectoryEntry {
    pub version_made_by: u16,
    pub version_needed: u16,
    pub flags: u16,
    pub compression_method: u16,
    pub last_modified_time: u16,
    pub last_modified_date: u16,
    pub last_modified_datetime: DosDateTime,
    pub crc32: u32,
    pub compressed_size: u64,
    pub uncompressed_size: u64,
    pub file_name_length: u16,
    pub extra_field_length: u16,
    pub file_comment_length: u16,
    pub disk_number: u16,
    pub internal_file_attributes: u16,
    pub external_file_attributes: u32,
    pub offset_to_local_file_header: u64,
    pub path: []const u8,
    pub comment: []const u8,
    pub is_unicode: bool,
    pub entry_type: EntryType,
    pub extra: Zip64Extra,

    pub fn isEncrypted(): bool {
        return (_.flags & FLAG_ENCRYPTED) != 0;
    }

    pub fn hasDataDescriptor(): bool {
        return (_.flags & FLAG_DATA_DESCRIPTOR) != 0;
    }

    pub fn buffer(allocator: std.mem.Allocator, archive: []const u8, password: ([]const u8)?, verify_crc: bool): ![]u8 {
        return try extractEntryData(
            allocator,
            archive,
            @intCast(_.offset_to_local_file_header),
            _.compressed_size,
            _.uncompressed_size,
            _.compression_method,
            _.flags,
            _.crc32,
            _.last_modified_time,
            password,
            verify_crc,
        );
    }
}

pub struct CentralDirectory {
    pub disk_number: u32,
    pub disk_start: u32,
    pub number_of_records_on_disk: u64,
    pub number_of_records: u64,
    pub size_of_central_directory: u64,
    pub offset_to_start_of_central_directory: u64,
    pub comment: []const u8,
    pub crx_header: CrxHeader? = null,
    pub files: std.ArrayList(CentralDirectoryEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.files.deinit(allocator);
    }

    pub fn findByPath(target_path: []const u8): (*const CentralDirectoryEntry)? {
        let i: usize = 0;
        const items = _.files.items;
        while (i < items.len) : (i += 1) {
            if (std.mem.eql(u8, items[i].path, target_path)) return &items[i];
        }
        return null;
    }
}

pub fn extractEntryData(
    allocator: std.mem.Allocator,
    archive: []const u8,
    local_header_offset: usize,
    compressed_size: u64,
    uncompressed_size: u64,
    compression_method: u16,
    flags: u16,
    expected_crc32: u32,
    last_mod_time: u16,
    password: ([]const u8)?,
    verify_crc: bool,
): ![]u8 {
    if (local_header_offset + 30 > archive.len) return error.TruncatedHeader;
    const sig = readU32LE(archive, local_header_offset) ?? return error.TruncatedHeader;
    if (sig != ZIP_LOCAL_FILE_SIG) return error.InvalidSignature;

    const fname_len: usize = @intCast(readU16LE(archive, local_header_offset + 26) ?? return error.TruncatedHeader);
    const extra_len: usize = @intCast(readU16LE(archive, local_header_offset + 28) ?? return error.TruncatedHeader);
    const data_start = local_header_offset + 30 + fname_len + extra_len;
    const comp_len: usize = @intCast(compressed_size);
    if (data_start + comp_len > archive.len) return error.TruncatedEntryData;

    const raw_slice = archive[data_start .. data_start + comp_len];
    let payload: []const u8 = raw_slice;
    let decrypted_buf: ([]u8)? = null;
    defer if (db := decrypted_buf) unsafe { allocator.free(db); }

    if ((flags & FLAG_ENCRYPTED) != 0) {
        const pw = password ?? return error.MissingPassword;
        if (raw_slice.len < 12) return error.TruncatedEntryData;
        let decryptor = Decrypt.withPassword(pw);
        const check_byte: u8 = if ((flags & FLAG_DATA_DESCRIPTOR) != 0)
            @intCast((last_mod_time >> 8) & 0xFF)
        else
            @intCast((expected_crc32 >> 24) & 0xFF);
        if (!decryptor.verifyAndConsumeHeader(raw_slice[0..12], check_byte)) {
            return error.BadPassword;
        }
        const dec_slice = try decryptor.decryptAlloc(allocator, raw_slice[12..]);
        decrypted_buf = dec_slice;
        payload = dec_slice;
    }

    let out: []u8 = undefined;
    if (compression_method == METHOD_STORE) {
        out = try unsafe { allocator.alloc(u8, payload.len) };
        copyStoredSimd(out, payload);
    } else if (compression_method == METHOD_DEFLATE) {
        const inf = inflateRaw(payload) ?? return error.TruncatedEntryData;
        defer { unsafe { std.heap.page_allocator.free(inf); } }
        out = try unsafe { allocator.dupe(u8, inf) };
    } else {
        return error.UnsupportedCompressionMethod;
    }
    errdefer { unsafe { allocator.free(out); } }

    if (verify_crc && uncompressed_size != 0 && expected_crc32 != 0) {
        const actual_crc = crc32Bytes(out);
        if (actual_crc != expected_crc32) return error.CrcMismatch;
    }
    return out;
}

pub fn openBuffer(allocator: std.mem.Allocator, data: []const u8, options: OpenOptions): !CentralDirectory {
    let crx_hdr: CrxHeader? = null;
    let start_offset: usize = 0;
    if (options.crx) {
        if (hdr := parseCrxHeader(data)) {
            crx_hdr = hdr;
            start_offset = hdr.size;
        }
    }

    const eocd_pos = findEocdOffsetSimd(data) ?? return error.InvalidArchive;
    if (eocd_pos + 22 > data.len) return error.TruncatedHeader;

    let disk_number: u32 = @intCast(readU16LE(data, eocd_pos + 4) ?? return error.TruncatedHeader);
    let disk_start: u32 = @intCast(readU16LE(data, eocd_pos + 6) ?? return error.TruncatedHeader);
    let records_on_disk: u64 = @intCast(readU16LE(data, eocd_pos + 8) ?? return error.TruncatedHeader);
    let total_records: u64 = @intCast(readU16LE(data, eocd_pos + 10) ?? return error.TruncatedHeader);
    let cd_size: u64 = @intCast(readU32LE(data, eocd_pos + 12) ?? return error.TruncatedHeader);
    let cd_offset: u64 = @intCast(readU32LE(data, eocd_pos + 16) ?? return error.TruncatedHeader);
    const comment_len: usize = @intCast(readU16LE(data, eocd_pos + 20) ?? return error.TruncatedHeader);

    let comment: []const u8 = "";
    if (comment_len > 0 && eocd_pos + 22 + comment_len <= data.len) {
        comment = data[eocd_pos + 22 .. eocd_pos + 22 + comment_len];
    }

    if (disk_number == 0xFFFF || total_records == 0xFFFF || cd_offset == 0xFFFFFFFF) {
        if (eocd_pos < 20) return error.InvalidZip64Locator;
        const loc_pos = eocd_pos - 20;
        const loc_sig = readU32LE(data, loc_pos) ?? return error.InvalidZip64Locator;
        if (loc_sig != ZIP_ZIP64_LOC_SIG) return error.InvalidZip64Locator;
        const z64_off: usize = @intCast(readU64LE(data, loc_pos + 8) ?? return error.InvalidZip64Locator);
        if (z64_off + 56 > data.len) return error.InvalidZip64Record;
        const z64_sig = readU32LE(data, z64_off) ?? return error.InvalidZip64Record;
        if (z64_sig != ZIP_ZIP64_EOCD_SIG) return error.InvalidZip64Record;

        disk_number = readU32LE(data, z64_off + 16) ?? return error.InvalidZip64Record;
        disk_start = readU32LE(data, z64_off + 20) ?? return error.InvalidZip64Record;
        records_on_disk = readU64LE(data, z64_off + 24) ?? return error.InvalidZip64Record;
        total_records = readU64LE(data, z64_off + 32) ?? return error.InvalidZip64Record;
        cd_size = readU64LE(data, z64_off + 40) ?? return error.InvalidZip64Record;
        cd_offset = readU64LE(data, z64_off + 48) ?? return error.InvalidZip64Record;
    } else {
        cd_offset += @as(u64, start_offset);
    }

    let dir = CentralDirectory{
        disk_number: disk_number,
        disk_start: disk_start,
        number_of_records_on_disk: records_on_disk,
        number_of_records: total_records,
        size_of_central_directory: cd_size,
        offset_to_start_of_central_directory: cd_offset,
        comment: comment,
        crx_header: crx_hdr,
    };
    errdefer dir.deinit(allocator);

    const cd_start: usize = @intCast(cd_offset);
    if (cd_start > data.len) return error.TruncatedHeader;
    let ps = PullStream.init(data[cd_start..]);

    let rec_i: u64 = 0;
    while (rec_i < total_records) : (rec_i += 1) {
        const hdr = ps.pull(46) ?? return error.TruncatedHeader;
        const sig = readU32LE(hdr, 0) ?? return error.TruncatedHeader;
        if (sig != ZIP_CENTRAL_DIR_SIG) return error.InvalidSignature;

        const ver_made = readU16LE(hdr, 4) ?? return error.TruncatedHeader;
        const ver_need = readU16LE(hdr, 6) ?? return error.TruncatedHeader;
        const flags = readU16LE(hdr, 8) ?? return error.TruncatedHeader;
        const method = readU16LE(hdr, 10) ?? return error.TruncatedHeader;
        const mod_time = readU16LE(hdr, 12) ?? return error.TruncatedHeader;
        const mod_date = readU16LE(hdr, 14) ?? return error.TruncatedHeader;
        const crc = readU32LE(hdr, 16) ?? return error.TruncatedHeader;
        const comp_sz = readU32LE(hdr, 20) ?? return error.TruncatedHeader;
        const uncomp_sz = readU32LE(hdr, 24) ?? return error.TruncatedHeader;
        const fname_len = readU16LE(hdr, 28) ?? return error.TruncatedHeader;
        const extra_len = readU16LE(hdr, 30) ?? return error.TruncatedHeader;
        const cmt_len = readU16LE(hdr, 32) ?? return error.TruncatedHeader;
        const dnum = readU16LE(hdr, 34) ?? return error.TruncatedHeader;
        const int_attr = readU16LE(hdr, 36) ?? return error.TruncatedHeader;
        const ext_attr = readU32LE(hdr, 38) ?? return error.TruncatedHeader;
        const loc_off = readU32LE(hdr, 42) ?? return error.TruncatedHeader;

        const fname_bytes = ps.pull(@intCast(fname_len)) ?? return error.TruncatedHeader;
        const extra_bytes = ps.pull(@intCast(extra_len)) ?? return error.TruncatedHeader;
        const cmt_bytes = ps.pull(@intCast(cmt_len)) ?? return error.TruncatedHeader;

        let sz_vars = EntrySizeVars{
            uncompressed_size: @as(u64, uncomp_sz),
            compressed_size: @as(u64, comp_sz),
            offset_to_local_file_header: @as(u64, loc_off),
        };
        const extra = parseExtraField(extra_bytes, &sz_vars);
        const final_off = sz_vars.offset_to_local_file_header + @as(u64, start_offset);
        const final_path = extra.unicode_path ?? fname_bytes;

        let etype = EntryType.File;
        if (sz_vars.uncompressed_size == 0 && final_path.len > 0 &&
            (final_path[final_path.len - 1] == '/' || final_path[final_path.len - 1] == '\\')) {
            etype = EntryType.Directory;
        } else if (((ext_attr >> 16) & 0xF000) == 0xA000) {
            etype = EntryType.SymbolicLink;
        }

        try dir.files.append(allocator, CentralDirectoryEntry{
            version_made_by: ver_made,
            version_needed: ver_need,
            flags: flags,
            compression_method: method,
            last_modified_time: mod_time,
            last_modified_date: mod_date,
            last_modified_datetime: parseDateTime(mod_date, mod_time),
            crc32: crc,
            compressed_size: sz_vars.compressed_size,
            uncompressed_size: sz_vars.uncompressed_size,
            file_name_length: fname_len,
            extra_field_length: extra_len,
            file_comment_length: cmt_len,
            disk_number: dnum,
            internal_file_attributes: int_attr,
            external_file_attributes: ext_attr,
            offset_to_local_file_header: final_off,
            path: final_path,
            comment: cmt_bytes,
            is_unicode: (flags & FLAG_UTF8) != 0,
            entry_type: etype,
            extra: extra,
        });
    }
    return dir;
}
