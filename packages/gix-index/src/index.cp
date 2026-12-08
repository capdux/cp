// Source: crates.io/gix-index@0.59.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 4925 -> CP LOC: 5896 (119.7%)
//
// Git index (DIRC V2/V3/V4) binary decoder, encoder, in-memory `State`, on-disk `File`,
// POSIX stat `Metadata`, and TREE/LINK/REUC/UNTR/FSMN/EOIE/IEOT/sdir extensions.

export {
    DIRC_SIGNATURE, HEADER_SIZE, Version, IndexErrorKind, IndexError, FileTime, ByteRange,
    DecodedVarInt, decodeVarInt, encodeVarInt,
    ReadU16Result, ReadU32Result, ReadU64Result, readBeU16, readBeU32, readBeU64, fromBeU32,
    appendBeU16, appendBeU32, appendBeU64, ByteSplit, splitAtByteExclusive,
    parseSignedI32, parseUnsignedUsize, parseOctalU32, appendDecimalUsize, appendDecimalI32, appendOctalU32,
    eqlIgnoreAsciiCase, rfindByte, sliceEql, emptyMutBytes,
} from "./version.cp";

export {
    S_IFMT, S_IFDIR, S_IFREG, S_IFLNK, S_IXUSR,
    SharedPermissions, MetadataResult, NormalizedTime, normalizeSecsNanos, Metadata,
} from "./fs.cp";

export {
    StageRaw, Stage, ModeChangeKind, ModeChange, EntryMode,
    AtRestFlags, AtRestFlagsExtended, Flags,
    Time, StatOptions, Stat, Entry,
} from "./entry.cp";

export {
    EXTENSION_MIN_SIZE, Signature,
    TREE_SIGNATURE, EOIE_SIGNATURE, IEOT_SIGNATURE, SPARSE_SIGNATURE,
    EOIE_MIN_SIZE, EOIE_MIN_SIZE_WITH_HEADER,
    signatureEql, signatureIsMandatory,
    ExtensionHeader, decodeExtensionHeader, ExtensionIterItem, ExtensionIter,
    TreeLookupFn, RawTreeEntry, nextRawTreeEntry, Tree,
    ExtTocEntry, decodeEndOfIndexEntry, writeEndOfIndexEntry,
    IndexEntryOffset, decodeIndexEntryOffsetTable, findIndexEntryOffsetTable, writeIndexEntryOffsetTable,
    writeSparseExtension,
} from "./extensions_tree.cp";

export {
    REUC_SIGNATURE, FSMN_SIGNATURE, LINK_SIGNATURE, UNTR_SIGNATURE,
    DecodedStat, decodeStat, writeStat,
    ResolveUndoStage, ResolveUndoPath, ResolveUndo,
    FsMonitorTokenKind, FsMonitorToken, FsMonitor,
    LinkBitmaps, Link, LinkResult,
    OidStat, UntrackedDirectory, UntrackedCache,
    DecodedExtensions, DecodeExtensionsResult, decodeAllExtensions,
} from "./extensions.cp";

export {
    SparseOptions, SparseMode, EntryIndexSearch, EntryRange,
    DirEntryRef, AccelerateLookup, FromTreeResult,
    isValidPathComponent, entryIsDir, State,
} from "./state.cp";

export {
    AVERAGE_V4_DELTA_PATH_LEN_IN_BYTES, DecodeOptions, DecodedHeader, decodeHeader,
    entriesBlockSizeInBytes, onDiskEntrySansPath, minEntrySizeInBytes,
    maxEntriesPossible, estimatePathStorageRequirementsInBytes,
    DecodeEntriesChunkResult, decodeEntriesChunk,
    DecodeStateResult, verifyBytesChecksum, decodeStateFromBytes,
} from "./decode.cp";

export {
    WriteExtensionsMode, WriteExtensions, WriteOptions, WriteResult,
    detectRequiredVersion, writeStateTo, writeIndexBytes,
} from "./write.cp";

export {
    FileResult, File, dissolveLinkInto,
} from "./file.cp";
