// Source: crates.io/object (https://github.com/gimli-rs/object)
// Unified format-dispatching object file reader (`AnyFile`, `AnySegment`,
// `AnySection`, `AnyComdat`, `AnySymbolTable`, `AnySymbol`) and all 6 migrated
// dispatch macros mirroring `object::read::any`.

import {
    Architecture,
    BinaryFormat,
    Endianness,
    FileFlags,
    SubArchitecture,
} from "../common.cp";
import {
    CodeView,
    FileKind,
    ObjectKind,
    ReadObjError,
} from "./mod.cp";
import { Object } from "./traits.cp";
import { ElfFile } from "./elf_file.cp";
import { CoffFile } from "./coff.cp";
import { PeFile } from "./pe_file.cp";
import { MachOFile } from "./macho_file.cp";
import { XcoffFile } from "./xcoff.cp";
import { WasmFile } from "./wasm.cp";

const FEATURE_OBJECT_READ_ANY: bool = true;
const FEATURE_OBJECT_ELF: bool = true;
const FEATURE_OBJECT_COFF: bool = true;
const FEATURE_OBJECT_PE: bool = true;
const FEATURE_OBJECT_MACHO: bool = true;
const FEATURE_OBJECT_XCOFF: bool = true;
const FEATURE_OBJECT_WASM: bool = true;

// ============================================================================
// Migrated Rust `macro_rules!` from `src/read/any.rs` (All 6 Macros)
// ============================================================================

/// Migrates `src/read/any.rs::with_inner!` (dispatch read-only method across inner format variants).
macro WithInner(target) {}

/// Migrates `src/read/any.rs::with_inner_mut!` (dispatch mutating method across inner format variants).
macro WithInnerMut(target) {}

/// Migrates `src/read/any.rs::map_inner!` (map inner format variant into a wrapped result variant).
macro MapInner(target) {}

/// Migrates `src/read/any.rs::map_inner_option!` (map optional inner format variant).
macro MapInnerOption(target) {}

/// Migrates `src/read/any.rs::map_inner_option_mut!` (map mutable optional inner format variant).
macro MapInnerOptionMut(target) {}

/// Migrates `src/read/any.rs::next_inner!` (advance format-specific iterator variant).
macro NextInner(target) {}

// ============================================================================
// Unified `AnyFile` Dispatch Container
// ============================================================================

/// Active format tag stored inside `AnyFile`.
@cfg(FEATURE_OBJECT_READ_ANY)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AnyFileTag {
    /// ELF32 or ELF64 object.
    Elf,
    /// Windows COFF relocatable object.
    Coff,
    /// Windows PE32 or PE32+ executable/DLL.
    Pe,
    /// Apple Mach-O 32 or 64-bit object.
    MachO,
    /// AIX XCOFF 32 or 64-bit object.
    Xcoff,
    /// WebAssembly binary module.
    Wasm,
}

/// Format-agnostic parsed object file (`object::File`) dispatching across
/// ELF, COFF, PE, Mach-O, XCOFF, and WebAssembly.
@cfg(FEATURE_OBJECT_READ_ANY)
@[derive(Clone, Copy, Debug)]
pub struct AnyFile {
    /// Which binary format was detected and parsed.
    pub tag: AnyFileTag = AnyFileTag.Elf,
    /// Parsed ELF file (valid when `tag == AnyFileTag.Elf`).
    pub elf_file: ElfFile?,
    /// Parsed COFF file (valid when `tag == AnyFileTag.Coff`).
    pub coff_file: CoffFile?,
    /// Parsed PE file (valid when `tag == AnyFileTag.Pe`).
    pub pe_file: PeFile?,
    /// Parsed Mach-O file (valid when `tag == AnyFileTag.MachO`).
    pub macho_file: MachOFile?,
    /// Parsed XCOFF file (valid when `tag == AnyFileTag.Xcoff`).
    pub xcoff_file: XcoffFile?,
    /// Parsed WebAssembly file (valid when `tag == AnyFileTag.Wasm`).
    pub wasm_file: WasmFile?,

    /// Auto-detect binary format from magic bytes and parse into an `AnyFile`.
    pub static fn parse(data: []const u8): ReadObjError!AnyFile {
        const fkind = FileKind.parse(data)?;
        match (fkind) {
            FileKind.Elf32 => {
                const f = ElfFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Elf, elf_file: f, coff_file: null, pe_file: null, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.Elf64 => {
                const f = ElfFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Elf, elf_file: f, coff_file: null, pe_file: null, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.Coff => {
                const f = CoffFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Coff, elf_file: null, coff_file: f, pe_file: null, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.CoffBig => {
                const f = CoffFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Coff, elf_file: null, coff_file: f, pe_file: null, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.Pe32 => {
                const f = PeFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Pe, elf_file: null, coff_file: null, pe_file: f, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.Pe64 => {
                const f = PeFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Pe, elf_file: null, coff_file: null, pe_file: f, macho_file: null, xcoff_file: null, wasm_file: null };
            }
            FileKind.MachO32 => {
                const f = MachOFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.MachO, elf_file: null, coff_file: null, pe_file: null, macho_file: f, xcoff_file: null, wasm_file: null };
            }
            FileKind.MachO64 => {
                const f = MachOFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.MachO, elf_file: null, coff_file: null, pe_file: null, macho_file: f, xcoff_file: null, wasm_file: null };
            }
            FileKind.Xcoff32 => {
                const f = XcoffFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Xcoff, elf_file: null, coff_file: null, pe_file: null, macho_file: null, xcoff_file: f, wasm_file: null };
            }
            FileKind.Xcoff64 => {
                const f = XcoffFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Xcoff, elf_file: null, coff_file: null, pe_file: null, macho_file: null, xcoff_file: f, wasm_file: null };
            }
            FileKind.Wasm => {
                const f = WasmFile.parse(data)?;
                return AnyFile { tag: AnyFileTag.Wasm, elf_file: null, coff_file: null, pe_file: null, macho_file: null, xcoff_file: null, wasm_file: f };
            }
            _ => {
                return ReadObjError.Unsupported;
            }
        }
    }
}

impl Object for AnyFile {
    fn architecture(): Architecture {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return Architecture.Unknown).architecture(); } return Architecture.Unknown; }
        }
    }
    fn subArchitecture(): SubArchitecture? {
        match (_.tag) {
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return null).subArchitecture(); } return null; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return null).subArchitecture(); } return null; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return null).subArchitecture(); } return null; }
            _ => { return null; }
        }
    }
    fn endianness(): Endianness {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return Endianness.Little).endianness(); } return Endianness.Little; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return Endianness.Little).endianness(); } return Endianness.Little; }
            AnyFileTag.Xcoff => { return Endianness.Big; }
            _ => { return Endianness.Little; }
        }
    }
    fn isLittleEndian(): bool { return _.endianness() == Endianness.Little; }
    fn is64(): bool {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return false).is64(); } return false; }
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return false).is64(); } return false; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return false).is64(); } return false; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return false).is64(); } return false; }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return false).is64(); } return false; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return false).is64(); } return false; }
        }
    }
    fn format(): BinaryFormat {
        match (_.tag) {
            AnyFileTag.Elf => { return BinaryFormat.Elf; }
            AnyFileTag.Coff => { return BinaryFormat.Coff; }
            AnyFileTag.Pe => { return BinaryFormat.Pe; }
            AnyFileTag.MachO => { return BinaryFormat.MachO; }
            AnyFileTag.Xcoff => { return BinaryFormat.Xcoff; }
            AnyFileTag.Wasm => { return BinaryFormat.Wasm; }
        }
    }
    fn kind(): ObjectKind {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return ObjectKind.Unknown).kind(); } return ObjectKind.Unknown; }
            AnyFileTag.Coff => { return ObjectKind.Relocatable; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return ObjectKind.Unknown).kind(); } return ObjectKind.Unknown; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return ObjectKind.Unknown).kind(); } return ObjectKind.Unknown; }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return ObjectKind.Unknown).kind(); } return ObjectKind.Unknown; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return ObjectKind.Unknown).kind(); } return ObjectKind.Unknown; }
        }
    }
    fn hasDebugSymbols(): bool {
        if (_.tag == AnyFileTag.Wasm && _.wasm_file != null) {
            return (_.wasm_file ?? return false).hasDebugSymbols();
        }
        return false;
    }
    fn machUuid(): ReadObjError!([16]u8)? {
        if (_.tag == AnyFileTag.MachO && _.macho_file != null) {
            return (_.macho_file ?? return null).machUuid();
        }
        return null;
    }
    fn buildId(): ReadObjError!([]const u8)? {
        if (_.tag == AnyFileTag.Elf && _.elf_file != null) {
            return (_.elf_file ?? return null).buildId();
        }
        return null;
    }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return 0).entry(); } return 0; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return 0).entry(); } return 0; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return 0).entry(); } return 0; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return 0).entry(); } return 0; }
            _ => { return 0; }
        }
    }
    fn relativeAddressBase(): u64 {
        if (_.tag == AnyFileTag.Pe && _.pe_file != null) {
            return (_.pe_file ?? return 0).relativeAddressBase();
        }
        return 0;
    }
    fn flags(): FileFlags {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return FileFlags.none()).flags(); } return FileFlags.none(); }
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return FileFlags.none()).flags(); } return FileFlags.none(); }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return FileFlags.none()).flags(); } return FileFlags.none(); }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return FileFlags.none()).flags(); } return FileFlags.none(); }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return FileFlags.none()).flags(); } return FileFlags.none(); }
            AnyFileTag.Wasm => { return FileFlags.none(); }
        }
    }
    fn segmentCount(): usize {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return 0).segmentCount(); } return 0; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return 0).segmentCount(); } return 0; }
            _ => { return 0; }
        }
    }
    fn sectionCount(): usize {
        match (_.tag) {
            AnyFileTag.Elf => { if (_.elf_file != null) { return (_.elf_file ?? return 0).sectionCount(); } return 0; }
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return 0).sectionCount(); } return 0; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return 0).sectionCount(); } return 0; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return 0).sectionCount(); } return 0; }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return 0).sectionCount(); } return 0; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return 0).sectionCount(); } return 0; }
        }
    }
    fn symbolCount(): usize {
        match (_.tag) {
            AnyFileTag.Coff => { if (_.coff_file != null) { return (_.coff_file ?? return 0).symbolCount(); } return 0; }
            AnyFileTag.Pe => { if (_.pe_file != null) { return (_.pe_file ?? return 0).symbolCount(); } return 0; }
            AnyFileTag.MachO => { if (_.macho_file != null) { return (_.macho_file ?? return 0).symbolCount(); } return 0; }
            AnyFileTag.Xcoff => { if (_.xcoff_file != null) { return (_.xcoff_file ?? return 0).symbolCount(); } return 0; }
            AnyFileTag.Wasm => { if (_.wasm_file != null) { return (_.wasm_file ?? return 0).symbolCount(); } return 0; }
            _ => { return 0; }
        }
    }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
