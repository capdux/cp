// goblin/src/elf/symver.cp — GNU Symbol Versioning (SHT_GNU_VERSYM, SHT_GNU_VERDEF, SHT_GNU_VERNEED)

import { GoblinError } from "../error.cp";
import { Ctx, Endian, preadU16, greadU16, greadU32, checkedAdd, checkedMul } from "../container.cp";

pub const SIZEOF_VERSYM: usize = 2;
pub const SIZEOF_VERDEF: usize = 20;
pub const SIZEOF_VERDAUX: usize = 8;
pub const SIZEOF_VERNEED: usize = 16;
pub const SIZEOF_VERNAUX: usize = 16;

// Special version indices
pub const VER_NDX_LOCAL: u16 = 0;
pub const VER_NDX_GLOBAL: u16 = 1;
pub const VER_NDX_LORESERVE: u16 = 0xff00;
pub const VER_NDX_ELIMINATE: u16 = 0xff01;

// Versym masks
pub const VERSYM_VERSION: u16 = 0x7fff;
pub const VERSYM_HIDDEN: u16 = 0x8000;

// Verdef / Verneed flags
pub const VER_FLG_BASE: u16 = 0x1;
pub const VER_FLG_WEAK: u16 = 0x2;
pub const VER_FLG_INFO: u16 = 0x4;

// Current structure revisions
pub const VER_DEF_CURRENT: u16 = 1;
pub const VER_NEED_CURRENT: u16 = 1;

/// Symbol version table entry (`Elf32_Versym` / `Elf64_Versym`).
pub struct Versym {
    pub vs_val: u16;

    pub fn isLocal(): bool {
        return _.version() == VER_NDX_LOCAL;
    }

    pub fn isGlobal(): bool {
        return _.version() == VER_NDX_GLOBAL;
    }

    pub fn isHidden(): bool {
        return (_.vs_val & VERSYM_HIDDEN) != 0;
    }

    pub fn version(): u16 {
        return _.vs_val & VERSYM_VERSION;
    }
}

/// Parsed `SHT_GNU_VERSYM` section.
pub struct VersymSection {
    pub bytes: []const u8;
    pub count: usize;
    pub endian: Endian;

    pub static fn parse(bytes: []const u8, offset: usize, size_bytes: usize, ctx: Ctx): !VersymSection {
        const end = try checkedAdd(offset, size_bytes);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return VersymSection{
            bytes: bytes[offset..end],
            count: size_bytes / SIZEOF_VERSYM,
            endian: ctx.le,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn getAt(index: usize): Versym? {
        if (index >= _.count) return null;
        const val = preadU16(_.bytes, index * SIZEOF_VERSYM, _.endian) catch return null;
        return Versym{ vs_val: val };
    }
}

/// Auxiliary version definition entry (`Elf32_Verdaux` / `Elf64_Verdaux`).
pub struct Verdaux {
    pub vda_name: u32;
    pub vda_next: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Verdaux {
        const vda_name = try greadU32(bytes, offset, endian);
        const vda_next = try greadU32(bytes, offset, endian);
        return Verdaux{ vda_name: vda_name, vda_next: vda_next };
    }
}

/// Version definition entry (`Elf32_Verdef` / `Elf64_Verdef`).
pub struct Verdef {
    pub vd_version: u16;
    pub vd_flags: u16;
    pub vd_ndx: u16;
    pub vd_cnt: u16;
    pub vd_hash: u32;
    pub vd_aux: u32;
    pub vd_next: u32;
    pub aux_entries: std.ArrayListUnmanaged(Verdaux);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.aux_entries.deinit(allocator);
    }

    pub fn isBase(): bool {
        return (_.vd_flags & VER_FLG_BASE) != 0;
    }

    pub fn isWeak(): bool {
        return (_.vd_flags & VER_FLG_WEAK) != 0;
    }
}

/// Parsed `SHT_GNU_VERDEF` section.
pub struct VerdefSection {
    pub defs: std.ArrayListUnmanaged(Verdef);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        count: usize,
        ctx: Ctx,
    ): !VerdefSection {
        let defs = std.ArrayListUnmanaged(Verdef).empty;
        errdefer {
            let k: usize = 0;
            while (k < defs.items.len) {
                defs.items[k].deinit(allocator);
                k += 1;
            }
            defs.deinit(allocator);
        }

        let cur: usize = offset + 0;
        let i: usize = 0;
        while (i < count) {
            const entry_start = cur;
            let off: usize = cur + 0;
            const vd_version = try greadU16(bytes, *off, ctx.le);
            const vd_flags = try greadU16(bytes, *off, ctx.le);
            const vd_ndx = try greadU16(bytes, *off, ctx.le);
            const vd_cnt = try greadU16(bytes, *off, ctx.le);
            const vd_hash = try greadU32(bytes, *off, ctx.le);
            const vd_aux = try greadU32(bytes, *off, ctx.le);
            const vd_next = try greadU32(bytes, *off, ctx.le);

            let aux_entries = std.ArrayListUnmanaged(Verdaux).empty;
            errdefer aux_entries.deinit(allocator);

            let aux_cur = try checkedAdd(entry_start, @as(usize, vd_aux));
            let j: u16 = 0;
            while (j < vd_cnt) {
                let aoff: usize = aux_cur + 0;
                const aux = try Verdaux.parse(bytes, *aoff, ctx.le);
                aux_entries.append(allocator, aux) catch return GoblinError.OutOfMemory;
                if (aux.vda_next == 0) break;
                aux_cur = try checkedAdd(aux_cur, @as(usize, aux.vda_next));
                j += 1;
            }

            defs.append(allocator, Verdef{
                vd_version: vd_version,
                vd_flags: vd_flags,
                vd_ndx: vd_ndx,
                vd_cnt: vd_cnt,
                vd_hash: vd_hash,
                vd_aux: vd_aux,
                vd_next: vd_next,
                aux_entries: aux_entries,
            }) catch return GoblinError.OutOfMemory;

            if (vd_next == 0) break;
            cur = try checkedAdd(entry_start, @as(usize, vd_next));
            i += 1;
        }

        return VerdefSection{ defs: defs, allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.defs.items.len) {
            _.defs.items[i].deinit(_.allocator);
            i += 1;
        }
        _.defs.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.defs.items.len;
    }
}

/// Auxiliary version dependency entry (`Elf32_Vernaux` / `Elf64_Vernaux`).
pub struct Vernaux {
    pub vna_hash: u32;
    pub vna_flags: u16;
    pub vna_other: u16;
    pub vna_name: u32;
    pub vna_next: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Vernaux {
        const vna_hash = try greadU32(bytes, offset, endian);
        const vna_flags = try greadU16(bytes, offset, endian);
        const vna_other = try greadU16(bytes, offset, endian);
        const vna_name = try greadU32(bytes, offset, endian);
        const vna_next = try greadU32(bytes, offset, endian);
        return Vernaux{
            vna_hash: vna_hash,
            vna_flags: vna_flags,
            vna_other: vna_other,
            vna_name: vna_name,
            vna_next: vna_next,
        };
    }

    pub fn version(): u16 {
        return _.vna_other & VERSYM_VERSION;
    }

    pub fn isHidden(): bool {
        return (_.vna_other & VERSYM_HIDDEN) != 0;
    }
}

/// Version dependency entry (`Elf32_Verneed` / `Elf64_Verneed`).
pub struct Verneed {
    pub vn_version: u16;
    pub vn_cnt: u16;
    pub vn_file: u32;
    pub vn_aux: u32;
    pub vn_next: u32;
    pub aux_entries: std.ArrayListUnmanaged(Vernaux);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.aux_entries.deinit(allocator);
    }
}

/// Parsed `SHT_GNU_VERNEED` section.
pub struct VerneedSection {
    pub needs: std.ArrayListUnmanaged(Verneed);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        count: usize,
        ctx: Ctx,
    ): !VerneedSection {
        let needs = std.ArrayListUnmanaged(Verneed).empty;
        errdefer {
            let k: usize = 0;
            while (k < needs.items.len) {
                needs.items[k].deinit(allocator);
                k += 1;
            }
            needs.deinit(allocator);
        }

        let cur: usize = offset + 0;
        let i: usize = 0;
        while (i < count) {
            const entry_start = cur;
            let off: usize = cur + 0;
            const vn_version = try greadU16(bytes, *off, ctx.le);
            const vn_cnt = try greadU16(bytes, *off, ctx.le);
            const vn_file = try greadU32(bytes, *off, ctx.le);
            const vn_aux = try greadU32(bytes, *off, ctx.le);
            const vn_next = try greadU32(bytes, *off, ctx.le);

            let aux_entries = std.ArrayListUnmanaged(Vernaux).empty;
            errdefer aux_entries.deinit(allocator);

            let aux_cur = try checkedAdd(entry_start, @as(usize, vn_aux));
            let j: u16 = 0;
            while (j < vn_cnt) {
                let aoff: usize = aux_cur + 0;
                const aux = try Vernaux.parse(bytes, *aoff, ctx.le);
                aux_entries.append(allocator, aux) catch return GoblinError.OutOfMemory;
                if (aux.vna_next == 0) break;
                aux_cur = try checkedAdd(aux_cur, @as(usize, aux.vna_next));
                j += 1;
            }

            needs.append(allocator, Verneed{
                vn_version: vn_version,
                vn_cnt: vn_cnt,
                vn_file: vn_file,
                vn_aux: vn_aux,
                vn_next: vn_next,
                aux_entries: aux_entries,
            }) catch return GoblinError.OutOfMemory;

            if (vn_next == 0) break;
            cur = try checkedAdd(entry_start, @as(usize, vn_next));
            i += 1;
        }

        return VerneedSection{ needs: needs, allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.needs.items.len) {
            _.needs.items[i].deinit(_.allocator);
            i += 1;
        }
        _.needs.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.needs.items.len;
    }
}
