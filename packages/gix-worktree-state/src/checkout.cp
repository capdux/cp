// Top-level worktree checkout orchestration with delayed symlinks and filter shutdown.
const std = @import("std");
import {
    IndexState,
    ObjectStore,
    FilterPipeline,
    Outcome,
    Options,
    ProgressCounter,
} from "./types.cp";
import {
    EntryOutcomeKind,
    DelayedFilteredStream,
    mkdirAll,
} from "./entry.cp";
import {
    ChunkOutcome,
    chunkOptionsFrom,
    processChunk,
    processDelayedFilterResults,
    checkoutEntryHandleResult,
} from "./chunk.cp";

/// Compute optimal chunk size for partitioning index entries.
pub fn computeChunkSize(total_entries: usize, thread_limit: usize?): usize {
    if (total_entries == 0) return 1;
    const threads = thread_limit orelse 1;
    if (threads <= 1) return total_entries;
    const per_thread = (total_entries + threads - 1) / threads;
    if (per_thread < 100) return 100;
    return per_thread;
}

/// Checkout the entire `index` into `dir`, resolving objects from `objects` and applying `filters`.
/// Symlinks are created after regular files to avoid writing through symlinks and to let
/// directory-link chains resolve cleanly.
/// If `should_interrupt` becomes true, checkout stops early and returns partial Outcome.
pub fn checkout(
    alloc: std.mem.Allocator,
    index: *IndexState,
    dir: []const u8,
    objects: *const ObjectStore,
    filters: *FilterPipeline,
    files: *ProgressCounter,
    bytes: *ProgressCounter,
    should_interrupt: *const std.atomic.Value(bool),
    options: Options,
): !Outcome {
    // Ensure root destination directory exists.
    mkdirAll(dir);

    let chunk_opts = chunkOptionsFrom(&options);
    let delayed_filter_results: std.ArrayListUnmanaged(DelayedFilteredStream) = .empty;
    defer {
        for (*d of delayed_filter_results.items) d.deinit(alloc);
        delayed_filter_results.deinit(alloc);
    }

    const total = index.len();
    const chunk_size = computeChunkSize(total, options.effectiveThreadLimit());

    let aggregate = ChunkOutcome.init();
    errdefer aggregate.deinit(alloc);

    let start: usize = 0;
    while (start < total) {
        if (should_interrupt.load(.monotonic)) break;
        const end = @min(start + chunk_size, total);
        let chunk_out = try processChunk(
            alloc,
            index,
            start,
            end,
            dir,
            objects,
            filters,
            files,
            bytes,
            should_interrupt,
            &delayed_filter_results,
            chunk_opts,
        );
        defer chunk_out.deinit(alloc);
        try aggregate.mergeFrom(alloc, &chunk_out);
        start = end;
    }

    if (delayed_filter_results.items.len > 0 || filters.extra_unknown_delayed.items.len > 0) {
        try processDelayedFilterResults(
            alloc,
            index,
            &delayed_filter_results,
            filters,
            files,
            bytes,
            &aggregate,
            chunk_opts,
        );
    }

    // Second pass: create delayed symlinks after regular files are on disk.
    let pending_symlinks = aggregate.delayed_symlinks;
    aggregate.delayed_symlinks = .empty;
    defer pending_symlinks.deinit(alloc);

    while (pending_symlinks.items.len > 0) {
        if (should_interrupt.load(.monotonic)) break;
        const prev_len = pending_symlinks.items.len;
        let retry: std.ArrayListUnmanaged(usize) = .empty;
        errdefer retry.deinit(alloc);

        for (entry_idx of pending_symlinks.items) {
            if (should_interrupt.load(.monotonic)) break;
            let entry = &index.entries.items[entry_idx];
            const res = try checkoutEntryHandleResult(
                alloc,
                entry,
                entry_idx,
                dir,
                objects,
                filters,
                &aggregate.errors,
                &aggregate.collisions,
                files,
                bytes,
                chunk_opts,
            );
            switch (res.kind) {
                EntryOutcomeKind.Written => {
                    aggregate.bytes_written += @as(u64, @intCast(res.bytes));
                    aggregate.files += 1;
                },
                EntryOutcomeKind.DelayedSymlink => {
                    try retry.append(alloc, entry_idx);
                },
                EntryOutcomeKind.Delayed => {},
            }
        }

        if (retry.items.len == prev_len) {
            chunk_opts.delay_symlinks = false;
        }
        pending_symlinks.deinit(alloc);
        pending_symlinks = retry;
    }

    filters.shutdown();

    const result = Outcome {
        files_updated: aggregate.files,
        bytes_written: aggregate.bytes_written,
        collisions: aggregate.collisions,
        errors: aggregate.errors,
        delayed_paths_unknown: aggregate.delayed_paths_unknown,
        delayed_paths_unprocessed: aggregate.delayed_paths_unprocessed,
    };
    aggregate.collisions = .empty;
    aggregate.errors = .empty;
    aggregate.delayed_paths_unknown = .empty;
    aggregate.delayed_paths_unprocessed = .empty;
    aggregate.deinit(alloc);

    return result;
}
