// Source: crates.io/goblin@0.10.7 (https://github.com/m4b/goblin, MIT) | Upstream LOC: 27498 -> CP LOC: 22853 (83.1%)

// ============================================================================
// Core: Error, Container, Options, Strtab, Hint, Unified Object
// ============================================================================
export {
    GoblinError,
    ErrorKind,
    ErrorDetail,
    errorName,
} from "./error.cp";

export {
    Endian,
    LE,
    BE,
    Container,
    CONTAINER,
    Ctx,
    checkedAdd,
    checkedMul,
    checkedAddU64,
    checkedSub,
    preadSlice,
    preadU8,
    preadI8,
    preadU16,
    preadI16,
    preadU32,
    preadI32,
    preadU64,
    preadI64,
    greadU8,
    greadI8,
    greadU16,
    greadI16,
    greadU32,
    greadI32,
    greadU64,
    greadI64,
    greadSlice,
    greadUleb128,
    greadSleb128,
    preadDelimitedStr,
    preadCStr,
    greadCStr,
    pwriteU16,
    pwriteU32,
    pwriteU64,
    bytesEqual,
    startsWith,
} from "./container.cp";

export {
    ParseMode,
    ParseOptions,
    orPermissiveValue,
} from "./options.cp";

export {
    StrtabEntry,
    StrtabIter,
    Strtab,
} from "./strtab.cp";

export {
    HintData,
    Hint,
    takeHintBytes,
    peekMachBytes,
    peekBytes,
    peekSlice,
    hintName,
} from "./hint.cp";

export {
    Object,
} from "./object.cp";

// ============================================================================
// Unix Archive (`ar`)
// ============================================================================
export {
    SIZEOF_MAGIC as ARCHIVE_SIZEOF_MAGIC,
    MAGIC as ARCHIVE_MAGIC,
    SIZEOF_HEADER as ARCHIVE_SIZEOF_HEADER,
    MemberHeader,
    ArchiveHeader,
    Member,
    IndexType,
    ArchiveIndex,
    NameIndex,
    NamedMemberEntry,
    SymbolMemberEntry,
    MemberSummary,
    Archive,
} from "./archive/mod.cp";

export {
    ArchiveMemberInput,
    formatMemberHeader,
    ArchiveBuilder,
} from "./archive/writer.cp";

// ============================================================================
// ELF32 / ELF64
// ============================================================================
export {
    EM_NONE,
    EM_386,
    EM_ARM,
    EM_X86_64,
    EM_AARCH64,
    EM_RISCV,
    EM_MIPS,
    EM_PPC,
    EM_PPC64,
    EM_LOONGARCH,
    EM_BPF,
    machineToStr as elfMachineToStr,
} from "./elf/constants_header.cp";

export {
    rToStr as elfRelocToStr,
} from "./elf/constants_reloc_b.cp";

export {
    SIZEOF_IDENT,
    SIZEOF_EHDR32,
    SIZEOF_EHDR64,
    ELFMAG,
    SELFMAG,
    EI_CLASS,
    ELFCLASSNONE,
    ELFCLASS32,
    ELFCLASS64,
    EI_DATA,
    ELFDATANONE,
    ELFDATA2LSB,
    ELFDATA2MSB,
    EI_VERSION,
    EV_NONE,
    EV_CURRENT,
    EI_OSABI,
    ELFOSABI_NONE,
    ELFOSABI_SYSV,
    ELFOSABI_LINUX,
    ELFOSABI_FREEBSD,
    ET_NONE,
    ET_REL,
    ET_EXEC,
    ET_DYN,
    ET_CORE,
    etToStr,
    classToStr,
    dataToStr,
    osabiToStr,
    Header32 as ElfHeader32,
    Header64 as ElfHeader64,
    Header as ElfHeader,
} from "./elf/header.cp";

export {
    SIZEOF_PHDR32,
    SIZEOF_PHDR64,
    PT_NULL,
    PT_LOAD,
    PT_DYNAMIC,
    PT_INTERP,
    PT_NOTE,
    PT_SHLIB,
    PT_PHDR,
    PT_TLS,
    PT_GNU_EH_FRAME,
    PT_GNU_STACK,
    PT_GNU_RELRO,
    PT_GNU_PROPERTY,
    PF_X,
    PF_W,
    PF_R,
    ptToStr,
    ByteRange,
    AddrRange,
    ProgramHeader32,
    ProgramHeader64,
    ProgramHeader,
} from "./elf/program_header.cp";

export {
    phdrFlagsStr,
    findSegmentForVaddr,
    findSegmentForOffset,
    fileOffsetToVaddr,
    sectionInSegment,
    totalLoadVmSize,
    countPhdrsByType,
} from "./elf/program_header_ext.cp";

export {
    SIZEOF_SHDR32,
    SIZEOF_SHDR64,
    SHN_UNDEF,
    SHN_ABS,
    SHN_COMMON,
    SHN_XINDEX,
    SHT_NULL,
    SHT_PROGBITS,
    SHT_SYMTAB,
    SHT_STRTAB,
    SHT_RELA,
    SHT_HASH,
    SHT_DYNAMIC,
    SHT_NOTE,
    SHT_NOBITS,
    SHT_REL,
    SHT_DYNSYM,
    SHT_INIT_ARRAY,
    SHT_FINI_ARRAY,
    SHT_GROUP,
    SHT_SYMTAB_SHNDX,
    SHT_RELR,
    SHT_GNU_HASH,
    SHT_GNU_VERDEF,
    SHT_GNU_VERNEED,
    SHT_GNU_VERSYM,
    SHF_WRITE,
    SHF_ALLOC,
    SHF_EXECINSTR,
    SHF_MERGE,
    SHF_STRINGS,
    SHF_GROUP,
    SHF_TLS,
    SHF_COMPRESSED,
    shtToStr,
    SectionHeader32,
    SectionHeader64,
    SectionHeader,
} from "./elf/section_header.cp";

export {
    shdrFlagsStr,
    findSectionByVaddr,
    findSectionByType,
    countSectionsByType,
    totalAllocSectionSize,
} from "./elf/section_header_ext.cp";

export {
    SIZEOF_SYM32,
    SIZEOF_SYM64,
    STB_LOCAL,
    STB_GLOBAL,
    STB_WEAK,
    STT_NOTYPE,
    STT_OBJECT,
    STT_FUNC,
    STT_SECTION,
    STT_FILE,
    STT_TLS,
    STV_DEFAULT,
    STV_HIDDEN,
    STV_PROTECTED,
    stBind,
    stType,
    stInfo,
    stVisibility,
    bindToStr,
    typeToStr,
    visibilityToStr,
    Sym32,
    Sym64,
    Sym,
    Symtab,
} from "./elf/sym.cp";

export {
    NamedElfSym,
    findElfSymbolByName,
    findElfSymbolByAddr,
    countElfFunctions,
    countElfExports,
    countElfImports,
    collectElfExportNames,
    collectElfImportNames,
} from "./elf/sym_helpers.cp";

export {
    SIZEOF_DYN32,
    SIZEOF_DYN64,
    DT_NULL,
    DT_NEEDED,
    DT_PLTRELSZ,
    DT_PLTGOT,
    DT_HASH,
    DT_STRTAB,
    DT_SYMTAB,
    DT_RELA,
    DT_RELASZ,
    DT_STRSZ,
    DT_SONAME,
    DT_RPATH,
    DT_REL,
    DT_JMPREL,
    DT_RUNPATH,
    DT_FLAGS,
    DT_FLAGS_1,
    DT_GNU_HASH,
    DF_1_PIE,
    tagToStr,
    Dyn32,
    Dyn64,
    Dyn,
    vmToOffset,
    DynamicInfo,
    Dynamic,
} from "./elf/dyn.cp";

export {
    SIZEOF_REL32,
    SIZEOF_RELA32,
    SIZEOF_REL64,
    SIZEOF_RELA64,
    rSym32,
    rType32,
    rInfo32,
    rSym64,
    rType64,
    rInfo64,
    Rel32,
    Rela32,
    Rel64,
    Rela64,
    Reloc,
    RelocSection,
    parseRelr,
} from "./elf/reloc.cp";

export {
    isRelativeReloc,
    isIrelativeReloc,
    isJumpSlotReloc,
    isGlobDatReloc,
    isCopyReloc,
    formatRelocSummary,
} from "./elf/reloc_helpers.cp";

export {
    SIZEOF_NHDR,
    NT_PRSTATUS,
    NT_PRPSINFO,
    NT_AUXV,
    NT_FILE,
    NT_GNU_ABI_TAG,
    NT_GNU_BUILD_ID,
    NT_GNU_PROPERTY_TYPE_0,
    noteTypeToStr,
    Nhdr32,
    Nhdr64,
    Note,
    NoteIterator,
} from "./elf/note.cp";

export {
    GnuAbiTag,
    GnuProperty,
    parseGnuProperties,
    AuxvEntry,
    parseAuxv,
    MappedFileEntry,
    parseNtFile,
} from "./elf/note_ext.cp";

export {
    gnuHash,
    GnuHashTable,
} from "./elf/gnu_hash.cp";

export {
    elfHash,
    SysvHashTable,
    SectionGroup,
    SymtabShndxSection,
} from "./elf/sysv_hash.cp";

export {
    Versym,
    VersymSection,
    Verdaux,
    Verdef,
    VerdefSection,
    Vernaux,
    Verneed,
    VerneedSection,
} from "./elf/symver.cp";

export {
    ELFCOMPRESS_ZLIB,
    ELFCOMPRESS_ZSTD,
    CompressionHeader32,
    CompressionHeader64,
    CompressionHeader,
} from "./elf/compression_header.cp";

export {
    ElfBuildAttribute,
    ElfBuildAttributes,
    riscvFloatAbiStr,
    armEabiVersion,
} from "./elf/arch_flags.cp";

export {
    UserRegsX86_64,
    UserRegsAArch64,
    PrStatusX86_64,
    PrPsInfo64,
} from "./elf/core_regs.cp";

export {
    GnuDebugLink,
    GnuDebugAltLink,
    EhFrameHdr,
    readEhPointer,
} from "./elf/dwarf_sections.cp";

export {
    pwriteProgramHeader,
    pwriteSectionHeader,
    pwriteSym,
    pwriteDyn,
    pwriteReloc,
} from "./elf/writer.cp";

export {
    ELF32_CTX_LE,
    ELF32_CTX_BE,
    ELF64_CTX_LE,
    ELF64_CTX_BE,
    formatElfHeaderSummary,
    formatPhdrSummary,
    formatShdrSummary,
    formatSymSummary,
    formatDynSummary,
    ElfSectionSpec,
    ElfBuilder,
} from "./elf/builder.cp";

export {
    ShdrRelocEntry,
    Elf,
} from "./elf/mod.cp";

// ============================================================================
// Mach-O 32/64 & Fat (Universal)
// ============================================================================
export {
    S_REGULAR,
    S_ZEROFILL,
    S_CSTRING_LITERALS,
    VM_PROT_NONE,
    VM_PROT_READ,
    VM_PROT_WRITE,
    VM_PROT_EXECUTE,
    PLATFORM_MACOS,
    PLATFORM_IOS,
    platformToStr,
    sectionTypeToStr,
} from "./mach/constants.cp";

export {
    CpuType,
    CpuSubType,
    CPU_TYPE_I386,
    CPU_TYPE_X86_64,
    CPU_TYPE_ARM,
    CPU_TYPE_ARM64,
    CPU_TYPE_ARM64_32,
    CPU_TYPE_POWERPC,
    CPU_TYPE_POWERPC64,
    CPU_SUBTYPE_X86_64_ALL,
    CPU_SUBTYPE_ARM64_ALL,
    CPU_SUBTYPE_ARM64_E,
    CPU_SUBTYPE_I386_ALL,
    CpuArchPair,
    getArchFromFlag,
    getArchNameFromTypes,
} from "./mach/cputype.cp";

export {
    SIZEOF_HEADER_32,
    SIZEOF_HEADER_64,
    MH_MAGIC,
    MH_CIGAM,
    MH_MAGIC_64,
    MH_CIGAM_64,
    MH_OBJECT,
    MH_EXECUTE,
    MH_DYLIB,
    MH_BUNDLE,
    MH_PIE,
    filetypeToStr,
    flagToStr,
    MachHeader32,
    MachHeader64,
    MachHeader,
} from "./mach/header.cp";

export {
    LC_SEGMENT,
    LC_SYMTAB,
    LC_DYSYMTAB,
    LC_LOAD_DYLIB,
    LC_ID_DYLIB,
    LC_SEGMENT_64,
    LC_UUID,
    LC_RPATH,
    LC_MAIN,
    LC_DYLD_INFO,
    LC_DYLD_INFO_ONLY,
    LC_BUILD_VERSION,
    LC_CODE_SIGNATURE,
    LC_FUNCTION_STARTS,
    LC_DATA_IN_CODE,
    LC_DYLD_EXPORTS_TRIE,
    LC_DYLD_CHAINED_FIXUPS,
    cmdToStr,
    SegmentCommand32,
    SegmentCommand64,
    Dylib,
    DylibCommand,
    SymtabCommand,
    DysymtabCommand,
    UuidCommand,
    RpathCommand,
    BuildVersionCommand,
    EntryPointCommand,
    DyldInfoCommand,
    LinkeditDataCommand,
    CommandVariant,
    LoadCommand,
} from "./mach/load_command.cp";

export {
    Section32,
    Section64,
    MachSection,
    MachSegment,
} from "./mach/segment.cp";

export {
    vmProtStr,
    machVmToFileOffset,
    machFileOffsetToVm,
    findMachSegmentByName,
    findMachSectionByName,
    findMachSymbolByName,
    countExternalMachSymbols,
    countUndefinedMachSymbols,
} from "./mach/segment_ext.cp";

export {
    Nlist32,
    Nlist64,
    Nlist,
    NamedNlist,
    MachSymbols,
} from "./mach/symbols.cp";

export {
    RelocationInfo,
    MachRelocationIterator,
    X86_64_RELOC_UNSIGNED,
    X86_64_RELOC_SIGNED,
    X86_64_RELOC_BRANCH,
    ARM64_RELOC_UNSIGNED,
    ARM64_RELOC_BRANCH26,
} from "./mach/relocation.cp";

export {
    machRelocToStr,
} from "./mach/reloc_constants.cp";

export {
    FAT_MAGIC,
    FAT_CIGAM,
    FAT_MAGIC_64,
    FAT_CIGAM_64,
    FatHeader,
    FatArch32,
    FatArch64,
    FatArch,
    MultiArch,
} from "./mach/fat.cp";

export {
    opcodeToStr,
} from "./mach/bind_opcodes.cp";

export {
    ExportKind,
    MachExport,
    parseExports,
} from "./mach/exports.cp";

export {
    MachImport,
    parseBindOpcodes,
} from "./mach/imports.cp";

export {
    DyldChainedFixupsHeader,
    DyldChainedImport,
    parseChainedImports,
    parseFunctionStarts,
    DataInCodeEntry,
    parseDataInCode,
    formatPackedVersion,
    parseUnixThreadEntry,
} from "./mach/chained_fixups.cp";

export {
    RebaseEntry,
    parseRebaseOpcodes,
    pwriteMachHeader,
    pwriteFatHeader,
} from "./mach/commands_ext.cp";

export {
    stabToStr,
    CodeSignatureSuperBlob,
    CodeDirectoryHeader,
    IndirectSymbolTable,
} from "./mach/constants_ext.cp";

export {
    DyldCacheHeader,
    DyldCacheMappingInfo,
    DyldCacheImageInfo,
    parseDyldCacheMappings,
    parseDyldCacheImages,
} from "./mach/dyld_cache.cp";

export {
    MachX86ThreadState32,
    MachX86ThreadState64,
    MachArmThreadState64,
    MachThreadState,
    parseMachThreadState,
} from "./mach/thread_state.cp";

export {
    MachSegmentSpec,
    MachOBuilder,
    FatSliceSpec,
    buildFatMachO,
} from "./mach/builder.cp";

export {
    MachO,
    Mach,
} from "./mach/mod.cp";

// ============================================================================
// PE32 / PE32+ / COFF / TE
// ============================================================================
export {
    IMAGE_FILE_EXECUTABLE_IMAGE,
    IMAGE_FILE_LARGE_ADDRESS_AWARE,
    IMAGE_FILE_32BIT_MACHINE,
    IMAGE_FILE_DLL,
    isDll,
    isExe,
    characteristicToStr,
} from "./pe/characteristic.cp";

export {
    IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA,
    IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE,
    IMAGE_DLLCHARACTERISTICS_NX_COMPAT,
    IMAGE_DLLCHARACTERISTICS_GUARD_CF,
    hasAslr,
    hasNxCompat,
    hasGuardCf,
    dllCharacteristicToStr,
} from "./pe/dll_characteristic.cp";

export {
    IMAGE_SUBSYSTEM_NATIVE,
    IMAGE_SUBSYSTEM_WINDOWS_GUI,
    IMAGE_SUBSYSTEM_WINDOWS_CUI,
    IMAGE_SUBSYSTEM_EFI_APPLICATION,
    subsystemToStr,
} from "./pe/subsystem.cp";

export {
    PeOptions,
} from "./pe/options.cp";

export {
    isInRange,
    alignDown,
    alignUp,
    findOffset,
    tryFindOffset,
    parseRvaCStr,
    getDataAtRva,
} from "./pe/utils.cp";

export {
    DOS_MAGIC,
    PE_MAGIC,
    TE_MAGIC,
    COFF_MACHINE_X86,
    COFF_MACHINE_X86_64,
    COFF_MACHINE_ARM64,
    COFF_MACHINE_ARM,
    COFF_MACHINE_RISCV64,
    machineToStr as peMachineToStr,
    DosHeader,
    CoffHeader,
    PeHeader,
} from "./pe/header.cp";

export {
    MAGIC_32 as PE_MAGIC_32,
    MAGIC_64 as PE_MAGIC_64,
    StandardFields,
    WindowsFields,
    OptionalHeader,
} from "./pe/optional_header.cp";

export {
    NUM_DATA_DIRECTORIES,
    DIR_EXPORT_TABLE,
    DIR_IMPORT_TABLE,
    DIR_RESOURCE_TABLE,
    DIR_EXCEPTION_TABLE,
    DIR_CERTIFICATE_TABLE,
    DIR_BASE_RELOCATION_TABLE,
    DIR_DEBUG_TABLE,
    DIR_TLS_TABLE,
    DIR_LOAD_CONFIG_TABLE,
    DIR_CLR_RUNTIME_HEADER,
    DataDirectory,
    DataDirectories,
} from "./pe/data_directories.cp";

export {
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_SCN_MEM_WRITE,
    SectionTable,
} from "./pe/section_table.cp";

export {
    ExportDirectoryTable,
    Reexport,
    PeExport,
    ExportData,
} from "./pe/export.cp";

export {
    ImportDirectoryEntry,
    HintNameTableEntry,
    ImportLookupTableEntry,
    PeImport,
    SyntheticImportDirectoryEntry,
    DelayLoadImportDirectoryEntry,
    ImportData,
} from "./pe/import.cp";

export {
    vaToRva,
    rvaToVa,
    rvaToSectionIndex,
    offsetToRva,
    findExportByName,
    findExportByOrdinal,
    findImportByName,
    countImportsByDll,
} from "./pe/export_import_ext.cp";

export {
    IMAGE_REL_BASED_ABSOLUTE,
    IMAGE_REL_BASED_HIGHLOW,
    IMAGE_REL_BASED_DIR64,
    baseRelocTypeToStr,
    CoffRelocation,
    BaseRelocationEntry,
    BaseRelocationBlock,
    BaseRelocations,
} from "./pe/relocation.cp";

export {
    coffRelocTypeToStr,
    CoffRelocationIterator,
} from "./pe/relocation_constants.cp";

export {
    IMAGE_DEBUG_TYPE_CODEVIEW,
    IMAGE_DEBUG_TYPE_REPRO,
    CODEVIEW_PDB70_MAGIC,
    CODEVIEW_PDB20_MAGIC,
    debugTypeToStr,
    ImageDebugDirectory,
    CodeviewPDB70DebugInfo,
    CodeviewPDB20DebugInfo,
    ReproInfo,
    DebugData,
} from "./pe/debug.cp";

export {
    FpoData,
    ImageDebugMisc,
    VcFeatureInfo,
    OmapEntry,
    PogoSection,
    PogoInfo,
    formatGuid,
} from "./pe/debug_ext.cp";

export {
    RuntimeFunction,
    UnwindOperation,
    UnwindCode,
    UnwindInfo,
    ExceptionData,
    x64RegisterName,
    unwindOpToStr,
} from "./pe/exception.cp";

export {
    ScopeRecord,
    ScopeTable,
    Arm64RuntimeFunction,
    Arm64PackedUnwindData,
    Arm64EpilogScope,
    Arm64UnwindCode,
    Arm64UnwindInfo,
} from "./pe/exception_arm64.cp";

export {
    X64FrameSummary,
    findRuntimeFunctionBinary,
    Arm32RuntimeFunction,
} from "./pe/exception_x64_ext.cp";

export {
    formatX64UnwindCode,
    formatArm64UnwindCode,
    pwriteRuntimeFunction,
    pwriteArm64RuntimeFunction,
} from "./pe/unwind_fmt.cp";

export {
    RT_ICON,
    RT_VERSION,
    RT_MANIFEST,
    resourceTypeToStr,
    ResourceDirectoryTable,
    ResourceDirectoryEntry,
    ResourceDataEntry,
    ResourceLeaf,
    ResourceData,
} from "./pe/resource.cp";

export {
    VS_FFI_SIGNATURE,
    VsFixedFileInfo,
    VsVersionInfo,
    decodeUtf16LeZ,
    decodeResourceDirString,
} from "./pe/resource_version.cp";

export {
    langIdToStr,
    GrpIconDirEntry,
    GrpIconDir,
    parseStringTableBundle,
    DialogTemplateHeader,
} from "./pe/resource_types.cp";

export {
    vosToStr,
    vftToStr,
    VersionStringEntry,
    VersionStringTable,
} from "./pe/version_strings.cp";

export {
    CoffSymbol,
    CoffSymbolTable,
    storageClassToStr,
} from "./pe/symbol.cp";

export {
    baseTypeToStr,
    derivedTypeToStr,
    comdatSelectToStr,
    AuxFunctionDefinition,
    AuxBfAndEfSymbol,
    AuxWeakExternal,
    AuxSectionDefinition,
    AuxClrToken,
} from "./pe/symbol_aux.cp";

export {
    ImageTlsDirectory,
    TlsData,
} from "./pe/tls.cp";

export {
    LoadConfigData,
    CodeIntegrity,
} from "./pe/load_config.cp";

export {
    DynamicRelocationTableHeader,
    DynamicRelocationEntry,
    ChpeMetadata,
    ImageEnclaveConfig,
} from "./pe/load_config_ext.cp";

export {
    AttributeCertificate,
    parseCertificates,
} from "./pe/certificate_table.cp";

export {
    Cor20Header,
    COMIMAGE_FLAGS_ILONLY,
    COMIMAGE_FLAGS_STRONGNAMESIGNED,
} from "./pe/clr.cp";

export {
    METADATA_SIGNATURE,
    metadataTableName,
    MetadataStreamHeader,
    MetadataRoot,
    MetadataTablesHeader,
    VTableFixup,
} from "./pe/clr_metadata.cp";

export {
    elementTypeToStr,
    greadCliCompressedUint,
    greadCliCompressedInt,
} from "./pe/clr_tables.cp";

export {
    RICH_MAGIC,
    DANS_MAGIC,
    productIdToStr,
    RichHeaderEntry,
    RichHeader,
} from "./pe/rich_header.cp";

export {
    ByteSpan,
    AuthenticodeRanges,
} from "./pe/authenticode.cp";

export {
    Asn1Tlv,
    isPkcs7SignedDataBlob,
    findManifestXml,
    peOverlayOffset,
    peOverlaySlice,
} from "./pe/manifest_authenticode_ext.cp";

export {
    AnonObjectHeaderBigObj,
    BigObjSymbol,
    ImportObjectHeader,
    computePeChecksum,
    pwriteDosHeader,
    pwriteCoffHeader,
    pwriteSectionTable,
} from "./pe/bigobj_import_lib.cp";

export {
    BoundImportDescriptor,
    BoundImportData,
    DelayImportSymbol,
    DelayImportData,
    pwriteOptionalHeader,
} from "./pe/delay_import.cp";

export {
    dataDirectoryName,
    sectionPermStr,
} from "./pe/constants_ext.cp";

export {
    PeSectionSpec,
    formatPeSummary,
    PeBuilder,
} from "./pe/builder.cp";

export {
    PE,
    Coff,
} from "./pe/mod.cp";

export {
    SIZEOF_TE_HEADER,
    TeHeader,
} from "./te/header.cp";

export {
    pwriteTeHeader,
    formatTeHeaderSummary,
    buildTeBinary,
} from "./te/builder.cp";

export {
    TE,
} from "./te/mod.cp";
