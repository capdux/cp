// Source: npm/fstream@1.0.12 (https://github.com/npm/fstream, ISC) | Upstream LOC: 1941 -> CP LOC: 1655 (85.3%)
import { EntryType, FstreamProps, statEntryType } from "./types.cp";
import { StreamCollector } from "./collect.cp";
import { ProxyReader, ProxyWriter } from "./proxy_stream.cp";
const std = @import("std");

export {
    EntryType,
    FstreamError,
    typeName,
    getTypeFromName,
    getTypeFromMode,
    getTypeFromFileKind,
    DecoratedError,
    FstreamProps,
    AbstractStream,
    EntryRecord,
    ensureParentDirs,
    deleteTreeRecursive,
    statEntryType,
} from "./types.cp";

export {
    StreamCollector,
} from "./collect.cp";

export {
    FileReader,
    FileWriter,
} from "./file_stream.cp";

export {
    SortMode,
    EntryFilterFn,
    DirReader,
    DirWriter,
} from "./dir_stream.cp";

export {
    LinkReader,
    LinkWriter,
    SocketReader,
} from "./link_stream.cp";

export {
    ProxyReader,
    ProxyWriter,
    PipeStats,
    pipeFile,
    pipeDirectory,
} from "./proxy_stream.cp";

export {
    StatProps,
    statFull,
    computeDirMode,
    normalizeFstreamPath,
    relativeToRoot,
    ClobberDecision,
    decideClobber,
    clobberPath,
    applyProps,
    CycleGuard,
    FilterRules,
    StreamPipeline,
    TreeSummary,
    summarizeTree,
    isSameInode,
} from "./reader_writer.cp";

/// Detects the fstream EntryType of an existing path on disk.
pub fn getType(path: []const u8, follow: bool): !EntryType {
    return try statEntryType(path, follow);
}

/// Creates a ProxyReader for the given filesystem path or properties.
pub fn createReader(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader {
    return ProxyReader.init(allocator, props);
}

/// Creates a ProxyWriter for the given filesystem path or properties.
pub fn createWriter(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter {
    return ProxyWriter.init(allocator, props);
}

/// Creates a StreamCollector for buffering chunks and entries.
pub fn collect(allocator: std.mem.Allocator, path: []const u8, entry_type: EntryType): StreamCollector {
    return StreamCollector.init(allocator, path, entry_type);
}
