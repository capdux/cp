// Source: crates.io/astral-tokio-tar@0.7.1 (https://github.com/astral-sh/tokio-tar, MIT OR Apache-2.0) | Upstream LOC: 5229 -> CP LOC: 4232 (80.9%)
//
// Streaming POSIX UStar / GNU / PAX TAR archive reader, writer, and hardened unpacker ported to pure CP.

export {
    TarErr,
    TarErrorKind,
    TarError,
    describeTarErr,
} from "./error.cp";

export {
    EntryType,
} from "./entry_type.cp";

export {
    PaxExtension,
    PaxExtensions,
    paxExtensions,
    parsePaxDecimal,
    parsePaxTimestampSecs,
    appendPaxRecord,
    PaxOverrides,
} from "./pax.cp";

export {
    HEADER_SIZE,
    isZeroBlock,
    truncateNull,
    octalFrom,
    octalInto,
    numericExtendedInto,
    numericExtendedFrom,
    numFieldFrom,
    numFieldInto,
    copyInto,
    UstarPathSplit,
    splitUstarPath,
    computeUnsignedChecksum,
    computeSignedChecksum,
    verifyHeaderChecksum,
    roundUpToBlock,
    paddingForSize,
} from "./header_codec.cp";

export {
    HeaderMode,
    GnuSparseHeader,
    GnuExtSparseHeader,
    HeaderFormat,
    Header,
} from "./header.cp";

export {
    isAbsolutePath,
    hasParentTraversal,
    sanitizeArchivePath,
    validateLinkTarget,
    VirtualNodeKind,
    VirtualNode,
    VirtualFs,
} from "./fs.cp";

export {
    SparseExtent,
    SparseMap,
    parsePaxSparseMap,
    ParsedGnuSparse,
    parseGnuSparseFromArchive,
} from "./sparse.cp";

export {
    Unpacked,
    UnpackOptions,
    Entry,
} from "./entry.cp";

export {
    ArchiveBuilder,
    Archive,
    RawEntry,
    RawEntries,
    Entries,
} from "./archive.cp";

export {
    Builder,
} from "./builder.cp";

export {
    OldHeader,
    UstarHeader,
    GnuHeader,
    formatHeaderSummary,
} from "./header_views.cp";

export {
    SliceReader,
    ChunkedReader,
    EntryIoSegment,
    EntryIo,
} from "./stream_io.cp";

export {
    SCHILY_XATTR_PREFIX,
    LIBARCHIVE_XATTR_PREFIX,
    XattrEntry,
    XattrList,
    percentDecode,
} from "./xattr.cp";

export {
    DeferredDirMtime,
    DirMtimeQueue,
    UnpackTracker,
    joinDestPath,
    preflightUnpack,
} from "./disk_unpack.cp";

export {
    ArchiveSummary,
    inspectArchive,
    extractEntryBytes,
    concatenateArchives,
    filterArchiveByPrefix,
} from "./verify.cp";

export {
    DEFAULT_SPARSE_HOLE_MIN,
    detectSparseExtents,
    packSparseData,
    encodePaxSparseV1,
    DecodedPaxSparseV1,
    decodePaxSparseV1,
    sparseStorageRatio,
} from "./pax_sparse_v1.cp";

export {
    IndexedEntry,
    ArchiveIndex,
} from "./index_table.cp";

export {
    PermissionBits,
    stripPathComponents,
    matchGlob,
    isWindowsReservedName,
    hasWindowsReservedComponent,
} from "./path_rules.cp";

export {
    ArchiveDiffKind,
    ArchiveDiffEntry,
    ArchiveDiff,
    hashPayload,
    diffArchives,
    archivesContentEqual,
} from "./diff.cp";

export {
    mkdirAll,
    writeFileBytes,
    readFileBytes,
    appendDiskFile,
    unpackArchiveToDir,
} from "./disk_io.cp";

export {
    TarValidationReport,
    validateTarStream,
    countTrailingZeroBlocks,
    looksLikeTarArchive,
} from "./checksum_verify.cp";
