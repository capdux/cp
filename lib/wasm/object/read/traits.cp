// Source: crates.io/object (https://github.com/gimli-rs/object)
// Unified object file reading traits mirroring `object::read::traits`:
// `Object`, `ObjectSegment`, `ObjectSection`, `ObjectComdat`,
// `ObjectSymbolTable`, and `ObjectSymbol`.

import {
    Architecture,
    BinaryFormat,
    ComdatKind,
    Endianness,
    FileFlags,
    SectionFlags,
    SectionKind,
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
} from "./mod.cp";

const FEATURE_OBJECT_READ_CORE: bool = true;
const FEATURE_OBJECT_COMPRESSION: bool = true;

/// An object file providing format-independent inspection of headers, segments,
/// sections, symbols, COMDAT groups, imports, exports, and debug metadata.
///
/// Mirrors `object::read::Object`.
pub trait Object {
    /// Get the architecture type of the file.
    fn architecture(): Architecture;

    /// Get the sub-architecture type of the file if known.
    fn subArchitecture(): SubArchitecture?;

    /// Get the endianness of the file.
    fn endianness(): Endianness;

    /// Return true if the file is little endian, false if it is big endian.
    fn isLittleEndian(): bool;

    /// Return true if the file can contain 64-bit addresses.
    fn is64(): bool;

    /// Return the binary format of the file.
    fn format(): BinaryFormat;

    /// Return the kind of this object file (relocatable, executable, dynamic, core).
    fn kind(): ObjectKind;

    /// Return true if the file contains DWARF or other debug symbols.
    fn hasDebugSymbols(): bool;

    /// Return the Mach-O UUID if present.
    fn machUuid(): ReadObjError!([16]u8)?;

    /// Return the ELF GNU build ID if present.
    fn buildId(): ReadObjError!([]const u8)?;

    /// Return the ELF `.gnu_debuglink` filename if present.
    fn gnuDebuglink(): ReadObjError!([]const u8)?;

    /// Return the PE CodeView PDB info if present.
    fn pdbInfo(): ReadObjError!CodeView?;

    /// Return the virtual address of the entry point.
    fn entry(): u64;

    /// Return the relative base address of the image (e.g., PE ImageBase or ELF base).
    fn relativeAddressBase(): u64;

    /// Return format-specific file flags.
    fn flags(): FileFlags;

    /// Return the number of loadable segments in this file.
    fn segmentCount(): usize;

    /// Return the number of sections in this file.
    fn sectionCount(): usize;

    /// Return the number of symbols in the primary symbol table.
    fn symbolCount(): usize;

    /// Return the number of dynamic symbols in the dynamic symbol table.
    fn dynamicSymbolCount(): usize;

    /// Return the number of COMDAT section groups.
    fn comdatCount(): usize;
}

/// A loadable segment in an object file (`object::read::ObjectSegment`).
pub trait ObjectSegment {
    /// Returns the virtual address of the segment.
    fn address(): u64;

    /// Returns the size of the segment in memory.
    fn size(): u64;

    /// Returns the alignment of the segment in memory.
    fn alignment(): u64;

    /// Returns the offset and size of the segment in the file.
    fn fileRange(): FileRange;

    /// Returns a reference to the file contents of the segment.
    fn data(): ReadObjError![]const u8;

    /// Return the segment data in the given virtual address range `[range_addr, range_addr + range_size)`.
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)?;

    /// Returns the name of the segment, if present (e.g., Mach-O `__TEXT`).
    fn nameBytes(): ReadObjError!([]const u8)?;

    /// Return format-specific segment flags.
    fn flags(): SegmentFlags;
}

/// A section in an object file (`object::read::ObjectSection`).
pub trait ObjectSection {
    /// Returns the section index.
    fn index(): SectionIndex;

    /// Returns the virtual address of the section.
    fn address(): u64;

    /// Returns the size of the section in memory.
    fn size(): u64;

    /// Returns the alignment of the section in memory.
    fn alignment(): u64;

    /// Returns the offset and size of the section in the file, or `null` for BSS sections.
    fn fileRange(): FileRange?;

    /// Returns the raw contents of the section (may be compressed).
    fn data(): ReadObjError![]const u8;

    /// Returns the section data in the given virtual address range.
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)?;

    /// Returns the file range of potentially compressed section data.
    fn compressedFileRange(): ReadObjError!CompressedFileRange;

    /// Returns the potentially compressed section data.
    fn compressedData(): ReadObjError!CompressedData;

    /// Returns the name of the section as raw bytes.
    fn nameBytes(): ReadObjError![]const u8;

    /// Returns the segment name of the section if applicable (Mach-O).
    fn segmentNameBytes(): ReadObjError!([]const u8)?;

    /// Returns the kind of the section.
    fn kind(): SectionKind;

    /// Return the number of relocations in this section.
    fn relocationCount(): usize;

    /// Return format-specific section flags.
    fn flags(): SectionFlags;
}

/// A COMDAT section group in an object file (`object::read::ObjectComdat`).
pub trait ObjectComdat {
    /// Returns the COMDAT selection kind.
    fn kind(): ComdatKind;

    /// Returns the index of the symbol used for the name of the COMDAT section group.
    fn symbol(): SymbolIndex;

    /// Returns the name of the COMDAT section group as raw bytes.
    fn nameBytes(): ReadObjError![]const u8;

    /// Returns the number of sections in this COMDAT group.
    fn sectionCount(): usize;
}

/// A symbol table in an object file (`object::read::ObjectSymbolTable`).
pub trait ObjectSymbolTable {
    /// Return the total number of symbols in this table.
    fn len(): usize;

    /// Return true if the symbol table has no entries.
    fn isEmpty(): bool;

    /// Return true if a symbol exists at the given index.
    fn hasSymbol(index: SymbolIndex): bool;
}

/// A symbol table entry in an object file (`object::read::ObjectSymbol`).
pub trait ObjectSymbol {
    /// The index of the symbol in its symbol table.
    fn index(): SymbolIndex;

    /// The name of the symbol as raw bytes.
    fn nameBytes(): ReadObjError![]const u8;

    /// The virtual address or value of the symbol.
    fn address(): u64;

    /// The size of the symbol in bytes.
    fn size(): u64;

    /// Return the kind of this symbol.
    fn kind(): SymbolKind;

    /// Returns the section where the symbol is defined.
    fn section(): SymbolSection;

    /// Returns the section index if the symbol is defined in a concrete section.
    fn sectionIndex(): SectionIndex?;

    /// Return true if the symbol is undefined.
    fn isUndefined(): bool;

    /// Return true if the symbol is a definition.
    fn isDefinition(): bool;

    /// Return true if the symbol is a common data symbol.
    fn isCommon(): bool;

    /// Return true if the symbol is weak.
    fn isWeak(): bool;

    /// Returns the symbol scope.
    fn scope(): SymbolScope;

    /// Return true if the symbol is visible outside of the compilation unit.
    fn isGlobal(): bool;

    /// Return true if the symbol is only visible within the compilation unit.
    fn isLocal(): bool;

    /// Return format-specific symbol flags.
    fn flags(): SymbolFlags;
}
