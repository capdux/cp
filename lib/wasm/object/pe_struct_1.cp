// Source: crates.io/object (https://github.com/gimli-rs/object)
// PE/COFF binary structures part 1 mirroring `object::pe`.

import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";

const FEATURE_OBJECT_PE: bool = true;

/// DOS .EXE header
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDosHeader {
    /// Magic number
    pub e_magic: U16,
    /// Bytes on last page of file
    pub e_cblp: U16,
    /// Pages in file
    pub e_cp: U16,
    /// Relocations
    pub e_crlc: U16,
    /// Size of header in paragraphs
    pub e_cparhdr: U16,
    /// Minimum extra paragraphs needed
    pub e_minalloc: U16,
    /// Maximum extra paragraphs needed
    pub e_maxalloc: U16,
    /// Initial (relative) SS value
    pub e_ss: U16,
    /// Initial SP value
    pub e_sp: U16,
    /// Checksum
    pub e_csum: U16,
    /// Initial IP value
    pub e_ip: U16,
    /// Initial (relative) CS value
    pub e_cs: U16,
    /// File address of relocation table
    pub e_lfarlc: U16,
    /// Overlay number
    pub e_ovno: U16,
    /// Reserved words
    pub e_res: [4]U16,
    /// OEM identifier (for e_oeminfo)
    pub e_oemid: U16,
    /// OEM information; e_oemid specific
    pub e_oeminfo: U16,
    /// Reserved words
    pub e_res2: [10]U16,
    /// File address of new exe header
    pub e_lfanew: U32,
}

/// OS/2 .EXE header
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageOs2Header {
    /// Magic number
    pub ne_magic: U16,
    /// Version number
    pub ne_ver: i8,
    /// Revision number
    pub ne_rev: i8,
    /// Offset of Entry Table
    pub ne_enttab: U16,
    /// Number of bytes in Entry Table
    pub ne_cbenttab: U16,
    /// Checksum of whole file
    pub ne_crc: I32,
    /// Flag word
    pub ne_flags: U16,
    /// Automatic data segment number
    pub ne_autodata: U16,
    /// Initial heap allocation
    pub ne_heap: U16,
    /// Initial stack allocation
    pub ne_stack: U16,
    /// Initial CS:IP setting
    pub ne_csip: I32,
    /// Initial SS:SP setting
    pub ne_sssp: I32,
    /// Count of file segments
    pub ne_cseg: U16,
    /// Entries in Module Reference Table
    pub ne_cmod: U16,
    /// Size of non-resident name table
    pub ne_cbnrestab: U16,
    /// Offset of Segment Table
    pub ne_segtab: U16,
    /// Offset of Resource Table
    pub ne_rsrctab: U16,
    /// Offset of resident name table
    pub ne_restab: U16,
    /// Offset of Module Reference Table
    pub ne_modtab: U16,
    /// Offset of Imported Names Table
    pub ne_imptab: U16,
    /// Offset of Non-resident Names Table
    pub ne_nrestab: I32,
    /// Count of movable entries
    pub ne_cmovent: U16,
    /// Segment alignment shift count
    pub ne_align: U16,
    /// Count of resource segments
    pub ne_cres: U16,
    /// Target Operating system
    pub ne_exetyp: u8,
    /// Other .EXE flags
    pub ne_flagsothers: u8,
    /// offset to return thunks
    pub ne_pretthunks: U16,
    /// offset to segment ref. bytes
    pub ne_psegrefbytes: U16,
    /// Minimum code swap area size
    pub ne_swaparea: U16,
    /// Expected Windows version number
    pub ne_expver: U16,
}

/// Windows VXD header
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageVxdHeader {
    /// Magic number
    pub e32_magic: U16,
    /// The byte ordering for the VXD
    pub e32_border: u8,
    /// The word ordering for the VXD
    pub e32_worder: u8,
    /// The EXE format level for now = 0
    pub e32_level: U32,
    /// The CPU type
    pub e32_cpu: U16,
    /// The OS type
    pub e32_os: U16,
    /// Module version
    pub e32_ver: U32,
    /// Module flags
    pub e32_mflags: U32,
    /// Module # pages
    pub e32_mpages: U32,
    /// Object # for instruction pointer
    pub e32_startobj: U32,
    /// Extended instruction pointer
    pub e32_eip: U32,
    /// Object # for stack pointer
    pub e32_stackobj: U32,
    /// Extended stack pointer
    pub e32_esp: U32,
    /// VXD page size
    pub e32_pagesize: U32,
    /// Last page size in VXD
    pub e32_lastpagesize: U32,
    /// Fixup section size
    pub e32_fixupsize: U32,
    /// Fixup section checksum
    pub e32_fixupsum: U32,
    /// Loader section size
    pub e32_ldrsize: U32,
    /// Loader section checksum
    pub e32_ldrsum: U32,
    /// Object table offset
    pub e32_objtab: U32,
    /// Number of objects in module
    pub e32_objcnt: U32,
    /// Object page map offset
    pub e32_objmap: U32,
    /// Object iterated data map offset
    pub e32_itermap: U32,
    /// Offset of Resource Table
    pub e32_rsrctab: U32,
    /// Number of resource entries
    pub e32_rsrccnt: U32,
    /// Offset of resident name table
    pub e32_restab: U32,
    /// Offset of Entry Table
    pub e32_enttab: U32,
    /// Offset of Module Directive Table
    pub e32_dirtab: U32,
    /// Number of module directives
    pub e32_dircnt: U32,
    /// Offset of Fixup Page Table
    pub e32_fpagetab: U32,
    /// Offset of Fixup Record Table
    pub e32_frectab: U32,
    /// Offset of Import Module Name Table
    pub e32_impmod: U32,
    /// Number of entries in Import Module Name Table
    pub e32_impmodcnt: U32,
    /// Offset of Import Procedure Name Table
    pub e32_impproc: U32,
    /// Offset of Per-Page Checksum Table
    pub e32_pagesum: U32,
    /// Offset of Enumerated Data Pages
    pub e32_datapage: U32,
    /// Number of preload pages
    pub e32_preload: U32,
    /// Offset of Non-resident Names Table
    pub e32_nrestab: U32,
    /// Size of Non-resident Name Table
    pub e32_cbnrestab: U32,
    /// Non-resident Name Table Checksum
    pub e32_nressum: U32,
    /// Object # for automatic data object
    pub e32_autodata: U32,
    /// Offset of the debugging information
    pub e32_debuginfo: U32,
    /// The length of the debugging info. in bytes
    pub e32_debuglen: U32,
    /// Number of instance pages in preload section of VXD file
    pub e32_instpreload: U32,
    /// Number of instance pages in demand load section of VXD file
    pub e32_instdemand: U32,
    /// Size of heap - for 16-bit apps
    pub e32_heapsize: U32,
    /// Reserved words
    pub e32_res3: [12]u8,
    pub e32_winresoff: U32,
    pub e32_winreslen: U32,
    /// Device ID for VxD
    pub e32_devid: U16,
    /// DDK version for VxD
    pub e32_ddkver: U16,
}

/// A PE rich header entry.
///
/// Rich headers have no official documentation, but have been heavily
/// reversed-engineered and documented in the wild, e.g.:
/// * `http://www.ntcore.com/files/richsign.htm`
/// * `https://www.researchgate.net/figure/Structure-of-the-Rich-Header_fig1_318145388`
///
/// This data is "masked", i.e. XORed with a checksum derived from the file data.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MaskedRichHeaderEntry {
    pub masked_comp_id: U32,
    pub masked_count: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageFileHeader {
    pub machine: U16,
    pub number_of_sections: U16,
    pub time_date_stamp: U32,
    pub pointer_to_symbol_table: U32,
    pub number_of_symbols: U32,
    pub size_of_optional_header: U16,
    pub characteristics: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDataDirectory {
    pub virtual_address: U32,
    pub size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageOptionalHeader32 {
    pub magic: U16,
    pub major_linker_version: u8,
    pub minor_linker_version: u8,
    pub size_of_code: U32,
    pub size_of_initialized_data: U32,
    pub size_of_uninitialized_data: U32,
    pub address_of_entry_point: U32,
    pub base_of_code: U32,
    pub base_of_data: U32,
    pub image_base: U32,
    pub section_alignment: U32,
    pub file_alignment: U32,
    pub major_operating_system_version: U16,
    pub minor_operating_system_version: U16,
    pub major_image_version: U16,
    pub minor_image_version: U16,
    pub major_subsystem_version: U16,
    pub minor_subsystem_version: U16,
    pub win32_version_value: U32,
    pub size_of_image: U32,
    pub size_of_headers: U32,
    pub check_sum: U32,
    pub subsystem: U16,
    pub dll_characteristics: U16,
    pub size_of_stack_reserve: U32,
    pub size_of_stack_commit: U32,
    pub size_of_heap_reserve: U32,
    pub size_of_heap_commit: U32,
    pub loader_flags: U32,
    pub number_of_rva_and_sizes: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageRomOptionalHeader {
    pub magic: U16,
    pub major_linker_version: u8,
    pub minor_linker_version: u8,
    pub size_of_code: U32,
    pub size_of_initialized_data: U32,
    pub size_of_uninitialized_data: U32,
    pub address_of_entry_point: U32,
    pub base_of_code: U32,
    pub base_of_data: U32,
    pub base_of_bss: U32,
    pub gpr_mask: U32,
    pub cpr_mask: [4]U32,
    pub gp_value: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageOptionalHeader64 {
    pub magic: U16,
    pub major_linker_version: u8,
    pub minor_linker_version: u8,
    pub size_of_code: U32,
    pub size_of_initialized_data: U32,
    pub size_of_uninitialized_data: U32,
    pub address_of_entry_point: U32,
    pub base_of_code: U32,
    pub image_base: U64,
    pub section_alignment: U32,
    pub file_alignment: U32,
    pub major_operating_system_version: U16,
    pub minor_operating_system_version: U16,
    pub major_image_version: U16,
    pub minor_image_version: U16,
    pub major_subsystem_version: U16,
    pub minor_subsystem_version: U16,
    pub win32_version_value: U32,
    pub size_of_image: U32,
    pub size_of_headers: U32,
    pub check_sum: U32,
    pub subsystem: U16,
    pub dll_characteristics: U16,
    pub size_of_stack_reserve: U64,
    pub size_of_stack_commit: U64,
    pub size_of_heap_reserve: U64,
    pub size_of_heap_commit: U64,
    pub loader_flags: U32,
    pub number_of_rva_and_sizes: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageNtHeaders64 {
    pub signature: U32,
    pub file_header: ImageFileHeader,
    pub optional_header: ImageOptionalHeader64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageNtHeaders32 {
    pub signature: U32,
    pub file_header: ImageFileHeader,
    pub optional_header: ImageOptionalHeader32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageRomHeaders {
    pub file_header: ImageFileHeader,
    pub optional_header: ImageRomOptionalHeader,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Guid {
    /// Underlying binary value.
    pub value: [16]u8,
}

/// Non-COFF Object file header
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AnonObjectHeader {
    /// Must be IMAGE_FILE_MACHINE_UNKNOWN
    pub sig1: U16,
    /// Must be 0xffff
    pub sig2: U16,
    /// >= 1 (implies the ClsId field is present)
    pub version: U16,
    pub machine: U16,
    pub time_date_stamp: U32,
    /// Used to invoke CoCreateInstance
    pub class_id: [16]u8,
    /// Size of data that follows the header
    pub size_of_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AnonObjectHeaderV2 {
    /// Must be IMAGE_FILE_MACHINE_UNKNOWN
    pub sig1: U16,
    /// Must be 0xffff
    pub sig2: U16,
    /// >= 2 (implies the Flags field is present - otherwise V1)
    pub version: U16,
    pub machine: U16,
    pub time_date_stamp: U32,
    /// Used to invoke CoCreateInstance
    pub class_id: [16]u8,
    /// Size of data that follows the header
    pub size_of_data: U32,
    /// 0x1 -> contains metadata
    pub flags: U32,
    /// Size of CLR metadata
    pub meta_data_size: U32,
    /// Offset of CLR metadata
    pub meta_data_offset: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct AnonObjectHeaderBigobj {
    /// Must be 0xffff
    pub sig2: U16,
    /// >= 2 (implies the Flags field is present)
    pub version: U16,
    /// Actual machine - IMAGE_FILE_MACHINE_xxx
    pub machine: U16,
    pub time_date_stamp: U32,
    /// Must be `ANON_OBJECT_HEADER_BIGOBJ_CLASS_ID`.
    pub class_id: [16]u8,
    /// Size of data that follows the header
    pub size_of_data: U32,
    /// 0x1 -> contains metadata
    pub flags: U32,
    /// Size of CLR metadata
    pub meta_data_size: U32,
    /// Offset of CLR metadata
    pub meta_data_offset: U32,
    pub pointer_to_symbol_table: U32,
    pub number_of_symbols: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSectionHeader {
    pub name: [8]u8,
    pub virtual_size: U32,
    pub virtual_address: U32,
    pub size_of_raw_data: U32,
    pub pointer_to_raw_data: U32,
    pub pointer_to_relocations: U32,
    pub pointer_to_linenumbers: U32,
    pub number_of_relocations: U16,
    pub number_of_linenumbers: U16,
    pub characteristics: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSymbol {
    /// If first 4 bytes are 0, then second 4 bytes are offset into string table.
    pub name: [8]u8,
    pub value: U32Bytes,
    pub section_number: U16Bytes,
    pub typ: U16Bytes,
    pub storage_class: u8,
    pub number_of_aux_symbols: u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSymbolBytes {
    /// Underlying binary value.
    pub value: [18]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSymbolEx {
    /// If first 4 bytes are 0, then second 4 bytes are offset into string table.
    pub name: [8]u8,
    pub value: U32Bytes,
    pub section_number: I32Bytes,
    pub typ: U16Bytes,
    pub storage_class: u8,
    pub number_of_aux_symbols: u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSymbolExBytes {
    /// Underlying binary value.
    pub value: [20]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolTokenDef {
    /// IMAGE_AUX_SYMBOL_TYPE
    pub aux_type: u8,
    /// Must be 0
    pub reserved1: u8,
    pub symbol_table_index: U32Bytes,
    /// Must be 0
    pub reserved2: [12]u8,
}

/// Auxiliary symbol format 1: function definitions.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolFunction {
    pub tag_index: U32Bytes,
    pub total_size: U32Bytes,
    pub pointer_to_linenumber: U32Bytes,
    pub pointer_to_next_function: U32Bytes,
    pub unused: [2]u8,
}

/// Auxiliary symbol format 2: .bf and .ef symbols.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolFunctionBeginEnd {
    pub unused1: [4]u8,
    /// declaration line number
    pub linenumber: U16Bytes,
    pub unused2: [6]u8,
    pub pointer_to_next_function: U32Bytes,
    pub unused3: [2]u8,
}

/// Auxiliary symbol format 3: weak externals.
///
/// Used for both `ImageSymbol` and `ImageSymbolEx` (both with padding).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolWeak {
    /// the weak extern default symbol index
    pub weak_default_sym_index: U32Bytes,
    pub weak_search_type: U32Bytes,
}

/// Auxiliary symbol format 5: sections.
///
/// Used for both `ImageSymbol` and `ImageSymbolEx` (with padding).
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolSection {
    /// section length
    pub length: U32Bytes,
    /// number of relocation entries
    pub number_of_relocations: U16Bytes,
    /// number of line numbers
    pub number_of_linenumbers: U16Bytes,
    /// checksum for communal
    pub check_sum: U32Bytes,
    /// section number to associate with
    pub number: U16Bytes,
    /// communal selection type
    pub selection: u8,
    pub reserved: u8,
    /// high bits of the section number
    pub high_number: U16Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAuxSymbolCrc {
    pub crc: U32Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageRelocation {
    /// Also `RelocCount` when IMAGE_SCN_LNK_NRELOC_OVFL is set
    pub virtual_address: U32Bytes,
    pub symbol_table_index: U32Bytes,
    pub typ: U16Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageLinenumber {
    /// Symbol table index of function name if Linenumber is 0.
    /// Otherwise virtual address of line number.
    pub symbol_table_index_or_virtual_address: U32Bytes,
    /// Line number.
    pub linenumber: U16Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageBaseRelocation {
    pub virtual_address: U32,
    pub size_of_block: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageArchiveMemberHeader {
    /// File member name - `/' terminated.
    pub name: [16]u8,
    /// File member date - decimal.
    pub date: [12]u8,
    /// File member user id - decimal.
    pub user_id: [6]u8,
    /// File member group id - decimal.
    pub group_id: [6]u8,
    /// File member mode - octal.
    pub mode: [8]u8,
    /// File member size - decimal.
    pub size: [10]u8,
    /// String to end header.
    pub end_header: [2]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageExportDirectory {
    pub characteristics: U32,
    pub time_date_stamp: U32,
    pub major_version: U16,
    pub minor_version: U16,
    pub name: U32,
    pub base: U32,
    pub number_of_functions: U32,
    pub number_of_names: U32,
    /// RVA from base of image
    pub address_of_functions: U32,
    /// RVA from base of image
    pub address_of_names: U32,
    /// RVA from base of image
    pub address_of_name_ordinals: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageImportByName {
    pub hint: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageThunkData64 {
    /// Underlying binary value.
    pub value: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageThunkData32 {
    /// Underlying binary value.
    pub value: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageTlsDirectory64 {
    pub start_address_of_raw_data: U64,
    pub end_address_of_raw_data: U64,
    /// PDWORD
    pub address_of_index: U64,
    /// PIMAGE_TLS_CALLBACK *;
    pub address_of_call_backs: U64,
    pub size_of_zero_fill: U32,
    pub characteristics: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageTlsDirectory32 {
    pub start_address_of_raw_data: U32,
    pub end_address_of_raw_data: U32,
    /// PDWORD
    pub address_of_index: U32,
    /// PIMAGE_TLS_CALLBACK *
    pub address_of_call_backs: U32,
    pub size_of_zero_fill: U32,
    pub characteristics: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageImportDescriptor {
    /// RVA to original unbound IAT (`ImageThunkData32`/`ImageThunkData64`)
    /// 0 for terminating null import descriptor
    pub original_first_thunk: U32Bytes,
    /// 0 if not bound,
    /// -1 if bound, and real date\time stamp
    ///     in IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT (new BIND)
    /// O.W. date/time stamp of DLL bound to (Old BIND)
    pub time_date_stamp: U32Bytes,
    /// -1 if no forwarders
    pub forwarder_chain: U32Bytes,
    pub name: U32Bytes,
    /// RVA to IAT (if bound this IAT has actual addresses)
    pub first_thunk: U32Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageBoundImportDescriptor {
    pub time_date_stamp: U32,
    pub offset_module_name: U16,
    pub number_of_module_forwarder_refs: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageBoundForwarderRef {
    pub time_date_stamp: U32,
    pub offset_module_name: U16,
    pub reserved: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDelayloadDescriptor {
    pub attributes: U32,
    /// RVA to the name of the target library (NULL-terminate ASCII string)
    pub dll_name_rva: U32,
    /// RVA to the HMODULE caching location (PHMODULE)
    pub module_handle_rva: U32,
    /// RVA to the start of the IAT (PIMAGE_THUNK_DATA)
    pub import_address_table_rva: U32,
    /// RVA to the start of the name table (PIMAGE_THUNK_DATA::AddressOfData)
    pub import_name_table_rva: U32,
    /// RVA to an optional bound IAT
    pub bound_import_address_table_rva: U32,
    /// RVA to an optional unload info table
    pub unload_information_table_rva: U32,
    /// 0 if not bound, otherwise, date/time of the target DLL
    pub time_date_stamp: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageResourceDirectory {
    pub characteristics: U32,
    pub time_date_stamp: U32,
    pub major_version: U16,
    pub minor_version: U16,
    pub number_of_named_entries: U16,
    pub number_of_id_entries: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageResourceDirectoryEntry {
    pub name_or_id: U32,
    pub offset_to_data_or_directory: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageResourceDirectoryString {
    pub length: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageResourceDirStringU {
    pub length: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageResourceDataEntry {
    /// RVA of the data.
    pub offset_to_data: U32,
    pub size: U32,
    pub code_page: U32,
    pub reserved: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageLoadConfigCodeIntegrity {
    /// Flags to indicate if CI information is available, etc.
    pub flags: U16,
    /// 0xFFFF means not available
    pub catalog: U16,
    pub catalog_offset: U32,
    /// Additional bitmask to be defined later
    pub reserved: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDynamicRelocationTable {
    pub version: U32,
    pub size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDynamicRelocation32 {
    pub symbol: U32,
    pub base_reloc_size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDynamicRelocation64 {
    pub symbol: U64,
    pub base_reloc_size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDynamicRelocation32V2 {
    pub header_size: U32,
    pub fixup_info_size: U32,
    pub symbol: U32,
    pub symbol_group: U32,
    pub flags: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDynamicRelocation64V2 {
    pub header_size: U32,
    pub fixup_info_size: U32,
    pub symbol: U64,
    pub symbol_group: U32,
    pub flags: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImagePrologueDynamicRelocationHeader {
    pub prologue_byte_count: u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageEpilogueDynamicRelocationHeader {
    pub epilogue_count: U32Bytes,
    pub epilogue_byte_count: u8,
    pub branch_descriptor_element_size: u8,
    pub branch_descriptor_count: U16Bytes,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageImportControlTransferDynamicRelocation {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageIndirControlTransferDynamicRelocation {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSwitchtableBranchDynamicRelocation {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageLoadConfigDirectory32 {
    pub size: U32,
    pub time_date_stamp: U32,
    pub major_version: U16,
    pub minor_version: U16,
    pub global_flags_clear: U32,
    pub global_flags_set: U32,
    pub critical_section_default_timeout: U32,
    pub de_commit_free_block_threshold: U32,
    pub de_commit_total_free_threshold: U32,
    /// VA
    pub lock_prefix_table: U32,
    pub maximum_allocation_size: U32,
    pub virtual_memory_threshold: U32,
    pub process_heap_flags: U32,
    pub process_affinity_mask: U32,
    pub csd_version: U16,
    pub dependent_load_flags: U16,
    /// VA
    pub edit_list: U32,
    /// VA
    pub security_cookie: U32,
    /// VA
    pub sehandler_table: U32,
    pub sehandler_count: U32,
    /// VA
    pub guard_cf_check_function_pointer: U32,
    /// VA
    pub guard_cf_dispatch_function_pointer: U32,
    /// VA
    pub guard_cf_function_table: U32,
    pub guard_cf_function_count: U32,
    pub guard_flags: U32,
    pub code_integrity: ImageLoadConfigCodeIntegrity,
    /// VA
    pub guard_address_taken_iat_entry_table: U32,
    pub guard_address_taken_iat_entry_count: U32,
    /// VA
    pub guard_long_jump_target_table: U32,
    pub guard_long_jump_target_count: U32,
    /// VA
    pub dynamic_value_reloc_table: U32,
    pub chpe_metadata_pointer: U32,
    /// VA
    pub guard_rf_failure_routine: U32,
    /// VA
    pub guard_rf_failure_routine_function_pointer: U32,
    pub dynamic_value_reloc_table_offset: U32,
    pub dynamic_value_reloc_table_section: U16,
    pub reserved2: U16,
    /// VA
    pub guard_rf_verify_stack_pointer_function_pointer: U32,
    pub hot_patch_table_offset: U32,
    pub reserved3: U32,
    /// VA
    pub enclave_configuration_pointer: U32,
    /// VA
    pub volatile_metadata_pointer: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageLoadConfigDirectory64 {
    pub size: U32,
    pub time_date_stamp: U32,
    pub major_version: U16,
    pub minor_version: U16,
    pub global_flags_clear: U32,
    pub global_flags_set: U32,
    pub critical_section_default_timeout: U32,
    pub de_commit_free_block_threshold: U64,
    pub de_commit_total_free_threshold: U64,
    /// VA
    pub lock_prefix_table: U64,
    pub maximum_allocation_size: U64,
    pub virtual_memory_threshold: U64,
    pub process_affinity_mask: U64,
    pub process_heap_flags: U32,
    pub csd_version: U16,
    pub dependent_load_flags: U16,
    /// VA
    pub edit_list: U64,
    /// VA
    pub security_cookie: U64,
    /// VA
    pub sehandler_table: U64,
    pub sehandler_count: U64,
    /// VA
    pub guard_cf_check_function_pointer: U64,
    /// VA
    pub guard_cf_dispatch_function_pointer: U64,
    /// VA
    pub guard_cf_function_table: U64,
    pub guard_cf_function_count: U64,
    pub guard_flags: U32,
    pub code_integrity: ImageLoadConfigCodeIntegrity,
    /// VA
    pub guard_address_taken_iat_entry_table: U64,
    pub guard_address_taken_iat_entry_count: U64,
    /// VA
    pub guard_long_jump_target_table: U64,
    pub guard_long_jump_target_count: U64,
    /// VA
    pub dynamic_value_reloc_table: U64,
    /// VA
    pub chpe_metadata_pointer: U64,
    /// VA
    pub guard_rf_failure_routine: U64,
    /// VA
    pub guard_rf_failure_routine_function_pointer: U64,
    pub dynamic_value_reloc_table_offset: U32,
    pub dynamic_value_reloc_table_section: U16,
    pub reserved2: U16,
    /// VA
    pub guard_rf_verify_stack_pointer_function_pointer: U64,
    pub hot_patch_table_offset: U32,
    pub reserved3: U32,
    /// VA
    pub enclave_configuration_pointer: U64,
    /// VA
    pub volatile_metadata_pointer: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageHotPatchInfo {
    pub version: U32,
    pub size: U32,
    pub sequence_number: U32,
    pub base_image_list: U32,
    pub base_image_count: U32,
    /// Version 2 and later
    pub buffer_offset: U32,
    /// Version 3 and later
    pub extra_patch_size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageHotPatchBase {
    pub sequence_number: U32,
    pub flags: U32,
    pub original_time_date_stamp: U32,
    pub original_check_sum: U32,
    pub code_integrity_info: U32,
    pub code_integrity_size: U32,
    pub patch_table: U32,
    /// Version 2 and later
    pub buffer_offset: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageHotPatchHashes {
    pub sha256: [32]u8,
    pub sha1: [20]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageCeRuntimeFunctionEntry {
    pub func_start: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageArmRuntimeFunctionEntry {
    pub begin_address: U32,
    pub unwind_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageArm64RuntimeFunctionEntry {
    pub begin_address: U32,
    pub unwind_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAlpha64RuntimeFunctionEntry {
    pub begin_address: U64,
    pub end_address: U64,
    pub exception_handler: U64,
    pub handler_data: U64,
    pub prolog_end_address: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageAlphaRuntimeFunctionEntry {
    pub begin_address: U32,
    pub end_address: U32,
    pub exception_handler: U32,
    pub handler_data: U32,
    pub prolog_end_address: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageRuntimeFunctionEntry {
    pub begin_address: U32,
    pub end_address: U32,
    pub unwind_info_address_or_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageEnclaveConfig32 {
    pub size: U32,
    pub minimum_required_config_size: U32,
    pub policy_flags: U32,
    pub number_of_imports: U32,
    pub import_list: U32,
    pub import_entry_size: U32,
    pub family_id: [16]u8,
    pub image_id: [16]u8,
    pub image_version: U32,
    pub security_version: U32,
    pub enclave_size: U32,
    pub number_of_threads: U32,
    pub enclave_flags: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageEnclaveConfig64 {
    pub size: U32,
    pub minimum_required_config_size: U32,
    pub policy_flags: U32,
    pub number_of_imports: U32,
    pub import_list: U32,
    pub import_entry_size: U32,
    pub family_id: [16]u8,
    pub image_id: [16]u8,
    pub image_version: U32,
    pub security_version: U32,
    pub enclave_size: U64,
    pub number_of_threads: U32,
    pub enclave_flags: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageEnclaveImport {
    pub match_type: U32,
    pub minimum_security_version: U32,
    pub unique_or_author_id: [32]u8,
    pub family_id: [16]u8,
    pub image_id: [16]u8,
    pub import_name: U32,
    pub reserved: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDebugDirectory {
    pub characteristics: U32,
    pub time_date_stamp: U32,
    pub major_version: U16,
    pub minor_version: U16,
    pub typ: U32,
    pub size_of_data: U32,
    pub address_of_raw_data: U32,
    pub pointer_to_raw_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageCoffSymbolsHeader {
    pub number_of_symbols: U32,
    pub lva_to_first_symbol: U32,
    pub number_of_linenumbers: U32,
    pub lva_to_first_linenumber: U32,
    pub rva_to_first_byte_of_code: U32,
    pub rva_to_last_byte_of_code: U32,
    pub rva_to_first_byte_of_data: U32,
    pub rva_to_last_byte_of_data: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FpoData {
    /// offset 1st byte of function code
    pub ul_off_start: U32,
    /// # bytes in function
    pub cb_proc_size: U32,
    /// # bytes in locals/4
    pub cdw_locals: U32,
    /// # bytes in params/4
    pub cdw_params: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageDebugMisc {
    /// type of misc data, see defines
    pub data_type: U32,
    /// total length of record, rounded to four byte multiple.
    pub length: U32,
    /// TRUE if data is unicode string
    pub unicode: u8,
    pub reserved: [3]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageFunctionEntry {
    pub starting_address: U32,
    pub ending_address: U32,
    pub end_of_prologue: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageFunctionEntry64 {
    pub starting_address: U64,
    pub ending_address: U64,
    pub end_of_prologue_or_unwind_info_address: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageSeparateDebugHeader {
    pub signature: U16,
    pub flags: U16,
    pub machine: U16,
    pub characteristics: U16,
    pub time_date_stamp: U32,
    pub check_sum: U32,
    pub image_base: U32,
    pub size_of_image: U32,
    pub number_of_sections: U32,
    pub exported_names_size: U32,
    pub debug_directory_size: U32,
    pub section_alignment: U32,
    pub reserved: [2]U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct NonPagedDebugInfo {
    pub signature: U16,
    pub flags: U16,
    pub size: U32,
    pub machine: U16,
    pub characteristics: U16,
    pub time_date_stamp: U32,
    pub check_sum: U32,
    pub size_of_image: U32,
    pub image_base: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageArchitectureHeader {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageArchitectureEntry {
    /// RVA of instruction to fixup
    pub fixup_inst_rva: U32,
    /// fixup instruction (see alphaops.h)
    pub new_inst: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImportObjectHeader {
    /// Must be IMAGE_FILE_MACHINE_UNKNOWN
    pub sig1: U16,
    /// Must be IMPORT_OBJECT_HDR_SIG2.
    pub sig2: U16,
    pub version: U16,
    pub machine: U16,
    /// Time/date stamp
    pub time_date_stamp: U32,
    /// particularly useful for incremental links
    pub size_of_data: U32,
    /// if grf & IMPORT_OBJECT_ORDINAL
    pub ordinal_or_hint: U16,
    pub name_type: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ImageCor20Header {
    pub cb: U32,
    pub major_runtime_version: U16,
    pub minor_runtime_version: U16,
    pub meta_data: ImageDataDirectory,
    pub flags: U32,
    pub entry_point_token_or_rva: U32,
    pub resources: ImageDataDirectory,
    pub strong_name_signature: ImageDataDirectory,
    pub code_manager_table: ImageDataDirectory,
    pub vtable_fixups: ImageDataDirectory,
    pub export_address_table_jumps: ImageDataDirectory,
    pub managed_native_header: ImageDataDirectory,
}
