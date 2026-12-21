// Chunk processing, delayed filter resolution, collision classification, and reduction.
const std = @import("std");
import {
    EntryMode,
    IndexEntry,
    IndexState,
    ObjectStore,
    FilterPipeline,
    Collision,
    CollisionKind,
    ErrorRecord,
    Options,
    ProgressCounter,
} from "./types.cp";
import {
    EntryChunkOptions,
    EntryOutcome,
    EntryOutcomeKind,
    DelayedFilteredStream,
    checkoutEntry,
    openFile,
    finalizeEntry,
} from "./entry.cp";

/// Outcome accumulated for a single checkout chunk.
pub struct ChunkOutcome {
    collisions: std.ArrayListUnmanaged(Collision),
    errors: std.ArrayListUnmanaged(ErrorRecord),
    delayed_symlinks: std.ArrayListUnmanaged(usize),
    bytes_written: u64,
    files: usize,
    delayed_paths_unknown: std.ArrayListUnmanaged([]u8),
    delayed_paths_unprocessed: std.ArrayListUnmanaged([]u8),

    pub static fn init(): ChunkOutcome {
        return ChunkOutcome {
            collisions: .empty, errors: .empty, delayed_symlinks: .empty,
            bytes_written: 0, files: 0,
            delayed_paths_unknown: .empty, delayed_paths_unprocessed: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.collisions.items) c.deinit(alloc);
        _.collisions.deinit(alloc);
        for (*e of _.errors.items) e.deinit(alloc);
        _.errors.deinit(alloc);
        _.delayed_symlinks.deinit(alloc);
        for (p of _.delayed_paths_unknown.items) unsafe { alloc.free(p); }
        _.delayed_paths_unknown.deinit(alloc);
        for (p of _.delayed_paths_unprocessed.items) unsafe { alloc.free(p); }
        _.delayed_paths_unprocessed.deinit(alloc);
    }

    /// Merge another ChunkOutcome into this aggregate, transferring ownership of allocations.
    pub fn mergeFrom(*_, alloc: std.mem.Allocator, other: *ChunkOutcome): !void {
        _.bytes_written += other.bytes_written;
        _.files += other.files;
        try _.collisions.appendSlice(alloc, other.collisions.items);
        other.collisions.clearRetainingCapacity();
        try _.errors.appendSlice(alloc, other.errors.items);
        other.errors.clearRetainingCapacity();
        try _.delayed_symlinks.appendSlice(alloc, other.delayed_symlinks.items);
        other.delayed_symlinks.clearRetainingCapacity();
        try _.delayed_paths_unknown.appendSlice(alloc, other.delayed_paths_unknown.items);
        other.delayed_paths_unknown.clearRetainingCapacity();
        try _.delayed_paths_unprocessed.appendSlice(alloc, other.delayed_paths_unprocessed.items);
        other.delayed_paths_unprocessed.clearRetainingCapacity();
    }
}

/// Convert top-level checkout Options into ChunkOptions.
pub fn chunkOptionsFrom(opts: *const Options): EntryChunkOptions {
    return EntryChunkOptions {
        fs: opts.fs,
        validate: opts.validate,
        destination_is_initially_empty: opts.destination_is_initially_empty,
        overwrite_existing: opts.overwrite_existing,
        keep_going: opts.keep_going,
        filter_process_delay: opts.filter_process_delay,
        delay_symlinks: true,
    };
}

/// Classify whether an I/O error represents a filesystem path collision.
pub fn classifyCollision(e: anyerror): CollisionKind? {
    const name = @errorName(e);
    if (std.mem.eql(u8, name, "PathAlreadyExists")) return CollisionKind.AlreadyExists;
    if (std.mem.eql(u8, name, "IsDir")) return CollisionKind.IsADirectory;
    if (std.mem.eql(u8, name, "NotDir")) return CollisionKind.NotADirectory;
    return null;
}

/// Record a collision if `e` is a collision error, returning true if handled.
pub fn recordCollision(alloc: std.mem.Allocator, e: anyerror, entry_path: []const u8, collisions: *std.ArrayListUnmanaged(Collision), files: *ProgressCounter): !bool {
    const kind = classifyCollision(e) orelse return false;
    try collisions.append(alloc, Collision { path: try unsafe { alloc.dupe(u8, entry_path) }, error_kind: kind });
    files.add(1);
    return true;
}

/// Handle a non-collision checkout error according to `keep_going`.
pub fn handleError(alloc: std.mem.Allocator, e: anyerror, entry_path: []const u8, files: *ProgressCounter, errors: *std.ArrayListUnmanaged(ErrorRecord), keep_going: bool): !void {
    if (keep_going) {
        const owned_path = try unsafe { alloc.dupe(u8, entry_path) };
        errdefer { unsafe { alloc.free(owned_path); } }
        try errors.append(alloc, ErrorRecord { path: owned_path, message: try unsafe { alloc.dupe(u8, @errorName(e)) } });
        files.add(1);
        return;
    }
    return e;
}

/// Check out a single entry and classify collisions / errors into the outcome lists.
pub fn checkoutEntryHandleResult(
    alloc: std.mem.Allocator, entry: *IndexEntry, entry_index: usize, root_dir: []const u8,
    objects: *const ObjectStore, filters: *FilterPipeline,
    errors: *std.ArrayListUnmanaged(ErrorRecord), collisions: *std.ArrayListUnmanaged(Collision),
    files: *ProgressCounter, bytes: *ProgressCounter, opts: EntryChunkOptions,
): !EntryOutcome {
    const res = checkoutEntry(alloc, entry, entry_index, root_dir, objects, filters, opts) catch |e| {
        if (try recordCollision(alloc, e, entry.path, collisions, files)) {
            return EntryOutcome.written(0);
        }
        try handleError(alloc, e, entry.path, files, errors, opts.keep_going);
        return EntryOutcome.written(0);
    };

    if (num := res.asBytes()) {
        bytes.add(num);
        files.add(1);
    }
    return res;
}

/// Process a range of index entries, deferring symlinks and collecting delayed filter streams.
pub fn processChunk(
    alloc: std.mem.Allocator, index: *IndexState, start_idx: usize, end_idx: usize,
    root_dir: []const u8, objects: *const ObjectStore, filters: *FilterPipeline,
    files: *ProgressCounter, bytes: *ProgressCounter, should_interrupt: *const std.atomic.Value(bool),
    delayed_filter_results: *std.ArrayListUnmanaged(DelayedFilteredStream), opts: EntryChunkOptions,
): !ChunkOutcome {
    let out = ChunkOutcome.init();
    errdefer out.deinit(alloc);

    let idx: usize = start_idx;
    while (idx < end_idx) {
        if (should_interrupt.load(.monotonic)) break;

        let entry = &index.entries.items[idx];
        if (entry.isSkipWorktree()) {
            files.add(1);
            out.files += 1;
            idx += 1;
            continue;
        }

        if (entry.mode == EntryMode.Symlink) {
            try out.delayed_symlinks.append(alloc, idx);
            idx += 1;
            continue;
        }

        const res = try checkoutEntryHandleResult(alloc, entry, idx, root_dir, objects, filters, &out.errors, &out.collisions, files, bytes, opts);

        switch (res.kind) {
            EntryOutcomeKind.Written => {
                out.bytes_written += @as(u64, @intCast(res.bytes));
                out.files += 1;
            },
            EntryOutcomeKind.Delayed => {
                if (stream := res.delayed) {
                    try delayed_filter_results.append(alloc, stream);
                }
            },
            EntryOutcomeKind.DelayedSymlink => {
                try out.delayed_symlinks.append(alloc, idx);
            },
        }
        idx += 1;
    }

    return out;
}

/// Process all delayed filter streams after initial chunk checkout, detecting unknown and unprocessed paths.
pub fn processDelayedFilterResults(
    alloc: std.mem.Allocator, index: *IndexState,
    delayed_filter_results: *std.ArrayListUnmanaged(DelayedFilteredStream),
    filters: *FilterPipeline, files: *ProgressCounter, bytes: *ProgressCounter,
    out: *ChunkOutcome, opts: EntryChunkOptions,
): !void {
    // Handle any unknown paths reported by the filter driver.
    for (unknown_path of filters.extra_unknown_delayed.items) {
        if (opts.keep_going) {
            const dup = try unsafe { alloc.dupe(u8, unknown_path) };
            try out.delayed_paths_unknown.append(alloc, dup);
        } else {
            return error.UnknownDelayedPath;
        }
    }

    // Match each delayed item produced by the driver against our pending delayed streams.
    for (item of filters.delayed_items.items) {
        let matched_idx: usize? = null;
        let i: usize = 0;
        while (i < delayed_filter_results.items.len) {
            if (!delayed_filter_results.items[i].processed &&
                std.mem.eql(u8, delayed_filter_results.items[i].entry_path, item.rela_path))
            {
                matched_idx = i;
                break;
            }
            i += 1;
        }

        if (mi := matched_idx) {
            let delayed = &delayed_filter_results.items[mi];
            delayed.processed = true;
            let entry = &index.entries.items[delayed.entry_index];

            const opened = openFile(
                delayed.validated_file_path,
                opts.destination_is_initially_empty,
                opts.overwrite_existing,
                delayed.fs_supports_executable_bit,
                entry.mode,
            ) catch |e| {
                if (!(try recordCollision(alloc, e, delayed.entry_path, &out.collisions, files))) {
                    try handleError(alloc, e, delayed.entry_path, files, &out.errors, opts.keep_going);
                }
                continue;
            };

            const actual_bytes: u64 = @intCast(item.content.len);
            try finalizeEntry(entry, opened, item.content);
            bytes.add(item.content.len);
            files.add(1);
            out.bytes_written += actual_bytes;
            out.files += 1;
        } else {
            if (opts.keep_going) {
                const dup = try unsafe { alloc.dupe(u8, item.rela_path) };
                try out.delayed_paths_unknown.append(alloc, dup);
            } else {
                return error.UnknownDelayedPath;
            }
        }
    }

    // Collect any delayed entries that the filter driver failed to return.
    for (*delayed of delayed_filter_results.items) {
        if (!delayed.processed) {
            const dup = try unsafe { alloc.dupe(u8, delayed.entry_path) };
            try out.delayed_paths_unprocessed.append(alloc, dup);
        }
    }

    if (!opts.keep_going && out.delayed_paths_unprocessed.items.len > 0) {
        return error.UnprocessedDelayedPaths;
    }
}
