// Source: crates.io/gix-ref@0.70.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 6042 -> CP LOC: 6217 (102.9%)
//
// Git references in loose and packed formats, reference names, categories, namespaces,
// reflog parsing & iteration, symbolic following & tag peeling, and atomic transactions.
//
// 1:1 port of `crates.io/gix-ref@0.70.0`.

export {
    ByteBuf,
    RefList,
    appendSlice,
    SharedPermissionsKind,
    SharedPermissions,
    parentPath,
    dirCreateAll,
    removeDirTree,
    removeEmptyUpward,
    isRegularFile,
    isDirectory,
    fileMtimeNanos,
    readFileToBuf,
    deleteFileIfExists,
    DirEntryKind,
    DirEntryInfo,
    readDirEntries,
    LockFailKind,
    LockFail,
    RefLockMarker,
    RefLockFile,
} from "./buf.cp";

export {
    ReferenceNameErrorKind,
    NameError,
    ValidateNameResult,
    validateReferenceName,
    validateReferenceNamePartial,
    isWindowsDeviceComponent,
    CategoryKind,
    Category,
    isPseudoRef,
    PartialNameRefResult,
    PartialNameResult,
    PartialNameRef,
    PartialName,
} from "./name.cp";

export {
    CategoryAndShortName,
    FullNameRefResult,
    FullNameResult,
    FullNameRef,
    categoryToFullName,
    FullName,
} from "./fullname.cp";

export {
    NamespaceResult,
    Namespace,
    expand,
} from "./namespace.cp";

export {
    isHexDigit,
    hexHash,
    hexHashAny,
    newline,
    untilLineEndWithoutSeparator,
    LooseDecodeErrorKind,
    LooseDecodeError,
    ParsedLooseTargetKind,
    ParsedLooseTarget,
    parseLooseRefContents,
    validateSymbolicTarget,
} from "./parse.cp";

export {
    Kind,
    TargetRef,
    Target,
    TargetDecodeResult,
    decodeLooseTarget,
} from "./target.cp";

export {
    Reference,
    LooseReferenceResult,
    LooseReference,
} from "./raw.cp";

export {
    compareRefNameBytes,
    compareFullNameRefs,
    compareFullNames,
    comparePartialNameRefs,
    fullNameEqlRef,
    fullNameEqlBytes,
    fullNameRefEqlBytes,
    partialNameEqlRef,
    partialNameEqlBytes,
    partialNameRefEqlBytes,
    namespaceEqlBytes,
    referenceHasName,
    referenceHasFullName,
    looseReferenceHasName,
    looseReferenceHasFullName,
    refNamesEqlIgnoreAsciiCase,
} from "./compare.cp";

export {
    LogLineErrorKind,
    LogLineError,
    writeSignatureRefToBuf,
    OwnedSignature,
    LineRefResult,
    LineResult,
    LineRef,
    checkLogMessageNewlines,
    Line,
} from "./log.cp";

export {
    WriteReflog,
    ReflogErrorKind,
    ReflogError,
    ForwardLogIter,
    ReverseLogIter,
    FileReverseLogIter,
    FileReverseLogIterResult,
    shouldAutocreateReflog,
    openForwardLogIter,
    openReverseLogIter,
    createOrAppendReflog,
} from "./store_log.cp";

export {
    PACKED_HEADER_LINE,
    PackedPeeled,
    PackedHeader,
    PackedErrorKind,
    PackedError,
    decodePackedHeader,
    PackedReference,
    PackedReferenceResult,
    PackedRecordItem,
    decodePackedReference,
    nameAtRecordStart,
    recordStartAtOffset,
    recordAtOffset,
    transformFullNameForLookup,
    BinarySearchResult,
    PackedIter,
    PackedIterResult,
    PackedBufferResult,
    PackedBuffer,
    writePackedRefBytes,
    PackedEdit,
    peelTagChainInMemoryStore,
    PackedTransaction,
    PackedTransactionResult,
} from "./store_packed.cp";

export {
    MAX_REF_DEPTH,
    DEFAULT_PACKED_MMAP_THRESHOLD,
    InitOptions,
    StoreErrorKind,
    StoreError,
    FindResult,
    LooseFindResult,
    PeelResult,
    BaseAndRelativeName,
    LooseEntry,
    SortedLoosePaths,
    LooseThenPacked,
    FileStore,
    GeneralStore,
    StoreHandle,
} from "./store_file.cp";

export {
    RefLog,
    LogChange,
    PreviousValueKind,
    PreviousValue,
    ChangeKind,
    Change,
    RefEdit,
    PackedRefsMode,
    TransactionErrorKind,
    TransactionError,
    TransactionEdit,
    CommitResult,
    assureOneNameHasOneEdit,
    extendWithSplitsOfSymbolicRefs,
    FileTransaction,
} from "./transaction.cp";
