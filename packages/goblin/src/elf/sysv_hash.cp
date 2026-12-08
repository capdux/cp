// goblin/src/elf/sysv_hash.cp — SysV ELF Hash Table (`SHT_HASH`), Section Groups (`SHT_GROUP`), and `SHT_SYMTAB_SHNDX`

import { GoblinError } from "../error.cp";
import { Endian, preadU32, greadU32, checkedAdd, checkedMul, bytesEqual } from "../container.cp";
import { Sym, Symtab } from "./sym.cp";
import { Strtab } from "../strtab.cp";

pub const STN_UNDEF: u32 = 0;

/// Standard ELF SysV symbol hash function.
pub fn elfHash(symbol: []const u8): u32 {
    let h: u32 = 0;
    let i: usize = 0;
    while (i < symbol.len) {
        h = (h << 4) +% @as(u32, symbol[i]);
        const g = h & 0xf000_0000;
        if (g != 0) {
            h ^= g >> 24;
        }
        h &= ~g;
        i += 1;
    }
    return h;
}

/// Parsed SysV ELF Hash Table (`SHT_HASH` / `DT_HASH`).
pub struct SysvHashTable {
    pub nbucket: u32;
    pub nchain: u32;
    pub bytes: []const u8;
    pub buckets_offset: usize;
    pub chains_offset: usize;
    pub endian: Endian;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !SysvHashTable {
        if (offset + 8 > bytes.len) return GoblinError.BufferTooShort;
        const nbucket = try preadU32(bytes, offset, endian);
        const nchain = try preadU32(bytes, offset + 4, endian);
        const buckets_offset = offset + 8;
        const buckets_bytes = try checkedMul(@as(usize, nbucket), 4);
        const chains_offset = try checkedAdd(buckets_offset, buckets_bytes);
        const chains_bytes = try checkedMul(@as(usize, nchain), 4);
        const end = try checkedAdd(chains_offset, chains_bytes);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        return SysvHashTable{
            nbucket: nbucket,
            nchain: nchain,
            bytes: bytes,
            buckets_offset: buckets_offset,
            chains_offset: chains_offset,
            endian: endian,
        };
    }

    /// Looks up a symbol by name in `dynsyms` using the SysV hash table.
    pub fn find(symbol: []const u8, dynsyms: Symtab, dynstrtab: Strtab): Sym? {
        if (_.nbucket == 0) return null;
        const h = elfHash(symbol);
        const bucket_idx: usize = @as(usize, h % _.nbucket);
        let sym_idx = preadU32(_.bytes, _.buckets_offset + bucket_idx * 4, _.endian) catch return null;
        let steps: u32 = 0;

        while (sym_idx != STN_UNDEF and sym_idx < _.nchain and steps < _.nchain) {
            if (sym := dynsyms.get(@as(usize, sym_idx))) {
                if (name := dynstrtab.getAt(sym.st_name)) {
                    if (bytesEqual(name, symbol)) {
                        return sym;
                    }
                }
            }
            sym_idx = preadU32(_.bytes, _.chains_offset + @as(usize, sym_idx) * 4, _.endian) catch return null;
            steps += 1;
        }
        return null;
    }
}

/// Parsed ELF Section Group (`SHT_GROUP`).
pub struct SectionGroup {
    pub flags: u32;
    pub section_indices: std.ArrayListUnmanaged(u32);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        size_bytes: usize,
        endian: Endian,
    ): !SectionGroup {
        if (size_bytes < 4) return GoblinError.Malformed;
        const end = try checkedAdd(offset, size_bytes);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const flags = try greadU32(bytes, *cur, endian);

        let indices = std.ArrayListUnmanaged(u32).empty;
        errdefer indices.deinit(allocator);
        while (cur + 4 <= end) {
            const idx = try greadU32(bytes, *cur, endian);
            indices.append(allocator, idx) catch return GoblinError.OutOfMemory;
        }
        return SectionGroup{
            flags: flags,
            section_indices: indices,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.section_indices.deinit(_.allocator);
    }

    pub fn isComdat(): bool {
        return (_.flags & 0x1) != 0;
    }
}

/// Extended Symbol Table Section Indices (`SHT_SYMTAB_SHNDX`).
pub struct SymtabShndxSection {
    pub bytes: []const u8;
    pub count: usize;
    pub endian: Endian;

    pub static fn parse(bytes: []const u8, offset: usize, size_bytes: usize, endian: Endian): !SymtabShndxSection {
        const end = try checkedAdd(offset, size_bytes);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return SymtabShndxSection{
            bytes: bytes[offset..end],
            count: size_bytes / 4,
            endian: endian,
        };
    }

    pub fn get(sym_index: usize): u32? {
        if (sym_index >= _.count) return null;
        return preadU32(_.bytes, sym_index * 4, _.endian) catch null;
    }
}
