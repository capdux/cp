// Verification of a single commit-graph `File` (checksum, filename hash, commit ordering, generation bounds).
// Ported 1:1 from `gix-commitgraph/src/file/verify.rs`.

const std = @import("std");
import {
    Oid,
    ObjectId,
    Ordering,
    HashErrorKind,
    hasher,
} from "gix-hash";
import { fileName } from "gix-path";
import {
    File,
    CommitGraphError,
    GENERATION_NUMBER_INFINITY,
    GENERATION_NUMBER_MAX,
} from "./file_mod.cp";
import { Commit } from "./file_commit.cp";
import {
    fileIterCommits,
    fileNumCommits,
    fileObjectHash,
} from "./file_access.cp";

/// Entry mapping parent count `N -> number of commits with N parents`.
export struct ParentCountEntry {
    pub num_parents: u32,
    pub num_commits: u32,
}

/// Statistics produced by `fileTraverse()`.
export struct FileVerifyOutcome {
    pub max_generation: u32,
    pub min_generation: u32,
    pub max_parents: u32,
    pub num_commits: u32,
    pub parent_counts: std.ArrayList(ParentCountEntry),

    pub static fn init(num_commits: u32): FileVerifyOutcome {
        return FileVerifyOutcome {
            max_generation: 0,
            min_generation: GENERATION_NUMBER_INFINITY,
            max_parents: 0,
            num_commits: num_commits,
            parent_counts: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parent_counts.deinit(alloc);
    }

    /// Increment the count for commits having `num_parents` parents.
    pub fn recordParentCount(*_, alloc: std.mem.Allocator, num_parents: u32): bool {
        if (num_parents > _.max_parents) {
            _.max_parents = num_parents;
        }
        for (i of 0.._.parent_counts.items.len) {
            if (_.parent_counts.items[i].num_parents == num_parents) {
                _.parent_counts.items[i].num_commits += 1;
                return true;
            }
        }
        _.parent_counts.append(alloc, ParentCountEntry {
            num_parents: num_parents,
            num_commits: 1,
        }) catch return false;
        return true;
    }

    /// Look up how many commits had `num_parents` parents.
    pub fn getParentCount(num_parents: u32): u32 {
        for (entry of _.parent_counts.items) {
            if (entry.num_parents == num_parents) {
                return entry.num_commits;
            }
        }
        return 0;
    }
}

/// Result of verifying a file's trailing checksum.
export union ChecksumVerifyResult {
    ok: ObjectId,
    err: CommitGraphError,
}

/// Result of traversing and verifying a single commit-graph `File`.
export union FileVerifyResult {
    ok: FileVerifyOutcome,
    err: CommitGraphError,
}

/// Returns the trailing checksum `Oid` over the entire content of `file`.
export fn fileChecksum(file: *const File): Oid {
    const start = file.data.len - file.hash_len;
    return Oid.fromBytesUnchecked(file.data[start..]);
}

/// Recomputes the hash over `file.data` excluding its trailer and compares it to `fileChecksum(file)`.
export fn fileVerifyChecksum(file: *const File): ChecksumVerifyResult {
    const data_len_without_trailer = file.data.len - file.hash_len;
    let h = hasher(fileObjectHash(file));
    h.update(file.data[0..data_len_without_trailer]);
    const actual = h.tryFinalize();
    const expected = fileChecksum(file);
    if (actual.asOid().verify(expected) != HashErrorKind.None) {
        return ChecksumVerifyResult { err: CommitGraphError.ChecksumMismatch };
    }
    return ChecksumVerifyResult { ok: actual };
}

/// If `path_str`'s basename matches `graph-<hex>.graph`, verify `<hex>` equals `expected`.
export fn verifySplitChainFilenameHash(path_str: []const u8, expected: Oid): CommitGraphError {
    const base = fileName(path_str) orelse return CommitGraphError.None;
    const prefix = "graph-";
    const suffix = ".graph";
    if (base.len <= prefix.len + suffix.len) {
        return CommitGraphError.None;
    }
    if (!std.mem.startsWith(u8, base, prefix)) {
        return CommitGraphError.None;
    }
    if (!std.mem.endsWith(u8, base, suffix)) {
        return CommitGraphError.None;
    }
    const hex = base[prefix.len..(base.len - suffix.len)];
    const decoded = ObjectId.fromHex(hex);
    if (decoded.err != HashErrorKind.None) {
        return CommitGraphError.FilenameChecksumMismatch;
    }
    if (!decoded.id.asOid().eql(expected)) {
        return CommitGraphError.FilenameChecksumMismatch;
    }
    return CommitGraphError.None;
}

/// Callback signature invoked per commit during `fileTraverse`.
export type CommitProcessorFn = fn (*anyopaque, Commit): CommitGraphError;

/// Default no-op commit processor.
export fn noopCommitProcessor(_ctx: *anyopaque, _commit: Commit): CommitGraphError {
    return CommitGraphError.None;
}

/// Traverse all commits in `file`, verifying checksum, split filename hash, strict OID order,
/// non-null IDs, generation bounds, and invoking `processor` on each commit.
export fn fileTraverse(
    alloc: std.mem.Allocator,
    file: *const File,
    ctx: *anyopaque,
    processor: CommitProcessorFn,
): FileVerifyResult {
    switch (fileVerifyChecksum(file)) {
        .ok => {},
        .err => |e| return FileVerifyResult { err: e },
    }
    const name_err = verifySplitChainFilenameHash(file.path_str, fileChecksum(file));
    if (name_err != CommitGraphError.None) {
        return FileVerifyResult { err: name_err };
    }

    const null_id = Oid.nullRef(fileObjectHash(file));
    let stats = FileVerifyOutcome.init(fileNumCommits(file));
    let prev_id = null_id;

    let it = fileIterCommits(file);
    while (commit := it.next()) {
        const cid = commit.id();
        const cmp_ord = cid.cmp(prev_id);
        if (cmp_ord == Ordering.Less || cmp_ord == Ordering.Equal) {
            stats.deinit(alloc);
            if (cid.eql(null_id)) {
                return FileVerifyResult { err: CommitGraphError.NullCommitId };
            }
            return FileVerifyResult { err: CommitGraphError.OutOfOrderCommit };
        }
        if (commit.rootTreeId().eql(null_id)) {
            stats.deinit(alloc);
            return FileVerifyResult { err: CommitGraphError.NullRootTreeId };
        }
        if (commit.generation() > GENERATION_NUMBER_MAX) {
            stats.deinit(alloc);
            return FileVerifyResult { err: CommitGraphError.InvalidGeneration };
        }

        const proc_err = processor(ctx, commit);
        if (proc_err != CommitGraphError.None) {
            stats.deinit(alloc);
            return FileVerifyResult { err: proc_err };
        }

        const gen = commit.generation();
        if (gen > stats.max_generation) {
            stats.max_generation = gen;
        }
        if (gen < stats.min_generation) {
            stats.min_generation = gen;
        }

        let parent_count: u32 = 0;
        let pit = commit.iterParents();
        while (pres := pit.next()) {
            switch (pres) {
                .ok => {
                    parent_count += 1;
                },
                .err => |e| {
                    stats.deinit(alloc);
                    return FileVerifyResult { err: e };
                },
            }
        }
        if (!stats.recordParentCount(alloc, parent_count)) {
            stats.deinit(alloc);
            return FileVerifyResult { err: CommitGraphError.OutOfMemory };
        }
        prev_id = cid;
    }

    if (stats.min_generation == GENERATION_NUMBER_INFINITY) {
        stats.min_generation = 0;
    }

    return FileVerifyResult { ok: stats };
}
