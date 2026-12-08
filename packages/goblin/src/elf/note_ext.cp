// goblin/src/elf/note_ext.cp — GNU ABI Tag, GNU Properties, Core Dump NT_AUXV & NT_FILE parsers

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64, preadCStr, checkedAdd } from "../container.cp";

// GNU Property types (NT_GNU_PROPERTY_TYPE_0)
pub const GNU_PROPERTY_STACK_SIZE: u32 = 1;
pub const GNU_PROPERTY_NO_COPY_ON_PROTECTED: u32 = 2;
pub const GNU_PROPERTY_AARCH64_FEATURE_1_AND: u32 = 0xc000_0000;
pub const GNU_PROPERTY_X86_ISA_1_USED: u32 = 0xc001_0002;
pub const GNU_PROPERTY_X86_ISA_1_NEEDED: u32 = 0xc000_8002;
pub const GNU_PROPERTY_X86_FEATURE_1_AND: u32 = 0xc000_0002;

// GNU Property x86 feature bits
pub const GNU_PROPERTY_X86_FEATURE_1_IBT: u32 = 1 << 0;
pub const GNU_PROPERTY_X86_FEATURE_1_SHSTK: u32 = 1 << 1;

// GNU Property AArch64 feature bits
pub const GNU_PROPERTY_AARCH64_FEATURE_1_BTI: u32 = 1 << 0;
pub const GNU_PROPERTY_AARCH64_FEATURE_1_PAC: u32 = 1 << 1;

// Auxiliary Vector types (AT_*)
pub const AT_NULL: u64 = 0;
pub const AT_IGNORE: u64 = 1;
pub const AT_EXECFD: u64 = 2;
pub const AT_PHDR: u64 = 3;
pub const AT_PHENT: u64 = 4;
pub const AT_PHNUM: u64 = 5;
pub const AT_PAGESZ: u64 = 6;
pub const AT_BASE: u64 = 7;
pub const AT_FLAGS: u64 = 8;
pub const AT_ENTRY: u64 = 9;
pub const AT_NOTELF: u64 = 10;
pub const AT_UID: u64 = 11;
pub const AT_EUID: u64 = 12;
pub const AT_GID: u64 = 13;
pub const AT_EGID: u64 = 14;
pub const AT_PLATFORM: u64 = 15;
pub const AT_HWCAP: u64 = 16;
pub const AT_CLKTCK: u64 = 17;
pub const AT_SECURE: u64 = 23;
pub const AT_BASE_PLATFORM: u64 = 24;
pub const AT_RANDOM: u64 = 25;
pub const AT_HWCAP2: u64 = 26;
pub const AT_EXECFN: u64 = 31;
pub const AT_SYSINFO_EHDR: u64 = 33;

pub fn auxvTypeToStr(a_type: u64): []const u8 {
    switch (a_type) {
        AT_NULL => return "AT_NULL",
        AT_IGNORE => return "AT_IGNORE",
        AT_EXECFD => return "AT_EXECFD",
        AT_PHDR => return "AT_PHDR",
        AT_PHENT => return "AT_PHENT",
        AT_PHNUM => return "AT_PHNUM",
        AT_PAGESZ => return "AT_PAGESZ",
        AT_BASE => return "AT_BASE",
        AT_FLAGS => return "AT_FLAGS",
        AT_ENTRY => return "AT_ENTRY",
        AT_NOTELF => return "AT_NOTELF",
        AT_UID => return "AT_UID",
        AT_EUID => return "AT_EUID",
        AT_GID => return "AT_GID",
        AT_EGID => return "AT_EGID",
        AT_PLATFORM => return "AT_PLATFORM",
        AT_HWCAP => return "AT_HWCAP",
        AT_CLKTCK => return "AT_CLKTCK",
        AT_SECURE => return "AT_SECURE",
        AT_BASE_PLATFORM => return "AT_BASE_PLATFORM",
        AT_RANDOM => return "AT_RANDOM",
        AT_HWCAP2 => return "AT_HWCAP2",
        AT_EXECFN => return "AT_EXECFN",
        AT_SYSINFO_EHDR => return "AT_SYSINFO_EHDR",
        else => return "AT_UNKNOWN",
    }
}

/// Parsed `NT_GNU_ABI_TAG` note descriptor (16 bytes).
pub struct GnuAbiTag {
    pub os: u32;
    pub major: u32;
    pub minor: u32;
    pub subminor: u32;

    pub static fn parse(desc: []const u8, endian: Endian): !GnuAbiTag {
        if (desc.len < 16) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const os = try greadU32(desc, *off, endian);
        const major = try greadU32(desc, *off, endian);
        const minor = try greadU32(desc, *off, endian);
        const subminor = try greadU32(desc, *off, endian);
        return GnuAbiTag{ os: os, major: major, minor: minor, subminor: subminor };
    }
}

/// Parsed single GNU Property entry from `NT_GNU_PROPERTY_TYPE_0`.
pub struct GnuProperty {
    pub pr_type: u32;
    pub pr_datasz: u32;
    pub data: []const u8;
}

/// Parses all GNU Property records from an `NT_GNU_PROPERTY_TYPE_0` descriptor.
pub fn parseGnuProperties(
    allocator: std.mem.Allocator,
    desc: []const u8,
    ctx: Ctx,
): !std.ArrayListUnmanaged(GnuProperty) {
    let out = std.ArrayListUnmanaged(GnuProperty).empty;
    errdefer out.deinit(allocator);
    const alignment: usize = if (ctx.isBig()) 8 else 4;
    let cur: usize = 0;

    while (cur + 8 <= desc.len) {
        const pr_type = try greadU32(desc, *cur, ctx.le);
        const pr_datasz = try greadU32(desc, *cur, ctx.le);
        const data_end = try checkedAdd(cur, @as(usize, pr_datasz));
        if (data_end > desc.len) return GoblinError.BufferTooShort;

        out.append(allocator, GnuProperty{
            pr_type: pr_type,
            pr_datasz: pr_datasz,
            data: desc[cur..data_end],
        }) catch return GoblinError.OutOfMemory;

        const rem = data_end % alignment;
        cur = if (rem == 0) data_end else data_end + (alignment - rem);
    }
    return out;
}

/// Auxiliary Vector entry from a core dump `NT_AUXV` note.
pub struct AuxvEntry {
    pub a_type: u64;
    pub a_val: u64;

    pub fn typeStr(): []const u8 {
        return auxvTypeToStr(_.a_type);
    }
}

pub fn parseAuxv(
    allocator: std.mem.Allocator,
    desc: []const u8,
    ctx: Ctx,
): !std.ArrayListUnmanaged(AuxvEntry) {
    let out = std.ArrayListUnmanaged(AuxvEntry).empty;
    errdefer out.deinit(allocator);
    const step: usize = if (ctx.isBig()) 16 else 8;
    let cur: usize = 0;

    while (cur + step <= desc.len) {
        const a_type: u64 = if (ctx.isBig())
            try greadU64(desc, *cur, ctx.le)
        else
            @as(u64, try greadU32(desc, *cur, ctx.le));
        const a_val: u64 = if (ctx.isBig())
            try greadU64(desc, *cur, ctx.le)
        else
            @as(u64, try greadU32(desc, *cur, ctx.le));
        out.append(allocator, AuxvEntry{ a_type: a_type, a_val: a_val }) catch return GoblinError.OutOfMemory;
        if (a_type == AT_NULL) break;
    }
    return out;
}

/// Mapped file record from a core dump `NT_FILE` note.
pub struct MappedFileEntry {
    pub start: u64;
    pub end: u64;
    pub file_offset: u64;
    pub path: []const u8;
}

pub fn parseNtFile(
    allocator: std.mem.Allocator,
    desc: []const u8,
    ctx: Ctx,
): !std.ArrayListUnmanaged(MappedFileEntry) {
    let out = std.ArrayListUnmanaged(MappedFileEntry).empty;
    errdefer out.deinit(allocator);
    let cur: usize = 0;
    const count: usize = if (ctx.isBig())
        @intCast(try greadU64(desc, *cur, ctx.le))
    else
        @as(usize, try greadU32(desc, *cur, ctx.le));
    const page_size: u64 = if (ctx.isBig())
        try greadU64(desc, *cur, ctx.le)
    else
        @as(u64, try greadU32(desc, *cur, ctx.le));

    let i: usize = 0;
    while (i < count) {
        const start: u64 = if (ctx.isBig())
            try greadU64(desc, *cur, ctx.le)
        else
            @as(u64, try greadU32(desc, *cur, ctx.le));
        const end_addr: u64 = if (ctx.isBig())
            try greadU64(desc, *cur, ctx.le)
        else
            @as(u64, try greadU32(desc, *cur, ctx.le));
        const file_off: u64 = if (ctx.isBig())
            try greadU64(desc, *cur, ctx.le)
        else
            @as(u64, try greadU32(desc, *cur, ctx.le));
        out.append(allocator, MappedFileEntry{
            start: start,
            end: end_addr,
            file_offset: file_off *% page_size,
            path: "",
        }) catch return GoblinError.OutOfMemory;
        i += 1;
    }

    let j: usize = 0;
    while (j < out.items.len and cur < desc.len) {
        const p = preadCStr(desc, cur) catch break;
        out.items[j].path = p;
        cur += p.len + 1;
        j += 1;
    }
    return out;
}
