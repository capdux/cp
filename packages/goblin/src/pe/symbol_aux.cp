// goblin/src/pe/symbol_aux.cp — COFF Auxiliary Symbol Records, Base/Derived Types, and COMDAT Selection

import { GoblinError } from "../error.cp";
import { LE, greadU8, greadU16, greadU32, checkedAdd } from "../container.cp";
import { SIZEOF_COFF_SYMBOL } from "./symbol.cp";

// COFF Symbol Base Types (low 4 bits of typ)
pub const IMAGE_SYM_TYPE_NULL: u16 = 0;
pub const IMAGE_SYM_TYPE_VOID: u16 = 1;
pub const IMAGE_SYM_TYPE_CHAR: u16 = 2;
pub const IMAGE_SYM_TYPE_SHORT: u16 = 3;
pub const IMAGE_SYM_TYPE_INT: u16 = 4;
pub const IMAGE_SYM_TYPE_LONG: u16 = 5;
pub const IMAGE_SYM_TYPE_FLOAT: u16 = 6;
pub const IMAGE_SYM_TYPE_DOUBLE: u16 = 7;
pub const IMAGE_SYM_TYPE_STRUCT: u16 = 8;
pub const IMAGE_SYM_TYPE_UNION: u16 = 9;
pub const IMAGE_SYM_TYPE_ENUM: u16 = 10;
pub const IMAGE_SYM_TYPE_MOE: u16 = 11;
pub const IMAGE_SYM_TYPE_BYTE: u16 = 12;
pub const IMAGE_SYM_TYPE_WORD: u16 = 13;
pub const IMAGE_SYM_TYPE_UINT: u16 = 14;
pub const IMAGE_SYM_TYPE_DWORD: u16 = 15;

// COMDAT Selection Values
pub const IMAGE_COMDAT_SELECT_NODUPLICATES: u8 = 1;
pub const IMAGE_COMDAT_SELECT_ANY: u8 = 2;
pub const IMAGE_COMDAT_SELECT_SAME_SIZE: u8 = 3;
pub const IMAGE_COMDAT_SELECT_EXACT_MATCH: u8 = 4;
pub const IMAGE_COMDAT_SELECT_ASSOCIATIVE: u8 = 5;
pub const IMAGE_COMDAT_SELECT_LARGEST: u8 = 6;

// Weak External Characteristics
pub const IMAGE_WEAK_EXTERN_SEARCH_NOLIBRARY: u32 = 1;
pub const IMAGE_WEAK_EXTERN_SEARCH_LIBRARY: u32 = 2;
pub const IMAGE_WEAK_EXTERN_SEARCH_ALIAS: u32 = 3;
pub const IMAGE_WEAK_EXTERN_ANTI_DEPENDENCY: u32 = 4;

pub fn baseTypeToStr(typ: u16): []const u8 {
    switch (typ & 0x0f) {
        IMAGE_SYM_TYPE_NULL => return "NULL",
        IMAGE_SYM_TYPE_VOID => return "VOID",
        IMAGE_SYM_TYPE_CHAR => return "CHAR",
        IMAGE_SYM_TYPE_SHORT => return "SHORT",
        IMAGE_SYM_TYPE_INT => return "INT",
        IMAGE_SYM_TYPE_LONG => return "LONG",
        IMAGE_SYM_TYPE_FLOAT => return "FLOAT",
        IMAGE_SYM_TYPE_DOUBLE => return "DOUBLE",
        IMAGE_SYM_TYPE_STRUCT => return "STRUCT",
        IMAGE_SYM_TYPE_UNION => return "UNION",
        IMAGE_SYM_TYPE_ENUM => return "ENUM",
        IMAGE_SYM_TYPE_MOE => return "MOE",
        IMAGE_SYM_TYPE_BYTE => return "BYTE",
        IMAGE_SYM_TYPE_WORD => return "WORD",
        IMAGE_SYM_TYPE_UINT => return "UINT",
        IMAGE_SYM_TYPE_DWORD => return "DWORD",
        else => return "UNKNOWN_BASE_TYPE",
    }
}

pub fn derivedTypeToStr(typ: u16): []const u8 {
    switch (typ >> 4) {
        0 => return "NULL",
        1 => return "POINTER",
        2 => return "FUNCTION",
        3 => return "ARRAY",
        else => return "UNKNOWN_DERIVED_TYPE",
    }
}

pub fn comdatSelectToStr(sel: u8): []const u8 {
    switch (sel) {
        IMAGE_COMDAT_SELECT_NODUPLICATES => return "NODUPLICATES",
        IMAGE_COMDAT_SELECT_ANY => return "ANY",
        IMAGE_COMDAT_SELECT_SAME_SIZE => return "SAME_SIZE",
        IMAGE_COMDAT_SELECT_EXACT_MATCH => return "EXACT_MATCH",
        IMAGE_COMDAT_SELECT_ASSOCIATIVE => return "ASSOCIATIVE",
        IMAGE_COMDAT_SELECT_LARGEST => return "LARGEST",
        else => return "UNKNOWN_COMDAT",
    }
}

/// Auxiliary Format 1: Function Definitions (18 bytes).
pub struct AuxFunctionDefinition {
    pub tag_index: u32;
    pub total_size: u32;
    pub pointer_to_linenumber: u32;
    pub pointer_to_next_function: u32;
    pub unused: u16;

    pub static fn parse(bytes: []const u8, offset: usize): !AuxFunctionDefinition {
        const end = try checkedAdd(offset, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const tag_index = try greadU32(bytes, *off, LE);
        const total_size = try greadU32(bytes, *off, LE);
        const ptr_ln = try greadU32(bytes, *off, LE);
        const ptr_next = try greadU32(bytes, *off, LE);
        const unused = try greadU16(bytes, *off, LE);
        return AuxFunctionDefinition{
            tag_index: tag_index,
            total_size: total_size,
            pointer_to_linenumber: ptr_ln,
            pointer_to_next_function: ptr_next,
            unused: unused,
        };
    }
}

/// Auxiliary Format 2: `.bf` and `.ef` Symbols (18 bytes).
pub struct AuxBfAndEfSymbol {
    pub unused1: u32;
    pub linenumber: u16;
    pub unused2: [6]u8;
    pub pointer_to_next_function: u32;
    pub unused3: u16;

    pub static fn parse(bytes: []const u8, offset: usize): !AuxBfAndEfSymbol {
        const end = try checkedAdd(offset, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const unused1 = try greadU32(bytes, *off, LE);
        const linenumber = try greadU16(bytes, *off, LE);
        let unused2: [6]u8 = [0; 6];
        @memcpy(unused2[0..6], bytes[off .. off + 6]);
        off += 6;
        const ptr_next = try greadU32(bytes, *off, LE);
        const unused3 = try greadU16(bytes, *off, LE);
        return AuxBfAndEfSymbol{
            unused1: unused1,
            linenumber: linenumber,
            unused2: unused2,
            pointer_to_next_function: ptr_next,
            unused3: unused3,
        };
    }
}

/// Auxiliary Format 3: Weak Externals (18 bytes).
pub struct AuxWeakExternal {
    pub tag_index: u32;
    pub characteristics: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !AuxWeakExternal {
        const end = try checkedAdd(offset, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const tag_index = try greadU32(bytes, *off, LE);
        const characteristics = try greadU32(bytes, *off, LE);
        return AuxWeakExternal{
            tag_index: tag_index,
            characteristics: characteristics,
        };
    }
}

/// Auxiliary Format 5: Section Definitions (18 bytes).
pub struct AuxSectionDefinition {
    pub length: u32;
    pub number_of_relocations: u16;
    pub number_of_linenumbers: u16;
    pub check_sum: u32;
    pub number: u16;
    pub selection: u8;
    pub unused: u8;
    pub high_number: u16;

    pub static fn parse(bytes: []const u8, offset: usize): !AuxSectionDefinition {
        const end = try checkedAdd(offset, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const length = try greadU32(bytes, *off, LE);
        const num_relocs = try greadU16(bytes, *off, LE);
        const num_lines = try greadU16(bytes, *off, LE);
        const check_sum = try greadU32(bytes, *off, LE);
        const number = try greadU16(bytes, *off, LE);
        const selection = try greadU8(bytes, *off);
        const unused = try greadU8(bytes, *off);
        const high_number = try greadU16(bytes, *off, LE);
        return AuxSectionDefinition{
            length: length,
            number_of_relocations: num_relocs,
            number_of_linenumbers: num_lines,
            check_sum: check_sum,
            number: number,
            selection: selection,
            unused: unused,
            high_number: high_number,
        };
    }

    pub fn associativeSectionNumber(): u32 {
        return @as(u32, _.number) | (@as(u32, _.high_number) << 16);
    }

    pub fn selectionStr(): []const u8 {
        return comdatSelectToStr(_.selection);
    }
}

/// Auxiliary Format 6: CLR Token Definition (18 bytes).
pub struct AuxClrToken {
    pub aux_type: u8;
    pub reserved1: u8;
    pub symbol_table_index: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !AuxClrToken {
        const end = try checkedAdd(offset, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const aux_type = try greadU8(bytes, *off);
        const reserved1 = try greadU8(bytes, *off);
        const sym_idx = try greadU32(bytes, *off, LE);
        return AuxClrToken{
            aux_type: aux_type,
            reserved1: reserved1,
            symbol_table_index: sym_idx,
        };
    }
}
