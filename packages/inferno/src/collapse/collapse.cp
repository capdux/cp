// packages/inferno/src/collapse/collapse.cp
// Unified exports and convenience helpers for `inferno::collapse`.

const std = @import("std");

export {
    CAPACITY_HASHMAP,
    CAPACITY_READER,
    DEFAULT_NSTACKS_PER_JOB,
    DEFAULT_NTHREADS,
    RUST_HASH_LENGTH,
    CollapseError,
    CowStr,
    LineReader,
    OccurrenceEntry,
    Occurrences,
    SplitPair,
    stripLineEnding,
    trimAscii,
    trimAsciiStart,
    trimAsciiEnd,
    isBlank,
    stripPrefix,
    stripSuffix,
    splitOnce,
    rsplitOnce,
    splitOnceByte,
    rsplitOnceByte,
    parseU64,
    parseI64,
    parseUsize,
    parseF64,
    isRustHash,
    isAsciiAlphanumeric,
    fixPartiallyDemangledRustSymbol,
    appendReplaced,
    replaceAllOwned,
    readFileBytes,
    writeFileBytes,
    formatWithCommas,
} from "./common.cp";

export {
    isVmlinux,
    isKernel,
} from "./matcher.cp";

export {
    DtraceOptions,
    DtraceFolder,
} from "./dtrace.cp";

export {
    PerfOptions,
    EventLineParts,
    StackLineParts,
    withModuleFallback,
    tidyGeneric,
    tidyJava,
    PerfFolder,
} from "./perf.cp";

export {
    GhcSource,
    GhcprofOptions,
    GhcprofFolder,
} from "./ghcprof.cp";

export {
    SampleOptions,
    SampleFolder,
} from "./sample.cp";

export {
    VsprofStackEntry,
    ParsedNumber,
    lineMatchesStartLine,
    getNextNumber,
    VsprofFolder,
} from "./vsprof.cp";

export {
    VtuneOptions,
    VtuneFolder,
} from "./vtune.cp";

export {
    XctraceFolder,
} from "./xctrace.cp";

export {
    RecursiveOptions,
    RecursiveLineParts,
    RecursiveFolder,
} from "./recursive.cp";

export {
    DetectedFormat,
    GuessOptions,
    GuessFolder,
} from "./guess.cp";

import { readFileBytes } from "./common.cp";
import { GuessFolder } from "./guess.cp";

/// Collapse a file on disk using auto-detection (`GuessFolder`), returning folded bytes.
pub fn collapseFileAuto(alloc: std.mem.Allocator, path: []const u8): ([]u8)! {
    const data = try readFileBytes(alloc, path, 256 * 1024 * 1024);
    defer { unsafe { alloc.free(data); } }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let folder = GuessFolder.init(alloc);
    try folder.collapse(data, &out);
    return out.toOwnedSlice(alloc);
}
