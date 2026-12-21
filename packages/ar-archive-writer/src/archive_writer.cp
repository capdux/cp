// Full 1:1 port of crates.io/ar_archive_writer@0.5.5 src/archive_writer.rs
// Supports GNU, GNU64, BSD, Darwin, Darwin64, COFF (with 2nd linker member & ECSYMBOLS), and AIX Big Archive.

const std = @import("std");
import { writeU16LE, writeU32LE, writeU32BE, writeU64LE, writeU64BE, startsWithBytes, endsWithBytes } from "cap:bin";
import {
    MAX_MEMBER_SIZE,
    BIG_AR_FIX_LEN_HDR_SIZE,
    BIG_AR_MEM_HDR_SIZE,
    ArchiveKind,
    alignTo,
    offsetToAlignment,
    isPowerOf2_64,
    isDarwin,
    isAixBigArchive,
    isCoffArchive,
    isBsdLike,
    is64BitKind,
    useStringTable,
} from "./archive.cp";
import { ObjectReader, DEFAULT_OBJECT_READER } from "./object_reader.cp";

pub const IMPORT_DESCRIPTOR_PREFIX: []const u8 = "__IMPORT_DESCRIPTOR_";
pub const NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME: []const u8 = "__NULL_IMPORT_DESCRIPTOR";
pub const NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME_PREFIX: []const u8 = "__NULL_IMPORT_DESCRIPTOR_";
pub const NULL_THUNK_DATA_PREFIX: []const u8 = "\x7f";
pub const NULL_THUNK_DATA_SUFFIX: []const u8 = "_NULL_THUNK_DATA";

/// Error set returned by archive writing operations.
pub const ArError = error {
    ThinModeOnlyGnu,
    MemberTooLarge,
    ArchiveTooLarge,
    Arm64xTooLarge,
    InvalidArgument,
    OutOfMemory,
};

let sym64_threshold_override: u64 = 1 << 32;

/// Overrides the 32-bit -> 64-bit symbol table threshold (for testing SYM64 switching).
pub fn setSym64Threshold(threshold: u64) {
    sym64_threshold_override = threshold;
}

/// Resets the SYM64 threshold back to the default `1 << 32`.
pub fn resetSym64Threshold() {
    sym64_threshold_override = 1 << 32;
}

/// Input member descriptor matching `ar_archive_writer::NewArchiveMember`.
pub struct NewArchiveMember {
    buf: []const u8,
    object_reader: *const ObjectReader,
    member_name: []const u8,
    mtime: u64 = 0,
    uid: u32 = 0,
    gid: u32 = 0,
    perms: u32 = 0o644,

    pub static fn init(buf: []const u8, reader: *const ObjectReader, name: []const u8): NewArchiveMember {
        return NewArchiveMember {
            buf: buf,
            object_reader: reader,
            member_name: name,
            mtime: 0,
            uid: 0,
            gid: 0,
            perms: 0o644,
        };
    }

    pub static fn withDefaultReader(buf: []const u8, name: []const u8): NewArchiveMember {
        return NewArchiveMember {
            buf: buf,
            object_reader: &DEFAULT_OBJECT_READER,
            member_name: name,
            mtime: 0,
            uid: 0,
            gid: 0,
            perms: 0o644,
        };
    }
}

/// Entry in a sorted COFF symbol map (`symbol_name -> 1-based member index`).
pub struct SymMapEntry {
    name: []u8,
    member_index: u16,
}

/// COFF symbol map (regular + ARM64EC symbol map) matching `SymMap`.
pub struct SymMap {
    use_ec_map: bool,
    map: std.ArrayList(SymMapEntry),
    ec_map: std.ArrayList(SymMapEntry),

    pub static fn init(): SymMap {
        return SymMap {
            use_ec_map: false,
            map: .empty,
            ec_map: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.map.items) unsafe { alloc.free(e.name); }
        _.map.deinit(alloc);
        for (e of _.ec_map.items) unsafe { alloc.free(e.name); }
        _.ec_map.deinit(alloc);
    }

    pub fn insert(*_, alloc: std.mem.Allocator, sym_name: []const u8, member_index: u16, is_ec: bool): !void {
        const target = if (is_ec) &_.ec_map else &_.map;
        // Deduplicate by name (first definition wins, matching BTreeMap/entry behavior)
        for (e of target.items) {
            if (std.mem.eql(u8, e.name, sym_name)) return;
        }
        try target.append(alloc, SymMapEntry {
            name: try unsafe { alloc.dupe(u8, sym_name) },
            member_index: member_index,
        });
    }

    /// Sorts both maps lexicographically by symbol name (required by PE/COFF 2nd linker member).
    pub fn sortAll(*_) {
        sortSymMapEntries(_.map.items);
        sortSymMapEntries(_.ec_map.items);
    }
}

fn sortSymMapEntries(items: []SymMapEntry) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, items[j - 1].name, key.name) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

/// Computed archive member with serialized header, payload reference, and padding.
struct MemberData {
    symbols: std.ArrayList(u64),
    header: std.ArrayList(u8),
    data: []const u8,
    padding: []const u8,
    pre_head_pad_size: u64,
    object_reader: *const ObjectReader,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.symbols.deinit(alloc);
        _.header.deinit(alloc);
    }
}

// ============================================================================
// Fixed-width ASCII header formatting helpers
// ============================================================================

fn appendLeftPaddedStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8, width: usize): !void {
    const take = if (s.len < width) s.len else width;
    try out.appendSlice(alloc, s[0..take]);
    if (take < width) {
        try out.appendNTimes(alloc, ' ', width - take);
    }
}

fn appendLeftPaddedDec(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: u64, width: usize): !void {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch "";
    try appendLeftPaddedStr(alloc, out, s, width);
}

fn appendLeftPaddedOct(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: u32, width: usize): !void {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{o}", .{val}) catch "";
    try appendLeftPaddedStr(alloc, out, s, width);
}

/// Writes the trailing 44 bytes of a standard 60-byte `ar` member header.
pub fn printRestOfMemberHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    mtime: u64,
    uid: u32,
    gid: u32,
    perms: u32,
    size: u64,
): !void {
    try appendLeftPaddedDec(alloc, w, mtime, 12);
    try appendLeftPaddedDec(alloc, w, @as(u64, uid % 1000000), 6);
    try appendLeftPaddedDec(alloc, w, @as(u64, gid % 1000000), 6);
    try appendLeftPaddedOct(alloc, w, perms, 8);
    try appendLeftPaddedDec(alloc, w, size, 10);
    try w.appendSlice(alloc, "`\n");
}

/// Writes a GNU/COFF short-name member header (`<name>/` padded to 16 bytes + 44-byte tail).
pub fn printGnuSmallMemberHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    name: []const u8,
    mtime: u64,
    uid: u32,
    gid: u32,
    perms: u32,
    size: u64,
): !void {
    let name_buf: [16]u8 = undefined;
    const copy_len = if (name.len < 15) name.len else 15;
    @memcpy(name_buf[0..copy_len], name[0..copy_len]);
    name_buf[copy_len] = '/';
    let i: usize = copy_len + 1;
    while (i < 16) : (i += 1) {
        name_buf[i] = ' ';
    }
    try w.appendSlice(alloc, &name_buf);
    try printRestOfMemberHeader(alloc, w, mtime, uid, gid, perms, size);
}

/// Writes a BSD/Darwin `#1/<len>` extended-name member header with 8-byte data alignment padding.
pub fn printBsdMemberHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    pos: u64,
    name: []const u8,
    mtime: u64,
    uid: u32,
    gid: u32,
    perms: u32,
    size: u64,
): !void {
    const pos_after_header = pos + 60 + @as(u64, name.len);
    const pad = offsetToAlignment(pos_after_header, 8);
    const name_with_padding = @as(u64, name.len) + pad;

    try w.appendSlice(alloc, "#1/");
    try appendLeftPaddedDec(alloc, w, name_with_padding, 13);
    try printRestOfMemberHeader(alloc, w, mtime, uid, gid, perms, name_with_padding + size);
    try w.appendSlice(alloc, name);
    if (pad > 0) {
        try w.appendNTimes(alloc, 0, @intCast(pad));
    }
}

/// Writes an AIX Big Archive member header.
pub fn printBigArchiveMemberHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    name: []const u8,
    mtime: u64,
    uid: u32,
    gid: u32,
    perms: u32,
    size: u64,
    prev_offset: u64,
    next_offset: u64,
): !void {
    try appendLeftPaddedDec(alloc, w, size, 20);
    try appendLeftPaddedDec(alloc, w, next_offset, 20);
    try appendLeftPaddedDec(alloc, w, prev_offset, 20);
    try appendLeftPaddedDec(alloc, w, mtime, 12);
    try appendLeftPaddedDec(alloc, w, @as(u64, uid) % 1000000000000, 12);
    try appendLeftPaddedDec(alloc, w, @as(u64, gid) % 1000000000000, 12);
    try appendLeftPaddedOct(alloc, w, perms, 12);
    try appendLeftPaddedDec(alloc, w, @as(u64, name.len), 4);
    if (name.len > 0) {
        try w.appendSlice(alloc, name);
        if ((name.len % 2) != 0) {
            try w.append(alloc, 0);
        }
    }
    try w.appendSlice(alloc, "`\n");
}

struct NameOffset {
    name: []const u8,
    offset: u64,
}

fn findNameOffset(table: []const NameOffset, name: []const u8): u64? {
    for (e of table) {
        if (std.mem.eql(u8, e.name, name)) return e.offset;
    }
    return null;
}

/// Writes a GNU/COFF/BSD member header, appending long names to `string_table` if needed.
fn printMemberHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    pos: u64,
    string_table: *std.ArrayList(u8),
    member_names: *std.ArrayList(NameOffset),
    kind: ArchiveKind,
    thin: bool,
    m: NewArchiveMember,
    mtime: u64,
    size: u64,
): !void {
    if (isBsdLike(kind)) {
        try printBsdMemberHeader(alloc, w, pos, m.member_name, mtime, m.uid, m.gid, m.perms, size);
        return;
    }
    if (!useStringTable(thin, m.member_name)) {
        try printGnuSmallMemberHeader(alloc, w, m.member_name, mtime, m.uid, m.gid, m.perms, size);
        return;
    }

    try w.append(alloc, '/');
    let name_pos: u64 = 0;
    if (thin) {
        name_pos = @as(u64, string_table.items.len);
        try string_table.appendSlice(alloc, m.member_name);
        try string_table.appendSlice(alloc, "/\n");
    } else if (existing := findNameOffset(member_names.items, m.member_name)) {
        name_pos = existing;
    } else {
        name_pos = @as(u64, string_table.items.len);
        try member_names.append(alloc, NameOffset { name: m.member_name, offset: name_pos });
        try string_table.appendSlice(alloc, m.member_name);
        if (isCoffArchive(kind)) {
            try string_table.append(alloc, 0);
        } else {
            try string_table.appendSlice(alloc, "/\n");
        }
    }
    try appendLeftPaddedDec(alloc, w, name_pos, 15);
    try printRestOfMemberHeader(alloc, w, mtime, m.uid, m.gid, m.perms, size);
}

/// Builds the `//` string table special member for GNU/COFF archives.
fn computeStringTable(alloc: std.mem.Allocator, names: []const u8): !MemberData {
    let header: std.ArrayList(u8) = .empty;
    errdefer header.deinit(alloc);
    const size: u64 = @as(u64, names.len);
    const pad: []const u8 = if ((size % 2) != 0) "\n" else "";
    try appendLeftPaddedStr(alloc, &header, "//", 16);
    try printRestOfMemberHeader(alloc, &header, 0, 0, 0, 0, size + @as(u64, pad.len));
    return MemberData {
        symbols: .empty,
        header: header,
        data: names,
        padding: pad,
        pre_head_pad_size: 0,
        object_reader: &DEFAULT_OBJECT_READER,
    };
}

/// Writes a 32-bit or 64-bit integer using the endianness and width of `kind`.
fn printNBits(alloc: std.mem.Allocator, w: *std.ArrayList(u8), kind: ArchiveKind, val: u64): !void {
    if (isBsdLike(kind)) {
        if (is64BitKind(kind)) {
            let b: [8]u8 = undefined;
            * = writeU64LE(&b, 0, val);
            try w.appendSlice(alloc, &b);
        } else {
            let b: [4]u8 = undefined;
            * = writeU32LE(&b, 0, @intCast(val));
            try w.appendSlice(alloc, &b);
        }
    } else {
        if (is64BitKind(kind)) {
            let b: [8]u8 = undefined;
            * = writeU64BE(&b, 0, val);
            try w.appendSlice(alloc, &b);
        } else {
            let b: [4]u8 = undefined;
            * = writeU32BE(&b, 0, @intCast(val));
            try w.appendSlice(alloc, &b);
        }
    }
}

struct SizeAndPad {
    size: u64,
    pad: u64,
}

fn computeSymbolTableSizeAndPad(kind: ArchiveKind, num_syms: u64, sym_names_size: u64): SizeAndPad {
    const is_64 = is64BitKind(kind);
    const word_size: u64 = if (is_64) 8 else 4;
    let size: u64 = word_size; // number of symbols (or byte size of ranlib table in BSD)
    if (isBsdLike(kind)) {
        size += num_syms * 2 * word_size;
        size += word_size; // size of string table
    } else {
        size += num_syms * word_size;
    }
    size += sym_names_size;
    const align_to_val: u64 = if (isDarwin(kind)) (if (is_64) 8 else 4) else 2;
    const pad = offsetToAlignment(size, align_to_val);
    return SizeAndPad { size: size + pad, pad: pad };
}

fn computeSymbolMapSizeAndPad(num_obj: usize, sym_map: *const SymMap): SizeAndPad {
    let size: u64 = 4; // num_obj
    size += @as(u64, num_obj) * 4; // member offsets
    size += 4; // num_syms
    size += @as(u64, sym_map.map.items.len) * 2; // 16-bit member indices
    for (e of sym_map.map.items) {
        size += @as(u64, e.name.len) + 1;
    }
    const pad = offsetToAlignment(size, 2);
    return SizeAndPad { size: size, pad: pad };
}

fn computeEcSymbolsSizeAndPad(sym_map: *const SymMap): SizeAndPad {
    let size: u64 = 4; // num_syms
    size += @as(u64, sym_map.ec_map.items.len) * 2;
    for (e of sym_map.ec_map.items) {
        size += @as(u64, e.name.len) + 1;
    }
    const pad = offsetToAlignment(size, 2);
    return SizeAndPad { size: size, pad: pad };
}

fn writeSymbolTableHeader(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    kind: ArchiveKind,
    size: u64,
    prev_member_offset: u64,
    next_member_offset_val: u64,
): !void {
    if (isBsdLike(kind)) {
        const name: []const u8 = if (is64BitKind(kind)) "__.SYMDEF_64" else "__.SYMDEF";
        try printBsdMemberHeader(alloc, w, @as(u64, w.items.len), name, 0, 0, 0, 0, size);
    } else if (isAixBigArchive(kind)) {
        try printBigArchiveMemberHeader(alloc, w, "", 0, 0, 0, 0, size, prev_member_offset, next_member_offset_val);
    } else {
        const name: []const u8 = if (is64BitKind(kind)) "/SYM64/" else "/";
        try appendLeftPaddedStr(alloc, w, name, 16);
        try printRestOfMemberHeader(alloc, w, 0, 0, 0, 0, size);
    }
}

fn computeHeadersSize(
    kind: ArchiveKind,
    num_members: usize,
    string_table_size: u64,
    num_syms: u64,
    sym_names_size: u64,
    sym_map_opt: (*const SymMap)?,
): !u64 {
    let offset: u64 = 8; // "!<arch>\n"
    if (num_syms > 0 || isCoffArchive(kind)) {
        const sp = computeSymbolTableSizeAndPad(kind, num_syms, sym_names_size);
        if (isBsdLike(kind)) {
            const name_len: u64 = if (is64BitKind(kind)) 12 else 9;
            const pad = offsetToAlignment(offset + 60 + name_len, 8);
            offset += 60 + name_len + pad + sp.size;
        } else {
            offset += 60 + sp.size;
        }
    }

    if (sm := sym_map_opt) {
        const map_sp = computeSymbolMapSizeAndPad(num_members, sm);
        offset += 60 + map_sp.size + map_sp.pad;
        if (sm.use_ec_map) {
            const ec_sp = computeEcSymbolsSizeAndPad(sm);
            offset += 60 + ec_sp.size + ec_sp.pad;
        }
    }

    offset += string_table_size;
    return offset;
}

fn writeSymbolTable(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    kind: ArchiveKind,
    members: []const MemberData,
    sym_names: []const u8,
    headers_size: u64,
    num_syms: u64,
    prev_member_offset: u64,
    next_member_offset_val: u64,
    is_64_bit_aix: bool,
): !void {
    if (num_syms == 0 && !isCoffArchive(kind)) {
        return;
    }

    const sp = computeSymbolTableSizeAndPad(kind, num_syms, @as(u64, sym_names.len));
    try writeSymbolTableHeader(alloc, w, kind, sp.size, prev_member_offset, next_member_offset_val);

    const word_size: u64 = if (is64BitKind(kind)) 8 else 4;
    if (isBsdLike(kind)) {
        try printNBits(alloc, w, kind, num_syms * 2 * word_size);
    } else {
        try printNBits(alloc, w, kind, num_syms);
    }

    let pos: u64 = headers_size;
    for (m of members) {
        pos += m.pre_head_pad_size;
        const include = if (isAixBigArchive(kind))
            (m.object_reader.is_64_bit_object_file(m.data) == is_64_bit_aix)
        else
            true;
        if (include) {
            for (sym_off of m.symbols.items) {
                if (isBsdLike(kind)) {
                    try printNBits(alloc, w, kind, sym_off);
                }
                try printNBits(alloc, w, kind, pos);
            }
        }
        pos += @as(u64, m.header.items.len + m.data.len + m.padding.len);
    }

    if (isBsdLike(kind)) {
        try printNBits(alloc, w, kind, @as(u64, sym_names.len) + sp.pad);
    }
    try w.appendSlice(alloc, sym_names);
    if (sp.pad > 0) {
        try w.appendNTimes(alloc, 0, @intCast(sp.pad));
    }
}

fn writeEcSymbols(alloc: std.mem.Allocator, w: *std.ArrayList(u8), sym_map: *const SymMap): !void {
    const sp = computeEcSymbolsSizeAndPad(sym_map);
    try appendLeftPaddedStr(alloc, w, "/<ECSYMBOLS>/", 16);
    try printRestOfMemberHeader(alloc, w, 0, 0, 0, 0, sp.size);

    let u32_buf: [4]u8 = undefined;
    * = writeU32LE(&u32_buf, 0, @intCast(sym_map.ec_map.items.len));
    try w.appendSlice(alloc, &u32_buf);

    for (e of sym_map.ec_map.items) {
        let u16_buf: [2]u8 = undefined;
        * = writeU16LE(&u16_buf, 0, e.member_index);
        try w.appendSlice(alloc, &u16_buf);
    }
    for (e of sym_map.ec_map.items) {
        try w.appendSlice(alloc, e.name);
        try w.append(alloc, 0);
    }
    if (sp.pad > 0) {
        try w.appendNTimes(alloc, '\n', @intCast(sp.pad));
    }
}

fn writeSymbolMap(
    alloc: std.mem.Allocator,
    w: *std.ArrayList(u8),
    members: []const MemberData,
    sym_map: *const SymMap,
    headers_size: u64,
): !void {
    const sp = computeSymbolMapSizeAndPad(members.len, sym_map);
    try appendLeftPaddedStr(alloc, w, "/", 16);
    try printRestOfMemberHeader(alloc, w, 0, 0, 0, 0, sp.size);

    let u32_buf: [4]u8 = undefined;
    * = writeU32LE(&u32_buf, 0, @intCast(members.len));
    try w.appendSlice(alloc, &u32_buf);

    let pos: u64 = headers_size;
    for (m of members) {
        pos += m.pre_head_pad_size;
        * = writeU32LE(&u32_buf, 0, @intCast(pos));
        try w.appendSlice(alloc, &u32_buf);
        pos += @as(u64, m.header.items.len + m.data.len + m.padding.len);
    }

    * = writeU32LE(&u32_buf, 0, @intCast(sym_map.map.items.len));
    try w.appendSlice(alloc, &u32_buf);

    for (e of sym_map.map.items) {
        let u16_buf: [2]u8 = undefined;
        * = writeU16LE(&u16_buf, 0, e.member_index);
        try w.appendSlice(alloc, &u16_buf);
    }
    for (e of sym_map.map.items) {
        try w.appendSlice(alloc, e.name);
        try w.append(alloc, 0);
    }
    if (sp.pad > 0) {
        try w.appendNTimes(alloc, '\n', @intCast(sp.pad));
    }

    if (sym_map.use_ec_map) {
        try writeEcSymbols(alloc, w, sym_map);
    }
}

/// Returns true if `name` is one of the special COFF import descriptor / null thunk symbols.
pub fn isImportDescriptor(name: []const u8): bool {
    return startsWithBytes(name, IMPORT_DESCRIPTOR_PREFIX) ||
        std.mem.eql(u8, name, NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME) ||
        startsWithBytes(name, NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME_PREFIX) ||
        (startsWithBytes(name, NULL_THUNK_DATA_PREFIX) && endsWithBytes(name, NULL_THUNK_DATA_SUFFIX));
}

struct SymbolCollectorCtx {
    alloc: std.mem.Allocator,
    sym_names: *std.ArrayList(u8),
    member_symbols: *std.ArrayList(u64),
    sym_map: (*SymMap)?,
    member_index: u16,
    is_ec_member: bool,
    is_coff: bool,
}

fn collectSymbolCallback(raw_ctx: *anyopaque, sym_name: []const u8): !void {
    const ctx: *SymbolCollectorCtx = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const name_off: u64 = @as(u64, ctx.sym_names.items.len);
    if (sm := ctx.sym_map) {
        if (ctx.is_ec_member && sm.use_ec_map) {
            try sm.insert(ctx.alloc, sym_name, ctx.member_index, true);
            if (!isImportDescriptor(sym_name)) {
                return;
            }
        }
        try sm.insert(ctx.alloc, sym_name, ctx.member_index, false);
    }
    try ctx.member_symbols.append(ctx.alloc, name_off);
    try ctx.sym_names.appendSlice(ctx.alloc, sym_name);
    try ctx.sym_names.append(ctx.alloc, 0);
}

/// Computes headers, symbols, and padding for all archive members.
fn computeMemberData(
    alloc: std.mem.Allocator,
    string_table: *std.ArrayList(u8),
    sym_names: *std.ArrayList(u8),
    kind: ArchiveKind,
    thin: bool,
    sym_map_opt: (*SymMap)?,
    new_members: []const NewArchiveMember,
    is_ec_opt: bool?,
): !std.ArrayList(MemberData) {
    let result: std.ArrayList(MemberData) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < result.items.len) : (i += 1) {
            result.items[i].deinit(alloc);
        }
        result.deinit(alloc);
    }

    let member_names: std.ArrayList(NameOffset) = .empty;
    defer member_names.deinit(alloc);

    if (sm := sym_map_opt) {
        if (ec := is_ec_opt) {
            sm.use_ec_map = ec;
        } else {
            for (m of new_members) {
                if (m.object_reader.is_any_arm64_coff(m.buf) && m.object_reader.is_ec_object_file(m.buf)) {
                    sm.use_ec_map = true;
                    break;
                }
            }
        }
    }

    let pos: u64 = if (isAixBigArchive(kind)) BIG_AR_FIX_LEN_HDR_SIZE else 0;
    let prev_offset: u64 = 0;

    let idx: usize = 0;
    while (idx < new_members.len) : (idx += 1) {
        const m = new_members[idx];
        const size: u64 = @as(u64, m.buf.len);
        if (!isAixBigArchive(kind) && size > MAX_MEMBER_SIZE) {
            return ArError.MemberTooLarge;
        }

        let symbols: std.ArrayList(u64) = .empty;
        errdefer symbols.deinit(alloc);

        const is_ec_member = if (isCoffArchive(kind)) m.object_reader.is_ec_object_file(m.buf) else false;
        let collector = SymbolCollectorCtx {
            alloc: alloc,
            sym_names: sym_names,
            member_symbols: &symbols,
            sym_map: sym_map_opt,
            member_index: @intCast(idx + 1),
            is_ec_member: is_ec_member,
            is_coff: isCoffArchive(kind),
        };
        const raw_ptr: *anyopaque = unsafe { @ptrCast(&collector) };
        * = try m.object_reader.get_symbols(m.buf, raw_ptr, &collectSymbolCallback);

        let header: std.ArrayList(u8) = .empty;
        errdefer header.deinit(alloc);

        let pre_head_pad_size: u64 = 0;
        let padding: []const u8 = "";

        if (isAixBigArchive(kind)) {
            const mem_align: u64 = @as(u64, m.object_reader.get_xcoff_member_alignment(m.buf));
            const name_aligned = alignTo(@as(u64, m.member_name.len), 2);
            const hdr_len = BIG_AR_MEM_HDR_SIZE + name_aligned;
            if (isPowerOf2_64(mem_align) && mem_align > 2) {
                pre_head_pad_size = offsetToAlignment(pos + hdr_len, mem_align);
            }
            const cur_offset = pos + pre_head_pad_size;
            const data_pad: u64 = if ((size % 2) != 0) 1 else 0;
            padding = if (data_pad == 1) "\x00" else "";
            const next_offset = cur_offset + hdr_len + size + data_pad;
            try printBigArchiveMemberHeader(
                alloc,
                &header,
                m.member_name,
                m.mtime,
                m.uid,
                m.gid,
                m.perms,
                size,
                prev_offset,
                next_offset,
            );
            prev_offset = cur_offset;
            pos = next_offset;
        } else {
            const member_pos = pos;
            try printMemberHeader(
                alloc,
                &header,
                member_pos,
                string_table,
                &member_names,
                kind,
                thin,
                m,
                m.mtime,
                size,
            );
            const total_member_bytes = @as(u64, header.items.len) + (if (thin) 0 else size);
            padding = if ((total_member_bytes % 2) != 0) "\n" else "";
            pos += total_member_bytes + @as(u64, padding.len);
        }

        try result.append(alloc, MemberData {
            symbols: symbols,
            header: header,
            data: if (thin) "" else m.buf,
            padding: padding,
            pre_head_pad_size: pre_head_pad_size,
            object_reader: m.object_reader,
        });
    }

    if (sm := sym_map_opt) {
        sm.sortAll();
    }

    return result;
}

/// Writes a complete archive (`Gnu`, `Gnu64`, `Bsd`, `Darwin`, `Darwin64`, `Coff`, or `AixBig`)
/// into `out` (`*std.ArrayList(u8)`).
pub fn writeArchiveToStream(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    new_members: []const NewArchiveMember,
    initial_kind: ArchiveKind,
    thin: bool,
    is_ec: bool?,
): !void {
    let kind = initial_kind;
    if (thin && isBsdLike(kind)) {
        return ArError.ThinModeOnlyGnu;
    }

    if (isCoffArchive(kind) && new_members.len > 0xfffe) {
        kind = .Gnu;
    }

    let sym_names: std.ArrayList(u8) = .empty;
    defer sym_names.deinit(alloc);
    let string_table: std.ArrayList(u8) = .empty;
    defer string_table.deinit(alloc);
    let sym_map = SymMap.init();
    defer sym_map.deinit(alloc);

    let members = try computeMemberData(
        alloc,
        &string_table,
        &sym_names,
        kind,
        thin,
        if (isCoffArchive(kind)) &sym_map else null,
        new_members,
        is_ec,
    );
    defer {
        let i: usize = 0;
        while (i < members.items.len) : (i += 1) {
            members.items[i].deinit(alloc);
        }
        members.deinit(alloc);
    }

    let string_table_size: u64 = 0;
    let string_table_member: MemberData? = null;
    defer if (stm := string_table_member) {
        let mut_stm = stm;
        mut_stm.deinit(alloc);
    }

    if (string_table.items.len > 0 && !isAixBigArchive(kind)) {
        const stm = try computeStringTable(alloc, string_table.items);
        string_table_size = @as(u64, stm.header.items.len + stm.data.len + stm.padding.len);
        string_table_member = stm;
    }

    let last_member_end_offset: u64 = 0;
    let last_member_header_offset: u64 = 0;
    let num_syms: u64 = 0;
    let num_syms32: u64 = 0;

    for (m of members.items) {
        last_member_end_offset += m.pre_head_pad_size;
        last_member_header_offset = last_member_end_offset;
        last_member_end_offset += @as(u64, m.header.items.len + m.data.len + m.padding.len);
        num_syms += @as(u64, m.symbols.items.len);
        if (isAixBigArchive(kind) && !m.object_reader.is_64_bit_object_file(m.data)) {
            num_syms32 += @as(u64, m.symbols.items.len);
        }
    }

    let maybe_headers_size: u64? = null;
    if (!is64BitKind(kind)) {
        const hs = try computeHeadersSize(
            kind,
            members.items.len,
            string_table_size,
            num_syms,
            @as(u64, sym_names.items.len),
            if (isCoffArchive(kind)) &sym_map else null,
        );
        maybe_headers_size = hs;

        if (hs + last_member_header_offset >= sym64_threshold_override) {
            switch (kind) {
                .Coff => {
                    if (sym_map.map.items.len > 0 && sym_map.ec_map.items.len > 0) {
                        return ArError.Arm64xTooLarge;
                    }
                    return writeArchiveToStream(alloc, out, new_members, .Gnu64, thin, is_ec);
                },
                .Darwin => kind = .Darwin64,
                else => kind = .Gnu64,
            }
            maybe_headers_size = null;
        }
    }

    if (thin) {
        try out.appendSlice(alloc, "!<thin>\n");
    } else if (isAixBigArchive(kind)) {
        try out.appendSlice(alloc, "<bigaf>\n");
    } else {
        try out.appendSlice(alloc, "!<arch>\n");
    }

    if (!isAixBigArchive(kind)) {
        const headers_size = maybe_headers_size ?? try computeHeadersSize(
            kind,
            members.items.len,
            string_table_size,
            num_syms,
            @as(u64, sym_names.items.len),
            if (isCoffArchive(kind)) &sym_map else null,
        );
        try writeSymbolTable(alloc, out, kind, members.items, sym_names.items, headers_size, num_syms, 0, 0, false);

        if (isCoffArchive(kind)) {
            try writeSymbolMap(alloc, out, members.items, &sym_map, headers_size);
        }

        if (stm := string_table_member) {
            try out.appendSlice(alloc, stm.header.items);
            try out.appendSlice(alloc, stm.data);
            try out.appendSlice(alloc, stm.padding);
        }

        for (m of members.items) {
            if (m.pre_head_pad_size > 0) {
                try out.appendNTimes(alloc, 0, @intCast(m.pre_head_pad_size));
            }
            try out.appendSlice(alloc, m.header.items);
            try out.appendSlice(alloc, m.data);
            try out.appendSlice(alloc, m.padding);
        }
        return;
    }

    // AIX Big Archive: fixed-length header (128 bytes total; magic already 8 bytes), then members,
    // then member table, then 32-bit global symbol table, then 64-bit global symbol table.
    const fix_hdr_start = out.items.len;
    try out.appendNTimes(alloc, ' ', 120); // placeholder for 6 * 20-byte offsets

    const first_child_offset: u64 = if (members.items.len > 0) BIG_AR_FIX_LEN_HDR_SIZE + members.items[0].pre_head_pad_size else 0;
    let last_child_offset: u64 = 0;

    let member_offsets: std.ArrayList(u64) = .empty;
    defer member_offsets.deinit(alloc);

    for (m of members.items) {
        if (m.pre_head_pad_size > 0) {
            try out.appendNTimes(alloc, 0, @intCast(m.pre_head_pad_size));
        }
        const cur_off: u64 = @as(u64, out.items.len);
        try member_offsets.append(alloc, cur_off);
        last_child_offset = cur_off;
        try out.appendSlice(alloc, m.header.items);
        try out.appendSlice(alloc, m.data);
        try out.appendSlice(alloc, m.padding);
    }

    // Member table
    const mem_table_offset: u64 = @as(u64, out.items.len);
    let mem_table_body: std.ArrayList(u8) = .empty;
    defer mem_table_body.deinit(alloc);
    try appendLeftPaddedDec(alloc, &mem_table_body, @as(u64, members.items.len), 20);
    for (mo of member_offsets.items) {
        try appendLeftPaddedDec(alloc, &mem_table_body, mo, 20);
    }
    for (nm of new_members) {
        try mem_table_body.appendSlice(alloc, nm.member_name);
        try mem_table_body.append(alloc, 0);
    }

    const num_syms64 = num_syms - num_syms32;
    const mem_table_pad: u64 = if ((mem_table_body.items.len % 2) != 0) 1 else 0;
    const after_mem_table = mem_table_offset + BIG_AR_MEM_HDR_SIZE + @as(u64, mem_table_body.items.len) + mem_table_pad;
    const next_after_mem: u64 = if (num_syms32 > 0 || num_syms64 > 0) after_mem_table else 0;

    try printBigArchiveMemberHeader(
        alloc,
        out,
        "",
        0,
        0,
        0,
        0,
        @as(u64, mem_table_body.items.len),
        last_child_offset,
        next_after_mem,
    );
    try out.appendSlice(alloc, mem_table_body.items);
    if (mem_table_pad == 1) try out.append(alloc, 0);

    let glob_sym_offset: u64 = 0;
    let glob_sym64_offset: u64 = 0;

    if (num_syms32 > 0) {
        glob_sym_offset = @as(u64, out.items.len);
        const sp32 = computeSymbolTableSizeAndPad(kind, num_syms32, @as(u64, sym_names.items.len));
        const next32: u64 = if (num_syms64 > 0) glob_sym_offset + BIG_AR_MEM_HDR_SIZE + sp32.size else 0;
        try writeSymbolTable(alloc, out, kind, members.items, sym_names.items, BIG_AR_FIX_LEN_HDR_SIZE, num_syms32, mem_table_offset, next32, false);
    }
    if (num_syms64 > 0) {
        glob_sym64_offset = @as(u64, out.items.len);
        const prev64: u64 = if (glob_sym_offset > 0) glob_sym_offset else mem_table_offset;
        try writeSymbolTable(alloc, out, kind, members.items, sym_names.items, BIG_AR_FIX_LEN_HDR_SIZE, num_syms64, prev64, 0, true);
    }

    // Backfill the 6 * 20-byte offsets in FixLenHdr
    let hdr_patch: std.ArrayList(u8) = .empty;
    defer hdr_patch.deinit(alloc);
    try appendLeftPaddedDec(alloc, &hdr_patch, mem_table_offset, 20);
    try appendLeftPaddedDec(alloc, &hdr_patch, glob_sym_offset, 20);
    try appendLeftPaddedDec(alloc, &hdr_patch, glob_sym64_offset, 20);
    try appendLeftPaddedDec(alloc, &hdr_patch, first_child_offset, 20);
    try appendLeftPaddedDec(alloc, &hdr_patch, last_child_offset, 20);
    try appendLeftPaddedDec(alloc, &hdr_patch, 0, 20); // free_offset
    @memcpy(out.items[fix_hdr_start .. fix_hdr_start + 120], hdr_patch.items[0..120]);
}
