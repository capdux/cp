// Source: crates.io/object (https://github.com/gimli-rs/object)
// ELF32/ELF64 binary header, program header, section header, symbol, dynamic, note, version & relocation structures.

import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";

const FEATURE_OBJECT_ELF: bool = true;

/// The header at the start of every 32-bit ELF file.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfFileHeader32 {
    /// Magic number and other information.
    pub e_ident: ElfIdent,
    /// Object file type. One of the `ET_*` constants.
    pub e_type: U16,
    /// Architecture. One of the `EM_*` constants.
    pub e_machine: U16,
    /// Object file version. Must be `EV_CURRENT`.
    pub e_version: U32,
    /// Entry point virtual address.
    pub e_entry: U32,
    /// Program header table file offset.
    pub e_phoff: U32,
    /// Section header table file offset.
    pub e_shoff: U32,
    /// Processor-specific flags.
    ///
    /// A combination of the `EF_*` constants.
    pub e_flags: U32,
    /// Size in bytes of this header.
    pub e_ehsize: U16,
    /// Program header table entry size.
    pub e_phentsize: U16,
    /// Program header table entry count.
    ///
    /// If the count is greater than or equal to `PN_XNUM` then this field is set to
    /// `PN_XNUM` and the count is stored in the `sh_info` field of section 0.
    pub e_phnum: U16,
    /// Section header table entry size.
    pub e_shentsize: U16,
    /// Section header table entry count.
    ///
    /// If the count is greater than or equal to `SHN_LORESERVE` then this field is set to
    /// `0` and the count is stored in the `sh_size` field of section 0.
    /// first section header.
    pub e_shnum: U16,
    /// Section header string table index.
    ///
    /// If the index is greater than or equal to `SHN_LORESERVE` then this field is set to
    /// `SHN_XINDEX` and the index is stored in the `sh_link` field of section 0.
    pub e_shstrndx: U16,
}

/// The header at the start of every 64-bit ELF file.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfFileHeader64 {
    /// Magic number and other information.
    pub e_ident: ElfIdent,
    /// Object file type. One of the `ET_*` constants.
    pub e_type: U16,
    /// Architecture. One of the `EM_*` constants.
    pub e_machine: U16,
    /// Object file version. Must be `EV_CURRENT`.
    pub e_version: U32,
    /// Entry point virtual address.
    pub e_entry: U64,
    /// Program header table file offset.
    pub e_phoff: U64,
    /// Section header table file offset.
    pub e_shoff: U64,
    /// Processor-specific flags.
    ///
    /// A combination of the `EF_*` constants.
    pub e_flags: U32,
    /// Size in bytes of this header.
    pub e_ehsize: U16,
    /// Program header table entry size.
    pub e_phentsize: U16,
    /// Program header table entry count.
    ///
    /// If the count is greater than or equal to `PN_XNUM` then this field is set to
    /// `PN_XNUM` and the count is stored in the `sh_info` field of section 0.
    pub e_phnum: U16,
    /// Section header table entry size.
    pub e_shentsize: U16,
    /// Section header table entry count.
    ///
    /// If the count is greater than or equal to `SHN_LORESERVE` then this field is set to
    /// `0` and the count is stored in the `sh_size` field of section 0.
    /// first section header.
    pub e_shnum: U16,
    /// Section header string table index.
    ///
    /// If the index is greater than or equal to `SHN_LORESERVE` then this field is set to
    /// `SHN_XINDEX` and the index is stored in the `sh_link` field of section 0.
    pub e_shstrndx: U16,
}

/// Magic number and other information.
///
/// Contained in the file header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfIdent {
    /// Magic number. Must be `ELFMAG`.
    pub magic: [4]u8,
    /// File class. One of the `ELFCLASS*` constants.
    pub class_: u8,
    /// Data encoding. One of the `ELFDATA*` constants.
    pub data: u8,
    /// ELF version. Must be `EV_CURRENT`.
    pub version: u8,
    /// OS ABI identification. One of the `ELFOSABI*` constants.
    pub os_abi: u8,
    /// ABI version.
    ///
    /// The meaning of this field depends on the `os_abi` value.
    pub abi_version: u8,
    /// Padding bytes.
    pub padding: [7]u8,
}

/// Section header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSectionHeader32 {
    /// Section name.
    ///
    /// This is an offset into the section header string table.
    pub sh_name: U32,
    /// Section type. One of the `SHT_*` constants.
    pub sh_type: U32,
    /// Section flags. A combination of the `SHF_*` constants.
    pub sh_flags: U32,
    /// Section virtual address at execution.
    pub sh_addr: U32,
    /// Section file offset.
    pub sh_offset: U32,
    /// Section size in bytes.
    pub sh_size: U32,
    /// Link to another section.
    ///
    /// The section relationship depends on the `sh_type` value.
    pub sh_link: U32,
    /// Additional section information.
    ///
    /// The meaning of this field depends on the `sh_type` value.
    pub sh_info: U32,
    /// Section alignment.
    pub sh_addralign: U32,
    /// Entry size if the section holds a table.
    pub sh_entsize: U32,
}

/// Section header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSectionHeader64 {
    /// Section name.
    ///
    /// This is an offset into the section header string table.
    pub sh_name: U32,
    /// Section type. One of the `SHT_*` constants.
    pub sh_type: U32,
    /// Section flags. A combination of the `SHF_*` constants.
    pub sh_flags: U64,
    /// Section virtual address at execution.
    pub sh_addr: U64,
    /// Section file offset.
    pub sh_offset: U64,
    /// Section size in bytes.
    pub sh_size: U64,
    /// Link to another section.
    ///
    /// The section relationship depends on the `sh_type` value.
    pub sh_link: U32,
    /// Additional section information.
    ///
    /// The meaning of this field depends on the `sh_type` value.
    pub sh_info: U32,
    /// Section alignment.
    pub sh_addralign: U64,
    /// Entry size if the section holds a table.
    pub sh_entsize: U64,
}

/// Section compression header.
///
/// Used when `SHF_COMPRESSED` is set.
///
/// Note: this type currently allows for misaligned headers, but that may be
/// changed in a future version.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfCompressionHeader32 {
    /// Compression format. One of the `ELFCOMPRESS_*` values.
    pub ch_type: U32Bytes,
    /// Uncompressed data size.
    pub ch_size: U32Bytes,
    /// Uncompressed data alignment.
    pub ch_addralign: U32Bytes,
}

/// Section compression header.
///
/// Used when `SHF_COMPRESSED` is set.
///
/// Note: this type currently allows for misaligned headers, but that may be
/// changed in a future version.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfCompressionHeader64 {
    /// Compression format. One of the `ELFCOMPRESS_*` values.
    pub ch_type: U32Bytes,
    /// Reserved.
    pub ch_reserved: U32Bytes,
    /// Uncompressed data size.
    pub ch_size: U64Bytes,
    /// Uncompressed data alignment.
    pub ch_addralign: U64Bytes,
}

/// Symbol table entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSym32 {
    /// Symbol name.
    ///
    /// This is an offset into the symbol string table.
    pub st_name: U32,
    /// Symbol value.
    pub st_value: U32,
    /// Symbol size.
    pub st_size: U32,
    /// Symbol type and binding.
    ///
    /// Use the `st_type` and `st_bind` methods to access this value.
    pub st_info: u8,
    /// Symbol visibility.
    ///
    /// Use the `st_visibility` method to access this value.
    pub st_other: u8,
    /// Section index or one of the `SHN_*` values.
    pub st_shndx: U16,
}

/// Symbol table entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSym64 {
    /// Symbol name.
    ///
    /// This is an offset into the symbol string table.
    pub st_name: U32,
    /// Symbol type and binding.
    ///
    /// Use the `st_bind` and `st_type` methods to access this value.
    pub st_info: u8,
    /// Symbol visibility.
    ///
    /// Use the `st_visibility` method to access this value.
    pub st_other: u8,
    /// Section index or one of the `SHN_*` values.
    pub st_shndx: U16,
    /// Symbol value.
    pub st_value: U64,
    /// Symbol size.
    pub st_size: U64,
}

/// Additional information about a `Sym32`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSyminfo32 {
    /// Direct bindings, symbol bound to.
    pub si_boundto: U16,
    /// Per symbol flags.
    pub si_flags: U16,
}

/// Additional information about a `Sym64`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfSyminfo64 {
    /// Direct bindings, symbol bound to.
    pub si_boundto: U16,
    /// Per symbol flags.
    pub si_flags: U16,
}

/// Relocation table entry without explicit addend.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRel32 {
    /// Relocation address.
    pub r_offset: U32,
    /// Relocation type and symbol index.
    pub r_info: U32,
}

/// Relocation table entry with explicit addend.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRela32 {
    /// Relocation address.
    pub r_offset: U32,
    /// Relocation type and symbol index.
    pub r_info: U32,
    /// Explicit addend.
    pub r_addend: I32,
}

/// Relocation table entry without explicit addend.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRel64 {
    /// Relocation address.
    pub r_offset: U64,
    /// Relocation type and symbol index.
    pub r_info: U64,
}

/// Relocation table entry with explicit addend.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRela64 {
    /// Relocation address.
    pub r_offset: U64,
    /// Relocation type and symbol index.
    pub r_info: U64,
    /// Explicit addend.
    pub r_addend: I64,
}

/// 32-bit relative relocation table entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelr32 {
    /// Underlying binary value.
    pub value: U32,
}

/// 64-bit relative relocation table entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfRelr64 {
    /// Underlying binary value.
    pub value: U64,
}

/// Program segment header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfProgramHeader32 {
    /// Segment type. One of the `PT_*` constants.
    pub p_type: U32,
    /// Segment file offset.
    pub p_offset: U32,
    /// Segment virtual address.
    pub p_vaddr: U32,
    /// Segment physical address.
    pub p_paddr: U32,
    /// Segment size in the file.
    pub p_filesz: U32,
    /// Segment size in memory.
    pub p_memsz: U32,
    /// Segment flags. A combination of the `PF_*` constants.
    pub p_flags: U32,
    /// Segment alignment.
    pub p_align: U32,
}

/// Program segment header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfProgramHeader64 {
    /// Segment type. One of the `PT_*` constants.
    pub p_type: U32,
    /// Segment flags. A combination of the `PF_*` constants.
    pub p_flags: U32,
    /// Segment file offset.
    pub p_offset: U64,
    /// Segment virtual address.
    pub p_vaddr: U64,
    /// Segment physical address.
    pub p_paddr: U64,
    /// Segment size in the file.
    pub p_filesz: U64,
    /// Segment size in memory.
    pub p_memsz: U64,
    /// Segment alignment.
    pub p_align: U64,
}

/// Dynamic section entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfDyn32 {
    /// Dynamic entry type.
    pub d_tag: U32,
    /// Value (integer or address).
    pub d_val: U32,
}

/// Dynamic section entry.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfDyn64 {
    /// Dynamic entry type.
    pub d_tag: U64,
    /// Value (integer or address).
    pub d_val: U64,
}

/// Version symbol information
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVersym {
    /// Underlying binary value.
    pub value: U16,
}

/// Version definition sections
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVerdef {
    /// Version revision
    pub vd_version: U16,
    /// Version information
    pub vd_flags: U16,
    /// Version Index
    pub vd_ndx: U16,
    /// Number of associated aux entries
    pub vd_cnt: U16,
    /// Version name hash value
    pub vd_hash: U32,
    /// Offset in bytes to verdaux array
    pub vd_aux: U32,
    /// Offset in bytes to next verdef entry
    pub vd_next: U32,
}

/// Auxiliary version information.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVerdaux {
    /// Version or dependency names
    pub vda_name: U32,
    /// Offset in bytes to next verdaux
    pub vda_next: U32,
}

/// Version dependency.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVerneed {
    /// Version of structure
    pub vn_version: U16,
    /// Number of associated aux entries
    pub vn_cnt: U16,
    /// Offset of filename for this dependency
    pub vn_file: U32,
    /// Offset in bytes to vernaux array
    pub vn_aux: U32,
    /// Offset in bytes to next verneed entry
    pub vn_next: U32,
}

/// Auxiliary needed version information.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfVernaux {
    /// Hash value of dependency name
    pub vna_hash: U32,
    /// Dependency specific information
    pub vna_flags: U16,
    /// Version Index
    pub vna_other: U16,
    /// Dependency name string offset
    pub vna_name: U32,
    /// Offset in bytes to next vernaux entry
    pub vna_next: U32,
}

/// Note section entry header.
///
/// A note consists of a header followed by a variable length name and descriptor.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfNoteHeader32 {
    /// Length of the note's name.
    ///
    /// Some known names are defined by the `ELF_NOTE_*` constants.
    pub n_namesz: U32,
    /// Length of the note's descriptor.
    ///
    /// The content of the descriptor depends on the note name and type.
    pub n_descsz: U32,
    /// Type of the note.
    ///
    /// One of the `NT_*` constants. The note name determines which
    /// `NT_*` constants are valid.
    pub n_type: U32,
}

/// Note section entry header.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfNoteHeader64 {
    /// Length of the note's name.
    ///
    /// Some known names are defined by the `ELF_NOTE_*` constants.
    pub n_namesz: U32,
    /// Length of the note's descriptor.
    ///
    /// The content of the descriptor depends on the note name and type.
    pub n_descsz: U32,
    /// Type of the note.
    ///
    /// One of the `NT_*` constants. The note name determines which
    /// `NT_*` constants are valid.
    pub n_type: U32,
}

/// Header of `SHT_HASH` section.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfHashHeader {
    /// The number of hash buckets.
    pub bucket_count: U32,
    /// The number of chain values.
    pub chain_count: U32,
}

/// Header of `SHT_GNU_HASH` section.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfGnuHashHeader {
    /// The number of hash buckets.
    pub bucket_count: U32,
    /// The symbol table index of the first symbol in the hash.
    pub symbol_base: U32,
    /// The number of words in the bloom filter.
    ///
    /// Must be a non-zero power of 2.
    pub bloom_count: U32,
    /// The bit shift count for the bloom filter.
    pub bloom_shift: U32,
}
