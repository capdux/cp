// Git byte-span similarity scoring (`diffcore-delta.c`) and rewrite configuration (`rewrites/mod.rs`, `rewrites/similarity.rs`).

const std = @import("std");

/// Largest similarity score representing 100% similarity (Git's `MAX_SCORE`).
pub const MAX_SIMILARITY_SCORE: u16 = 60_000;

/// Modulo constant from Git's `diffcore-delta.c` span hash reduction.
const SPAN_HASH_MOD: u32 = 107_927;

/// Maximum counted bytes per span when no newline is encountered.
const MAX_SPAN_LEN: usize = 64;

/// Git's byte-span similarity score in `0..=60000`, independent of line ordering.
pub struct Similarity {
    pub raw: u16,

    pub static fn fromScore(raw_score: u16): Similarity? {
        if (raw_score <= MAX_SIMILARITY_SCORE) {
            return Similarity { raw: raw_score };
        }
        return null;
    }

    pub static fn zero(): Similarity {
        return Similarity { raw: 0 };
    }

    pub static fn exact(): Similarity {
        return Similarity { raw: MAX_SIMILARITY_SCORE };
    }

    /// Returns the exact Git score in `0..=60000`.
    pub fn score(): u16 {
        return _.raw;
    }

    /// Returns the whole percentage (`0..=100`), rounded down like Git's diff output.
    pub fn percentage(): u8 {
        return @as(u8, @intCast(_.raw / (MAX_SIMILARITY_SCORE / 100)));
    }

    /// Returns similarity as a fraction in `0.0..=1.0`.
    pub fn fraction(): f32 {
        return @as(f32, @floatFromInt(_.raw)) / @as(f32, @floatFromInt(MAX_SIMILARITY_SCORE));
    }

    pub fn eql(other: Similarity): bool {
        return _.raw == other.raw;
    }
}

/// Determines which set of files to search for copy sources.
pub enum CopySource {
    /// Search modified and deleted files (including sources already used by renames).
    FromSetOfModifiedFiles,
    /// Search modified files as well as all files known to the source tree/index.
    FromSetOfModifiedFilesAndAllSources,

    pub static fn defaultValue(): CopySource {
        return CopySource.FromSetOfModifiedFiles;
    }
}

/// Copy detection settings (`gix_diff::rewrites::Copies`).
pub struct Copies {
    pub source: CopySource,
    /// Minimum similarity fraction in `0.0..=1.0` (`null` means exact 100% only).
    pub percentage: f32?,

    pub static fn defaultValue(): Copies {
        return Copies {
            source: CopySource.FromSetOfModifiedFiles,
            percentage: 0.5,
        };
    }

    pub fn thresholdScore(): u16 {
        if (p := _.percentage) {
            return fractionToScore(p);
        }
        return MAX_SIMILARITY_SCORE;
    }
}

/// Rename and copy tracking configuration (`gix_diff::Rewrites`).
pub struct Rewrites {
    /// If non-null, also detect copies.
    pub copies: Copies?,
    /// Minimum similarity fraction for renames (default `0.5`, matching `git diff -M50%`).
    pub percentage: f32?,
    /// Maximum files for O(N*M) fuzzy matching (default `1000`, `0` = unlimited).
    pub limit: usize,
    /// Whether empty blobs participate in rename tracking (default `false`).
    pub track_empty: bool,

    pub static fn defaultValue(): Rewrites {
        return Rewrites {
            copies: null,
            percentage: 0.5,
            limit: 1000,
            track_empty: false,
        };
    }

    pub fn thresholdScore(): u16 {
        if (p := _.percentage) {
            return fractionToScore(p);
        }
        return MAX_SIMILARITY_SCORE;
    }
}

/// Converts a `0.0..=1.0` fraction into a quantized `0..=60000` Git similarity threshold.
pub fn fractionToScore(frac: f32): u16 {
    if (frac <= 0.0) return 0;
    if (frac >= 1.0) return MAX_SIMILARITY_SCORE;
    const scaled = frac * @as(f32, @floatFromInt(MAX_SIMILARITY_SCORE));
    return @as(u16, @intFromFloat(scaled));
}

/// Statistics collected during rewrite tracking (`gix_diff::rewrites::Outcome`).
pub struct RewriteOutcome {
    pub options: Rewrites,
    pub num_similarity_checks: usize,
    pub num_similarity_checks_skipped_for_rename_tracking_due_to_limit: usize,
    pub num_similarity_checks_skipped_for_copy_tracking_due_to_limit: usize,

    pub static fn init(opts: Rewrites): RewriteOutcome {
        return RewriteOutcome {
            options: opts,
            num_similarity_checks: 0,
            num_similarity_checks_skipped_for_rename_tracking_due_to_limit: 0,
            num_similarity_checks_skipped_for_copy_tracking_due_to_limit: 0,
        };
    }
}

/// A single `(hash, total_bytes)` bucket in a `Signature`.
pub struct SpanBucket {
    pub hash: u32,
    pub byte_count: usize,
}

/// Order-independent byte-span signature matching Git's `diffcore-delta.c`.
pub struct Signature {
    /// Original byte length of the input (before CRLF normalization).
    pub orig_size: usize,
    /// Sorted list of `(span_hash, total_bytes)` pairs.
    pub spans: std.ArrayList(SpanBucket),

    pub static fn init(alloc: std.mem.Allocator, data: []const u8, is_binary: bool): !Signature {
        let counts: std.AutoHashMapUnmanaged(u32, usize) = .{};
        defer counts.deinit(alloc);

        let first: u32 = 0;
        let second: u32 = 0;
        let span_len: usize = 0;

        let idx: usize = 0;
        while (idx < data.len) {
            const byte = data[idx];
            if (!is_binary && byte == '\r' && idx + 1 < data.len && data[idx + 1] == '\n') {
                idx += 1;
                continue;
            }
            const previous = first;
            first = ((first << 7) ^ (second >> 25)) +% @as(u32, byte);
            second = (second << 7) ^ (previous >> 25);
            span_len += 1;
            if (span_len == MAX_SPAN_LEN || byte == '\n') {
                const h = (first +% (second *% 0x61)) % SPAN_HASH_MOD;
                if (ptr := counts.getPtr(h)) {
                    ptr.* += span_len;
                } else {
                    try counts.put(alloc, h, span_len);
                }
                span_len = 0;
                first = 0;
                second = 0;
            }
            idx += 1;
        }

        if (span_len != 0) {
            const h = (first +% (second *% 0x61)) % SPAN_HASH_MOD;
            if (ptr := counts.getPtr(h)) {
                ptr.* += span_len;
            } else {
                try counts.put(alloc, h, span_len);
            }
        }

        let spans = std.ArrayList(SpanBucket).empty;
        errdefer spans.deinit(alloc);
        try spans.ensureTotalCapacity(alloc, counts.count());

        let it = counts.iterator();
        while (entry := it.next()) {
            try spans.append(alloc, SpanBucket {
                hash: entry.key_ptr.*,
                byte_count: entry.value_ptr.*,
            });
        }

        sortSpanBuckets(spans.items);

        return Signature {
            orig_size: data.len,
            spans: spans,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spans.deinit(alloc);
        _.orig_size = 0;
    }

    /// Returns the original byte length of the input before CRLF normalization.
    pub fn size(): usize {
        return _.orig_size;
    }

    /// Computes symmetric byte-span similarity score in `0..=60000`.
    pub fn similarity(other: *const Signature): u16 {
        const max_size = if (_.orig_size > other.orig_size) _.orig_size else other.orig_size;
        if (max_size == 0) return 0;

        let copied: usize = 0;
        let i: usize = 0;
        let j: usize = 0;
        const a = _.spans.items;
        const b = other.spans.items;

        while (i < a.len && j < b.len) {
            if (a[i].hash < b[j].hash) {
                i += 1;
            } else if (a[i].hash > b[j].hash) {
                j += 1;
            } else {
                const shared = if (a[i].byte_count < b[j].byte_count) a[i].byte_count else b[j].byte_count;
                copied += shared;
                i += 1;
                j += 1;
            }
        }

        const scaled: u128 = @as(u128, @intCast(copied)) * @as(u128, MAX_SIMILARITY_SCORE);
        const result: u128 = scaled / @as(u128, @intCast(max_size));
        if (result > MAX_SIMILARITY_SCORE) return MAX_SIMILARITY_SCORE;
        return @as(u16, @intCast(result));
    }

    /// Returns similarity wrapped in a `Similarity` value.
    pub fn similarityScore(other: *const Signature): Similarity {
        return Similarity { raw: _.similarity(other) };
    }
}

/// Computes `Signature`-based similarity between two raw byte slices directly.
pub fn computeBytesSimilarity(
    alloc: std.mem.Allocator,
    src: []const u8,
    dst: []const u8,
    is_binary: bool,
): !Similarity {
    let sig_a = try Signature.init(alloc, src, is_binary);
    defer sig_a.deinit(alloc);
    let sig_b = try Signature.init(alloc, dst, is_binary);
    defer sig_b.deinit(alloc);
    return sig_a.similarityScore(&sig_b);
}

/// Checks whether two file sizes can possibly achieve `min_score` similarity (fast upper-bound filter).
pub fn sizeAllowsSimilarity(size_a: usize, size_b: usize, min_score: u16): bool {
    if (size_a == 0 && size_b == 0) return true;
    const min_s = if (size_a < size_b) size_a else size_b;
    const max_s = if (size_a > size_b) size_a else size_b;
    if (max_s == 0) return false;
    const max_possible: u128 = (@as(u128, @intCast(min_s)) * @as(u128, MAX_SIMILARITY_SCORE)) / @as(u128, @intCast(max_s));
    return max_possible >= @as(u128, min_score);
}

fn sortSpanBuckets(items: []SpanBucket) {
    if (items.len <= 1) return;
    // Shell sort (in-place, O(n log^2 n), zero allocations)
    let gap = items.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < items.len) {
            const key = items[i];
            let j = i;
            while (j >= gap && items[j - gap].hash > key.hash) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = key;
            i += 1;
        }
        gap /= 2;
    }
}

/// Extracts the basename (after the last `/`) from a slash-separated Git path.
pub fn pathBasename(path: []const u8): []const u8 {
    if (pos := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[pos + 1 ..];
    }
    return path;
}

/// Extracts the parent directory (before the last `/`, or `""` for root files) from a Git path.
pub fn pathDirname(path: []const u8): []const u8 {
    if (pos := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[0..pos];
    }
    return "";
}
