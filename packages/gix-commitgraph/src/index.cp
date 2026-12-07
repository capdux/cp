// Source: crates.io/gix-commitgraph@0.43.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1470 -> CP LOC: 1742 (118.5%)
//
// Read, verify, and traverse git commit graphs.
// Ported 1:1 from Rust `gix-commitgraph` 0.43.0 to pure CP.

const std = @import("std");
import { Kind as HashKind } from "gix-hash";
import { Graph, GraphResult } from "./graph.cp";

export {
    GENERATION_NUMBER_INFINITY,
    GENERATION_NUMBER_MAX,
    MAX_COMMITS,
    COMMIT_DATA_ENTRY_SIZE_SANS_HASH,
    FAN_LEN,
    HEADER_LEN,
    SIGNATURE,
    BASE_GRAPHS_LIST_CHUNK_ID,
    COMMIT_DATA_CHUNK_ID,
    EXTENDED_EDGES_LIST_CHUNK_ID,
    GENERATION_DATA_CHUNK_ID,
    GENERATION_OVERFLOW_CHUNK_ID,
    OID_FAN_CHUNK_ID,
    OID_LOOKUP_CHUNK_ID,
    NO_PARENT,
    EXTENDED_EDGES_MASK,
    LAST_EXTENDED_EDGE_MASK,
    MIN_FILE_SIZE,
    CommitGraphError,
    Position,
    FilePosition,
    Parent,
    FileResult,
    CommitCountResult,
    commitCount,
    readFan,
    hashKindFromByte,
    hashLenBytes,
    hashLenHex,
    File,
    readFileBytes,
} from "./file_mod.cp";

export {
    ParentEdge,
    ExtraEdge,
    ParentPositionResult,
    Parent1Result,
    CorrectedDateResult,
    ParentIteratorState,
    SizeHint,
    Commit,
    Parents,
} from "./file_commit.cp";

export {
    BaseGraphIdIter,
    FileCommitIter,
    FileIdIter,
    fileBaseGraphCount,
    fileCommitAt,
    fileObjectHash,
    fileIdAt,
    fileIterBaseGraphIds,
    fileIterCommits,
    fileIterIds,
    fileLookup,
    fileNumCommits,
    filePath,
    fileCommitDataBytes,
    fileExtraEdgesData,
} from "./file_access.cp";

export {
    ParentCountEntry,
    FileVerifyOutcome,
    ChecksumVerifyResult,
    FileVerifyResult,
    CommitProcessorFn,
    noopCommitProcessor,
    fileChecksum,
    fileVerifyChecksum,
    verifySplitChainFilenameHash,
    fileTraverse,
} from "./file_verify.cp";

export {
    GraphResult,
    GraphVerifyOutcome,
    GraphVerifyResult,
    GraphCommitIter,
    GraphIdIter,
    Graph,
} from "./graph.cp";

/// Instantiate a commit graph from an `.git/objects/info` directory or a commit-graph file.
export fn at(
    alloc: std.mem.Allocator,
    path_str: []const u8,
    object_hash: HashKind,
    alloc_limit_bytes: usize?,
): GraphResult {
    return Graph.at(alloc, path_str, object_hash, alloc_limit_bytes);
}
