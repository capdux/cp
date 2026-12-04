// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O binary structures part 1 mirroring `object::macho`.

import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";

const FEATURE_OBJECT_MACHO: bool = true;

/// The dyld cache header.
/// Corresponds to struct dyld_cache_header from dyld_cache_format.h.
/// This header has grown over time. Only the fields up to and including dyld_base_address
/// are guaranteed to be present. For all other fields, check the header size before
/// accessing the field. The header size is stored in mapping_offset; the mappings start
/// right after the theader.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheHeader {
    /// e.g. "dyld_v0    i386"
    pub magic: [16]u8,
    /// file offset to first dyld_cache_mapping_info
    pub mapping_offset: U32,
    /// number of dyld_cache_mapping_info entries
    pub mapping_count: U32,
    /// UNUSED: moved to imagesOffset to prevent older dsc_extarctors from crashing
    pub images_offset_old: U32,
    /// UNUSED: moved to imagesCount to prevent older dsc_extarctors from crashing
    pub images_count_old: U32,
    /// base address of dyld when cache was built
    pub dyld_base_address: U64,
    /// file offset of code signature blob
    pub code_signature_offset: U64,
    /// size of code signature blob (zero means to end of file)
    pub code_signature_size: U64,
    /// unused.  Used to be file offset of kernel slid info
    pub slide_info_offset_unused: U64,
    /// unused.  Used to be size of kernel slid info
    pub slide_info_size_unused: U64,
    /// file offset of where local symbols are stored
    pub local_symbols_offset: U64,
    /// size of local symbols information
    pub local_symbols_size: U64,
    /// unique value for each shared cache file
    pub uuid: [16]u8,
    /// 0 for development, 1 for production, 2 for multi-cache
    pub cache_type: U64,
    /// file offset to table of uint64_t pool addresses
    pub branch_pools_offset: U32,
    /// number of uint64_t entries
    pub branch_pools_count: U32,
    /// (unslid) address of mach_header of dyld in cache
    pub dyld_in_cache_mh: U64,
    /// (unslid) address of entry point (_dyld_start) of dyld in cache
    pub dyld_in_cache_entry: U64,
    /// file offset to first dyld_cache_image_text_info
    pub images_text_offset: U64,
    /// number of dyld_cache_image_text_info entries
    pub images_text_count: U64,
    /// (unslid) address of dyld_cache_patch_info
    pub patch_info_addr: U64,
    /// Size of all of the patch information pointed to via the dyld_cache_patch_info
    pub patch_info_size: U64,
    /// unused
    pub other_image_group_addr_unused: U64,
    /// unused
    pub other_image_group_size_unused: U64,
    /// (unslid) address of list of program launch closures
    pub prog_closures_addr: U64,
    /// size of list of program launch closures
    pub prog_closures_size: U64,
    /// (unslid) address of trie of indexes into program launch closures
    pub prog_closures_trie_addr: U64,
    /// size of trie of indexes into program launch closures
    pub prog_closures_trie_size: U64,
    /// platform number (macOS=1, etc)
    pub platform: U32,
    pub flags: U32,
    /// base load address of cache if not slid
    pub shared_region_start: U64,
    /// overall size required to map the cache and all subCaches, if any
    pub shared_region_size: U64,
    /// runtime slide of cache can be between zero and this value
    pub max_slide: U64,
    /// (unslid) address of ImageArray for dylibs in this cache
    pub dylibs_image_array_addr: U64,
    /// size of ImageArray for dylibs in this cache
    pub dylibs_image_array_size: U64,
    /// (unslid) address of trie of indexes of all cached dylibs
    pub dylibs_trie_addr: U64,
    /// size of trie of cached dylib paths
    pub dylibs_trie_size: U64,
    /// (unslid) address of ImageArray for dylibs and bundles with dlopen closures
    pub other_image_array_addr: U64,
    /// size of ImageArray for dylibs and bundles with dlopen closures
    pub other_image_array_size: U64,
    /// (unslid) address of trie of indexes of all dylibs and bundles with dlopen closures
    pub other_trie_addr: U64,
    /// size of trie of dylibs and bundles with dlopen closures
    pub other_trie_size: U64,
    /// file offset to first dyld_cache_mapping_and_slide_info
    pub mapping_with_slide_offset: U32,
    /// number of dyld_cache_mapping_and_slide_info entries
    pub mapping_with_slide_count: U32,
    /// unused
    pub dylibs_pbl_state_array_addr_unused: U64,
    /// (unslid) address of PrebuiltLoaderSet of all cached dylibs
    pub dylibs_pbl_set_addr: U64,
    /// (unslid) address of pool of PrebuiltLoaderSet for each program
    pub programs_pbl_set_pool_addr: U64,
    /// size of pool of PrebuiltLoaderSet for each program
    pub programs_pbl_set_pool_size: U64,
    /// (unslid) address of trie mapping program path to PrebuiltLoaderSet
    pub program_trie_addr: U64,
    /// OS Version of dylibs in this cache for the main platform
    pub os_version: U32,
    /// e.g. iOSMac on macOS
    pub alt_platform: U32,
    /// e.g. 14.0 for iOSMac
    pub alt_os_version: U32,
    pub reserved1: [4]u8,
    /// VM offset from cache_header* to Swift optimizations header
    pub swift_opts_offset: U64,
    /// size of Swift optimizations header
    pub swift_opts_size: U64,
    /// file offset to first dyld_subcache_entry
    pub sub_cache_array_offset: U32,
    /// number of subCache entries
    pub sub_cache_array_count: U32,
    /// unique value for the shared cache file containing unmapped local symbols
    pub symbol_file_uuid: [16]u8,
    /// (unslid) address of the start of where Rosetta can add read-only/executable data
    pub rosetta_read_only_addr: U64,
    /// maximum size of the Rosetta read-only/executable region
    pub rosetta_read_only_size: U64,
    /// (unslid) address of the start of where Rosetta can add read-write data
    pub rosetta_read_write_addr: U64,
    /// maximum size of the Rosetta read-write region
    pub rosetta_read_write_size: U64,
    /// file offset to first dyld_cache_image_info
    pub images_offset: U32,
    /// number of dyld_cache_image_info entries
    pub images_count: U32,
    /// 0 for development, 1 for production, when cacheType is multi-cache(2)
    pub cache_sub_type: U32,
    /// VM offset from cache_header* to ObjC optimizations header
    pub objc_opts_offset: U64,
    /// size of ObjC optimizations header
    pub objc_opts_size: U64,
    /// VM offset from cache_header* to embedded cache atlas for process introspection
    pub cache_atlas_offset: U64,
    /// size of embedded cache atlas
    pub cache_atlas_size: U64,
    /// VM offset from cache_header* to the location of dyld_cache_dynamic_data_header
    pub dynamic_data_offset: U64,
    /// maximum size of space reserved from dynamic data
    pub dynamic_data_max_size: U64,
}

/// Corresponds to struct dyld_cache_mapping_info from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheMappingInfo {
    pub address: U64,
    pub size: U64,
    pub file_offset: U64,
    pub max_prot: U32,
    pub init_prot: U32,
}

/// Corresponds to struct dyld_cache_mapping_and_slide_info from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheMappingAndSlideInfo {
    pub address: U64,
    pub size: U64,
    pub file_offset: U64,
    pub slide_info_file_offset: U64,
    pub slide_info_file_size: U64,
    pub flags: U64,
    pub max_prot: U32,
    pub init_prot: U32,
}

/// Corresponds to struct dyld_cache_image_info from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheImageInfo {
    pub address: U64,
    pub mod_time: U64,
    pub inode: U64,
    pub path_file_offset: U32,
    pub pad: U32,
}

/// Corresponds to struct dyld_cache_slide_info2 from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheSlideInfo2 {
    pub page_starts_count: U32,
    pub page_extras_offset: U32,
    pub page_extras_count: U32,
}

/// Corresponds to struct dyld_cache_slide_info3 from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheSlideInfo3 {
    pub reserved1: [4]u8,
    pub auth_value_add: U64,
}

/// Corresponds to union dyld_cache_slide_pointer3 from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheSlidePointer3 {
    /// Underlying binary value.
    pub value: u64,
}

/// Corresponds to struct dyld_cache_slide_info5 from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheSlideInfo5 {
    pub reserved1: [4]u8,
    pub value_add: U64,
}

/// Corresponds to struct dyld_cache_slide_pointer5 from dyld_cache_format.h.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldCacheSlidePointer5 {
    /// Underlying binary value.
    pub value: u64,
}

/// Added in dyld-940, which shipped with macOS 12 / iOS 15.
/// Originally called `dyld_subcache_entry`, renamed to `dyld_subcache_entry_v1`
/// in dyld-1042.1.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldSubCacheEntryV1 {
    /// The UUID of this subcache.
    pub uuid: [16]u8,
    /// The offset of this subcache from the main cache base address.
    pub cache_vm_offset: U64,
}

/// Added in dyld-1042.1, which shipped with macOS 13 / iOS 16.
/// Called `dyld_subcache_entry` as of dyld-1042.1.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldSubCacheEntryV2 {
    /// The UUID of this subcache.
    pub uuid: [16]u8,
    /// The offset of this subcache from the main cache base address.
    pub cache_vm_offset: U64,
    /// The file name suffix of the subCache file, e.g. ".25.data" or ".03.development".
    pub file_suffix: [32]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FatHeader {
    /// FAT_MAGIC or FAT_MAGIC_64
    pub magic: U32,
    /// number of structs that follow
    pub nfat_arch: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FatArch32 {
    /// cpu specifier (int)
    pub cputype: U32,
    /// machine specifier (int)
    pub cpusubtype: U32,
    /// file offset to this object file
    pub offset: U32,
    /// size of this object file
    pub size: U32,
    /// alignment as a power of 2
    pub align_: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FatArch64 {
    /// cpu specifier (int)
    pub cputype: U32,
    /// machine specifier (int)
    pub cpusubtype: U32,
    /// file offset to this object file
    pub offset: U64,
    /// size of this object file
    pub size: U64,
    /// alignment as a power of 2
    pub align_: U32,
    /// reserved
    pub reserved: U32,
}

/// The 32-bit mach header.
///
/// Appears at the very beginning of the object file for 32-bit architectures.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachHeader32 {
    /// mach magic number identifier
    pub magic: U32,
    /// cpu specifier
    pub cputype: U32,
    /// machine specifier
    pub cpusubtype: U32,
    /// type of file
    pub filetype: U32,
    /// number of load commands
    pub ncmds: U32,
    /// the size of all the load commands
    pub sizeofcmds: U32,
    /// flags
    pub flags: U32,
}

/// The 64-bit mach header.
///
/// Appears at the very beginning of object files for 64-bit architectures.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachHeader64 {
    /// mach magic number identifier
    pub magic: U32,
    /// cpu specifier
    pub cputype: U32,
    /// machine specifier
    pub cpusubtype: U32,
    /// type of file
    pub filetype: U32,
    /// number of load commands
    pub ncmds: U32,
    /// the size of all the load commands
    pub sizeofcmds: U32,
    /// flags
    pub flags: U32,
    /// reserved
    pub reserved: U32,
}

/// Common fields at the start of every load command.
///
/// The load commands directly follow the mach_header.  The total size of all
/// of the commands is given by the sizeofcmds field in the mach_header.  All
/// load commands must have as their first two fields `cmd` and `cmdsize`.  The `cmd`
/// field is filled in with a constant for that command type.  Each command type
/// has a structure specifically for it.  The `cmdsize` field is the size in bytes
/// of the particular load command structure plus anything that follows it that
/// is a part of the load command (i.e. section structures, strings, etc.).  To
/// advance to the next load command the `cmdsize` can be added to the offset or
/// pointer of the current load command.  The `cmdsize` for 32-bit architectures
/// MUST be a multiple of 4 bytes and for 64-bit architectures MUST be a multiple
/// of 8 bytes (these are forever the maximum alignment of any load commands).
/// The padded bytes must be zero.  All tables in the object file must also
/// follow these rules so the file can be memory mapped.  Otherwise the pointers
/// to these tables will not work well or at all on some machines.  With all
/// padding zeroed like objects will compare byte for byte.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOLoadCommand {
    /// Type of load command.
    ///
    /// One of the `LC_*` constants.
    pub cmd: U32,
    /// Total size of command in bytes.
    pub cmdsize: U32,
}

/// A variable length string in a load command.
///
/// The strings are stored just after the load command structure and
/// the offset is from the start of the load command structure.  The size
/// of the string is reflected in the `cmdsize` field of the load command.
/// Once again any padded bytes to bring the `cmdsize` field to a multiple
/// of 4 bytes must be zero.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOLcStr {
    /// offset to the string
    pub offset: U32,
}

/// 32-bit segment load command.
///
/// The segment load command indicates that a part of this file is to be
/// mapped into the task's address space.  The size of this segment in memory,
/// vmsize, maybe equal to or larger than the amount to map from this file,
/// filesize.  The file is mapped starting at fileoff to the beginning of
/// the segment in memory, vmaddr.  The rest of the memory of the segment,
/// if any, is allocated zero fill on demand.  The segment's maximum virtual
/// memory protection and initial virtual memory protection are specified
/// by the maxprot and initprot fields.  If the segment has sections then the
/// `Section32` structures directly follow the segment command and their size is
/// reflected in `cmdsize`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSegmentCommand32 {
    /// LC_SEGMENT
    pub cmd: U32,
    /// includes sizeof section structs
    pub cmdsize: U32,
    /// segment name
    pub segname: [16]u8,
    /// memory address of this segment
    pub vmaddr: U32,
    /// memory size of this segment
    pub vmsize: U32,
    /// file offset of this segment
    pub fileoff: U32,
    /// amount to map from the file
    pub filesize: U32,
    /// maximum VM protection
    pub maxprot: U32,
    /// initial VM protection
    pub initprot: U32,
    /// number of sections in segment
    pub nsects: U32,
    /// flags
    pub flags: U32,
}

/// 64-bit segment load command.
///
/// The 64-bit segment load command indicates that a part of this file is to be
/// mapped into a 64-bit task's address space.  If the 64-bit segment has
/// sections then `Section64` structures directly follow the 64-bit segment
/// command and their size is reflected in `cmdsize`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSegmentCommand64 {
    /// LC_SEGMENT_64
    pub cmd: U32,
    /// includes sizeof section_64 structs
    pub cmdsize: U32,
    /// segment name
    pub segname: [16]u8,
    /// memory address of this segment
    pub vmaddr: U64,
    /// memory size of this segment
    pub vmsize: U64,
    /// file offset of this segment
    pub fileoff: U64,
    /// amount to map from the file
    pub filesize: U64,
    /// maximum VM protection
    pub maxprot: U32,
    /// initial VM protection
    pub initprot: U32,
    /// number of sections in segment
    pub nsects: U32,
    /// flags
    pub flags: U32,
}

/// 32-bit section.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSection32 {
    /// name of this section
    pub sectname: [16]u8,
    /// segment this section goes in
    pub segname: [16]u8,
    /// memory address of this section
    pub addr: U32,
    /// size in bytes of this section
    pub size: U32,
    /// file offset of this section
    pub offset: U32,
    /// section alignment (power of 2)
    pub align_: U32,
    /// file offset of relocation entries
    pub reloff: U32,
    /// number of relocation entries
    pub nreloc: U32,
    /// flags (section type and attributes)
    pub flags: U32,
    /// reserved (for offset or index)
    pub reserved1: U32,
    /// reserved (for count or sizeof)
    pub reserved2: U32,
}

/// 64-bit section.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSection64 {
    /// name of this section
    pub sectname: [16]u8,
    /// segment this section goes in
    pub segname: [16]u8,
    /// memory address of this section
    pub addr: U64,
    /// size in bytes of this section
    pub size: U64,
    /// file offset of this section
    pub offset: U32,
    /// section alignment (power of 2)
    pub align_: U32,
    /// file offset of relocation entries
    pub reloff: U32,
    /// number of relocation entries
    pub nreloc: U32,
    /// flags (section type and attributes)
    pub flags: U32,
    /// reserved (for offset or index)
    pub reserved1: U32,
    /// reserved (for count or sizeof)
    pub reserved2: U32,
    /// reserved
    pub reserved3: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOFvmlib {
    /// library's target pathname
    pub name: MachOLcStr,
    /// library's minor version number
    pub minor_version: U32,
    /// library's header address
    pub header_addr: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOFvmlibCommand {
    /// LC_IDFVMLIB or LC_LOADFVMLIB
    pub cmd: U32,
    /// includes pathname string
    pub cmdsize: U32,
    /// the library identification
    pub fvmlib: MachOFvmlib,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylib {
    /// library's path name
    pub name: MachOLcStr,
    /// library's build time stamp
    pub timestamp: U32,
    /// library's current version number
    pub current_version: U32,
    /// library's compatibility vers number
    pub compatibility_version: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylibCommand {
    /// LC_ID_DYLIB, LC_LOAD_{,WEAK_}DYLIB, LC_REEXPORT_DYLIB
    pub cmd: U32,
    /// includes pathname string
    pub cmdsize: U32,
    /// the library identification
    pub dylib: MachODylib,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSubFrameworkCommand {
    /// LC_SUB_FRAMEWORK
    pub cmd: U32,
    /// includes umbrella string
    pub cmdsize: U32,
    /// the umbrella framework name
    pub umbrella: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSubClientCommand {
    /// LC_SUB_CLIENT
    pub cmd: U32,
    /// includes client string
    pub cmdsize: U32,
    /// the client name
    pub client: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSubUmbrellaCommand {
    /// LC_SUB_UMBRELLA
    pub cmd: U32,
    /// includes sub_umbrella string
    pub cmdsize: U32,
    /// the sub_umbrella framework name
    pub sub_umbrella: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSubLibraryCommand {
    /// LC_SUB_LIBRARY
    pub cmd: U32,
    /// includes sub_library string
    pub cmdsize: U32,
    /// the sub_library name
    pub sub_library: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOPreboundDylibCommand {
    /// LC_PREBOUND_DYLIB
    pub cmd: U32,
    /// includes strings
    pub cmdsize: U32,
    /// library's path name
    pub name: MachOLcStr,
    /// number of modules in library
    pub nmodules: U32,
    /// bit vector of linked modules
    pub linked_modules: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylinkerCommand {
    /// LC_ID_DYLINKER, LC_LOAD_DYLINKER or LC_DYLD_ENVIRONMENT
    pub cmd: U32,
    /// includes pathname string
    pub cmdsize: U32,
    /// dynamic linker's path name
    pub name: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOThreadCommand {
    /// LC_THREAD or  LC_UNIXTHREAD
    pub cmd: U32,
    /// total size of this command
    pub cmdsize: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachORoutinesCommand32 {
    /// total size of this command
    pub cmdsize: U32,
    /// address of initialization routine
    pub init_address: U32,
    /// index into the module table that the init routine is defined in
    pub init_module: U32,
    pub reserved1: U32,
    pub reserved2: U32,
    pub reserved3: U32,
    pub reserved4: U32,
    pub reserved5: U32,
    pub reserved6: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachORoutinesCommand64 {
    /// total size of this command
    pub cmdsize: U32,
    /// address of initialization routine
    pub init_address: U64,
    /// index into the module table that the init routine is defined in
    pub init_module: U64,
    pub reserved1: U64,
    pub reserved2: U64,
    pub reserved3: U64,
    pub reserved4: U64,
    pub reserved5: U64,
    pub reserved6: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSymtabCommand {
    /// LC_SYMTAB
    pub cmd: U32,
    /// sizeof(struct SymtabCommand)
    pub cmdsize: U32,
    /// symbol table offset
    pub symoff: U32,
    /// number of symbol table entries
    pub nsyms: U32,
    /// string table offset
    pub stroff: U32,
    /// string table size in bytes
    pub strsize: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODysymtabCommand {
    /// LC_DYSYMTAB
    pub cmd: U32,
    /// sizeof(struct DysymtabCommand)
    pub cmdsize: U32,
    /// number of local symbols
    pub nlocalsym: U32,
    /// index to externally defined symbols
    pub iextdefsym: U32,
    /// number of externally defined symbols
    pub nextdefsym: U32,
    /// index to undefined symbols
    pub iundefsym: U32,
    /// number of undefined symbols
    pub nundefsym: U32,
    /// number of entries in table of contents
    pub ntoc: U32,
    /// number of module table entries
    pub nmodtab: U32,
    /// number of referenced symbol table entries
    pub nextrefsyms: U32,
    /// number of indirect symbol table entries
    pub nindirectsyms: U32,
    /// number of external relocation entries
    pub nextrel: U32,
    /// number of local relocation entries
    pub nlocrel: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylibTableOfContents {
    /// the defined external symbol (index into the symbol table)
    pub symbol_index: U32,
    /// index into the module table this symbol is defined in
    pub module_index: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylibModule32 {
    /// the module name (index into string table)
    pub module_name: U32,
    /// index into externally defined symbols
    pub iextdefsym: U32,
    /// number of externally defined symbols
    pub nextdefsym: U32,
    /// index into reference symbol table
    pub irefsym: U32,
    /// number of reference symbol table entries
    pub nrefsym: U32,
    /// index into symbols for local symbols
    pub ilocalsym: U32,
    /// number of local symbols
    pub nlocalsym: U32,
    /// index into external relocation entries
    pub iextrel: U32,
    /// number of external relocation entries
    pub nextrel: U32,
    /// low 16 bits are the index into the init section, high 16 bits are the index into the term section
    pub iinit_iterm: U32,
    /// low 16 bits are the number of init section entries, high 16 bits are the number of term section entries
    pub ninit_nterm: U32,
    /// for this module address of the start of the (__OBJC,__module_info) section
    pub objc_module_info_addr: U32,
    /// for this module size of the (__OBJC,__module_info) section
    pub objc_module_info_size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylibModule64 {
    /// the module name (index into string table)
    pub module_name: U32,
    /// index into externally defined symbols
    pub iextdefsym: U32,
    /// number of externally defined symbols
    pub nextdefsym: U32,
    /// index into reference symbol table
    pub irefsym: U32,
    /// number of reference symbol table entries
    pub nrefsym: U32,
    /// index into symbols for local symbols
    pub ilocalsym: U32,
    /// number of local symbols
    pub nlocalsym: U32,
    /// index into external relocation entries
    pub iextrel: U32,
    /// number of external relocation entries
    pub nextrel: U32,
    /// low 16 bits are the index into the init section, high 16 bits are the index into the term section
    pub iinit_iterm: U32,
    /// low 16 bits are the number of init section entries, high 16 bits are the number of term section entries
    pub ninit_nterm: U32,
    /// for this module size of the (__OBJC,__module_info) section
    pub objc_module_info_size: U32,
    /// for this module address of the start of the (__OBJC,__module_info) section
    pub objc_module_info_addr: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODylibReference {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOTwolevelHintsCommand {
    /// LC_TWOLEVEL_HINTS
    pub cmd: U32,
    /// sizeof(struct TwolevelHintsCommand)
    pub cmdsize: U32,
    /// offset to the hint table
    pub offset: U32,
    /// number of hints in the hint table
    pub nhints: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOTwolevelHint {
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOPrebindCksumCommand {
    /// LC_PREBIND_CKSUM
    pub cmd: U32,
    /// sizeof(struct PrebindCksumCommand)
    pub cmdsize: U32,
    /// the check sum or zero
    pub cksum: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOUuidCommand {
    /// LC_UUID
    pub cmd: U32,
    /// sizeof(struct UuidCommand)
    pub cmdsize: U32,
    /// the 128-bit uuid
    pub uuid: [16]u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachORpathCommand {
    /// LC_RPATH
    pub cmd: U32,
    /// includes string
    pub cmdsize: U32,
    /// path to add to run path
    pub path: MachOLcStr,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOLinkeditDataCommand {
    /// `LC_CODE_SIGNATURE`, `LC_SEGMENT_SPLIT_INFO`, `LC_FUNCTION_STARTS`,
    /// `LC_DATA_IN_CODE`, `LC_DYLIB_CODE_SIGN_DRS`, `LC_LINKER_OPTIMIZATION_HINT`,
    /// `LC_DYLD_EXPORTS_TRIE`, or `LC_DYLD_CHAINED_FIXUPS`.
    pub cmd: U32,
    /// sizeof(struct LinkeditDataCommand)
    pub cmdsize: U32,
    /// file offset of data in __LINKEDIT segment
    pub dataoff: U32,
    /// file size of data in __LINKEDIT segment
    pub datasize: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOFilesetEntryCommand {
    pub cmd: U32,
    /// includes id string
    pub cmdsize: U32,
    /// memory address of the dylib
    pub vmaddr: U64,
    /// file offset of the dylib
    pub fileoff: U64,
    /// contained entry id
    pub entry_id: MachOLcStr,
    /// entry_id is 32-bits long, so this is the reserved padding
    pub reserved: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOEncryptionInfoCommand32 {
    /// LC_ENCRYPTION_INFO
    pub cmd: U32,
    /// sizeof(struct EncryptionInfoCommand32)
    pub cmdsize: U32,
    /// file offset of encrypted range
    pub cryptoff: U32,
    /// file size of encrypted range
    pub cryptsize: U32,
    /// which enryption system, 0 means not-encrypted yet
    pub cryptid: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOEncryptionInfoCommand64 {
    /// LC_ENCRYPTION_INFO_64
    pub cmd: U32,
    /// sizeof(struct EncryptionInfoCommand64)
    pub cmdsize: U32,
    /// file offset of encrypted range
    pub cryptoff: U32,
    /// file size of encrypted range
    pub cryptsize: U32,
    /// which enryption system, 0 means not-encrypted yet
    pub cryptid: U32,
    /// padding to make this struct's size a multiple of 8 bytes
    pub pad: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOVersionMinCommand {
    /// LC_VERSION_MIN_MACOSX or LC_VERSION_MIN_IPHONEOS or LC_VERSION_MIN_WATCHOS or LC_VERSION_MIN_TVOS
    pub cmd: U32,
    /// sizeof(struct VersionMinCommand)
    pub cmdsize: U32,
    /// X.Y.Z is encoded in nibbles xxxx.yy.zz
    pub version: U32,
    /// X.Y.Z is encoded in nibbles xxxx.yy.zz
    pub sdk: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOBuildVersionCommand {
    /// LC_BUILD_VERSION
    pub cmd: U32,
    /// sizeof(struct BuildVersionCommand) plus ntools * sizeof(struct BuildToolVersion)
    pub cmdsize: U32,
    /// platform
    pub platform: U32,
    /// X.Y.Z is encoded in nibbles xxxx.yy.zz
    pub minos: U32,
    /// X.Y.Z is encoded in nibbles xxxx.yy.zz
    pub sdk: U32,
    /// number of tool entries following this
    pub ntools: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOBuildToolVersion {
    /// enum for the tool
    pub tool: U32,
    /// version number of the tool
    pub version: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DyldInfoCommand {
    /// LC_DYLD_INFO or LC_DYLD_INFO_ONLY
    pub cmd: U32,
    /// sizeof(struct DyldInfoCommand)
    pub cmdsize: U32,
    /// size of rebase info
    pub rebase_size: U32,
    /// size of binding info
    pub bind_size: U32,
    /// size of weak binding info
    pub weak_bind_size: U32,
    /// size of lazy binding infs
    pub lazy_bind_size: U32,
    /// size of lazy binding infs
    pub export_size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOLinkerOptionCommand {
    /// LC_LINKER_OPTION only used in MH_OBJECT filetypes
    pub cmd: U32,
    pub cmdsize: U32,
    /// number of strings
    pub count: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSymsegCommand {
    /// LC_SYMSEG
    pub cmd: U32,
    /// sizeof(struct SymsegCommand)
    pub cmdsize: U32,
    /// symbol segment offset
    pub offset: U32,
    /// symbol segment size in bytes
    pub size: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOIdentCommand {
    /// LC_IDENT
    pub cmd: U32,
    /// strings that follow this command
    pub cmdsize: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOFvmfileCommand {
    /// LC_FVMFILE
    pub cmd: U32,
    /// includes pathname string
    pub cmdsize: U32,
    /// files pathname
    pub name: MachOLcStr,
    /// files virtual address
    pub header_addr: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOEntryPointCommand {
    /// LC_MAIN only used in MH_EXECUTE filetypes
    pub cmd: U32,
    /// 24
    pub cmdsize: U32,
    /// file (__TEXT) offset of main()
    pub entryoff: U64,
    /// if not zero, initial stack size
    pub stacksize: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOSourceVersionCommand {
    /// LC_SOURCE_VERSION
    pub cmd: U32,
    /// 16
    pub cmdsize: U32,
    /// A.B.C.D.E packed as a24.b10.c10.d10.e10
    pub version: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachODataInCodeEntry {
    /// from mach_header to start of data range
    pub offset: U32,
    /// number of bytes in data range
    pub length: U16,
    /// a DICE_KIND_* value
    pub kind: U16,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachONoteCommand {
    /// LC_NOTE
    pub cmd: U32,
    /// sizeof(struct NoteCommand)
    pub cmdsize: U32,
    /// owner name for this LC_NOTE
    pub data_owner: [16]u8,
    /// file offset of this data
    pub offset: U64,
    /// length of data region
    pub size: U64,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachONlist32 {
    /// index into the string table
    pub n_strx: U32,
    /// type flag, see below
    pub n_type: u8,
    /// section number or NO_SECT
    pub n_sect: u8,
    /// see <mach-o/stab.h>
    pub n_desc: U16,
    /// value of this symbol (or stab offset)
    pub n_value: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachONlist64 {
    /// index into the string table
    pub n_strx: U32,
    /// type flag, see below
    pub n_type: u8,
    /// section number or NO_SECT
    pub n_sect: u8,
    /// see <mach-o/stab.h>
    pub n_desc: U16,
    /// value of this symbol (or stab offset)
    pub n_value: U64Bytes,
}

/// A relocation entry.
///
/// Mach-O relocations have plain and scattered variants, with the
/// meaning of the fields depending on the variant.
///
/// This type provides functions for determining whether the relocation
/// is scattered, and for accessing the fields of each variant.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachORelocation {
    pub r_word0: U32,
    pub r_word1: U32,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachORelocationInfo {
    /// offset in the section to what is being relocated
    pub r_address: u32,
    /// symbol index if r_extern == 1 or section ordinal if r_extern == 0
    pub r_symbolnum: u32,
    /// was relocated pc relative already
    pub r_pcrel: bool,
    /// 0=byte, 1=word, 2=long, 3=quad
    pub r_length: u8,
    /// does not include value of sym referenced
    pub r_extern: bool,
    /// if not 0, machine specific relocation type
    pub r_type: u8,
}

@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOScatteredRelocationInfo {
    /// offset in the section to what is being relocated
    pub r_address: u32,
    /// if not 0, machine specific relocation type
    pub r_type: u8,
    /// 0=byte, 1=word, 2=long, 3=quad
    pub r_length: u8,
    /// was relocated pc relative already
    pub r_pcrel: bool,
    /// the value the item to be relocated is referring to (without any offset added)
    pub r_value: u32,
}
