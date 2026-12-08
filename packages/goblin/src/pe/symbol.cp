// goblin/src/pe/symbol.cp — COFF Symbol Table (`IMAGE_SYMBOL`) and Auxiliary Records

import { GoblinError } from "../error.cp";
import { LE, preadU32, greadU8, greadI16, greadU16, greadU32, greadSlice, checkedAdd, checkedMul } from "../container.cp";
import { Strtab } from "../strtab.cp";

pub const SIZEOF_COFF_SYMBOL: usize = 18;

// Special section numbers
pub const IMAGE_SYM_UNDEFINED: i16 = 0;
pub const IMAGE_SYM_ABSOLUTE: i16 = -1;
pub const IMAGE_SYM_DEBUG: i16 = -2;

// Storage classes
pub const IMAGE_SYM_CLASS_END_OF_FUNCTION: u8 = 0xff;
pub const IMAGE_SYM_CLASS_NULL: u8 = 0;
pub const IMAGE_SYM_CLASS_AUTOMATIC: u8 = 1;
pub const IMAGE_SYM_CLASS_EXTERNAL: u8 = 2;
pub const IMAGE_SYM_CLASS_STATIC: u8 = 3;
pub const IMAGE_SYM_CLASS_REGISTER: u8 = 4;
pub const IMAGE_SYM_CLASS_EXTERNAL_DEF: u8 = 5;
pub const IMAGE_SYM_CLASS_LABEL: u8 = 6;
pub const IMAGE_SYM_CLASS_UNDEFINED_LABEL: u8 = 7;
pub const IMAGE_SYM_CLASS_MEMBER_OF_STRUCT: u8 = 8;
pub const IMAGE_SYM_CLASS_ARGUMENT: u8 = 9;
pub const IMAGE_SYM_CLASS_STRUCT_TAG: u8 = 10;
pub const IMAGE_SYM_CLASS_MEMBER_OF_UNION: u8 = 11;
pub const IMAGE_SYM_CLASS_UNION_TAG: u8 = 12;
pub const IMAGE_SYM_CLASS_TYPE_DEFINITION: u8 = 13;
pub const IMAGE_SYM_CLASS_UNDEFINED_STATIC: u8 = 14;
pub const IMAGE_SYM_CLASS_ENUM_TAG: u8 = 15;
pub const IMAGE_SYM_CLASS_MEMBER_OF_ENUM: u8 = 16;
pub const IMAGE_SYM_CLASS_REGISTER_PARAM: u8 = 17;
pub const IMAGE_SYM_CLASS_BIT_FIELD: u8 = 18;
pub const IMAGE_SYM_CLASS_BLOCK: u8 = 100;
pub const IMAGE_SYM_CLASS_FUNCTION: u8 = 101;
pub const IMAGE_SYM_CLASS_END_OF_STRUCT: u8 = 102;
pub const IMAGE_SYM_CLASS_FILE: u8 = 103;
pub const IMAGE_SYM_CLASS_SECTION: u8 = 104;
pub const IMAGE_SYM_CLASS_WEAK_EXTERNAL: u8 = 105;
pub const IMAGE_SYM_CLASS_CLR_TOKEN: u8 = 107;

// Derived types
pub const IMAGE_SYM_DTYPE_NULL: u16 = 0;
pub const IMAGE_SYM_DTYPE_POINTER: u16 = 1;
pub const IMAGE_SYM_DTYPE_FUNCTION: u16 = 2;
pub const IMAGE_SYM_DTYPE_ARRAY: u16 = 3;

pub fn storageClassToStr(sc: u8): []const u8 {
    switch (sc) {
        IMAGE_SYM_CLASS_NULL => return "NULL",
        IMAGE_SYM_CLASS_AUTOMATIC => return "AUTOMATIC",
        IMAGE_SYM_CLASS_EXTERNAL => return "EXTERNAL",
        IMAGE_SYM_CLASS_STATIC => return "STATIC",
        IMAGE_SYM_CLASS_REGISTER => return "REGISTER",
        IMAGE_SYM_CLASS_EXTERNAL_DEF => return "EXTERNAL_DEF",
        IMAGE_SYM_CLASS_LABEL => return "LABEL",
        IMAGE_SYM_CLASS_FUNCTION => return "FUNCTION",
        IMAGE_SYM_CLASS_FILE => return "FILE",
        IMAGE_SYM_CLASS_SECTION => return "SECTION",
        IMAGE_SYM_CLASS_WEAK_EXTERNAL => return "WEAK_EXTERNAL",
        IMAGE_SYM_CLASS_CLR_TOKEN => return "CLR_TOKEN",
        IMAGE_SYM_CLASS_END_OF_FUNCTION => return "END_OF_FUNCTION",
        else => return "UNKNOWN_STORAGE_CLASS",
    }
}

/// 18-byte COFF Symbol Table entry.
pub struct CoffSymbol {
    pub name: [8]u8;
    pub value: u32;
    pub section_number: i16;
    pub typ: u16;
    pub storage_class: u8;
    pub number_of_aux_symbols: u8;

    pub static fn parse(bytes: []const u8, offset: *usize): !CoffSymbol {
        const end = try checkedAdd(offset.*, SIZEOF_COFF_SYMBOL);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const raw_name = try greadSlice(bytes, offset, 8);
        let name: [8]u8 = [0; 8];
        @memcpy(name[0..8], raw_name);
        const value = try greadU32(bytes, offset, LE);
        const section_number = try greadI16(bytes, offset, LE);
        const typ = try greadU16(bytes, offset, LE);
        const storage_class = try greadU8(bytes, offset);
        const number_of_aux_symbols = try greadU8(bytes, offset);
        return CoffSymbol{
            name: name,
            value: value,
            section_number: section_number,
            typ: typ,
            storage_class: storage_class,
            number_of_aux_symbols: number_of_aux_symbols,
        };
    }

    pub fn isFunctionDefinition(): bool {
        return _.storage_class == IMAGE_SYM_CLASS_EXTERNAL and
            (_.typ >> 4) == IMAGE_SYM_DTYPE_FUNCTION and
            _.section_number > 0;
    }

    pub fn isSectionDefinition(): bool {
        return _.storage_class == IMAGE_SYM_CLASS_STATIC and
            _.typ == 0 and
            _.number_of_aux_symbols > 0;
    }

    pub fn isFile(): bool {
        return _.storage_class == IMAGE_SYM_CLASS_FILE;
    }

    pub fn stringTableOffset(): usize? {
        const z = preadU32(_.name[0..8], 0, LE) catch return null;
        if (z != 0) return null;
        const off = preadU32(_.name[0..8], 4, LE) catch return null;
        return @as(usize, off);
    }

    pub fn resolveName(*_, strtab: Strtab): []const u8 {
        if (st_off := _.stringTableOffset()) {
            return strtab.getAt(st_off) orelse "";
        }
        let len: usize = 0;
        while (len < 8 and _.name[len] != 0) {
            len += 1;
        }
        return _.name[0..len];
    }

    pub fn storageClassStr(): []const u8 {
        return storageClassToStr(_.storage_class);
    }
}

/// COFF Symbol Table container.
pub struct CoffSymbolTable {
    pub bytes: []const u8;
    pub count: usize;

    pub static fn parse(bytes: []const u8, offset: usize, count: usize): !CoffSymbolTable {
        if (count == 0) {
            return CoffSymbolTable{ bytes: "", count: 0 };
        }
        const total = try checkedMul(count, SIZEOF_COFF_SYMBOL);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return CoffSymbolTable{
            bytes: bytes[offset..end],
            count: count,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn get(index: usize): CoffSymbol? {
        if (index >= _.count) return null;
        let off = index * SIZEOF_COFF_SYMBOL;
        return CoffSymbol.parse(_.bytes, *off) catch null;
    }
}
