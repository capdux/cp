// Source: crates.io/object (https://github.com/gimli-rs/object)
// WebAssembly binary object reader implementing the unified `Object*` traits
// mirroring `object::read::wasm`.

import {
    Architecture,
    BinaryFormat,
    ComdatKind,
    Endianness,
    FileFlags,
    SectionFlags,
    SectionKind,
    SectionKindTag,
    SegmentFlags,
    SubArchitecture,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import {
    CodeView,
    CompressedData,
    CompressedFileRange,
    FileRange,
    ObjectKind,
    ReadObjError,
    SectionIndex,
    SymbolIndex,
    SymbolSection,
    SymbolSectionKind,
    bytesEqual,
    readUleb128,
} from "./mod.cp";
import {
    Object,
    ObjectComdat,
    ObjectSection,
    ObjectSegment,
    ObjectSymbol,
    ObjectSymbolTable,
} from "./traits.cp";

const FEATURE_OBJECT_WASM: bool = true;

/// WebAssembly binary magic (`\0asm`).
pub const OBJ_WASM_MAGIC: [4]u8 = [0x00, 0x61, 0x73, 0x6D];

/// WebAssembly binary version 1 (`0x01 0x00 0x00 0x00`).
pub const OBJ_WASM_VERSION_1: [4]u8 = [0x01, 0x00, 0x00, 0x00];

/// WebAssembly standard section IDs.
pub const WASM_SEC_CUSTOM: u8 = 0;
/// Type section ID.
pub const WASM_SEC_TYPE: u8 = 1;
/// Import section ID.
pub const WASM_SEC_IMPORT: u8 = 2;
/// Function section ID.
pub const WASM_SEC_FUNCTION: u8 = 3;
/// Table section ID.
pub const WASM_SEC_TABLE: u8 = 4;
/// Memory section ID.
pub const WASM_SEC_MEMORY: u8 = 5;
/// Global section ID.
pub const WASM_SEC_GLOBAL: u8 = 6;
/// Export section ID.
pub const WASM_SEC_EXPORT: u8 = 7;
/// Start section ID.
pub const WASM_SEC_START: u8 = 8;
/// Element section ID.
pub const WASM_SEC_ELEMENT: u8 = 9;
/// Code section ID.
pub const WASM_SEC_CODE: u8 = 10;
/// Data section ID.
pub const WASM_SEC_DATA: u8 = 11;
/// Data count section ID.
pub const WASM_SEC_DATA_COUNT: u8 = 12;
/// Tag section ID (exception handling).
pub const WASM_SEC_TAG: u8 = 13;

/// Maximum tracked sections per WebAssembly object file.
pub const WASM_MAX_SECTIONS: usize = 64;

/// Maximum tracked symbols per WebAssembly object file.
pub const WASM_MAX_SYMBOLS: usize = 256;

/// Metadata for a single parsed WebAssembly section (`object::read::wasm::WasmSection`).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmObjSection {
    /// Section index (1-based for standard/custom sections).
    pub section_index: SectionIndex = SectionIndex { index: 0 },
    /// Raw WebAssembly section ID (0 = custom, 1..13 = standard).
    pub id: u8 = 0,
    /// Section name bytes (custom section name or canonical name such as `<code`>).
    pub name: []const u8,
    /// File offset of the section payload.
    pub file_offset: u64 = 0,
    /// Byte length of the section payload.
    pub byte_size: u64 = 0,
    /// Raw payload slice.
    pub payload: []const u8,
    /// Classified `SectionKind`.
    pub sec_kind: SectionKind = SectionKind { tag: SectionKindTag.Unknown, elf_type: 0 },
}

impl ObjectSection for WasmObjSection {
    fn index(): SectionIndex { return _.section_index; }
    fn address(): u64 { return 0; }
    fn size(): u64 { return _.byte_size; }
    fn alignment(): u64 { return 1; }
    fn fileRange(): FileRange? {
        return FileRange { offset: _.file_offset, size: _.byte_size };
    }
    fn data(): ReadObjError![]const u8 { return _.payload; }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        const start = range_addr as usize;
        const byte_len = range_size as usize;
        if (start > _.payload.len || byte_len > _.payload.len - start) {
            return null;
        }
        return _.payload[start..(start + byte_len)];
    }
    fn compressedFileRange(): ReadObjError!CompressedFileRange {
        return CompressedFileRange.none(_.file_offset, _.byte_size);
    }
    fn compressedData(): ReadObjError!CompressedData {
        return CompressedData.none(_.payload);
    }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn segmentNameBytes(): ReadObjError!([]const u8)? { return null; }
    fn kind(): SectionKind { return _.sec_kind; }
    fn relocationCount(): usize { return 0; }
    fn flags(): SectionFlags { return SectionFlags.none(); }
}

/// Placeholder segment type for WebAssembly (WebAssembly has no loadable segments).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmObjSegment {
    /// Dummy zero-length payload.
    pub payload: []const u8,
}

impl ObjectSegment for WasmObjSegment {
    fn address(): u64 { return 0; }
    fn size(): u64 { return 0; }
    fn alignment(): u64 { return 1; }
    fn fileRange(): FileRange { return FileRange { offset: 0, size: 0 }; }
    fn data(): ReadObjError![]const u8 { return _.payload; }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (range_addr == 0 && range_size == 0) {
            return _.payload;
        }
        return null;
    }
    fn nameBytes(): ReadObjError!([]const u8)? { return null; }
    fn flags(): SegmentFlags { return SegmentFlags.none(); }
}

/// Placeholder COMDAT type for WebAssembly (WebAssembly has no COMDAT groups).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmObjComdat {
    /// Empty name slice.
    pub name: []const u8,
}

impl ObjectComdat for WasmObjComdat {
    fn kind(): ComdatKind { return ComdatKind.Unknown; }
    fn symbol(): SymbolIndex { return SymbolIndex.new(0); }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn sectionCount(): usize { return 0; }
}

/// A symbol parsed from a WebAssembly module (`object::read::wasm::WasmSymbol`).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmObjSymbol {
    /// Symbol index.
    pub sym_index: SymbolIndex = SymbolIndex { index: 0 },
    /// Symbol name bytes.
    pub name: []const u8,
    /// Virtual address / function index.
    pub addr: u64 = 0,
    /// Symbol size in bytes.
    pub byte_size: u64 = 0,
    /// Symbol kind.
    pub sym_kind: SymbolKind = SymbolKind.Unknown,
    /// Symbol section.
    pub sym_section: SymbolSection = SymbolSection { kind: SymbolSectionKind.Unknown, section: SectionIndex { index: 0 } },
    /// Symbol scope.
    pub sym_scope: SymbolScope = SymbolScope.Unknown,
    /// Whether this symbol is weak.
    pub weak: bool = false,
}

impl ObjectSymbol for WasmObjSymbol {
    fn index(): SymbolIndex { return _.sym_index; }
    fn nameBytes(): ReadObjError![]const u8 { return _.name; }
    fn address(): u64 { return _.addr; }
    fn size(): u64 { return _.byte_size; }
    fn kind(): SymbolKind { return _.sym_kind; }
    fn section(): SymbolSection { return _.sym_section; }
    fn sectionIndex(): SectionIndex? { return _.sym_section.index(); }
    fn isUndefined(): bool { return _.sym_section.kind == SymbolSectionKind.Undefined; }
    fn isDefinition(): bool { return _.sym_section.kind == SymbolSectionKind.Section; }
    fn isCommon(): bool { return _.sym_section.kind == SymbolSectionKind.Common; }
    fn isWeak(): bool { return _.weak; }
    fn scope(): SymbolScope { return _.sym_scope; }
    fn isGlobal(): bool { return _.sym_scope == SymbolScope.Linkage || _.sym_scope == SymbolScope.Dynamic; }
    fn isLocal(): bool { return _.sym_scope == SymbolScope.Compilation; }
    fn flags(): SymbolFlags { return SymbolFlags.none(); }
}

/// Symbol table view over a WebAssembly module (`object::read::wasm::WasmSymbolTable`).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmObjSymbolTable {
    /// Number of symbols.
    pub count: usize = 0,
}

impl ObjectSymbolTable for WasmObjSymbolTable {
    fn len(): usize { return _.count; }
    fn isEmpty(): bool { return _.count == 0; }
    fn hasSymbol(idx: SymbolIndex): bool { return idx.index < _.count; }
}

/// Map a standard WebAssembly section ID to its canonical `SectionKind`.
@cfg(FEATURE_OBJECT_WASM)
pub fn wasmSectionKind(id: u8): SectionKind {
    match (id) {
        WASM_SEC_CODE => { return SectionKind.text(); }
        WASM_SEC_DATA => { return SectionKind.data(); }
        WASM_SEC_CUSTOM => { return SectionKind.other(); }
        _ => { return SectionKind.metadata(); }
    }
}

/// Map a standard WebAssembly section ID to its canonical display name.
@cfg(FEATURE_OBJECT_WASM)
pub fn wasmStandardSectionName(id: u8): string {
    match (id) {
        WASM_SEC_TYPE => { return "<type>"; }
        WASM_SEC_IMPORT => { return "<import>"; }
        WASM_SEC_FUNCTION => { return "<function>"; }
        WASM_SEC_TABLE => { return "<table>"; }
        WASM_SEC_MEMORY => { return "<memory>"; }
        WASM_SEC_GLOBAL => { return "<global>"; }
        WASM_SEC_EXPORT => { return "<export>"; }
        WASM_SEC_START => { return "<start>"; }
        WASM_SEC_ELEMENT => { return "<element>"; }
        WASM_SEC_CODE => { return "<code>"; }
        WASM_SEC_DATA => { return "<data>"; }
        WASM_SEC_DATA_COUNT => { return "<data_count>"; }
        WASM_SEC_TAG => { return "<tag>"; }
        _ => { return "<custom>"; }
    }
}

/// A parsed WebAssembly object file implementing `Object` (`object::read::wasm::WasmFile`).
@cfg(FEATURE_OBJECT_WASM)
@[derive(Clone, Copy, Debug)]
pub struct WasmFile {
    /// Raw WebAssembly binary bytes.
    pub data: []const u8,
    /// True if 64-bit WebAssembly (memory64), false for wasm32.
    pub is_64: bool = false,
    /// True if the module contains a `linking` custom section (relocatable object).
    pub is_relocatable: bool = false,
    /// True if the module contains DWARF `.debug_*` custom sections.
    pub has_debug_info: bool = false,
    /// Number of parsed sections.
    pub num_sections: usize = 0,
    /// Number of parsed symbols (imports + exports).
    pub num_symbols: usize = 0,
    /// Entry point function index (if a `start` section is present).
    pub start_func: u64 = 0,
    /// Whether a `start` section was found.
    pub has_start: bool = false,

    /// Parse a WebAssembly binary module from `data`.
    pub static fn parse(data: []const u8): ReadObjError!WasmFile {
        if (data.len < 8) {
            return ReadObjError.UnexpectedEof;
        }
        if (data[0] != 0x00 || data[1] != 0x61 || data[2] != 0x73 || data[3] != 0x6D) {
            return ReadObjError.InvalidMagic;
        }
        if (data[4] != 0x01 || data[5] != 0x00 || data[6] != 0x00 || data[7] != 0x00) {
            return ReadObjError.InvalidHeader;
        }

        let pos: usize = 8;
        let sec_count: usize = 0;
        let sym_count: usize = 0;
        let is_reloc = false;
        let has_dbg = false;
        let start_fn: u64 = 0;
        let found_start = false;
        let is_wasm64 = false;

        const linking_name: [7]u8 = [0x6C, 0x69, 0x6E, 0x6B, 0x69, 0x6E, 0x67];
        const debug_prefix: [7]u8 = [0x2E, 0x64, 0x65, 0x62, 0x75, 0x67, 0x5F];

        while (pos < data.len) {
            const sec_id = data[pos];
            pos += 1;
            const len_res = readUleb128(data, pos)?;
            pos = len_res.next_offset;
            const sec_len = len_res.value as usize;
            if (sec_len > data.len - pos) {
                return ReadObjError.UnexpectedEof;
            }
            const payload_start = pos;
            const payload_end = pos + sec_len;
            sec_count += 1;

            if (sec_id == WASM_SEC_CUSTOM) {
                const name_len_res = readUleb128(data, payload_start)?;
                const nstart = name_len_res.next_offset;
                const nlen = name_len_res.value as usize;
                if (nstart <= payload_end && nlen <= payload_end - nstart) {
                    const cname = data[nstart..(nstart + nlen)];
                    if (bytesEqual(cname, linking_name[0..7])) {
                        is_reloc = true;
                    }
                    if (cname.len >= 7 && bytesEqual(cname[0..7], debug_prefix[0..7])) {
                        has_dbg = true;
                    }
                }
            } else if (sec_id == WASM_SEC_START) {
                const fn_res = readUleb128(data, payload_start)?;
                start_fn = fn_res.value;
                found_start = true;
            } else if (sec_id == WASM_SEC_IMPORT || sec_id == WASM_SEC_EXPORT) {
                if (payload_start < payload_end) {
                    const cnt_res = readUleb128(data, payload_start)?;
                    sym_count += cnt_res.value as usize;
                }
            } else if (sec_id == WASM_SEC_MEMORY) {
                if (payload_start < payload_end) {
                    const cnt_res = readUleb128(data, payload_start)?;
                    if (cnt_res.value > 0 && cnt_res.next_offset < payload_end) {
                        const flags_byte = data[cnt_res.next_offset];
                        if ((flags_byte & 0x04) != 0) {
                            is_wasm64 = true;
                        }
                    }
                }
            }
            pos = payload_end;
        }

        return WasmFile {
            data: data,
            is_64: is_wasm64,
            is_relocatable: is_reloc,
            has_debug_info: has_dbg,
            num_sections: sec_count,
            num_symbols: sym_count,
            start_func: start_fn,
            has_start: found_start,
        };
    }

    /// Retrieve the `target_idx`-th section (0-based) from the WebAssembly binary.
    pub fn sectionAt(target_idx: usize): ReadObjError!WasmObjSection? {
        if (target_idx >= _.num_sections) {
            return null;
        }
        let pos: usize = 8;
        let idx: usize = 0;
        while (pos < _.data.len) {
            const sec_id = _.data[pos];
            pos += 1;
            const len_res = readUleb128(_.data, pos)?;
            pos = len_res.next_offset;
            const sec_len = len_res.value as usize;
            if (sec_len > _.data.len - pos) {
                return ReadObjError.UnexpectedEof;
            }
            const payload_start = pos;
            const payload_end = pos + sec_len;
            if (idx == target_idx) {
                let sname = _.data[0..0];
                let data_start = payload_start;
                if (sec_id == WASM_SEC_CUSTOM) {
                    const nl_res = readUleb128(_.data, payload_start)?;
                    const ns = nl_res.next_offset;
                    const nl = nl_res.value as usize;
                    if (ns <= payload_end && nl <= payload_end - ns) {
                        sname = _.data[ns..(ns + nl)];
                        data_start = ns + nl;
                    }
                }
                return WasmObjSection {
                    section_index: SectionIndex.new(idx + 1),
                    id: sec_id,
                    name: sname,
                    file_offset: data_start as u64,
                    byte_size: (payload_end - data_start) as u64,
                    payload: _.data[data_start..payload_end],
                    sec_kind: wasmSectionKind(sec_id),
                };
            }
            idx += 1;
            pos = payload_end;
        }
        return null;
    }

    /// Return a `WasmObjSymbolTable` descriptor for this file.
    pub fn symbolTable(): WasmObjSymbolTable {
        return WasmObjSymbolTable { count: _.num_symbols };
    }
}

impl Object for WasmFile {
    fn architecture(): Architecture {
        if (_.is_64) { return Architecture.Wasm64; }
        return Architecture.Wasm32;
    }
    fn subArchitecture(): SubArchitecture? { return null; }
    fn endianness(): Endianness { return Endianness.Little; }
    fn isLittleEndian(): bool { return true; }
    fn is64(): bool { return _.is_64; }
    fn format(): BinaryFormat { return BinaryFormat.Wasm; }
    fn kind(): ObjectKind {
        if (_.is_relocatable) { return ObjectKind.Relocatable; }
        return ObjectKind.Executable;
    }
    fn hasDebugSymbols(): bool { return _.has_debug_info; }
    fn machUuid(): ReadObjError!([16]u8)? { return null; }
    fn buildId(): ReadObjError!([]const u8)? { return null; }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 { return _.start_func; }
    fn relativeAddressBase(): u64 { return 0; }
    fn flags(): FileFlags { return FileFlags.none(); }
    fn segmentCount(): usize { return 0; }
    fn sectionCount(): usize { return _.num_sections; }
    fn symbolCount(): usize { return _.num_symbols; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
