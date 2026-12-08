// goblin/src/pe/certificate_table.cp — PE Attribute Certificate Table (WIN_CERTIFICATE)

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { alignUp } from "./utils.cp";

pub const SIZEOF_ATTRIBUTE_CERTIFICATE_HEADER: usize = 8;

pub const WIN_CERT_REVISION_1_0: u16 = 0x0100;
pub const WIN_CERT_REVISION_2_0: u16 = 0x0200;

pub const WIN_CERT_TYPE_X509: u16 = 0x0001;
pub const WIN_CERT_TYPE_PKCS_SIGNED_DATA: u16 = 0x0002;
pub const WIN_CERT_TYPE_RESERVED_1: u16 = 0x0003;
pub const WIN_CERT_TYPE_TS_STACK_SIGNED: u16 = 0x0004;

pub struct AttributeCertificate {
    pub length: u32;
    pub revision: u16;
    pub certificate_type: u16;
    pub certificate: []const u8;

    pub fn isPkcsSignedData(): bool {
        return _.certificate_type == WIN_CERT_TYPE_PKCS_SIGNED_DATA;
    }

    pub fn isX509(): bool {
        return _.certificate_type == WIN_CERT_TYPE_X509;
    }
}

/// Parses all `WIN_CERTIFICATE` records from the PE Security Data Directory.
/// Note: The Certificate Table `virtual_address` is a raw file offset (not an RVA).
pub fn parseCertificates(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    dd: DataDirectory,
): !std.ArrayListUnmanaged(AttributeCertificate) {
    let out = std.ArrayListUnmanaged(AttributeCertificate).empty;
    errdefer out.deinit(allocator);

    const start: usize = @as(usize, dd.virtual_address);
    const end = try checkedAdd(start, @as(usize, dd.size));
    if (end > bytes.len) return GoblinError.BufferTooShort;

    let cur: usize = start + 0;
    while (cur + SIZEOF_ATTRIBUTE_CERTIFICATE_HEADER <= end) {
        const entry_start = cur;
        const length = try greadU32(bytes, *cur, LE);
        const revision = try greadU16(bytes, *cur, LE);
        const cert_type = try greadU16(bytes, *cur, LE);
        if (length < SIZEOF_ATTRIBUTE_CERTIFICATE_HEADER) return GoblinError.Malformed;
        const entry_end = try checkedAdd(entry_start, @as(usize, length));
        if (entry_end > end) return GoblinError.BufferTooShort;

        out.append(allocator, AttributeCertificate{
            length: length,
            revision: revision,
            certificate_type: cert_type,
            certificate: bytes[cur..entry_end],
        }) catch return GoblinError.OutOfMemory;

        // Certificates are 8-byte aligned
        cur = alignUp(entry_end, 8);
    }

    return out;
}
