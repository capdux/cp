// packages/google-gax/src/pagination_ext.cp
// Extended pagination utilities (`paginationCalls/`): opaque base64 cursor tokens,
// deduplicating page merger, prefetch buffer, and pagination telemetry.

const std = @import("std");
import { ManagedVec } from "cap:col";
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
    pub items: ManagedVec<string>? = null;
    pub duplicatesSkipped: usize;
    pub pagesMerged: usize;
    pub maxItems: usize;

    pub static fn init(maxItems: usize): DeduplicatingPageMerger {
        return DeduplicatingPageMerger{
            items: null,
            duplicatesSkipped: 0,
            pagesMerged: 0,
            maxItems: maxItems,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.items != null) {
            const v = &_.items.?;
            v.deinit();
            _.items = null;
        }
    }

    pub fn contains(item: string): bool {
        if (_.items != null) {
            const v = &_.items.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i], item)) return true;
                i += 1;
            }
        }
        return false;
    }

    /// Merge a page of items, skipping duplicates and respecting `maxItems`.
    pub fn mergePage(*_, alloc: std.mem.Allocator, pageItems: []const string): usize! {
        _.pagesMerged += 1;
        let added: usize = 0;
        let i: usize = 0;
        while (i < pageItems.len) {
            const curLen: usize = if (_.items != null) (&_.items.?).length() else 0;
            if (_.maxItems > 0 && curLen >= _.maxItems) break;
            if (_.contains(pageItems[i])) {
                _.duplicatesSkipped += 1;
            } else {
                if (_.items == null) {
                    _.items = ManagedVec<string>.init(alloc);
                }
                const v = &_.items.?;
                try v.push(pageItems[i]);
                added += 1;
            }
            i += 1;
        }
        return added;
    }
}

/// Prefetch ring/queue buffering upcoming pages for smooth async iteration (`listAsync`).
pub struct PagePrefetchBuffer {
    pub queuedItems: ManagedVec<string>? = null;
    pub prefetchThreshold: usize;
    pub exhausted: bool;
    pub totalConsumed: u64;

    pub static fn init(prefetchThreshold: usize): PagePrefetchBuffer {
        return PagePrefetchBuffer{
            queuedItems: null,
            prefetchThreshold: if (prefetchThreshold > 0) prefetchThreshold else 10,
            exhausted: false,
            totalConsumed: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.queuedItems != null) {
            const v = &_.queuedItems.?;
            v.deinit();
            _.queuedItems = null;
        }
    }

    pub fn pushBatch(*_, alloc: std.mem.Allocator, batch: []const string, isLastPage: bool): void! {
        if (batch.len > 0) {
            if (_.queuedItems == null) {
                _.queuedItems = ManagedVec<string>.init(alloc);
            }
            const v = &_.queuedItems.?;
            let i: usize = 0;
            while (i < batch.len) {
                try v.push(batch[i]);
                i += 1;
            }
        }
        if (isLastPage) _.exhausted = true;
    }

    pub fn needsPrefetch(): bool {
        if (_.exhausted) return false;
        return _.bufferedCount() <= _.prefetchThreshold;
    }

    pub fn popNext(*_): string? {
        if (_.queuedItems == null) return null;
        const v = &_.queuedItems.?;
        if (v.length() == 0) return null;
        _.totalConsumed += 1;
        return v.orderedRemove(0);
    }

    pub fn bufferedCount(): usize {
        if (_.queuedItems == null) return 0;
        const v = &_.queuedItems.?;
        return v.length();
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
