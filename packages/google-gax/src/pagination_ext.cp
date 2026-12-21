// packages/google-gax/src/pagination_ext.cp
// Extended pagination utilities (`paginationCalls/`): opaque base64 cursor tokens,
// deduplicating page merger, prefetch buffer, and pagination telemetry.

const std = @import("std");
import { trim } from "cap:ascii";
import { Base64 } from "cap:encoding";

/// Decoded opaque pagination cursor (`offset` + optional `filterHash` + `version`).
pub struct PageCursorToken {
    pub version: u32 = 1;
    pub offset: u64 = 0;
    pub pageSize: u32 = 0;
    pub valid: bool = false;
}

/// Encode a `PageCursorToken` into a URL-safe base64 opaque page token string.
pub fn encodePageCursor(alloc: std.mem.Allocator, offset: u64, pageSize: u32): []u8! {
    const raw = try std.fmt.allocPrint(alloc, "v1:{d}:{d}", .{ offset, pageSize });
    defer { unsafe { alloc.free(raw); } }
    return Base64.encodeAlloc(alloc, raw);
}

/// Decode an opaque base64 page token string back to `PageCursorToken`.
pub fn decodePageCursor(alloc: std.mem.Allocator, tokenB64: string): PageCursorToken! {
    const s = trim(tokenB64);
    if (s.len == 0) return PageCursorToken{};
    const raw = Base64.decodeAlloc(alloc, s) catch return PageCursorToken{};
    defer { unsafe { alloc.free(raw); } }

    let it = std.mem.splitScalar(u8, raw, ':');
    const verStr = it.next() orelse return PageCursorToken{};
    if (!std.mem.eql(u8, verStr, "v1")) return PageCursorToken{};
    const offStr = it.next() orelse return PageCursorToken{};
    const szStr = it.next() orelse return PageCursorToken{};
    const off = std.fmt.parseInt(u64, offStr, 10) catch return PageCursorToken{};
    const sz = std.fmt.parseInt(u32, szStr, 10) catch return PageCursorToken{};
    return PageCursorToken{
        version: 1,
        offset: off,
        pageSize: sz,
        valid: true,
    };
}

/// Deduplicating multi-page resource aggregator (`paginationCalls/resourceCollector.js` extension).
pub struct DeduplicatingPageMerger {
    pub items: std.ArrayListUnmanaged(string);
    pub duplicatesSkipped: usize;
    pub pagesMerged: usize;
    pub maxItems: usize;

    pub static fn init(maxItems: usize): DeduplicatingPageMerger {
        return DeduplicatingPageMerger{
            items: .empty,
            duplicatesSkipped: 0,
            pagesMerged: 0,
            maxItems: maxItems,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    pub fn contains(item: string): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i], item)) return true;
            i += 1;
        }
        return false;
    }

    /// Merge a page of items, skipping duplicates and respecting `maxItems`.
    pub fn mergePage(*_, alloc: std.mem.Allocator, pageItems: []const string): usize! {
        _.pagesMerged += 1;
        let added: usize = 0;
        let i: usize = 0;
        while (i < pageItems.len) {
            if (_.maxItems > 0 && _.items.items.len >= _.maxItems) break;
            if (_.contains(pageItems[i])) {
                _.duplicatesSkipped += 1;
            } else {
                try _.items.append(alloc, pageItems[i]);
                added += 1;
            }
            i += 1;
        }
        return added;
    }
}

/// Prefetch ring/queue buffering upcoming pages for smooth async iteration (`listAsync`).
pub struct PagePrefetchBuffer {
    pub queuedItems: std.ArrayListUnmanaged(string);
    pub prefetchThreshold: usize;
    pub exhausted: bool;
    pub totalConsumed: u64;

    pub static fn init(prefetchThreshold: usize): PagePrefetchBuffer {
        return PagePrefetchBuffer{
            queuedItems: .empty,
            prefetchThreshold: if (prefetchThreshold > 0) prefetchThreshold else 10,
            exhausted: false,
            totalConsumed: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.queuedItems.deinit(alloc);
    }

    pub fn pushBatch(*_, alloc: std.mem.Allocator, batch: []const string, isLastPage: bool): void! {
        let i: usize = 0;
        while (i < batch.len) {
            try _.queuedItems.append(alloc, batch[i]);
            i += 1;
        }
        if (isLastPage) _.exhausted = true;
    }

    pub fn needsPrefetch(): bool {
        if (_.exhausted) return false;
        return _.queuedItems.items.len <= _.prefetchThreshold;
    }

    pub fn popNext(*_): string? {
        if (_.queuedItems.items.len == 0) return null;
        _.totalConsumed += 1;
        return _.queuedItems.orderedRemove(0);
    }

    pub fn bufferedCount(): usize {
        return _.queuedItems.items.len;
    }
}

/// Telemetry counters for paginated RPC streams.
pub struct PaginationMetrics {
    pub pagesFetched: u64 = 0,
    pub itemsReturned: u64 = 0,
    pub emptyPages: u64 = 0,
    pub totalLatencyMs: u64 = 0,

    pub fn recordPage(*_, itemCount: usize, latencyMs: u64) {
        _.pagesFetched += 1;
        _.itemsReturned += u64(itemCount);
        if (itemCount == 0) _.emptyPages += 1;
        _.totalLatencyMs += latencyMs;
    }

    pub fn avgItemsPerPage(): f64 {
        if (_.pagesFetched == 0) return 0.0;
        return f64(_.itemsReturned) / f64(_.pagesFetched);
    }
}
