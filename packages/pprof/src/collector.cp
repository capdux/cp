// 4-way set-associative HashCounter and spill-backed Collector for signal-safe profiling.
// Mirrors crates.io/pprof src/collector.rs.

const std = @import("std");
import { UnresolvedFrames } from "./frames.cp";

pub const DEFAULT_BUCKETS: usize = 256;
pub const BUCKETS_ASSOCIATIVITY: usize = 4;

/// A single counted entry stored in a HashCounter bucket or spill buffer.
pub struct Entry {
    pub item: UnresolvedFrames;
    pub count: isize;

    pub static fn init(item: UnresolvedFrames, count: isize): Entry {
        return Entry{ .item = item, .count = count };
    }

    pub static fn empty(): Entry {
        return Entry{
            .item = UnresolvedFrames.empty(),
            .count = 0,
        };
    }

    pub fn isOccupied(): bool {
        return _.count != 0;
    }
}

/// 4-way set-associative bucket matching upstream `pprof::collector::Bucket`.
pub struct Bucket {
    pub length: usize;
    pub entries: [BUCKETS_ASSOCIATIVITY]Entry;

    pub static fn empty(): Bucket {
        return Bucket{
            .length = 0,
            .entries = [Entry.empty(), Entry.empty(), Entry.empty(), Entry.empty()],
        };
    }

    /// Adds `count` to an existing matching entry, or inserts into a free slot.
    /// If the bucket is full, evicts the least-frequently-sampled entry and returns it!
    pub fn add(*_, key: UnresolvedFrames, count: isize): Entry? {
        // 1. Check existing slots
        let i: usize = 0;
        while (i < _.length) : (i += 1) {
            if (_.entries[i].item.eql(key)) {
                _.entries[i].count += count;
                return null;
            }
        }
        // 2. Insert into free slot if space remains
        if (_.length < BUCKETS_ASSOCIATIVITY) {
            _.entries[_.length] = Entry.init(key, count);
            _.length += 1;
            return null;
        }
        // 3. Evict minimum-count slot (LFU eviction matching pprof-rs)
        let minIdx: usize = 0;
        let minCount = _.entries[0].count;
        let j: usize = 1;
        while (j < BUCKETS_ASSOCIATIVITY) : (j += 1) {
            if (_.entries[j].count < minCount) {
                minCount = _.entries[j].count;
                minIdx = j;
            }
        }
        const evicted = _.entries[minIdx];
        _.entries[minIdx] = Entry.init(key, count);
        return evicted;
    }

    pub fn clear(*_) {
        _.length = 0;
        let i: usize = 0;
        while (i < BUCKETS_ASSOCIATIVITY) : (i += 1) {
            _.entries[i] = Entry.empty();
        }
    }
}

/// Set-associative hash table for aggregating stack samples with bounded memory.
pub struct HashCounter {
    allocator: std.mem.Allocator;
    buckets: []Bucket;
    pub bucketMask: usize;
    pub totalAdded: usize;
    pub evictionCount: usize;

    pub static fn init(allocator: std.mem.Allocator, numBuckets: usize): !HashCounter {
        // Round up to power of two (minimum 16)
        let n: usize = 16;
        while (n < numBuckets) {
            n *= 2;
        }
        let buckets = try unsafe { allocator.alloc(Bucket, n) };
        let i: usize = 0;
        while (i < n) : (i += 1) {
            buckets[i] = Bucket.empty();
        }
        return HashCounter{
            .allocator = allocator,
            .buckets = buckets,
            .bucketMask = n - 1,
            .totalAdded = 0,
            .evictionCount = 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buckets); }
    }

    /// Adds a sample with `count` and returns an evicted Entry if the bucket overflowed.
    pub fn add(*_, key: UnresolvedFrames, count: isize): Entry? {
        const h = key.hash64();
        const idx = @as(usize, @truncate(h)) & _.bucketMask;
        _.totalAdded += 1;
        const evicted = _.buckets[idx].add(key, count);
        if (evicted != null) {
            _.evictionCount += 1;
        }
        return evicted;
    }

    pub fn bucketCount(): usize {
        return _.buckets.len;
    }

    pub fn activeEntries(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.buckets.len) : (i += 1) {
            total += _.buckets[i].length;
        }
        return total;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.len) : (i += 1) {
            _.buckets[i].clear();
        }
        _.totalAdded = 0;
        _.evictionCount = 0;
    }

    /// Collects all active entries in the HashCounter into `out`.
    pub fn collectInto(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(Entry)): !void {
        let i: usize = 0;
        while (i < _.buckets.len) : (i += 1) {
            const b = _.buckets[i];
            let j: usize = 0;
            while (j < b.length) : (j += 1) {
                if (b.entries[j].count != 0) {
                    try out.append(allocator, b.entries[j]);
                }
            }
        }
    }
}

/// Spill storage for evicted HashCounter entries (mirrors `TempFdArray`).
pub struct SpillBuffer {
    allocator: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(Entry);

    pub static fn init(allocator: std.mem.Allocator): SpillBuffer {
        return SpillBuffer{
            .allocator = allocator,
            .entries = std.ArrayListUnmanaged(Entry).empty,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn push(*_, entry: Entry): !void {
        try _.entries.append(_.allocator, entry);
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }
}

/// Two-tier sample collector combining fast set-associative HashCounter with lossless SpillBuffer.
pub struct Collector {
    allocator: std.mem.Allocator;
    pub counter: HashCounter;
    pub spill: SpillBuffer;

    pub static fn init(allocator: std.mem.Allocator): !Collector {
        return Collector.initWithBuckets(allocator, DEFAULT_BUCKETS);
    }

    pub static fn initWithBuckets(allocator: std.mem.Allocator, bucketCount: usize): !Collector {
        let hc = try HashCounter.init(allocator, bucketCount);
        return Collector{
            .allocator = allocator,
            .counter = hc,
            .spill = SpillBuffer.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.counter.deinit();
        _.spill.deinit();
    }

    /// Records `count` occurrences of `frames` (spilling evicted entries losslessly).
    pub fn add(*_, frames: UnresolvedFrames, count: isize): !void {
        if (evicted := _.counter.add(frames, count)) {
            try _.spill.push(evicted);
        }
    }

    /// Aggregates all entries from both HashCounter and SpillBuffer, merging identical stacks.
    pub fn mergeAll(allocator: std.mem.Allocator): ![]Entry {
        let raw = std.ArrayListUnmanaged(Entry).empty;
        defer raw.deinit(allocator);
        try _.counter.collectInto(allocator, &raw);
        try raw.appendSlice(allocator, _.spill.entries.items);

        let merged = std.ArrayListUnmanaged(Entry).empty;
        errdefer merged.deinit(allocator);

        let i: usize = 0;
        while (i < raw.items.len) : (i += 1) {
            const e = raw.items[i];
            if (e.count == 0) {
                continue;
            }
            let found = false;
            let j: usize = 0;
            while (j < merged.items.len) : (j += 1) {
                if (merged.items[j].item.eql(e.item)) {
                    merged.items[j].count += e.count;
                    found = true;
                    break;
                }
            }
            if (!found) {
                try merged.append(allocator, e);
            }
        }
        return merged.toOwnedSlice(allocator);
    }

    pub fn totalSamples(): isize {
        let total: isize = 0;
        let i: usize = 0;
        while (i < _.counter.buckets.len) : (i += 1) {
            const b = _.counter.buckets[i];
            let j: usize = 0;
            while (j < b.length) : (j += 1) {
                total += b.entries[j].count;
            }
        }
        let k: usize = 0;
        while (k < _.spill.entries.items.len) : (k += 1) {
            total += _.spill.entries.items[k].count;
        }
        return total;
    }

    pub fn clear(*_) {
        _.counter.clear();
        _.spill.clear();
    }
}
