// Shared library / `/proc/self/maps` mapping parser and Report diff/merge/filter utilities.
// Mirrors crates.io/pprof src/backtrace/framehop_unwinder/shlib.rs and report analysis helpers.

const std = @import("std");
import { Mapping } from "../../pprof-format/src/index.cp";
import { Frames } from "./frames.cp";
import { Report, ResolvedSample } from "./report.cp";
import { ReportTiming } from "./timer.cp";

/// A mapped executable/shared-library region parsed from `/proc/<pid>/maps`.
pub struct SharedObject {
    pub id: u64;
    pub memoryStart: u64;
    pub memoryLimit: u64;
    pub fileOffset: u64;
    pub path: []u8;
    pub buildId: []u8;
    pub isExecutable: bool;

    pub fn contains(addr: u64): bool {
        return addr >= _.memoryStart and addr < _.memoryLimit;
    }

    pub fn relativeAddr(addr: u64): u64 {
        if (addr < _.memoryStart) {
            return 0;
        }
        return (addr - _.memoryStart) + _.fileOffset;
    }

    pub fn size(): u64 {
        if (_.memoryLimit <= _.memoryStart) {
            return 0;
        }
        return _.memoryLimit - _.memoryStart;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.buildId); }
    }
}

/// Registry of loaded shared objects / executable memory mappings.
pub struct SharedObjectMap {
    allocator: std.mem.Allocator;
    pub objects: std.ArrayListUnmanaged(SharedObject);

    pub static fn init(allocator: std.mem.Allocator): SharedObjectMap {
        return SharedObjectMap{
            .allocator = allocator,
            .objects = std.ArrayListUnmanaged(SharedObject).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.objects.items.len) : (i += 1) {
            _.objects.items[i].deinit(_.allocator);
        }
        _.objects.deinit(_.allocator);
    }

    /// Parses Linux `/proc/self/maps` text format into executable/mapped `SharedObject` entries.
    /// Format: `start-end perms offset dev inode [pathname]`
    pub static fn parseProcMaps(allocator: std.mem.Allocator, content: string, onlyExecutable: bool): !SharedObjectMap {
        let map = SharedObjectMap.init(allocator);
        errdefer map.deinit();

        let nextId: u64 = 1;
        let pos: usize = 0;
        while (pos < content.len) {
            let lineEnd = pos;
            while (lineEnd < content.len and content[lineEnd] != '\n') {
                lineEnd += 1;
            }
            const rawLine = std.mem.trimEnd(u8, content[pos..lineEnd], "\r ");
            pos = if (lineEnd < content.len) lineEnd + 1 else content.len;

            const line = std.mem.trimStart(u8, rawLine, " \t");
            if (line.len == 0) {
                continue;
            }

            // 1. start-end
            const sp1 = std.mem.indexOfScalar(u8, line, ' ') orelse continue;
            const rangePart = line[0..sp1];
            const dash = std.mem.indexOfScalar(u8, rangePart, '-') orelse continue;
            const startAddr = std.fmt.parseInt(u64, rangePart[0..dash], 16) catch continue;
            const endAddr = std.fmt.parseInt(u64, rangePart[dash + 1 ..], 16) catch continue;

            // 2. perms (e.g. "r-xp")
            const after1 = std.mem.trimStart(u8, line[sp1..], " \t");
            const sp2 = std.mem.indexOfScalar(u8, after1, ' ') orelse continue;
            const perms = after1[0..sp2];
            const isExec = std.mem.indexOfScalar(u8, perms, 'x') != null;
            if (onlyExecutable and !isExec) {
                continue;
            }

            // 3. offset
            const after2 = std.mem.trimStart(u8, after1[sp2..], " \t");
            const sp3 = std.mem.indexOfScalar(u8, after2, ' ') orelse continue;
            const fileOffset = std.fmt.parseInt(u64, after2[0..sp3], 16) catch 0;

            // 4. dev
            const after3 = std.mem.trimStart(u8, after2[sp3..], " \t");
            const sp4 = std.mem.indexOfScalar(u8, after3, ' ') orelse continue;

            // 5. inode
            const after4 = std.mem.trimStart(u8, after3[sp4..], " \t");
            let pathStr: string = "";
            if (sp5 := std.mem.indexOfScalar(u8, after4, ' ')) {
                pathStr = std.mem.trimStart(u8, after4[sp5..], " \t");
            }

            const ownedPath = try unsafe { allocator.dupe(u8, pathStr) };
            errdefer { unsafe { allocator.free(ownedPath); } }
            const ownedBuild = try unsafe { allocator.dupe(u8, "") };
            errdefer { unsafe { allocator.free(ownedBuild); } }

            try map.objects.append(allocator, SharedObject{
                .id = nextId,
                .memoryStart = startAddr,
                .memoryLimit = endAddr,
                .fileOffset = fileOffset,
                .path = ownedPath,
                .buildId = ownedBuild,
                .isExecutable = isExec,
            });
            nextId += 1;
        }
        return map;
    }

    pub fn addObject(
        *_,
        memoryStart: u64,
        memoryLimit: u64,
        fileOffset: u64,
        path: string,
        buildId: string,
        isExecutable: bool,
    ): !u64 {
        const id = @as(u64, _.objects.items.len) + 1;
        const ownedPath = try unsafe { _.allocator.dupe(u8, path) };
        errdefer { unsafe { _.allocator.free(ownedPath); } }
        const ownedBuild = try unsafe { _.allocator.dupe(u8, buildId) };
        errdefer { unsafe { _.allocator.free(ownedBuild); } }
        try _.objects.append(_.allocator, SharedObject{
            .id = id,
            .memoryStart = memoryStart,
            .memoryLimit = memoryLimit,
            .fileOffset = fileOffset,
            .path = ownedPath,
            .buildId = ownedBuild,
            .isExecutable = isExecutable,
        });
        return id;
    }

    pub fn findMapping(addr: u64): SharedObject? {
        let i: usize = 0;
        while (i < _.objects.items.len) : (i += 1) {
            if (_.objects.items[i].contains(addr)) {
                return _.objects.items[i];
            }
        }
        return null;
    }

    pub fn count(): usize {
        return _.objects.items.len;
    }

    /// Converts a SharedObject entry to a `pprof-format::Mapping` message.
    pub static fn toPprofMapping(obj: SharedObject, filenameIdx: i64, buildIdIdx: i64): Mapping {
        return Mapping{
            .id = obj.id,
            .memory_start = obj.memoryStart,
            .memory_limit = obj.memoryLimit,
            .file_offset = obj.fileOffset,
            .filename = filenameIdx,
            .build_id = buildIdIdx,
            .has_functions = obj.isExecutable,
            .has_filenames = obj.path.len > 0,
            .has_line_numbers = false,
            .has_inline_frames = false,
        };
    }
}

/// Merges two `Report` instances into a single combined `Report`.
pub fn mergeReports(allocator: std.mem.Allocator, a: *const Report, b: *const Report): !Report {
    const startTs = @min(a.timing.startTimeNanos, b.timing.startTimeNanos);
    const totalDur = a.timing.durationNanos + b.timing.durationNanos;
    let out = Report.init(allocator, ReportTiming.init(a.timing.frequency, startTs, totalDur));
    errdefer out.deinit();

    let i: usize = 0;
    while (i < a.data.items.len) : (i += 1) {
        try out.addSample(a.data.items[i].frames, a.data.items[i].count);
    }
    let j: usize = 0;
    while (j < b.data.items.len) : (j += 1) {
        try out.addSample(b.data.items[j].frames, b.data.items[j].count);
    }
    return out;
}

/// Filters a `Report` to include only samples belonging to a specific thread name.
pub fn filterReportByThread(allocator: std.mem.Allocator, src: *const Report, threadName: string): !Report {
    let out = Report.init(allocator, src.timing);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < src.data.items.len) : (i += 1) {
        if (std.mem.eql(u8, src.data.items[i].frames.threadNameStr(), threadName)) {
            try out.addSample(src.data.items[i].frames, src.data.items[i].count);
        }
    }
    return out;
}

/// Filters a `Report` to include only stacks containing a function whose name contains `needle`.
pub fn filterReportByFunction(allocator: std.mem.Allocator, src: *const Report, needle: string): !Report {
    let out = Report.init(allocator, src.timing);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < src.data.items.len) : (i += 1) {
        const syms = src.data.items[i].frames.symbols.items;
        let matched = false;
        let j: usize = 0;
        while (j < syms.len) : (j += 1) {
            if (std.mem.indexOf(u8, syms[j].displayName(), needle) != null) {
                matched = true;
                break;
            }
        }
        if (matched) {
            try out.addSample(src.data.items[i].frames, src.data.items[i].count);
        }
    }
    return out;
}

/// Differential sample entry comparing `after - before` counts for a stack.
pub struct DiffEntry {
    pub stackName: []u8;
    pub beforeCount: isize;
    pub afterCount: isize;
    pub delta: isize;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.stackName); }
    }
}

/// Computes per-stack differential counts (`after - before`) between two reports.
pub fn diffReportsAlloc(allocator: std.mem.Allocator, before: *const Report, after: *const Report): ![]DiffEntry {
    let diffs = std.ArrayListUnmanaged(DiffEntry).empty;
    errdefer {
        let k: usize = 0;
        while (k < diffs.items.len) : (k += 1) {
            diffs.items[k].deinit(allocator);
        }
        diffs.deinit(allocator);
    }

    let i: usize = 0;
    while (i < after.data.items.len) : (i += 1) {
        const stackStr = try after.data.items[i].frames.formatFoldedAlloc(allocator, false);
        errdefer { unsafe { allocator.free(stackStr); } }
        let prevCount: isize = 0;
        let j: usize = 0;
        while (j < before.data.items.len) : (j += 1) {
            if (before.data.items[j].frames.eql(after.data.items[i].frames)) {
                prevCount = before.data.items[j].count;
                break;
            }
        }
        const aft = after.data.items[i].count;
        try diffs.append(allocator, DiffEntry{
            .stackName = stackStr,
            .beforeCount = prevCount,
            .afterCount = aft,
            .delta = aft - prevCount,
        });
    }
    return diffs.toOwnedSlice(allocator);
}
