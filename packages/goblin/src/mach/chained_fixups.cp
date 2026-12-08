// goblin/src/mach/chained_fixups.cp — Mach-O Chained Fixups, Function Starts, Data-In-Code, and Thread States

import { GoblinError } from "../error.cp";
import { Endian, LE, preadU16, preadU32, greadU16, greadU32, greadU64, greadUleb128, preadCStr, checkedAdd } from "../container.cp";

// Chained fixup pointer formats
pub const DYLD_CHAINED_PTR_ARM64E: u16 = 1;
pub const DYLD_CHAINED_PTR_64: u16 = 2;
pub const DYLD_CHAINED_PTR_32: u16 = 3;
pub const DYLD_CHAINED_PTR_32_CACHE: u16 = 4;
pub const DYLD_CHAINED_PTR_32_FIRMWARE: u16 = 5;
pub const DYLD_CHAINED_PTR_64_OFFSET: u16 = 6;
pub const DYLD_CHAINED_PTR_ARM64E_OFFSET: u16 = 7;
pub const DYLD_CHAINED_PTR_ARM64E_KERNEL: u16 = 7;
pub const DYLD_CHAINED_PTR_64_KERNEL_CACHE: u16 = 8;
pub const DYLD_CHAINED_PTR_ARM64E_USERLAND: u16 = 9;
pub const DYLD_CHAINED_PTR_ARM64E_FIRMWARE: u16 = 10;
pub const DYLD_CHAINED_PTR_X86_64_KERNEL_CACHE: u16 = 11;
pub const DYLD_CHAINED_PTR_ARM64E_USERLAND24: u16 = 12;

// Chained import formats
pub const DYLD_CHAINED_IMPORT: u32 = 1;
pub const DYLD_CHAINED_IMPORT_ADDEND: u32 = 2;
pub const DYLD_CHAINED_IMPORT_ADDEND64: u32 = 3;

// Thread state flavors
pub const X86_THREAD_STATE32: u32 = 1;
pub const X86_THREAD_STATE64: u32 = 4;
pub const ARM_THREAD_STATE: u32 = 1;
pub const ARM_THREAD_STATE64: u32 = 6;

/// `dyld_chained_fixups_header` (28 bytes).
pub struct DyldChainedFixupsHeader {
    pub fixups_version: u32;
    pub starts_offset: u32;
    pub imports_offset: u32;
    pub symbols_offset: u32;
    pub imports_count: u32;
    pub imports_format: u32;
    pub symbols_format: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !DyldChainedFixupsHeader {
        const end = try checkedAdd(offset, 28);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const fixups_version = try greadU32(bytes, *off, endian);
        const starts_offset = try greadU32(bytes, *off, endian);
        const imports_offset = try greadU32(bytes, *off, endian);
        const symbols_offset = try greadU32(bytes, *off, endian);
        const imports_count = try greadU32(bytes, *off, endian);
        const imports_format = try greadU32(bytes, *off, endian);
        const symbols_format = try greadU32(bytes, *off, endian);
        return DyldChainedFixupsHeader{
            fixups_version: fixups_version,
            starts_offset: starts_offset,
            imports_offset: imports_offset,
            symbols_offset: symbols_offset,
            imports_count: imports_count,
            imports_format: imports_format,
            symbols_format: symbols_format,
        };
    }
}

/// Decoded chained fixup import entry.
pub struct DyldChainedImport {
    pub lib_ordinal: i32;
    pub weak_import: bool;
    pub name_offset: u32;
    pub addend: i64;
    pub name: []const u8;
}

/// Parses all chained fixup imports from an `LC_DYLD_CHAINED_FIXUPS` payload.
pub fn parseChainedImports(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    base_offset: usize,
    endian: Endian,
): !std.ArrayListUnmanaged(DyldChainedImport) {
    const hdr = try DyldChainedFixupsHeader.parse(bytes, base_offset, endian);
    let out = std.ArrayListUnmanaged(DyldChainedImport).empty;
    errdefer out.deinit(allocator);

    let imp_off = try checkedAdd(base_offset, @as(usize, hdr.imports_offset));
    const sym_base = try checkedAdd(base_offset, @as(usize, hdr.symbols_offset));

    let i: u32 = 0;
    while (i < hdr.imports_count) {
        let lib_ord: i32 = 0;
        let weak = false;
        let name_off: u32 = 0;
        let addend: i64 = 0;

        if (hdr.imports_format == DYLD_CHAINED_IMPORT) {
            const word = try greadU32(bytes, *imp_off, endian);
            const raw_ord: i8 = @bitCast(@as(u8, @truncate(word & 0xff)));
            lib_ord = @as(i32, raw_ord);
            weak = ((word >> 8) & 1) != 0;
            name_off = word >> 9;
        } else if (hdr.imports_format == DYLD_CHAINED_IMPORT_ADDEND) {
            const word = try greadU32(bytes, *imp_off, endian);
            const raw_add = try greadU32(bytes, *imp_off, endian);
            const raw_ord: i8 = @bitCast(@as(u8, @truncate(word & 0xff)));
            lib_ord = @as(i32, raw_ord);
            weak = ((word >> 8) & 1) != 0;
            name_off = word >> 9;
            const signed_add: i32 = @bitCast(raw_add);
            addend = @as(i64, signed_add);
        } else if (hdr.imports_format == DYLD_CHAINED_IMPORT_ADDEND64) {
            const word = try greadU64(bytes, *imp_off, endian);
            const raw_add = try greadU64(bytes, *imp_off, endian);
            const raw_ord: i16 = @bitCast(@as(u16, @truncate(word & 0xffff)));
            lib_ord = @as(i32, raw_ord);
            weak = ((word >> 16) & 1) != 0;
            name_off = @truncate((word >> 17) & 0xffff_ffff);
            addend = @bitCast(raw_add);
        } else {
            return GoblinError.Malformed;
        }

        const str_pos = try checkedAdd(sym_base, @as(usize, name_off));
        const sym_name = preadCStr(bytes, str_pos) catch "";
        out.append(allocator, DyldChainedImport{
            lib_ordinal: lib_ord,
            weak_import: weak,
            name_offset: name_off,
            addend: addend,
            name: sym_name,
        }) catch return GoblinError.OutOfMemory;
        i += 1;
    }

    return out;
}

/// Decodes ULEB128 delta-encoded function start offsets from `LC_FUNCTION_STARTS`.
pub fn parseFunctionStarts(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    dataoff: usize,
    datasize: usize,
    text_vmaddr: u64,
): !std.ArrayListUnmanaged(u64) {
    let out = std.ArrayListUnmanaged(u64).empty;
    errdefer out.deinit(allocator);
    if (datasize == 0) return out;
    const end = try checkedAdd(dataoff, datasize);
    if (end > bytes.len) return GoblinError.BufferTooShort;

    let cur: usize = dataoff + 0;
    let addr: u64 = text_vmaddr;
    while (cur < end) {
        const delta = try greadUleb128(bytes, *cur);
        if (delta == 0) break;
        addr = addr +% delta;
        out.append(allocator, addr) catch return GoblinError.OutOfMemory;
    }
    return out;
}

/// Data-in-code entry (`data_in_code_entry`, 8 bytes) from `LC_DATA_IN_CODE`.
pub struct DataInCodeEntry {
    pub offset: u32;
    pub length: u16;
    pub kind: u16;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !DataInCodeEntry {
        const off_val = try greadU32(bytes, offset, endian);
        const len_val = try greadU16(bytes, offset, endian);
        const kind_val = try greadU16(bytes, offset, endian);
        return DataInCodeEntry{ offset: off_val, length: len_val, kind: kind_val };
    }
}

/// Parses all `DataInCodeEntry` records from an `LC_DATA_IN_CODE` region.
pub fn parseDataInCode(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    dataoff: usize,
    datasize: usize,
    endian: Endian,
): !std.ArrayListUnmanaged(DataInCodeEntry) {
    let out = std.ArrayListUnmanaged(DataInCodeEntry).empty;
    errdefer out.deinit(allocator);
    if (datasize == 0) return out;
    const end = try checkedAdd(dataoff, datasize);
    if (end > bytes.len) return GoblinError.BufferTooShort;

    let cur: usize = dataoff + 0;
    while (cur + 8 <= end) {
        const entry = try DataInCodeEntry.parse(bytes, *cur, endian);
        out.append(allocator, entry) catch return GoblinError.OutOfMemory;
    }
    return out;
}

/// Formats a packed Mach-O `XXXX.YY.ZZ` version integer (e.g. `LC_BUILD_VERSION` / `LC_LOAD_DYLIB`).
pub fn formatPackedVersion(ver: u32, buf: []u8): ![]const u8 {
    const major = ver >> 16;
    const minor = (ver >> 8) & 0xff;
    const patch = ver & 0xff;
    return std.fmt.bufPrint(buf, "{d}.{d}.{d}", .{ major, minor, patch }) catch return GoblinError.BufferTooShort;
}

/// Extracts the initial PC / RIP entry point from an `LC_UNIXTHREAD` command payload.
pub fn parseUnixThreadEntry(bytes: []const u8, cmd_offset: usize, cmdsize: usize, endian: Endian): !u64? {
    const end = try checkedAdd(cmd_offset, cmdsize);
    if (end > bytes.len or cmdsize < 16) return null;
    let cur = cmd_offset + 8;
    const flavor = try greadU32(bytes, *cur, endian);
    const count = try greadU32(bytes, *cur, endian);
    const state_bytes = @as(usize, count) * 4;
    if (cur + state_bytes > end) return null;

    if (flavor == X86_THREAD_STATE64 and state_bytes >= 136) {
        // RIP is register index 16 (offset 16 * 8 = 128)
        let rip_off = cur + 128;
        return try greadU64(bytes, *rip_off, endian);
    }
    if (flavor == ARM_THREAD_STATE64 and state_bytes >= 264) {
        // PC is register index 32 (offset 32 * 8 = 256)
        let pc_off = cur + 256;
        return try greadU64(bytes, *pc_off, endian);
    }
    if (flavor == X86_THREAD_STATE32 and state_bytes >= 44) {
        // EIP is register index 10 (offset 10 * 4 = 40)
        let eip_off = cur + 40;
        return @as(u64, try greadU32(bytes, *eip_off, endian));
    }
    return null;
}
