// goblin/src/pe/relocation.cp — PE Base Relocations and COFF Section Relocations

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

pub const SIZEOF_COFF_RELOCATION: usize = 10;
pub const SIZEOF_BASE_RELOCATION_BLOCK: usize = 8;

// PE Base Relocation Types (IMAGE_REL_BASED_*)
pub const IMAGE_REL_BASED_ABSOLUTE: u16 = 0;
pub const IMAGE_REL_BASED_HIGH: u16 = 1;
pub const IMAGE_REL_BASED_LOW: u16 = 2;
pub const IMAGE_REL_BASED_HIGHLOW: u16 = 3;
pub const IMAGE_REL_BASED_HIGHADJ: u16 = 4;
pub const IMAGE_REL_BASED_MIPS_JMPADDR: u16 = 5;
pub const IMAGE_REL_BASED_ARM_MOV32: u16 = 5;
pub const IMAGE_REL_BASED_RISCV_HIGH20: u16 = 5;
pub const IMAGE_REL_BASED_THUMB_MOV32: u16 = 7;
pub const IMAGE_REL_BASED_RISCV_LOW12I: u16 = 7;
pub const IMAGE_REL_BASED_RISCV_LOW12S: u16 = 8;
pub const IMAGE_REL_BASED_LOONGARCH32_MARK_LA: u16 = 8;
pub const IMAGE_REL_BASED_LOONGARCH64_MARK_LA: u16 = 8;
pub const IMAGE_REL_BASED_MIPS_JMPADDR16: u16 = 9;
pub const IMAGE_REL_BASED_DIR64: u16 = 10;

// COFF x86 (I386) Relocation Types
pub const IMAGE_REL_I386_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_I386_DIR16: u16 = 0x0001;
pub const IMAGE_REL_I386_REL16: u16 = 0x0002;
pub const IMAGE_REL_I386_DIR32: u16 = 0x0006;
pub const IMAGE_REL_I386_DIR32NB: u16 = 0x0007;
pub const IMAGE_REL_I386_SEG12: u16 = 0x0009;
pub const IMAGE_REL_I386_SECTION: u16 = 0x000A;
pub const IMAGE_REL_I386_SECREL: u16 = 0x000B;
pub const IMAGE_REL_I386_TOKEN: u16 = 0x000C;
pub const IMAGE_REL_I386_SECREL7: u16 = 0x000D;
pub const IMAGE_REL_I386_REL32: u16 = 0x0014;

// COFF x86_64 (AMD64) Relocation Types
pub const IMAGE_REL_AMD64_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_AMD64_ADDR64: u16 = 0x0001;
pub const IMAGE_REL_AMD64_ADDR32: u16 = 0x0002;
pub const IMAGE_REL_AMD64_ADDR32NB: u16 = 0x0003;
pub const IMAGE_REL_AMD64_REL32: u16 = 0x0004;
pub const IMAGE_REL_AMD64_REL32_1: u16 = 0x0005;
pub const IMAGE_REL_AMD64_REL32_2: u16 = 0x0006;
pub const IMAGE_REL_AMD64_REL32_3: u16 = 0x0007;
pub const IMAGE_REL_AMD64_REL32_4: u16 = 0x0008;
pub const IMAGE_REL_AMD64_REL32_5: u16 = 0x0009;
pub const IMAGE_REL_AMD64_SECTION: u16 = 0x000A;
pub const IMAGE_REL_AMD64_SECREL: u16 = 0x000B;
pub const IMAGE_REL_AMD64_SECREL7: u16 = 0x000C;
pub const IMAGE_REL_AMD64_TOKEN: u16 = 0x000D;
pub const IMAGE_REL_AMD64_SREL32: u16 = 0x000E;
pub const IMAGE_REL_AMD64_PAIR: u16 = 0x000F;
pub const IMAGE_REL_AMD64_SSPAN32: u16 = 0x0010;

// COFF ARM64 Relocation Types
pub const IMAGE_REL_ARM64_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_ARM64_ADDR32: u16 = 0x0001;
pub const IMAGE_REL_ARM64_ADDR32NB: u16 = 0x0002;
pub const IMAGE_REL_ARM64_BRANCH26: u16 = 0x0003;
pub const IMAGE_REL_ARM64_PAGEBASE_REL21: u16 = 0x0004;
pub const IMAGE_REL_ARM64_REL21: u16 = 0x0005;
pub const IMAGE_REL_ARM64_PAGEOFFSET_12A: u16 = 0x0006;
pub const IMAGE_REL_ARM64_PAGEOFFSET_12L: u16 = 0x0007;
pub const IMAGE_REL_ARM64_SECREL: u16 = 0x0008;
pub const IMAGE_REL_ARM64_SECREL_LOW12A: u16 = 0x0009;
pub const IMAGE_REL_ARM64_SECREL_HIGH12A: u16 = 0x000A;
pub const IMAGE_REL_ARM64_SECREL_LOW12L: u16 = 0x000B;
pub const IMAGE_REL_ARM64_TOKEN: u16 = 0x000C;
pub const IMAGE_REL_ARM64_SECTION: u16 = 0x000D;
pub const IMAGE_REL_ARM64_ADDR64: u16 = 0x000E;
pub const IMAGE_REL_ARM64_BRANCH19: u16 = 0x000F;
pub const IMAGE_REL_ARM64_BRANCH14: u16 = 0x0010;
pub const IMAGE_REL_ARM64_REL32: u16 = 0x0011;

pub fn baseRelocTypeToStr(typ: u16): []const u8 {
    switch (typ) {
        IMAGE_REL_BASED_ABSOLUTE => return "IMAGE_REL_BASED_ABSOLUTE",
        IMAGE_REL_BASED_HIGH => return "IMAGE_REL_BASED_HIGH",
        IMAGE_REL_BASED_LOW => return "IMAGE_REL_BASED_LOW",
        IMAGE_REL_BASED_HIGHLOW => return "IMAGE_REL_BASED_HIGHLOW",
        IMAGE_REL_BASED_HIGHADJ => return "IMAGE_REL_BASED_HIGHADJ",
        IMAGE_REL_BASED_MIPS_JMPADDR => return "IMAGE_REL_BASED_MIPS_JMPADDR",
        IMAGE_REL_BASED_THUMB_MOV32 => return "IMAGE_REL_BASED_THUMB_MOV32",
        IMAGE_REL_BASED_RISCV_LOW12S => return "IMAGE_REL_BASED_RISCV_LOW12S",
        IMAGE_REL_BASED_MIPS_JMPADDR16 => return "IMAGE_REL_BASED_MIPS_JMPADDR16",
        IMAGE_REL_BASED_DIR64 => return "IMAGE_REL_BASED_DIR64",
        else => return "IMAGE_REL_BASED_UNKNOWN",
    }
}

/// COFF Section Relocation Entry (10 bytes).
pub struct CoffRelocation {
    pub virtual_address: u32;
    pub symbol_table_index: u32;
    pub typ: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !CoffRelocation {
        const va = try greadU32(bytes, offset, LE);
        const sym_idx = try greadU32(bytes, offset, LE);
        const typ = try greadU16(bytes, offset, LE);
        return CoffRelocation{
            virtual_address: va,
            symbol_table_index: sym_idx,
            typ: typ,
        };
    }
}

/// A single 16-bit entry inside a PE Base Relocation Block.
pub struct BaseRelocationEntry {
    pub typ: u16;
    pub offset: u16;

    pub static fn fromWord(word: u16): BaseRelocationEntry {
        return BaseRelocationEntry{
            typ: word >> 12,
            offset: word & 0x0fff,
        };
    }

    pub fn typeStr(): []const u8 {
        return baseRelocTypeToStr(_.typ);
    }
}

/// A PE Base Relocation Block (`IMAGE_BASE_RELOCATION`).
pub struct BaseRelocationBlock {
    pub page_rva: u32;
    pub block_size: u32;
    pub entries: std.ArrayListUnmanaged(BaseRelocationEntry);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }
}

/// Parsed PE Base Relocation Table (`.reloc` / DataDirectory[5]).
pub struct BaseRelocations {
    pub blocks: std.ArrayListUnmanaged(BaseRelocationBlock);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        opts: PeOptions,
    ): !BaseRelocations {
        let blocks = std.ArrayListUnmanaged(BaseRelocationBlock).empty;
        errdefer {
            let k: usize = 0;
            while (k < blocks.items.len) {
                blocks.items[k].deinit(allocator);
                k += 1;
            }
            blocks.deinit(allocator);
        }

        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        const dir_end = try checkedAdd(dir_off, @as(usize, dd.size));
        if (dir_end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = dir_off + 0;
        while (cur + SIZEOF_BASE_RELOCATION_BLOCK <= dir_end) {
            const page_rva = try greadU32(bytes, *cur, LE);
            const block_size = try greadU32(bytes, *cur, LE);
            if (block_size < SIZEOF_BASE_RELOCATION_BLOCK) break;
            const entry_bytes = @as(usize, block_size) - SIZEOF_BASE_RELOCATION_BLOCK;
            const block_end = try checkedAdd(cur, entry_bytes);
            if (block_end > dir_end) break;

            let entries = std.ArrayListUnmanaged(BaseRelocationEntry).empty;
            errdefer entries.deinit(allocator);
            while (cur + 2 <= block_end) {
                const word = try greadU16(bytes, *cur, LE);
                entries.append(allocator, BaseRelocationEntry.fromWord(word)) catch return GoblinError.OutOfMemory;
            }
            cur = block_end;

            blocks.append(allocator, BaseRelocationBlock{
                page_rva: page_rva,
                block_size: block_size,
                entries: entries,
            }) catch return GoblinError.OutOfMemory;
        }

        return BaseRelocations{ blocks: blocks, allocator: allocator };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.blocks.items.len) {
            _.blocks.items[i].deinit(_.allocator);
            i += 1;
        }
        _.blocks.deinit(_.allocator);
    }
}
