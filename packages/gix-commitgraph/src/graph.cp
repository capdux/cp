// Multi-file `Graph` assembly, lookup, iteration, initialization, and integrity verification.
// Ported 1:1 from `gix-commitgraph/src/access.rs`, `src/init.rs`, and `src/verify.rs`.

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId, HashErrorKind } from "gix-hash";
import { joinPath } from "gix-fs";
import {
    File, Position, FilePosition, Parent, CommitGraphError,
    MAX_COMMITS, GENERATION_NUMBER_MAX, hashLenHex, readFileBytes,
} from "./file_mod.cp";
import { Commit } from "./file_commit.cp";
import {
    fileBaseGraphCount, fileCommitAt, fileObjectHash, fileIdAt,
    fileIterBaseGraphIds, fileIterCommits, fileLookup, fileNumCommits, fileExtraEdgesData,
} from "./file_access.cp";
import { ParentCountEntry, CommitProcessorFn, fileChecksum, fileTraverse } from "./file_verify.cp";

struct LookupByIdResult {
    pub file_index: usize,
    pub file_pos: FilePosition,
    pub graph_pos: Position,
}

struct LookupByPositionResult {
    pub file_index: usize,
    pub pos: FilePosition,
}

export union(enum) GraphResult {
    ok: Graph,
    err: CommitGraphError,
}

export struct GraphVerifyOutcome {
    pub longest_path_length: u32?,
    pub num_commits: u32,
    pub parent_counts: std.ArrayList(ParentCountEntry),

    pub static fn init(): GraphVerifyOutcome {
        return GraphVerifyOutcome { longest_path_length: null, num_commits: 0, parent_counts: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parent_counts.deinit(alloc);
    }

    pub fn addParentCount(*_, alloc: std.mem.Allocator, num_parents: u32, count: u32): bool {
        for (i of 0.._.parent_counts.items.len) {
            if (_.parent_counts.items[i].num_parents == num_parents) {
                _.parent_counts.items[i].num_commits += count;
                return true;
            }
        }
        _.parent_counts.append(alloc, ParentCountEntry { num_parents: num_parents, num_commits: count }) catch return false;
        return true;
    }

    pub fn getParentCount(num_parents: u32): u32 {
        for (entry of _.parent_counts.items) {
            if (entry.num_parents == num_parents) return entry.num_commits;
        }
        return 0;
    }
}

export union(enum) GraphVerifyResult {
    ok: GraphVerifyOutcome,
    err: CommitGraphError,
}

export struct GraphCommitIter {
    pub graph: *const Graph,
    pub file_index: usize,
    pub commit_index: u32,

    pub fn next(*_): Commit? {
        while (_.file_index < _.graph.files.items.len) {
            const f = &_.graph.files.items[_.file_index];
            if (_.commit_index < fileNumCommits(f)) {
                const pos = FilePosition.new(_.commit_index);
                _.commit_index += 1;
                return fileCommitAt(f, pos);
            }
            _.file_index += 1;
            _.commit_index = 0;
        }
        return null;
    }
}

export struct GraphIdIter {
    pub graph: *const Graph,
    pub file_index: usize,
    pub commit_index: u32,

    pub fn next(*_): Oid? {
        while (_.file_index < _.graph.files.items.len) {
            const f = &_.graph.files.items[_.file_index];
            if (_.commit_index < fileNumCommits(f)) {
                const pos = FilePosition.new(_.commit_index);
                _.commit_index += 1;
                return fileIdAt(f, pos);
            }
            _.file_index += 1;
            _.commit_index = 0;
        }
        return null;
    }
}

struct VerifyBridgeCtx {
    pub graph: *Graph,
    pub user_ctx: *anyopaque,
    pub user_proc: CommitProcessorFn,
}

fn verifyCommitBridge(raw_ctx: *anyopaque, commit: Commit): CommitGraphError {
    const ctx: *VerifyBridgeCtx = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    let max_parent_gen: u32 = 0;
    let has_uncomputed_parent = false;

    let pit = commit.iterParents();
    while (pres := pit.next()) {
        switch (pres) {
            .ok => |parent_pos| {
                const pgen = ctx.graph.commitAt(parent_pos).generation();
                if (pgen > max_parent_gen) max_parent_gen = pgen;
                if (pgen == 0) has_uncomputed_parent = true;
            },
            .err => |e| return e,
        }
    }

    if (commit.generation() == 0 || has_uncomputed_parent) {
        return CommitGraphError.UncomputedGeneration;
    }

    let expected_gen: u32 = max_parent_gen + 1;
    if (expected_gen > GENERATION_NUMBER_MAX) expected_gen = GENERATION_NUMBER_MAX;
    if (commit.generation() != expected_gen) return CommitGraphError.GenerationMismatch;
    return ctx.user_proc(ctx.user_ctx, commit);
}

enum PathKind {
    Missing,
    RegularFile,
    Directory,
    Other,
}

fn statPathKind(path_str: []const u8): PathKind {
    const st = std.posix.stat(path_str) catch return PathKind.Missing;
    const mode_type = st.mode & std.posix.S.IFMT;
    if (mode_type == std.posix.S.IFREG) return PathKind.RegularFile;
    if (mode_type == std.posix.S.IFDIR) return PathKind.Directory;
    return PathKind.Other;
}

fn freeFileList(alloc: std.mem.Allocator, files: *std.ArrayList(File)) {
    for (i of 0..files.items.len) {
        files.items[i].deinit(alloc);
    }
    files.deinit(alloc);
}

/// A complete commit graph assembled from one or more split `File`s.
export struct Graph {
    pub files: std.ArrayList(File),
    pub has_corrected_dates: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeFileList(alloc, &_.files);
    }

    /// Assemble a `Graph` from a validated list of `File`s (takes ownership, emptying `files`).
    pub static fn new(alloc: std.mem.Allocator, files: *std.ArrayList(File)): GraphResult {
        if (files.items.len == 0) {
            files.deinit(alloc);
            return GraphResult { err: CommitGraphError.EmptyGraph };
        }
        if (files.items.len > 256) {
            freeFileList(alloc, files);
            return GraphResult { err: CommitGraphError.TooManyFiles };
        }

        let total_commits: u64 = 0;
        for (i of 0..files.items.len) {
            total_commits += @as(u64, @intCast(fileNumCommits(&files.items[i])));
        }
        if (total_commits > @as(u64, @intCast(MAX_COMMITS))) {
            freeFileList(alloc, files);
            return GraphResult { err: CommitGraphError.TooManyCommits };
        }

        const first_hash = fileObjectHash(&files.items[0]);
        for (i of 1..files.items.len) {
            if (fileObjectHash(&files.items[i]) != first_hash) {
                freeFileList(alloc, files);
                return GraphResult { err: CommitGraphError.HashMismatch };
            }
        }

        let parent_limit: u32 = 0;
        let all_corrected = true;
        for (i of 0..files.items.len) {
            parent_limit += fileNumCommits(&files.items[i]);
            files.items[i].parent_position_limit = parent_limit;
            if (files.items[i].generation_data_offset == null) all_corrected = false;
        }
        const moved = files.*;
        files.* = .empty;
        return GraphResult { ok: Graph { files: moved, has_corrected_dates: all_corrected } };
    }

    /// Construct a single-file `Graph` from in-memory bytes (borrowed).
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        data: []const u8,
        path_str: []const u8,
        object_hash: HashKind,
    ): GraphResult {
        const fres = File.fromBytes(alloc, data, path_str, false, false);
        const f = switch (fres) {
            .ok => |file| file,
            .err => |e| return GraphResult { err: e },
        };
        if (fileObjectHash(&f) != object_hash) return GraphResult { err: CommitGraphError.HashMismatch };
        let list: std.ArrayList(File) = .empty;
        list.append(alloc, f) catch return GraphResult { err: CommitGraphError.OutOfMemory };
        return Graph.new(alloc, &list);
    }

    /// Open a single commit-graph file from disk and verify its hash kind.
    pub static fn fromFile(alloc: std.mem.Allocator, path_str: []const u8, object_hash: HashKind): GraphResult {
        const fres = File.at(alloc, path_str);
        let f = switch (fres) {
            .ok => |file| file,
            .err => |e| return GraphResult { err: e },
        };
        if (fileObjectHash(&f) != object_hash) {
            f.deinit(alloc);
            return GraphResult { err: CommitGraphError.HashMismatch };
        }
        let list: std.ArrayList(File) = .empty;
        list.append(alloc, f) catch {
            f.deinit(alloc);
            return GraphResult { err: CommitGraphError.OutOfMemory };
        };
        return Graph.new(alloc, &list);
    }

    /// Open a split commit-graph from a `commit-graphs` directory containing `commit-graph-chain`.
    pub static fn fromCommitGraphsDir(
        alloc: std.mem.Allocator,
        dir_path: []const u8,
        object_hash: HashKind,
    ): GraphResult {
        const chain_path = joinPath(alloc, dir_path, "commit-graph-chain") orelse {
            return GraphResult { err: CommitGraphError.OutOfMemory };
        };
        defer alloc.free(chain_path);

        const chain_bytes = readFileBytes(alloc, chain_path) orelse {
            return GraphResult { err: CommitGraphError.NotFound };
        };
        defer alloc.free(chain_bytes);

        const expected_hex = hashLenHex(object_hash);
        let files: std.ArrayList(File) = .empty;
        let pos: usize = 0;

        while (pos < chain_bytes.len) {
            let line_end = pos;
            while (line_end < chain_bytes.len && chain_bytes[line_end] != '\n') line_end += 1;
            let line = chain_bytes[pos..line_end];
            if (line.len > 0 && line[line.len - 1] == '\r') line = line[0..(line.len - 1)];
            pos = if (line_end < chain_bytes.len) line_end + 1 else chain_bytes.len;

            if (line.len != expected_hex || ObjectId.fromHex(line).err != HashErrorKind.None) {
                freeFileList(alloc, &files);
                return GraphResult { err: CommitGraphError.InvalidChainEntry };
            }
            if (files.items.len == 256) {
                freeFileList(alloc, &files);
                return GraphResult { err: CommitGraphError.TooManyFiles };
            }

            let name_buf: [80]u8 = undefined;
            @memcpy(name_buf[0..6], "graph-");
            @memcpy(name_buf[6..(6 + expected_hex)], line);
            @memcpy(name_buf[(6 + expected_hex)..(12 + expected_hex)], ".graph");

            const gpath = joinPath(alloc, dir_path, name_buf[0..(12 + expected_hex)]) orelse {
                freeFileList(alloc, &files);
                return GraphResult { err: CommitGraphError.OutOfMemory };
            };
            defer alloc.free(gpath);

            let f = switch (File.at(alloc, gpath)) {
                .ok => |file| file,
                .err => |e| {
                    freeFileList(alloc, &files);
                    return GraphResult { err: e };
                },
            };
            if (fileObjectHash(&f) != object_hash) {
                f.deinit(alloc);
                freeFileList(alloc, &files);
                return GraphResult { err: CommitGraphError.HashMismatch };
            }
            files.append(alloc, f) catch {
                f.deinit(alloc);
                freeFileList(alloc, &files);
                return GraphResult { err: CommitGraphError.OutOfMemory };
            };
        }

        return Graph.new(alloc, &files);
    }

    /// Instantiate a commit graph from an `.git/objects/info` directory.
    pub static fn fromInfoDir(alloc: std.mem.Allocator, info_dir: []const u8, object_hash: HashKind): GraphResult {
        const mono = joinPath(alloc, info_dir, "commit-graph") orelse {
            return GraphResult { err: CommitGraphError.OutOfMemory };
        };
        defer alloc.free(mono);

        const res = Graph.fromFile(alloc, mono, object_hash);
        switch (res) {
            .ok => return res,
            .err => |e| {
                if (e != CommitGraphError.NotFound) return res;
            },
        }

        const split_dir = joinPath(alloc, info_dir, "commit-graphs") orelse {
            return GraphResult { err: CommitGraphError.OutOfMemory };
        };
        defer alloc.free(split_dir);
        return Graph.fromCommitGraphsDir(alloc, split_dir, object_hash);
    }

    /// Instantiate a commit graph from a file path, `commit-graphs` dir, or `objects/info` dir.
    pub static fn at(
        alloc: std.mem.Allocator,
        path_str: []const u8,
        object_hash: HashKind,
        alloc_limit_bytes: usize?,
    ): GraphResult {
        const kind = statPathKind(path_str);
        const gres: GraphResult = switch (kind) {
            PathKind.RegularFile => Graph.fromFile(alloc, path_str, object_hash),
            PathKind.Directory => blk: {
                const chain = joinPath(alloc, path_str, "commit-graph-chain") orelse {
                    break :blk GraphResult { err: CommitGraphError.OutOfMemory };
                };
                defer alloc.free(chain);
                if (statPathKind(chain) == PathKind.RegularFile) {
                    break :blk Graph.fromCommitGraphsDir(alloc, path_str, object_hash);
                }
                break :blk Graph.fromInfoDir(alloc, path_str, object_hash);
            },
            PathKind.Missing => GraphResult { err: CommitGraphError.NotFound },
            PathKind.Other => GraphResult { err: CommitGraphError.IoError },
        };

        let g = switch (gres) {
            .ok => |graph| graph,
            .err => |e| return GraphResult { err: e },
        };

        if (limit := alloc_limit_bytes) {
            const per_parent = 2 * @sizeOf(Parent);
            for (i of 0..g.files.items.len) {
                if (edges := fileExtraEdgesData(&g.files.items[i])) {
                    const parent_count = (edges.len / 4) + 1;
                    const mul = @mulWithOverflow(parent_count, per_parent);
                    if (mul[1] != 0 || mul[0] > limit) {
                        g.deinit(alloc);
                        return GraphResult { err: CommitGraphError.AllocationLimitExceeded };
                    }
                }
            }
        }
        return GraphResult { ok: g };
    }

    fn lookupById(id: Oid): LookupByIdResult? {
        let current_file_start: u32 = 0;
        for (i of 0.._.files.items.len) {
            const f = &_.files.items[i];
            if (lex_pos := fileLookup(f, id)) {
                return LookupByIdResult {
                    file_index: i,
                    file_pos: lex_pos,
                    graph_pos: Position.new(current_file_start + lex_pos.value),
                };
            }
            current_file_start += fileNumCommits(f);
        }
        return null;
    }

    fn lookupByPos(pos: Position): LookupByPositionResult {
        let remaining: u32 = pos.value;
        for (i of 0.._.files.items.len) {
            const count = fileNumCommits(&_.files.items[i]);
            if (remaining < count) {
                return LookupByPositionResult { file_index: i, pos: FilePosition.new(remaining) };
            }
            remaining -= count;
        }
        @panic("gix-commitgraph: graph position too large");
    }

    pub fn commitAt(*_, pos: Position): Commit {
        const r = _.lookupByPos(pos);
        return fileCommitAt(&_.files.items[r.file_index], r.pos);
    }

    pub fn objectHash(*_): HashKind {
        return fileObjectHash(&_.files.items[0]);
    }

    pub fn commitById(*_, id: Oid): Commit? {
        const r = _.lookupById(id) orelse return null;
        return fileCommitAt(&_.files.items[r.file_index], r.file_pos);
    }

    pub fn idAt(*_, pos: Position): Oid {
        const r = _.lookupByPos(pos);
        return fileIdAt(&_.files.items[r.file_index], r.pos);
    }

    pub fn generationNumbersAvailable(): bool {
        for (i of 0.._.files.items.len) {
            let it = fileIterCommits(&_.files.items[i]);
            if (first := it.next()) {
                if (first.generation() == 0) return false;
            }
        }
        return true;
    }

    pub fn correctedCommitDatesAvailable(): bool {
        return _.has_corrected_dates;
    }

    pub fn iterCommits(*_): GraphCommitIter {
        return GraphCommitIter { graph: _, file_index: 0, commit_index: 0 };
    }

    pub fn iterIds(*_): GraphIdIter {
        return GraphIdIter { graph: _, file_index: 0, commit_index: 0 };
    }

    pub fn lookup(id: Oid): Position? {
        const r = _.lookupById(id) orelse return null;
        return r.graph_pos;
    }

    pub fn numCommits(): u32 {
        let total: u32 = 0;
        for (i of 0.._.files.items.len) total += fileNumCommits(&_.files.items[i]);
        return total;
    }

    /// Traverse all commits in the graph, verifying base graph chains, checksums, and generation numbers.
    pub fn verifyIntegrity(
        *_,
        alloc: std.mem.Allocator,
        ctx: *anyopaque,
        processor: CommitProcessorFn,
    ): GraphVerifyResult {
        let stats = GraphVerifyOutcome.init();
        let max_generation: u32 = 0;
        let bridge = VerifyBridgeCtx { graph: _, user_ctx: ctx, user_proc: processor };

        for (file_index of 0.._.files.items.len) {
            const f = &_.files.items[file_index];
            if (@as(usize, @intCast(fileBaseGraphCount(f))) != file_index) {
                stats.deinit(alloc);
                return GraphVerifyResult { err: CommitGraphError.BaseGraphCountMismatch };
            }

            let base_it = fileIterBaseGraphIds(f);
            let base_idx: usize = 0;
            while (actual := base_it.next()) {
                if (base_idx >= file_index) {
                    stats.deinit(alloc);
                    return GraphVerifyResult { err: CommitGraphError.BaseGraphCountMismatch };
                }
                if (!actual.eql(fileChecksum(&_.files.items[base_idx]))) {
                    stats.deinit(alloc);
                    return GraphVerifyResult { err: CommitGraphError.ChecksumMismatch };
                }
                base_idx += 1;
            }

            let file_stats = switch (fileTraverse(alloc, f, unsafe { @ptrCast(&bridge) }, verifyCommitBridge)) {
                .ok => |s| s,
                .err => |e| {
                    stats.deinit(alloc);
                    return GraphVerifyResult { err: e };
                },
            };
            defer file_stats.deinit(alloc);

            if (file_stats.max_generation > max_generation) max_generation = file_stats.max_generation;
            stats.num_commits += file_stats.num_commits;
            for (entry of file_stats.parent_counts.items) {
                if (!stats.addParentCount(alloc, entry.num_parents, entry.num_commits)) {
                    stats.deinit(alloc);
                    return GraphVerifyResult { err: CommitGraphError.OutOfMemory };
                }
            }
        }

        if (max_generation < GENERATION_NUMBER_MAX) {
            stats.longest_path_length = if (max_generation > 0) max_generation - 1 else 0;
        } else {
            stats.longest_path_length = null;
        }
        return GraphVerifyResult { ok: stats };
    }
}
