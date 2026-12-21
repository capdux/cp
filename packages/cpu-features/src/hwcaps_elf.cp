// cpu-features::hwcaps_elf — Linux ELF Auxiliary Vector (AT_HWCAP / AT_PLATFORM) parser
const std = @import("std");

/// Standard Linux ELF auxiliary vector (`<linux/auxvec.h>`) type constants.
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
pub const AT_DCACHEBSIZE: u64 = 19;
pub const AT_ICACHEBSIZE: u64 = 20;
pub const AT_UCACHEBSIZE: u64 = 21;
pub const AT_SECURE: u64 = 23;
pub const AT_BASE_PLATFORM: u64 = 24;
pub const AT_RANDOM: u64 = 25;
pub const AT_HWCAP2: u64 = 26;
pub const AT_EXECFN: u64 = 31;
pub const AT_SYSINFO_EHDR: u64 = 33;

/// Single decoded ELF auxiliary vector entry (`Elf64_auxv_t` / `Elf32_auxv_t`).
pub struct ElfAuxvEntry {
    pub a_type: u64,
    pub a_val: u64,
}

/// Hardware capabilities pair matching `cpu_features::HardwareCapabilities`.
pub struct HardwareCapabilities {
    pub hwcaps: u64,
    pub hwcaps2: u64,
    pub page_size: u64,
    pub dcache_bsize: u64,
    pub icache_bsize: u64,
    pub ucache_bsize: u64,
    pub clktck: u64,

    pub static fn empty(): HardwareCapabilities {
        return HardwareCapabilities{
            hwcaps: 0,
            hwcaps2: 0,
            page_size: 0,
            dcache_bsize: 0,
            icache_bsize: 0,
            ucache_bsize: 0,
            clktck: 0,
        };
    }

    pub fn hasHwcap(mask: u64): bool {
        return (_.hwcaps & mask) == mask;
    }

    pub fn hasHwcap2(mask: u64): bool {
        return (_.hwcaps2 & mask) == mask;
    }

    pub fn merge(*_, other: HardwareCapabilities) {
        _.hwcaps |= other.hwcaps;
        _.hwcaps2 |= other.hwcaps2;
        if (_.page_size == 0) _.page_size = other.page_size;
        if (_.dcache_bsize == 0) _.dcache_bsize = other.dcache_bsize;
        if (_.icache_bsize == 0) _.icache_bsize = other.icache_bsize;
        if (_.ucache_bsize == 0) _.ucache_bsize = other.ucache_bsize;
        if (_.clktck == 0) _.clktck = other.clktck;
    }
}

/// Parse a raw 64-bit ELF `/proc/self/auxv` binary buffer into `HardwareCapabilities`.
pub fn parseAuxv64(raw: []const u8, little_endian: bool): HardwareCapabilities {
    let caps = HardwareCapabilities.empty();
    let endian: std.builtin.Endian = if (little_endian) .little else .big;
    let pos: usize = 0;
    while (pos + 16 <= raw.len) : (pos += 16) {
        let a_type = std.mem.readInt(u64, raw[pos .. pos + 8][0..8], endian);
        let a_val = std.mem.readInt(u64, raw[pos + 8 .. pos + 16][0..8], endian);
        if (a_type == AT_NULL) break;
        applyAuxvEntry(&caps, a_type, a_val);
    }
    return caps;
}

/// Parse a raw 32-bit ELF `/proc/self/auxv` binary buffer into `HardwareCapabilities`.
pub fn parseAuxv32(raw: []const u8, little_endian: bool): HardwareCapabilities {
    let caps = HardwareCapabilities.empty();
    let endian: std.builtin.Endian = if (little_endian) .little else .big;
    let pos: usize = 0;
    while (pos + 8 <= raw.len) : (pos += 8) {
        let a_type = @as(u64, std.mem.readInt(u32, raw[pos .. pos + 4][0..4], endian));
        let a_val = @as(u64, std.mem.readInt(u32, raw[pos + 4 .. pos + 8][0..4], endian));
        if (a_type == AT_NULL) break;
        applyAuxvEntry(&caps, a_type, a_val);
    }
    return caps;
}

fn applyAuxvEntry(caps: *HardwareCapabilities, a_type: u64, a_val: u64) {
    if (a_type == AT_HWCAP) {
        caps.hwcaps = a_val;
    } else if (a_type == AT_HWCAP2) {
        caps.hwcaps2 = a_val;
    } else if (a_type == AT_PAGESZ) {
        caps.page_size = a_val;
    } else if (a_type == AT_DCACHEBSIZE) {
        caps.dcache_bsize = a_val;
    } else if (a_type == AT_ICACHEBSIZE) {
        caps.icache_bsize = a_val;
    } else if (a_type == AT_UCACHEBSIZE) {
        caps.ucache_bsize = a_val;
    } else if (a_type == AT_CLKTCK) {
        caps.clktck = a_val;
    }
}

/// Encode a list of `ElfAuxvEntry` items into a 64-bit auxv byte buffer (with trailing `AT_NULL`).
pub fn encodeAuxv64(allocator: std.mem.Allocator, entries: []const ElfAuxvEntry, little_endian: bool): ![]u8 {
    let endian: std.builtin.Endian = if (little_endian) .little else .big;
    let out = try unsafe { allocator.alloc(u8, (entries.len + 1) * 16) };
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        let base = i * 16;
        std.mem.writeInt(u64, out[base .. base + 8][0..8], entries[i].a_type, endian);
        std.mem.writeInt(u64, out[base + 8 .. base + 16][0..8], entries[i].a_val, endian);
    }
    let tail = entries.len * 16;
    std.mem.writeInt(u64, out[tail .. tail + 8][0..8], AT_NULL, endian);
    std.mem.writeInt(u64, out[tail + 8 .. tail + 16][0..8], 0, endian);
    return out;
}

/// Map an `AT_*` numeric tag to its human-readable symbolic name.
pub fn auxvTypeName(a_type: u64): []const u8 {
    return switch (a_type) {
        AT_NULL => "AT_NULL",
        AT_PAGESZ => "AT_PAGESZ",
        AT_PLATFORM => "AT_PLATFORM",
        AT_HWCAP => "AT_HWCAP",
        AT_CLKTCK => "AT_CLKTCK",
        AT_DCACHEBSIZE => "AT_DCACHEBSIZE",
        AT_ICACHEBSIZE => "AT_ICACHEBSIZE",
        AT_UCACHEBSIZE => "AT_UCACHEBSIZE",
        AT_SECURE => "AT_SECURE",
        AT_BASE_PLATFORM => "AT_BASE_PLATFORM",
        AT_HWCAP2 => "AT_HWCAP2",
        AT_EXECFN => "AT_EXECFN",
        else => "AT_UNKNOWN",
    };
}
