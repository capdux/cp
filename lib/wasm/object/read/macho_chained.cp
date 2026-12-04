// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O dyld chained fixups, slide pointer bitfield decoders (v1/v2/v3/v5),
// export trie traversal, and dyld bind/rebase opcode decoders mirroring
// `object::read::macho::{dyld_cache, relocation, symbol}` & `macho.rs`.

import { Endianness } from "../common.cp";
import {
    DYLD_CHAINED_IMPORT,
    DYLD_CHAINED_IMPORT_ADDEND,
    DYLD_CHAINED_IMPORT_ADDEND64,
    DYLD_CHAINED_PTR_64,
    DYLD_CHAINED_PTR_64_OFFSET,
    DYLD_CHAINED_PTR_ARM64E,
    DYLD_CHAINED_PTR_ARM64E_USERLAND,
    DYLD_CHAINED_PTR_ARM64E_USERLAND24,
    DYLD_CHAINED_PTR_START_NONE,
    EXPORT_SYMBOL_FLAGS_KIND_MASK,
    EXPORT_SYMBOL_FLAGS_KIND_REGULAR,
    EXPORT_SYMBOL_FLAGS_KIND_THREAD_LOCAL,
    EXPORT_SYMBOL_FLAGS_KIND_ABSOLUTE,
    EXPORT_SYMBOL_FLAGS_WEAK_DEFINITION,
    EXPORT_SYMBOL_FLAGS_REEXPORT,
    EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER,
    BIND_OPCODE_MASK,
    BIND_IMMEDIATE_MASK,
    BIND_OPCODE_DONE,
    BIND_OPCODE_SET_DYLIB_ORDINAL_IMM,
    BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB,
    BIND_OPCODE_SET_DYLIB_SPECIAL_IMM,
    BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM,
    BIND_OPCODE_SET_TYPE_IMM,
    BIND_OPCODE_SET_ADDEND_SLEB,
    BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB,
    BIND_OPCODE_ADD_ADDR_ULEB,
    BIND_OPCODE_DO_BIND,
    BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB,
    BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED,
    BIND_OPCODE_DO_BIND_ULEB_TIMES_SKIPPING_ULEB,
    REBASE_OPCODE_MASK,
    REBASE_IMMEDIATE_MASK,
    REBASE_OPCODE_DONE,
    REBASE_OPCODE_SET_TYPE_IMM,
    REBASE_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB,
    REBASE_OPCODE_ADD_ADDR_ULEB,
    REBASE_OPCODE_ADD_ADDR_IMM_SCALED,
    REBASE_OPCODE_DO_REBASE_IMM_TIMES,
    REBASE_OPCODE_DO_REBASE_ULEB_TIMES,
    REBASE_OPCODE_DO_REBASE_ADD_ADDR_ULEB,
    REBASE_OPCODE_DO_REBASE_ULEB_TIMES_SKIPPING_ULEB,
} from "../macho.cp";
import { ReadObjError, readSleb128, readUleb128 } from "./mod.cp";
import { machoReadU32, machoReadU64 } from "./macho_file.cp";

const FEATURE_OBJECT_MACHO_CHAINED: bool = true;

// ============================================================================
// Dyld Chained Fixups (`LC_DYLD_CHAINED_FIXUPS`)
// ============================================================================

/// Parsed 28-byte `DyldChainedFixupsHeader`.
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedChainedFixupsHeader {
    /// Fixups format version (0).
    pub fixups_version: u32 = 0,
    /// Byte offset of `DyldChainedStartsInImage`.
    pub starts_offset: u32 = 0,
    /// Byte offset of imports table.
    pub imports_offset: u32 = 0,
    /// Byte offset of symbol string pool.
    pub symbols_offset: u32 = 0,
    /// Number of imported symbols.
    pub imports_count: u32 = 0,
    /// Import entry format (`DYLD_CHAINED_IMPORT*`).
    pub imports_format: u32 = DYLD_CHAINED_IMPORT,
    /// Symbol encoding (0 = uncompressed).
    pub symbols_format: u32 = 0,

    /// Parse a 28-byte `DyldChainedFixupsHeader` from `data`.
    pub static fn parse(data: []const u8, endian: Endianness): ReadObjError!ParsedChainedFixupsHeader {
        if (data.len < 28) { return ReadObjError.UnexpectedEof; }
        return ParsedChainedFixupsHeader {
            fixups_version: machoReadU32(data, 0, endian)?,
            starts_offset: machoReadU32(data, 4, endian)?,
            imports_offset: machoReadU32(data, 8, endian)?,
            symbols_offset: machoReadU32(data, 12, endian)?,
            imports_count: machoReadU32(data, 16, endian)?,
            imports_format: machoReadU32(data, 20, endian)?,
            symbols_format: machoReadU32(data, 24, endian)?,
        };
    }
}

/// Decoded chained fixup import entry (unified across `IMPORT`, `IMPORT_ADDEND`, `IMPORT_ADDEND64`).
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DecodedChainedImport {
    /// Library ordinal (1-based dylib index or special negative ordinal).
    pub lib_ordinal: i32 = 0,
    /// True if this is a weak import.
    pub weak_import: bool = false,
    /// Offset of the symbol name in the chained symbols pool.
    pub name_offset: u32 = 0,
    /// Constant signed addend.
    pub addend: i64 = 0,

    /// Decode a 4-byte `DYLD_CHAINED_IMPORT` word.
    pub static fn fromBasic(raw: u32): DecodedChainedImport {
        const lib = ((raw & 0xFF) as i8) as i32;
        const weak = ((raw >> 8) & 1) != 0;
        const name_off = raw >> 9;
        return DecodedChainedImport {
            lib_ordinal: lib,
            weak_import: weak,
            name_offset: name_off,
            addend: 0,
        };
    }

    /// Decode an 8-byte `DYLD_CHAINED_IMPORT_ADDEND` entry.
    pub static fn fromAddend(raw: u32, addend: i32): DecodedChainedImport {
        let base = DecodedChainedImport.fromBasic(raw);
        base.addend = addend as i64;
        return base;
    }

    /// Decode a 16-byte `DYLD_CHAINED_IMPORT_ADDEND64` entry.
    pub static fn fromAddend64(raw: u64, addend: i64): DecodedChainedImport {
        const lib = ((raw & 0xFFFF) as i16) as i32;
        const weak = ((raw >> 16) & 1) != 0;
        const name_off = ((raw >> 17) & 0xFFFFFFFF) as u32;
        return DecodedChainedImport {
            lib_ordinal: lib,
            weak_import: weak,
            name_offset: name_off,
            addend: addend,
        };
    }
}

/// Decoded 64-bit chained fixup pointer (`DYLD_CHAINED_PTR_64` / `DYLD_CHAINED_PTR_64_OFFSET`).
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DecodedChainedPtr64 {
    /// Raw 64-bit pointer value.
    pub raw: u64 = 0,

    /// Return true if this entry is a bind (bit 63 == 1), false if rebase.
    pub fn isBind(): bool { return ((_.raw >> 63) & 1) != 0; }
    /// Stride in 4-byte units to the next fixup in the page chain (bits 51..62).
    pub fn nextStride(): u64 { return (_.raw >> 51) & 0xFFF; }
    /// Rebase target address/offset (low 36 bits).
    pub fn rebaseTarget(): u64 { return _.raw & 0x0000000FFFFFFFFF; }
    /// Rebase high8 byte (bits 36..43).
    pub fn rebaseHigh8(): u8 { return ((_.raw >> 36) & 0xFF) as u8; }
    /// Bind ordinal (low 24 bits).
    pub fn bindOrdinal(): u32 { return (_.raw & 0x00FFFFFF) as u32; }
    /// Bind addend (bits 24..31).
    pub fn bindAddend(): u8 { return ((_.raw >> 24) & 0xFF) as u8; }
}

/// Decoded ARM64E chained fixup pointer (`DYLD_CHAINED_PTR_ARM64E*`).
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DecodedChainedPtrArm64e {
    /// Raw 64-bit pointer value.
    pub raw: u64 = 0,

    /// Return true if PAC authenticated (bit 63 == 1).
    pub fn isAuth(): bool { return ((_.raw >> 63) & 1) != 0; }
    /// Return true if bind (bit 62 == 1), false if rebase.
    pub fn isBind(): bool { return ((_.raw >> 62) & 1) != 0; }
    /// Stride in 8-byte (or 4-byte) units to the next fixup in the chain (bits 51..61).
    pub fn nextStride(): u64 { return (_.raw >> 51) & 0x7FF; }
    /// PAC signing key (bits 49..50, valid when `isAuth()`).
    pub fn authKey(): u8 { return ((_.raw >> 49) & 0x03) as u8; }
    /// PAC address diversity flag (bit 48, valid when `isAuth()`).
    pub fn authAddrDiv(): bool { return ((_.raw >> 48) & 1) != 0; }
    /// PAC 16-bit diversity discriminator (bits 32..47, valid when `isAuth()`).
    pub fn authDiversity(): u16 { return ((_.raw >> 32) & 0xFFFF) as u16; }
    /// Non-auth rebase target (low 43 bits).
    pub fn rebaseTarget(): u64 { return _.raw & 0x000007FFFFFFFFFF; }
    /// Auth rebase target offset from image base (low 32 bits).
    pub fn authRebaseTarget(): u32 { return (_.raw & 0xFFFFFFFF) as u32; }
    /// Bind ordinal (low 16 bits for classic ARM64E, low 24 bits for userland24).
    pub fn bindOrdinal(): u32 { return (_.raw & 0xFFFF) as u32; }
}

/// Decoded dyld shared cache slide pointer v3 (`DyldCacheSlidePointer3`).
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DecodedSlidePointer3 {
    /// Raw 64-bit slide pointer word.
    pub raw: u64 = 0,

    /// True if PAC authenticated (bit 63).
    pub fn isAuth(): bool { return ((_.raw >> 63) & 1) != 0; }
    /// Delta to next slide pointer in 8-byte units (bits 51..61).
    pub fn deltaToNext(): u64 { return ((_.raw >> 51) & 0x7FF) * 8; }
    /// Plain pointer value (bits 0..50) when `!isAuth()`.
    pub fn plainValue(): u64 { return _.raw & 0x0007FFFFFFFFFFFF; }
    /// Auth offset from shared cache base (low 32 bits) when `isAuth()`.
    pub fn authOffsetFromSharedCacheBase(): u32 { return (_.raw & 0xFFFFFFFF) as u32; }
}

/// Decoded dyld shared cache slide pointer v5 (`DyldCacheSlidePointer5`).
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DecodedSlidePointer5 {
    /// Raw 64-bit slide pointer word.
    pub raw: u64 = 0,

    /// True if PAC authenticated (bit 63).
    pub fn isAuth(): bool { return ((_.raw >> 63) & 1) != 0; }
    /// Delta to next slide pointer in 8-byte units (bits 51..61).
    pub fn deltaToNext(): u64 { return ((_.raw >> 51) & 0x7FF) * 8; }
    /// Runtime offset from shared cache base (low 34 bits).
    pub fn runtimeOffset(): u64 { return _.raw & 0x00000003FFFFFFFF; }
    /// High8 byte for non-auth pointers (bits 34..41).
    pub fn high8(): u8 { return ((_.raw >> 34) & 0xFF) as u8; }
}

// ============================================================================
// Mach-O Export Trie Node Parser & Dyld Bind/Rebase Opcode Decoder
// ============================================================================

/// Terminal symbol export info decoded from a Mach-O export trie node.
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug)]
pub struct MachOExportTrieInfo {
    /// Export flags (`EXPORT_SYMBOL_FLAGS_*`).
    pub flags: u64 = 0,
    /// Symbol address offset from image base (or ordinal if re-export).
    pub address: u64 = 0,
    /// Resolver address (if `EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER`).
    pub other: u64 = 0,
    /// Re-export library ordinal (if `EXPORT_SYMBOL_FLAGS_REEXPORT`).
    pub reexport_ordinal: u64 = 0,
    /// Re-export target symbol name (if `EXPORT_SYMBOL_FLAGS_REEXPORT`).
    pub reexport_name: []const u8,

    /// Parse terminal export info from a trie node's terminal payload slice.
    pub static fn parse(terminal: []const u8): ReadObjError!MachOExportTrieInfo {
        const flags_res = readUleb128(terminal, 0)?;
        const fl = flags_res.value;
        const pos = flags_res.next_offset;
        if ((fl & (EXPORT_SYMBOL_FLAGS_REEXPORT as u64)) != 0) {
            const ord_res = readUleb128(terminal, pos)?;
            const nstart = ord_res.next_offset;
            let nend = nstart;
            while (nend < terminal.len && terminal[nend] != 0) { nend += 1; }
            return MachOExportTrieInfo {
                flags: fl,
                address: 0,
                other: 0,
                reexport_ordinal: ord_res.value,
                reexport_name: terminal[nstart..nend],
            };
        }
        const addr_res = readUleb128(terminal, pos)?;
        let other_val: u64 = 0;
        if ((fl & (EXPORT_SYMBOL_FLAGS_STUB_AND_RESOLVER as u64)) != 0) {
            const oth_res = readUleb128(terminal, addr_res.next_offset)?;
            other_val = oth_res.value;
        }
        return MachOExportTrieInfo {
            flags: fl,
            address: addr_res.value,
            other: other_val,
            reexport_ordinal: 0,
            reexport_name: terminal[0..0],
        };
    }

    /// Return true if this export is a weak definition.
    pub fn isWeak(): bool { return (_.flags & (EXPORT_SYMBOL_FLAGS_WEAK_DEFINITION as u64)) != 0; }
    /// Return true if this export is a re-export from another dylib.
    pub fn isReexport(): bool { return (_.flags & (EXPORT_SYMBOL_FLAGS_REEXPORT as u64)) != 0; }
    /// Return true if this export is a thread-local symbol.
    pub fn isThreadLocal(): bool {
        return (_.flags & (EXPORT_SYMBOL_FLAGS_KIND_MASK as u64)) == (EXPORT_SYMBOL_FLAGS_KIND_THREAD_LOCAL as u64);
    }
}

/// Decoded dyld bind operation emitted by the bind bytecode stream.
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug)]
pub struct DyldBindRecord {
    /// Segment index.
    pub segment_index: u8 = 0,
    /// Byte offset within segment.
    pub segment_offset: u64 = 0,
    /// Library ordinal.
    pub library_ordinal: i64 = 0,
    /// Bind type (`BIND_TYPE_*`).
    pub bind_type: u8 = 1,
    /// Symbol flags.
    pub symbol_flags: u8 = 0,
    /// Symbol name bytes.
    pub symbol_name: []const u8,
    /// Signed addend.
    pub addend: i64 = 0,
}

/// Stateful bytecode interpreter for Mach-O `LC_DYLD_INFO` bind streams.
@cfg(FEATURE_OBJECT_MACHO_CHAINED)
@[derive(Clone, Copy, Debug)]
pub struct DyldBindInterpreter {
    /// Raw bind opcode stream bytes.
    pub data: []const u8,
    /// Current cursor offset in `data`.
    pub pos: usize = 0,
    /// Pointer size in bytes (8 for 64-bit, 4 for 32-bit).
    pub ptr_size: u64 = 8,
    /// Current state register: segment index.
    pub seg_index: u8 = 0,
    /// Current state register: segment offset.
    pub seg_offset: u64 = 0,
    /// Current state register: library ordinal.
    pub lib_ordinal: i64 = 0,
    /// Current state register: bind type.
    pub bind_type: u8 = 1,
    /// Current state register: symbol flags.
    pub sym_flags: u8 = 0,
    /// Current state register: symbol name.
    pub sym_name: []const u8,
    /// Current state register: addend.
    pub addend: i64 = 0,

    /// Advance the bytecode stream and return the next `DyldBindRecord`, or `null` on `DONE`.
    pub fn next(*_): ReadObjError!DyldBindRecord? {
        while (_.pos < _.data.len) {
            const b = _.data[_.pos];
            _.pos += 1;
            const op = b & (BIND_OPCODE_MASK as u8);
            const imm = b & (BIND_IMMEDIATE_MASK as u8);
            if (op == (BIND_OPCODE_DONE as u8)) {
                return null;
            } else if (op == (BIND_OPCODE_SET_DYLIB_ORDINAL_IMM as u8)) {
                _.lib_ordinal = imm as i64;
            } else if (op == (BIND_OPCODE_SET_DYLIB_ORDINAL_ULEB as u8)) {
                const r = readUleb128(_.data, _.pos)?;
                _.pos = r.next_offset;
                _.lib_ordinal = r.value as i64;
            } else if (op == (BIND_OPCODE_SET_DYLIB_SPECIAL_IMM as u8)) {
                _.lib_ordinal = if (imm == 0) 0 else (((imm | 0xF0) as i8) as i64);
            } else if (op == (BIND_OPCODE_SET_SYMBOL_TRAILING_FLAGS_IMM as u8)) {
                _.sym_flags = imm;
                const start = _.pos;
                while (_.pos < _.data.len && _.data[_.pos] != 0) { _.pos += 1; }
                _.sym_name = _.data[start.._.pos];
                if (_.pos < _.data.len) { _.pos += 1; }
            } else if (op == (BIND_OPCODE_SET_TYPE_IMM as u8)) {
                _.bind_type = imm;
            } else if (op == (BIND_OPCODE_SET_ADDEND_SLEB as u8)) {
                const r = readSleb128(_.data, _.pos)?;
                _.pos = r.next_offset;
                _.addend = r.value;
            } else if (op == (BIND_OPCODE_SET_SEGMENT_AND_OFFSET_ULEB as u8)) {
                _.seg_index = imm;
                const r = readUleb128(_.data, _.pos)?;
                _.pos = r.next_offset;
                _.seg_offset = r.value;
            } else if (op == (BIND_OPCODE_ADD_ADDR_ULEB as u8)) {
                const r = readUleb128(_.data, _.pos)?;
                _.pos = r.next_offset;
                _.seg_offset += r.value;
            } else if (op == (BIND_OPCODE_DO_BIND as u8)) {
                const rec = DyldBindRecord {
                    segment_index: _.seg_index,
                    segment_offset: _.seg_offset,
                    library_ordinal: _.lib_ordinal,
                    bind_type: _.bind_type,
                    symbol_flags: _.sym_flags,
                    symbol_name: _.sym_name,
                    addend: _.addend,
                };
                _.seg_offset += _.ptr_size;
                return rec;
            } else if (op == (BIND_OPCODE_DO_BIND_ADD_ADDR_ULEB as u8)) {
                const rec = DyldBindRecord {
                    segment_index: _.seg_index,
                    segment_offset: _.seg_offset,
                    library_ordinal: _.lib_ordinal,
                    bind_type: _.bind_type,
                    symbol_flags: _.sym_flags,
                    symbol_name: _.sym_name,
                    addend: _.addend,
                };
                const r = readUleb128(_.data, _.pos)?;
                _.pos = r.next_offset;
                _.seg_offset += _.ptr_size + r.value;
                return rec;
            } else if (op == (BIND_OPCODE_DO_BIND_ADD_ADDR_IMM_SCALED as u8)) {
                const rec = DyldBindRecord {
                    segment_index: _.seg_index,
                    segment_offset: _.seg_offset,
                    library_ordinal: _.lib_ordinal,
                    bind_type: _.bind_type,
                    symbol_flags: _.sym_flags,
                    symbol_name: _.sym_name,
                    addend: _.addend,
                };
                _.seg_offset += _.ptr_size + (imm as u64) * _.ptr_size;
                return rec;
            }
        }
        return null;
    }
}
