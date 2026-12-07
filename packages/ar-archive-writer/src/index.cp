// Source: crates.io/ar_archive_writer@0.5.5 (https://github.com/rust-lang/ar_archive_writer, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 2860 -> CP LOC: 2424 (84.8%)
// Pure CP 1:1 port of crates.io/ar_archive_writer: Unix GNU/GNU64, BSD/Darwin/Darwin64, COFF, AIX Big Archive writer
// and Windows COFF DLL import library (.lib) generator.

export {
    MAX_MEMBER_SIZE,
    AR_HEADER_SIZE,
    BIG_AR_FIX_LEN_HDR_SIZE,
    BIG_AR_MEM_HDR_SIZE,
    ArchiveKind,
    BigArMemHdrType,
    FixLenHdr,
    alignTo,
    offsetToAlignment,
    isPowerOf2_64,
    isPowerOf2_32,
    isDarwin,
    isAixBigArchive,
    isCoffArchive,
    isBsdLike,
    is64BitKind,
    useStringTable,
} from "./archive.cp";

export {
    IMAGE_FILE_MACHINE_I386,
    IMAGE_FILE_MACHINE_ARMNT,
    IMAGE_FILE_MACHINE_AMD64,
    IMAGE_FILE_MACHINE_ARM64,
    IMAGE_FILE_MACHINE_ARM64EC,
    IMAGE_FILE_MACHINE_ARM64X,
    MachineTypes,
    isArm64ec,
    isAnyArm64,
    is64BitMachine,
    ImportType,
    ImportNameType,
    ManglerError,
    getArm64ecMangledFunctionName,
    getArm64ecDemangledFunctionName,
} from "./coff.cp";

export {
    ObjectFileKind,
    SymbolVisitorFn,
    GetSymbolsFn,
    Is64BitObjectFileFn,
    IsEcObjectFileFn,
    IsAnyArm64CoffFn,
    GetXcoffMemberAlignmentFn,
    ObjectReader,
    detectObjectFileKind,
    is64BitSymbolicFile,
    isEcObject,
    isAnyArm64Coff,
    getMemberAlignment,
    getShortImportSymbols,
    getNativeObjectSymbols,
    DEFAULT_OBJECT_READER,
} from "./object_reader.cp";

export {
    IMPORT_DESCRIPTOR_PREFIX,
    NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME,
    NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME_PREFIX,
    NULL_THUNK_DATA_PREFIX,
    NULL_THUNK_DATA_SUFFIX,
    ArError,
    setSym64Threshold,
    resetSym64Threshold,
    NewArchiveMember,
    SymMapEntry,
    SymMap,
    printRestOfMemberHeader,
    printGnuSmallMemberHeader,
    printBsdMemberHeader,
    printBigArchiveMemberHeader,
    isImportDescriptor,
    writeArchiveToStream,
} from "./archive_writer.cp";

export {
    CoffImportError,
    COFFShortExport,
    applyNameType,
    getImgRelRelocation,
    writeStringTable,
    getNameType,
    replaceSymbol,
    OwnedImportMember,
    ObjectFactory,
    writeImportLibrary,
} from "./coff_import_file.cp";
