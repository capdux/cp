// Source: crates.io/object (https://github.com/gimli-rs/object)
// Core binary object writing types, `WritableBuffer` trait, string table builder,
// section/symbol/relocation/COMDAT descriptors, and `WriteObject` builder
// mirroring `object::write::{mod, util, string}`.

import {
    Architecture,
    BinaryFormat,
    ComdatKind,
    Endianness,
    FileFlags,
    RelocationEncoding,
    RelocationFlags,
    RelocationKind,
    SectionFlags,
    SectionKind,
    SubArchitecture,
    SymbolFlags,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import {
    u16ToBeBytes,
    u16ToLeBytes,
    u32ToBeBytes,
    u32ToLeBytes,
    u64ToBeBytes,
    u64ToLeBytes,
} from "../endian.cp";
import { bytesEqual } from "../read/mod.cp";

const FEATURE_OBJECT_WRITE_CORE: bool = true;

// ============================================================================
// Write Errors & `WritableBuffer` Trait
// ============================================================================

/// Error returned when constructing or serializing an object file.
pub err WriteObjError {
    /// Output buffer capacity exceeded.
    BufferFull,
    /// Invalid or unsupported section configuration.
    InvalidSection,
    /// Invalid or unsupported symbol configuration.
    InvalidSymbol,
    /// Invalid or unsupported relocation for the target format/architecture.
    InvalidRelocation,
    /// Invalid or unsupported COMDAT configuration.
    InvalidComdat,
    /// Unsupported binary format or architecture combination.
    Unsupported,
    /// Internal size/offset reservation mismatch.
    ReservationMismatch,
}

/// Trait mirroring `object::write::WritableBuffer` for streaming binary object output.
@cfg(FEATURE_OBJECT_WRITE_CORE)
pub trait WritableBuffer {
    /// Return the current number of bytes written.
    fn len(): usize;
    /// Return true if no bytes have been written.
    fn isEmpty(): bool;
    /// Reserve space for at least `additional` more bytes.
    fn reserve(*_, additional: usize): WriteObjError!void;
    /// Append a slice of bytes to the buffer.
    fn writeBytes(*_, data: []const u8): WriteObjError!void;
    /// Append a single byte `val` repeated `count` times.
    fn writeZeros(*_, count: usize): WriteObjError!void;
    /// Return the written bytes slice.
    fn written(): []const u8;
}

/// Fixed-capacity slice-backed `WritableBuffer` implementation.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug)]
pub struct SliceWriter {
    /// Destination mutable buffer.
    pub buf: []u8,
    /// Number of bytes written so far.
    pub pos: usize = 0,

    /// Create a `SliceWriter` over `buf`.
    pub static fn new(buf: []u8): SliceWriter {
        return SliceWriter { buf: buf, pos: 0 };
    }

    /// Write a `u8`.
    pub fn writeU8(*_, v: u8): WriteObjError!void {
        if (_.pos + 1 > _.buf.len) { return WriteObjError.BufferFull; }
        _.buf[_.pos] = v;
        _.pos += 1;
    }

    /// Write a `u16` using the given `endian`.
    pub fn writeU16(*_, v: u16, endian: Endianness): WriteObjError!void {
        const b = if (endian == Endianness.Big) u16ToBeBytes(v) else u16ToLeBytes(v);
        return _.writeBytes(b[0..2]);
    }

    /// Write a `u32` using the given `endian`.
    pub fn writeU32(*_, v: u32, endian: Endianness): WriteObjError!void {
        const b = if (endian == Endianness.Big) u32ToBeBytes(v) else u32ToLeBytes(v);
        return _.writeBytes(b[0..4]);
    }

    /// Write a `u64` using the given `endian`.
    pub fn writeU64(*_, v: u64, endian: Endianness): WriteObjError!void {
        const b = if (endian == Endianness.Big) u64ToBeBytes(v) else u64ToLeBytes(v);
        return _.writeBytes(b[0..8]);
    }

    /// Pad with zero bytes until `_.pos` is a multiple of `align_to`.
    pub fn padToAlign(*_, align_to: usize): WriteObjError!void {
        if (align_to <= 1) { return; }
        const rem = _.pos % align_to;
        if (rem != 0) {
            return _.writeZeros(align_to - rem);
        }
    }
}

impl WritableBuffer for SliceWriter {
    fn len(): usize { return _.pos; }
    fn isEmpty(): bool { return _.pos == 0; }
    fn reserve(*_, additional: usize): WriteObjError!void {
        if (additional > _.buf.len - _.pos) {
            return WriteObjError.BufferFull;
        }
    }
    fn writeBytes(*_, data: []const u8): WriteObjError!void {
        if (data.len > _.buf.len - _.pos) {
            return WriteObjError.BufferFull;
        }
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.pos + i] = data[i];
            i += 1;
        }
        _.pos += data.len;
    }
    fn writeZeros(*_, count: usize): WriteObjError!void {
        if (count > _.buf.len - _.pos) {
            return WriteObjError.BufferFull;
        }
        let i: usize = 0;
        while (i < count) {
            _.buf[_.pos + i] = 0;
            i += 1;
        }
        _.pos += count;
    }
    fn written(): []const u8 {
        return _.buf[0.._.pos];
    }
}

// ============================================================================
// String Table Builder (`object::write::string`)
// ============================================================================

/// Identifier for an interned string in a `WriteStringTable`.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteStringId {
    /// Byte offset of the string inside the serialized string table.
    pub offset: u32 = 0,
}

/// NUL-terminated string table builder for ELF/Mach-O/COFF/XCOFF writers.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug)]
pub struct WriteStringTable {
    /// Backing storage for string bytes.
    pub buf: []u8,
    /// Current serialized byte length.
    pub len: usize = 0,

    /// Initialize an ELF/Mach-O string table (starts with a single NUL byte at offset 0).
    pub static fn newElf(buf: []u8): WriteObjError!WriteStringTable {
        if (buf.len < 1) { return WriteObjError.BufferFull; }
        buf[0] = 0;
        return WriteStringTable { buf: buf, len: 1 };
    }

    /// Initialize a COFF/XCOFF string table (starts with a 4-byte length prefix).
    pub static fn newCoff(buf: []u8): WriteObjError!WriteStringTable {
        if (buf.len < 4) { return WriteObjError.BufferFull; }
        buf[0] = 4;
        buf[1] = 0;
        buf[2] = 0;
        buf[3] = 0;
        return WriteStringTable { buf: buf, len: 4 };
    }

    /// Append a NUL-terminated string and return its `WriteStringId`.
    pub fn add(*_, s: []const u8): WriteObjError!WriteStringId {
        if (s.len == 0) {
            return WriteStringId { offset: 0 };
        }
        if (s.len + 1 > _.buf.len - _.len) {
            return WriteObjError.BufferFull;
        }
        const off = _.len as u32;
        let i: usize = 0;
        while (i < s.len) {
            _.buf[_.len + i] = s[i];
            i += 1;
        }
        _.buf[_.len + s.len] = 0;
        _.len += s.len + 1;
        return WriteStringId { offset: off };
    }

    /// Finalize the 4-byte little-endian length prefix for a COFF string table.
    pub fn finalizeCoffHeader(*_) {
        const b = u32ToLeBytes(_.len as u32);
        _.buf[0] = b[0];
        _.buf[1] = b[1];
        _.buf[2] = b[2];
        _.buf[3] = b[3];
    }

    /// Finalize the 4-byte big-endian length prefix for an XCOFF string table.
    pub fn finalizeXcoffHeader(*_) {
        const b = u32ToBeBytes(_.len as u32);
        _.buf[0] = b[0];
        _.buf[1] = b[1];
        _.buf[2] = b[2];
        _.buf[3] = b[3];
    }

    /// Return the serialized bytes of the string table.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }
}

// ============================================================================
// Standard Sections, Segments, Mangling, and Write Descriptors
// ============================================================================

/// Standard segment kinds (`object::write::StandardSegment`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum StandardSegment {
    /// Executable text segment (`__TEXT`).
    Text,
    /// Writable data segment (`__DATA`).
    Data,
    /// Debug information segment (`__DWARF`).
    Debug,
}

/// Standard section kinds (`object::write::StandardSection`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum StandardSection {
    /// Executable code (`.text`, `__TEXT/__text`).
    Text,
    /// Writable initialized data (`.data`, `__DATA/__data`).
    Data,
    /// Read-only data (`.rodata`, `__TEXT/__const`).
    ReadOnlyData,
    /// Read-only data containing relocations (`.data.rel.ro`).
    ReadOnlyDataWithRel,
    /// Read-only NUL-terminated strings (`.rodata.str1.1`, `__TEXT/__cstring`).
    ReadOnlyString,
    /// Uninitialized writable data (`.bss`, `__DATA/__bss`).
    UninitializedData,
    /// Initialized thread-local storage (`.tdata`, `__DATA/__thread_data`).
    Tls,
    /// Uninitialized thread-local storage (`.tbss`, `__DATA/__thread_bss`).
    UninitializedTls,
    /// Thread-local storage descriptors (`__DATA/__thread_vars`).
    TlsVariables,
    /// Common uninitialized data (`__DATA/__common`).
    Common,
    /// Linker options / directives (`.drectve`).
    Linker,

    /// Return the corresponding `SectionKind` for this standard section.
    pub fn sectionKind(): SectionKind {
        match (_) {
            StandardSection.Text => { return SectionKind.text(); }
            StandardSection.Data => { return SectionKind.data(); }
            StandardSection.ReadOnlyData => { return SectionKind.readOnlyData(); }
            StandardSection.ReadOnlyDataWithRel => { return SectionKind.readOnlyDataWithRel(); }
            StandardSection.ReadOnlyString => { return SectionKind.readOnlyString(); }
            StandardSection.UninitializedData => { return SectionKind.uninitializedData(); }
            StandardSection.Tls => { return SectionKind.tls(); }
            StandardSection.UninitializedTls => { return SectionKind.uninitializedTls(); }
            StandardSection.TlsVariables => { return SectionKind.tlsVariables(); }
            StandardSection.Common => { return SectionKind.common(); }
            StandardSection.Linker => { return SectionKind.linker(); }
        }
    }

    /// Return the canonical ELF section name for this standard section.
    pub fn elfName(): string {
        match (_) {
            StandardSection.Text => { return ".text"; }
            StandardSection.Data => { return ".data"; }
            StandardSection.ReadOnlyData => { return ".rodata"; }
            StandardSection.ReadOnlyDataWithRel => { return ".data.rel.ro"; }
            StandardSection.ReadOnlyString => { return ".rodata.str1.1"; }
            StandardSection.UninitializedData => { return ".bss"; }
            StandardSection.Tls => { return ".tdata"; }
            StandardSection.UninitializedTls => { return ".tbss"; }
            StandardSection.TlsVariables => { return ".tdata"; }
            StandardSection.Common => { return ".bss"; }
            StandardSection.Linker => { return ".comment"; }
        }
    }

    /// Return the canonical Mach-O section name for this standard section.
    pub fn machOName(): string {
        match (_) {
            StandardSection.Text => { return "__text"; }
            StandardSection.Data => { return "__data"; }
            StandardSection.ReadOnlyData => { return "__const"; }
            StandardSection.ReadOnlyDataWithRel => { return "__const"; }
            StandardSection.ReadOnlyString => { return "__cstring"; }
            StandardSection.UninitializedData => { return "__bss"; }
            StandardSection.Tls => { return "__thread_data"; }
            StandardSection.UninitializedTls => { return "__thread_bss"; }
            StandardSection.TlsVariables => { return "__thread_vars"; }
            StandardSection.Common => { return "__common"; }
            StandardSection.Linker => { return "__linker"; }
        }
    }
}

/// Symbol name mangling scheme (`object::write::Mangling`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mangling {
    /// No symbol name mangling.
    None,
    /// Default mangling for the target format/architecture.
    Default,
    /// ELF mangling (no leading underscore).
    Elf,
    /// Mach-O mangling (leading `_`).
    MachO,
    /// Windows x86 COFF mangling (leading `_`).
    WindowsCoffI386,
    /// Windows non-x86 COFF mangling (no leading underscore).
    WindowsCoff,
    /// AIX XCOFF mangling.
    Xcoff,

    /// Return the symbol prefix byte (`'_'` = `0x5F`) if this mangling scheme uses one, else `0`.
    pub fn globalPrefix(): u8 {
        if (_ == Mangling.MachO || _ == Mangling.WindowsCoffI386) {
            return 0x5F;
        }
        return 0;
    }

    /// Return the default `Mangling` for `(format, arch)`.
    pub static fn defaultFor(format: BinaryFormat, arch: Architecture): Mangling {
        match (format) {
            BinaryFormat.Elf => { return Mangling.Elf; }
            BinaryFormat.MachO => { return Mangling.MachO; }
            BinaryFormat.Coff => {
                if (arch == Architecture.I386) { return Mangling.WindowsCoffI386; }
                return Mangling.WindowsCoff;
            }
            BinaryFormat.Pe => {
                if (arch == Architecture.I386) { return Mangling.WindowsCoffI386; }
                return Mangling.WindowsCoff;
            }
            BinaryFormat.Xcoff => { return Mangling.Xcoff; }
            BinaryFormat.Wasm => { return Mangling.None; }
        }
    }
}

/// Opaque section identifier inside `WriteObject`.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteSectionId {
    /// Zero-based section index.
    pub id: usize = 0,
}

/// Opaque symbol identifier inside `WriteObject`.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteSymbolId {
    /// Zero-based symbol index.
    pub id: usize = 0,
}

/// Opaque COMDAT group identifier inside `WriteObject`.
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteComdatId {
    /// Zero-based COMDAT index.
    pub id: usize = 0,
}

/// A section definition queued for serialization (`object::write::Section`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug)]
pub struct WriteSectionSpec {
    /// Owning segment name (used by Mach-O).
    pub segment: []const u8,
    /// Section name bytes.
    pub name: []const u8,
    /// High-level section kind.
    pub kind: SectionKind,
    /// Raw section payload bytes.
    pub data: []const u8,
    /// Virtual/uninitialized size (for BSS sections).
    pub bss_size: u64 = 0,
    /// Alignment in bytes.
    pub align_bytes: u64 = 1,
    /// Format-specific section flags.
    pub flags: SectionFlags,
}

/// A symbol definition queued for serialization (`object::write::Symbol`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug)]
pub struct WriteSymbolSpec {
    /// Symbol name bytes.
    pub name: []const u8,
    /// Symbol value / offset within section.
    pub value: u64 = 0,
    /// Symbol size in bytes.
    pub size: u64 = 0,
    /// Symbol kind.
    pub kind: SymbolKind = SymbolKind.Unknown,
    /// Symbol scope.
    pub scope: SymbolScope = SymbolScope.Compilation,
    /// Whether the symbol is weak.
    pub weak: bool = false,
    /// Whether the symbol is defined in a section (false = undefined).
    pub is_defined: bool = false,
    /// Owning section ID (when `is_defined` is true).
    pub section: WriteSectionId = WriteSectionId { id: 0 },
    /// Format-specific symbol flags.
    pub flags: SymbolFlags,
}

/// A relocation entry queued for serialization (`object::write::Relocation`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteRelocationSpec {
    /// Offset within the section where the relocation applies.
    pub offset: u64 = 0,
    /// Target symbol ID.
    pub symbol: WriteSymbolId = WriteSymbolId { id: 0 },
    /// Signed addend.
    pub addend: i64 = 0,
    /// Relocation flags (generic or format-specific).
    pub flags: RelocationFlags,
}

/// A COMDAT section group queued for serialization (`object::write::Comdat`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug)]
pub struct WriteComdatSpec {
    /// Selection kind.
    pub kind: ComdatKind = ComdatKind.Any,
    /// Defining symbol ID.
    pub symbol: WriteSymbolId = WriteSymbolId { id: 0 },
    /// Slice of member section IDs.
    pub sections: []const WriteSectionId,
}

/// Configuration header for constructing a relocatable object file (`object::write::Object`).
@cfg(FEATURE_OBJECT_WRITE_CORE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct WriteObjectConfig {
    /// Target binary format.
    pub format: BinaryFormat = BinaryFormat.Elf,
    /// Target CPU architecture.
    pub architecture: Architecture = Architecture.X86_64,
    /// Optional sub-architecture.
    pub sub_architecture: SubArchitecture? = null,
    /// Byte order.
    pub endian: Endianness = Endianness.Little,
    /// Symbol mangling scheme.
    pub mangling: Mangling = Mangling.Default,
    /// Format-specific file flags.
    pub flags: FileFlags,

    /// Construct a default `WriteObjectConfig` for `(format, arch, endian)`.
    pub static fn new(format: BinaryFormat, arch: Architecture, endian: Endianness): WriteObjectConfig {
        return WriteObjectConfig {
            format: format,
            architecture: arch,
            sub_architecture: null,
            endian: endian,
            mangling: Mangling.defaultFor(format, arch),
            flags: FileFlags.none(),
        };
    }

    /// Return true if this configuration targets a 64-bit address space.
    pub fn is64(): bool {
        const asz = _.architecture.addressSize();
        if (asz != null) {
            return (asz ?? return false).bytes() == 8;
        }
        return false;
    }
}
