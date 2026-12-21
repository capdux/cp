// lzma-rust2/src/lz_decoder.cp
// Sliding-window LZ ring-buffer decoder matching crates.io/lzma-rust2@0.26.0 (src/lz/lz_decoder.rs).
// Provides lazy geometric window growth, preset dictionary loading, overlapping RLE match
// repetition, pending match continuation, speculative rollback/commit, and history inspection.

const std = @import("std");
import { LzmaErrorSet } from "./error.cp";
import { DICT_SIZE_MIN, DICT_SIZE_MAX } from "./state.cp";

/// Minimum allocation increment when lazily growing the sliding-window buffer.
pub const LZ_MIN_GROWTH: usize = 64 * 1024;

/// Default maximum bytes drained in a single streaming flush pass.
pub const LZ_DEFAULT_DRAIN_MAX: usize = 4096;

/// Maximum bytes backed up for a single speculative decode pass.
pub const LZ_SPEC_OUTPUT_MAX: usize = 4096;

/// Maximum addressable dictionary size on 64-bit platforms (2 GiB - 16).
pub const LZ_MAX_ALLOC_SIZE: usize = 0x7FFFFFF0;

/// Rounds `dict_size` up to a 16-byte boundary with a minimum of `DICT_SIZE_MIN` (4096).
pub fn normalizeDictSize(dict_size: u32): !u32 {
    if (dict_size > DICT_SIZE_MAX) {
        return LzmaErrorSet.DictSizeTooLarge;
    }
    const clamped: u32 = if (dict_size < DICT_SIZE_MIN) DICT_SIZE_MIN else dict_size;
    if (clamped >= 0xFFFFFFF0) {
        return 0xFFFFFFF0;
    }
    return (clamped + 15) & ~@as(u32, 15);
}

/// Validates that `dict_size` is within `[DICT_SIZE_MIN, DICT_SIZE_MAX]`.
pub fn validateDictSize(dict_size: u32): !void {
    if (dict_size < DICT_SIZE_MIN) {
        return LzmaErrorSet.DictSizeTooSmall;
    }
    if (dict_size > DICT_SIZE_MAX) {
        return LzmaErrorSet.DictSizeTooLarge;
    }
}

/// Estimates the dictionary memory usage in KiB (matching upstream `get_dict_size / 1024`).
pub fn estimateDictMemoryKb(dict_size: u32): !u32 {
    const norm = try normalizeDictSize(dict_size);
    return norm / 1024;
}

/// Snapshot of `LzDecoder` state saved before a speculative decode pass so the
/// pass can be rolled back without losing live history bytes.
pub struct LzSpeculation {
    pub pos: usize,
    pub full: usize,
    pub limit: usize,
    pub pending_len: usize,
    pub pending_dist: usize,
    pub total_written: u64,
    pub saved: []u8?,

    pub static fn initEmpty(
        pos: usize,
        full: usize,
        limit: usize,
        pending_len: usize,
        pending_dist: usize,
        total_written: u64,
    ): LzSpeculation {
        return LzSpeculation {
            pos: pos,
            full: full,
            limit: limit,
            pending_len: pending_len,
            pending_dist: pending_dist,
            total_written: total_written,
            saved: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.saved) {
            if (s.len > 0) {
                unsafe { allocator.free(s); }
            }
        }
        _.saved = null;
    }

    pub fn savedLen(): usize {
        if (s := _.saved) {
            return s.len;
        }
        return 0;
    }
}

/// Diagnostic snapshot of the ring-buffer decoder's current state and counters.
pub struct LzWindowStats {
    pub buf_size: usize,
    pub allocated_len: usize,
    pub start: usize,
    pub pos: usize,
    pub full: usize,
    pub limit: usize,
    pub pending_len: usize,
    pub pending_dist: usize,
    pub unflushed_bytes: usize,
    pub available_space: usize,
    pub total_written: u64,
    pub total_flushed: u64,
    pub wrap_count: u64,
    pub has_wrapped: bool,
}

/// Result returned by partial uncompressed copy operations.
pub struct LzCopyResult {
    pub copied: usize,
    pub remaining: usize,
    pub wrapped: bool,
}

/// Result returned by history match comparisons.
pub struct LzHistoryMatch {
    pub matched_len: usize,
    pub exact: bool,
}

/// Ring-buffer LZ sliding-window decoder (`lzma_rust2::lz::LzDecoder`).
///
/// The backing buffer grows lazily up to `buf_size` so small streams with large
/// declared dictionaries do not waste memory up front. Unwritten positions
/// logically read as zero.
pub struct LzDecoder {
    pub allocator: std.mem.Allocator,
    pub buf: []u8,
    pub buf_size: usize,
    pub start: usize,
    pub pos: usize,
    pub full: usize,
    pub limit: usize,
    pub pending_len: usize,
    pub pending_dist: usize,
    pub allocated: bool,
    pub spec_end: usize?,
    pub total_written: u64,
    pub total_flushed: u64,
    pub wrap_count: u64,

    /// Creates a new `LzDecoder` with dictionary capacity `dict_size` and optional `preset_dict`.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: usize,
        preset_dict: ([]const u8)?,
    ): !LzDecoder {
        const effective_size: usize = if (dict_size == 0) DICT_SIZE_MIN as usize else dict_size;
        const empty_buf = unsafe { allocator.alloc(u8, 0) } catch return LzmaErrorSet.OutOfMemory;
        let lz = LzDecoder {
            allocator: allocator,
            buf: empty_buf,
            buf_size: effective_size,
            start: 0,
            pos: 0,
            full: 0,
            limit: 0,
            pending_len: 0,
            pending_dist: 0,
            allocated: false,
            spec_end: null,
            total_written: 0,
            total_flushed: 0,
            wrap_count: 0,
        };
        if (preset := preset_dict) {
            try lz.setPresetDict(preset);
        }
        return lz;
    }

    /// Creates a new `LzDecoder` without a preset dictionary.
    pub static fn initEmpty(allocator: std.mem.Allocator, dict_size: usize): !LzDecoder {
        return LzDecoder.init(allocator, dict_size, null);
    }

    /// Releases the ring-buffer allocation.
    pub fn deinit(*_) {
        if (_.buf.len > 0) {
            unsafe { _.allocator.free(_.buf); }
            _.buf = _.buf[0..0];
        }
        _.start = 0;
        _.pos = 0;
        _.full = 0;
        _.limit = 0;
        _.pending_len = 0;
        _.pending_dist = 0;
        _.allocated = false;
        _.spec_end = null;
    }

    /// Validates that `buf_size` is allocatable and marks the decoder ready for decoding.
    pub fn ensureCapacity(*_): !void {
        if (_.allocated) {
            return;
        }
        if (_.buf_size > LZ_MAX_ALLOC_SIZE) {
            return LzmaErrorSet.OutOfMemory;
        }
        _.allocated = true;
    }

    /// Ensures `buf[0..len]` is addressable, growing geometrically up to `buf_size`.
    pub fn growTo(*_, len: usize): !void {
        if (len <= _.buf.len) {
            return;
        }
        try _.growSlow(len);
    }

    fn growSlow(*_, len: usize): !void {
        if (len > _.buf_size) {
            return LzmaErrorSet.OutOfMemory;
        }
        let target: usize = len;
        const doubled: usize = if (_.buf.len > LZ_MAX_ALLOC_SIZE / 2) _.buf_size else _.buf.len * 2;
        if (doubled > target) {
            target = doubled;
        }
        if (LZ_MIN_GROWTH > target) {
            target = LZ_MIN_GROWTH;
        }
        if (target > _.buf_size) {
            target = _.buf_size;
        }
        const old_len = _.buf.len;
        if (old_len == 0) {
            const mem = unsafe { _.allocator.alloc(u8, target) } catch return LzmaErrorSet.OutOfMemory;
            @memset(mem, 0);
            _.buf = mem;
        } else {
            const mem = unsafe { _.allocator.realloc(_.buf, target) } catch return LzmaErrorSet.OutOfMemory;
            @memset(mem[old_len..target], 0);
            _.buf = mem;
        }
    }

    /// Loads `preset` into the dictionary window, keeping the trailing `min(preset.len, buf_size)` bytes.
    pub fn setPresetDict(*_, preset: []const u8): !void {
        if (preset.len == 0) {
            return;
        }
        const copy_len: usize = if (preset.len < _.buf_size) preset.len else _.buf_size;
        const src_start: usize = preset.len - copy_len;
        try _.growTo(copy_len);
        @memcpy(_.buf[0..copy_len], preset[src_start..preset.len]);
        _.pos = copy_len;
        _.full = copy_len;
        _.start = copy_len;
        _.limit = copy_len;
        _.pending_len = 0;
        _.pending_dist = 0;
        if (_.pos == _.buf_size) {
            _.pos = 0;
            _.start = 0;
            _.limit = 0;
            _.wrap_count += 1;
        }
    }

    /// Resets the dictionary state for a new stream or LZMA2 dictionary-reset chunk.
    /// Keeps the allocated buffer to avoid re-allocation overhead.
    pub fn reset(*_) {
        _.start = 0;
        _.pos = 0;
        _.full = 0;
        _.limit = 0;
        _.pending_len = 0;
        _.pending_dist = 0;
        _.spec_end = null;
        // `getByte(0)` at position 0 reads `buf[buf_size - 1]`. Clear it if allocated.
        if (_.buf.len == _.buf_size and _.buf_size > 0) {
            _.buf[_.buf_size - 1] = 0;
        }
    }

    /// Resets the dictionary and zeroes the entire allocated backing buffer.
    pub fn resetZeroed(*_) {
        _.reset();
        if (_.buf.len > 0) {
            @memset(_.buf, 0);
        }
        _.total_written = 0;
        _.total_flushed = 0;
        _.wrap_count = 0;
    }

    /// Sets the write limit to `min(pos + out_max, buf_size)` and grows the backing buffer.
    pub fn setLimit(*_, out_max: usize): !void {
        let new_limit: usize = _.buf_size;
        if (out_max < _.buf_size - _.pos) {
            new_limit = _.pos + out_max;
        }
        if (se := _.spec_end) {
            if (new_limit > se) {
                new_limit = se;
            }
        }
        _.limit = new_limit;
        try _.growTo(_.limit);
    }

    /// Sets the write limit clamped by both `out_max` and `max_cap`.
    pub fn setLimitClamped(*_, out_max: usize, max_cap: usize): !void {
        const eff: usize = if (out_max < max_cap) out_max else max_cap;
        try _.setLimit(eff);
    }

    /// Returns `true` if `pos < limit` (the decoder may emit more bytes before flushing).
    pub fn hasSpace(): bool {
        return _.pos < _.limit;
    }

    /// Returns `true` if a match repetition was truncated by `limit` and still has pending bytes.
    pub fn hasPending(): bool {
        return _.pending_len > 0;
    }

    /// Returns `true` if there are decoded bytes waiting to be flushed (`pos > start`).
    pub fn hasOutput(): bool {
        return _.pos > _.start;
    }

    /// Returns `true` if the ring buffer has filled to capacity at least once.
    pub fn isFull(): bool {
        return _.full == _.buf_size;
    }

    /// Returns `true` if the ring buffer has wrapped around at least once.
    pub fn hasWrapped(): bool {
        return _.wrap_count > 0;
    }

    /// Returns the current write position within the ring buffer.
    pub fn getPos(): usize {
        return _.pos;
    }

    /// Returns the start offset of unflushed bytes.
    pub fn getStart(): usize {
        return _.start;
    }

    /// Returns the high-water mark of valid history bytes (up to `buf_size`).
    pub fn getFull(): usize {
        return _.full;
    }

    /// Returns the current write limit within the ring buffer.
    pub fn getLimit(): usize {
        return _.limit;
    }

    /// Returns the configured dictionary capacity in bytes.
    pub fn getDictSize(): usize {
        return _.buf_size;
    }

    /// Returns the currently allocated backing buffer length in bytes.
    pub fn getAllocatedLen(): usize {
        return _.buf.len;
    }

    /// Returns the number of pending match-repeat bytes remaining.
    pub fn getPendingLen(): usize {
        return _.pending_len;
    }

    /// Returns the distance of the pending match repeat.
    pub fn getPendingDist(): usize {
        return _.pending_dist;
    }

    /// Returns how many bytes can be written before reaching the end of the ring buffer
    /// (or the active speculation boundary).
    pub fn availableSpace(): usize {
        let end_bound: usize = _.buf_size;
        if (se := _.spec_end) {
            end_bound = se;
        }
        if (end_bound <= _.pos) return 0;
        return end_bound - _.pos;
    }

    /// Returns how many bytes can be written before reaching `limit`.
    pub fn spaceUntilLimit(): usize {
        if (_.limit <= _.pos) return 0;
        return _.limit - _.pos;
    }

    /// Returns the number of decoded bytes currently waiting to be flushed.
    pub fn unflushedCount(): usize {
        if (_.pos <= _.start) return 0;
        return _.pos - _.start;
    }

    /// Returns a diagnostic snapshot of the window state.
    pub fn stats(): LzWindowStats {
        return LzWindowStats {
            buf_size: _.buf_size,
            allocated_len: _.buf.len,
            start: _.start,
            pos: _.pos,
            full: _.full,
            limit: _.limit,
            pending_len: _.pending_len,
            pending_dist: _.pending_dist,
            unflushed_bytes: _.unflushedCount(),
            available_space: _.availableSpace(),
            total_written: _.total_written,
            total_flushed: _.total_flushed,
            wrap_count: _.wrap_count,
            has_wrapped: _.wrap_count > 0,
        };
    }

    /// Computes the physical ring-buffer index for a byte `dist` positions before `pos`
    /// (`dist == 0` refers to the most recently written byte).
    pub fn ringOffset(dist: usize): usize? {
        if (_.buf_size == 0) return null;
        if (dist >= _.buf_size) return null;
        if (dist >= _.pos) {
            return _.buf_size + _.pos - dist - 1;
        }
        return _.pos - dist - 1;
    }

    /// Returns the byte at `dist` positions before the current write position (`dist == 0` is
    /// the previous byte). Returns `0` for unwritten positions (matching LZMA specification).
    pub fn getByte(dist: usize): u8 {
        if (_.buf.len == 0) return 0;
        let offset: usize = 0;
        if (dist >= _.pos) {
            const needed = dist + 1;
            if (_.buf_size + _.pos < needed) return 0;
            offset = _.buf_size + _.pos - needed;
        } else {
            offset = _.pos - dist - 1;
        }
        if (offset >= _.buf.len) return 0;
        return _.buf[offset];
    }

    /// Bounds-checked variant of `getByte` that rejects distances exceeding `full`.
    pub fn getByteChecked(dist: usize): !u8 {
        if (dist >= _.full) {
            return LzmaErrorSet.CorruptInput;
        }
        return _.getByte(dist);
    }

    /// Returns the most recently written byte, or `0` if no bytes have been written.
    pub fn peekLastByte(): u8 {
        return _.getByte(0);
    }

    /// Writes a single literal byte at `pos` and advances `pos` / `full`.
    /// Caller must ensure `hasSpace()` is true (or `pos < buf.len`).
    pub fn putByte(*_, b: u8) {
        _.buf[_.pos] = b;
        _.pos += 1;
        _.total_written += 1;
        if (_.full < _.pos) {
            _.full = _.pos;
        }
    }

    /// Bounds-checked variant of `putByte` that grows the buffer if needed.
    pub fn putByteChecked(*_, b: u8): !void {
        if (_.pos >= _.buf_size) {
            return LzmaErrorSet.BufferTooSmall;
        }
        if (_.pos >= _.buf.len) {
            try _.growTo(_.pos + 1);
        }
        _.buf[_.pos] = b;
        _.pos += 1;
        _.total_written += 1;
        if (_.full < _.pos) {
            _.full = _.pos;
        }
    }

    /// Writes a slice of literal bytes into the window, clamping to available space.
    pub fn putSlice(*_, data: []const u8): !usize {
        const space = _.availableSpace();
        const n: usize = if (data.len < space) data.len else space;
        if (n == 0) return 0;
        try _.growTo(_.pos + n);
        @memcpy(_.buf[_.pos.._.pos + n], data[0..n]);
        _.pos += n;
        _.total_written += n as u64;
        if (_.full < _.pos) {
            _.full = _.pos;
        }
        return n;
    }

    /// Repeats `len` bytes starting at `dist` bytes before `pos` (`dist == 0` repeats the
    /// immediately preceding byte, supporting overlapping RLE copies).
    ///
    /// If `len` exceeds `limit - pos`, writes as many bytes as fit and saves the remainder
    /// in `pending_len` / `pending_dist` for `repeatPending()`.
    pub fn repeat(*_, dist: usize, len: usize): !void {
        if (dist >= _.full) {
            return LzmaErrorSet.CorruptInput;
        }
        const avail: usize = if (_.limit > _.pos) _.limit - _.pos else 0;
        let left: usize = if (avail < len) avail else len;
        _.pending_len = len - left;
        _.pending_dist = dist;

        if (left == 0) {
            return;
        }

        if (_.pos + left > _.buf.len) {
            try _.growTo(_.pos + left);
        }

        let back: usize = 0;
        if (_.pos < dist + 1) {
            // Distance wraps around to the tail of the cyclic dictionary buffer.
            back = _.buf_size + _.pos - dist - 1;
            const tail_avail = _.buf_size - back;
            const copy_size: usize = if (tail_avail < left) tail_avail else left;
            // Source range [back..back + copy_size] cannot overlap destination [pos..pos + copy_size]
            // because pos < dist + 1 implies pos + copy_size <= back when dist < buf_size.
            // Use byte-wise copy if ranges could touch, otherwise @memcpy.
            if (_.pos + copy_size <= back or back + copy_size <= _.pos) {
                @memcpy(_.buf[_.pos.._.pos + copy_size], _.buf[back..back + copy_size]);
            } else {
                let k: usize = 0;
                while (k < copy_size) {
                    _.buf[_.pos + k] = _.buf[back + k];
                    k += 1;
                }
            }
            _.pos += copy_size;
            _.total_written += copy_size as u64;
            back = 0;
            left -= copy_size;
            if (left == 0) {
                if (_.full < _.pos) {
                    _.full = _.pos;
                }
                return;
            }
        } else {
            back = _.pos - dist - 1;
        }

        if (dist >= left) {
            // Non-overlapping forward copy: safe to use @memcpy.
            @memcpy(_.buf[_.pos.._.pos + left], _.buf[back..back + left]);
            _.pos += left;
            _.total_written += left as u64;
        } else {
            // Overlapping RLE copy: exponentially double copied span using non-overlapping chunks.
            while (left > 0) {
                const span = _.pos - back;
                const copy_size: usize = if (left < span) left else span;
                @memcpy(_.buf[_.pos.._.pos + copy_size], _.buf[back..back + copy_size]);
                _.pos += copy_size;
                _.total_written += copy_size as u64;
                left -= copy_size;
            }
        }

        if (_.full < _.pos) {
            _.full = _.pos;
        }
    }

    /// Resumes any pending match repetition left over from a previous `repeat()` call.
    pub fn repeatPending(*_): !void {
        if (_.pending_len > 0) {
            const d = _.pending_dist;
            const l = _.pending_len;
            try _.repeat(d, l);
        }
    }

    /// Copies up to `min(len, buf_size - pos)` uncompressed bytes from `src` into the window.
    /// Returns the number of bytes copied.
    pub fn copyUncompressed(*_, src: []const u8, len: usize): !usize {
        if (src.len < len) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const avail = _.buf_size - _.pos;
        const copy_size: usize = if (avail < len) avail else len;
        if (copy_size == 0) return 0;
        try _.growTo(_.pos + copy_size);
        @memcpy(_.buf[_.pos.._.pos + copy_size], src[0..copy_size]);
        _.pos += copy_size;
        _.total_written += copy_size as u64;
        if (_.full < _.pos) {
            _.full = _.pos;
        }
        return copy_size;
    }

    /// Copies up to `min(data.len, buf_size - pos)` bytes from `data` into the window.
    pub fn copyUncompressedSlice(*_, data: []const u8): !usize {
        const avail = _.buf_size - _.pos;
        const copy_size: usize = if (avail < data.len) avail else data.len;
        if (copy_size == 0) return 0;
        try _.growTo(_.pos + copy_size);
        @memcpy(_.buf[_.pos.._.pos + copy_size], data[0..copy_size]);
        _.pos += copy_size;
        _.total_written += copy_size as u64;
        if (_.full < _.pos) {
            _.full = _.pos;
        }
        return copy_size;
    }

    /// Copies uncompressed data and reports copied count, remaining count, and wrap status.
    pub fn copyUncompressedPartial(*_, data: []const u8): !LzCopyResult {
        const copied = try _.copyUncompressedSlice(data);
        return LzCopyResult {
            copied: copied,
            remaining: data.len - copied,
            wrapped: _.pos == _.buf_size,
        };
    }

    /// Starts a speculative decode pass that may write at most `max_output` bytes.
    /// Saves overwritten live history bytes if the dictionary has already wrapped.
    pub fn beginSpeculation(*_, max_output: usize): !LzSpeculation {
        const rem_buf = _.buf_size - _.pos;
        const clamped_out: usize = if (max_output < rem_buf) max_output else rem_buf;
        const end = _.pos + clamped_out;

        let spec = LzSpeculation.initEmpty(
            _.pos,
            _.full,
            _.limit,
            _.pending_len,
            _.pending_dist,
            _.total_written,
        );

        if (_.full == _.buf_size and end > _.pos) {
            const backup_len = end - _.pos;
            const saved_buf = unsafe { _.allocator.alloc(u8, backup_len) } catch return LzmaErrorSet.OutOfMemory;
            @memcpy(saved_buf, _.buf[_.pos..end]);
            spec.saved = saved_buf;
        }

        _.spec_end = end;
        return spec;
    }

    /// Commits a speculative decode pass, releasing its saved history backup.
    pub fn commitSpeculation(*_, spec: *LzSpeculation) {
        spec.deinit(_.allocator);
        _.spec_end = null;
    }

    /// Rolls back a speculative decode pass, restoring positions and overwritten history bytes.
    pub fn rollbackSpeculation(*_, spec: *LzSpeculation) {
        _.pos = spec.pos;
        _.full = spec.full;
        _.limit = spec.limit;
        _.pending_len = spec.pending_len;
        _.pending_dist = spec.pending_dist;
        _.total_written = spec.total_written;
        if (s := spec.saved) {
            if (s.len > 0) {
                @memcpy(_.buf[spec.pos..spec.pos + s.len], s);
            }
        }
        spec.deinit(_.allocator);
        _.spec_end = null;
    }

    /// Flushes all unflushed decoded bytes (`buf[start..pos]`) into `out[out_off..]`.
    /// Wraps `pos` back to `0` when it reaches `buf_size`. Returns the number of bytes copied.
    pub fn flush(*_, out: []u8, out_off: usize): !usize {
        const copy_size: usize = if (_.pos > _.start) _.pos - _.start else 0;
        const src_start = _.start;

        if (_.pos == _.buf_size) {
            _.pos = 0;
            _.wrap_count += 1;
        }

        if (copy_size > 0) {
            if (src_start + copy_size > _.buf.len) {
                return LzmaErrorSet.InvalidData;
            }
            if (out_off + copy_size > out.len) {
                return LzmaErrorSet.BufferTooSmall;
            }
            @memcpy(out[out_off..out_off + copy_size], _.buf[src_start..src_start + copy_size]);
            _.total_flushed += copy_size as u64;
        }

        _.start = _.pos;
        return copy_size;
    }

    /// Flushes up to `out.len` unflushed bytes into `out` without failing if `out` is smaller
    /// than the available unflushed data. Wraps `pos` and `start` when fully drained at `buf_size`.
    pub fn flushPartial(*_, out: []u8): usize {
        const available: usize = if (_.pos > _.start) _.pos - _.start else 0;
        const copy_size: usize = if (available < out.len) available else out.len;
        if (copy_size > 0) {
            @memcpy(out[0..copy_size], _.buf[_.start.._.start + copy_size]);
            _.start += copy_size;
            _.total_flushed += copy_size as u64;
        }
        if (_.start == _.pos and _.pos == _.buf_size) {
            _.pos = 0;
            _.start = 0;
            _.wrap_count += 1;
        }
        return copy_size;
    }

    /// Appends all unflushed bytes to `list` using `list_alloc` and advances `start` (wrapping if full).
    pub fn flushToList(
        *_,
        list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
    ): !usize {
        const copy_size: usize = if (_.pos > _.start) _.pos - _.start else 0;
        const src_start = _.start;

        if (_.pos == _.buf_size) {
            _.pos = 0;
            _.wrap_count += 1;
        }

        if (copy_size > 0) {
            if (src_start + copy_size > _.buf.len) {
                return LzmaErrorSet.InvalidData;
            }
            list.appendSlice(list_alloc, _.buf[src_start..src_start + copy_size]) catch return LzmaErrorSet.OutOfMemory;
            _.total_flushed += copy_size as u64;
        }

        _.start = _.pos;
        return copy_size;
    }

    /// Appends up to `max_bytes` unflushed bytes to `list` using `list_alloc`.
    pub fn flushToListLimit(
        *_,
        list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
        max_bytes: usize,
    ): !usize {
        const available: usize = if (_.pos > _.start) _.pos - _.start else 0;
        const copy_size: usize = if (available < max_bytes) available else max_bytes;
        if (copy_size > 0) {
            list.appendSlice(list_alloc, _.buf[_.start.._.start + copy_size]) catch return LzmaErrorSet.OutOfMemory;
            _.start += copy_size;
            _.total_flushed += copy_size as u64;
        }
        if (_.start == _.pos and _.pos == _.buf_size) {
            _.pos = 0;
            _.start = 0;
            _.wrap_count += 1;
        }
        return copy_size;
    }

    /// Flushes all unflushed bytes into a newly allocated owned slice.
    pub fn flushAllAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const copy_size: usize = if (_.pos > _.start) _.pos - _.start else 0;
        const out = unsafe { allocator.alloc(u8, copy_size) } catch return LzmaErrorSet.OutOfMemory;
        errdefer { unsafe { allocator.free(out); } }
        * = try _.flush(out, 0);
        return out;
    }

    /// Discards all unflushed bytes without copying them out.
    pub fn discardOutput(*_): usize {
        const discarded: usize = if (_.pos > _.start) _.pos - _.start else 0;
        if (_.pos == _.buf_size) {
            _.pos = 0;
            _.wrap_count += 1;
        }
        _.start = _.pos;
        return discarded;
    }

    /// Reads `out.len` bytes from sliding-window history starting at `dist` bytes back from `pos`
    /// (`dist == 0` starts at the last written byte and reads forward in time, wrapping as needed).
    /// Returns the number of bytes actually copied (clamped to available history).
    pub fn readHistory(dist: usize, out: []u8): usize {
        if (out.len == 0 or _.full == 0 or dist >= _.full) {
            return 0;
        }
        const max_avail = dist + 1;
        const to_read: usize = if (out.len < max_avail) out.len else max_avail;
        let i: usize = 0;
        while (i < to_read) {
            out[i] = _.getByte(dist - i);
            i += 1;
        }
        return to_read;
    }

    /// Exports the most recent `min(max_bytes, full)` bytes of sliding-window history
    /// in chronological order (oldest first, newest last) as a newly allocated slice.
    /// Useful for chaining a preset dictionary into a subsequent decoder.
    pub fn copyHistoryAlloc(allocator: std.mem.Allocator, max_bytes: usize): ![]u8 {
        const total: usize = if (max_bytes < _.full) max_bytes else _.full;
        const out = unsafe { allocator.alloc(u8, total) } catch return LzmaErrorSet.OutOfMemory;
        if (total == 0) return out;

        if (total <= _.pos) {
            // Entire requested history lies contiguously before `pos`.
            const src_start = _.pos - total;
            @memcpy(out, _.buf[src_start.._.pos]);
        } else {
            // History wraps around: first take tail of ring buffer, then [0..pos].
            const tail_len = total - _.pos;
            const tail_start = _.buf_size - tail_len;
            @memcpy(out[0..tail_len], _.buf[tail_start.._.buf_size]);
            if (_.pos > 0) {
                @memcpy(out[tail_len..total], _.buf[0.._.pos]);
            }
        }
        return out;
    }

    /// Compares `expected` against the sliding-window history starting at `dist` bytes back.
    pub fn compareHistory(dist: usize, expected: []const u8): LzHistoryMatch {
        if (expected.len == 0) {
            return LzHistoryMatch { matched_len: 0, exact: true };
        }
        if (_.full == 0 or dist >= _.full) {
            return LzHistoryMatch { matched_len: 0, exact: false };
        }
        let matched: usize = 0;
        const max_len: usize = if (expected.len <= dist + 1) expected.len else dist + 1;
        while (matched < max_len) {
            const hist_byte = _.getByte(dist - matched);
            if (hist_byte != expected[matched]) {
                break;
            }
            matched += 1;
        }
        return LzHistoryMatch {
            matched_len: matched,
            exact: matched == expected.len,
        };
    }

    /// Counts the longest common prefix between two distances in the sliding window
    /// (up to `max_len` bytes). Useful for debugging and verifying match correctness.
    pub fn commonPrefixLen(dist_a: usize, dist_b: usize, max_len: usize): usize {
        if (_.full == 0 or dist_a >= _.full or dist_b >= _.full) {
            return 0;
        }
        let limit_len = max_len;
        if (dist_a + 1 < limit_len) limit_len = dist_a + 1;
        if (dist_b + 1 < limit_len) limit_len = dist_b + 1;
        let n: usize = 0;
        while (n < limit_len) {
            if (_.getByte(dist_a - n) != _.getByte(dist_b - n)) {
                break;
            }
            n += 1;
        }
        return n;
    }

    /// Searches backward through the sliding window (up to `max_search` bytes) for the
    /// most recent occurrence of `needle_byte`, returning its 0-based distance if found.
    pub fn findLastByte(needle_byte: u8, max_search: usize): usize? {
        const bound: usize = if (max_search < _.full) max_search else _.full;
        let d: usize = 0;
        while (d < bound) {
            if (_.getByte(d) == needle_byte) {
                return d;
            }
            d += 1;
        }
        return null;
    }
}

/// Sequential read-only cursor over the chronological history of an `LzDecoder`.
pub struct LzHistoryReader {
    pub lz: *const LzDecoder,
    pub total: usize,
    pub cursor: usize,

    /// Creates a history reader covering the most recent `min(max_bytes, lz.full)` bytes.
    pub static fn init(lz: *const LzDecoder, max_bytes: usize): LzHistoryReader {
        const total: usize = if (max_bytes < lz.full) max_bytes else lz.full;
        return LzHistoryReader {
            lz: lz,
            total: total,
            cursor: 0,
        };
    }

    /// Returns the number of unread history bytes remaining.
    pub fn remaining(): usize {
        if (_.cursor >= _.total) return 0;
        return _.total - _.cursor;
    }

    /// Returns `true` if all history bytes have been consumed.
    pub fn isEof(): bool {
        return _.cursor >= _.total;
    }

    /// Resets the cursor back to the oldest byte in the selected history span.
    pub fn reset(*_) {
        _.cursor = 0;
    }

    /// Reads the next chronological byte from history, or `null` at EOF.
    pub fn readByte(*_): u8? {
        if (_.cursor >= _.total) return null;
        const dist = (_.total - 1) - _.cursor;
        _.cursor += 1;
        return _.lz.getByte(dist);
    }

    /// Reads up to `out.len` chronological bytes into `out` and returns the count read.
    pub fn readSlice(*_, out: []u8): usize {
        const rem = _.remaining();
        const n: usize = if (out.len < rem) out.len else rem;
        let i: usize = 0;
        while (i < n) {
            const dist = (_.total - 1) - (_.cursor + i);
            out[i] = _.lz.getByte(dist);
            i += 1;
        }
        _.cursor += n;
        return n;
    }

    /// Advances the cursor by up to `count` bytes and returns the actual number skipped.
    pub fn skip(*_, count: usize): usize {
        const rem = _.remaining();
        const n: usize = if (count < rem) count else rem;
        _.cursor += n;
        return n;
    }
}

/// Helper for computing the optimal dictionary size for a known uncompressed stream size
/// and optional preset dictionary (matching `LzmaReader::construct2_recover`).
pub fn computeEffectiveDictSize(
    declared_dict_size: u32,
    uncomp_size: u64,
    preset_len: usize,
): !u32 {
    let dict_size = try normalizeDictSize(declared_dict_size);
    const preset_clamped: u64 = if ((preset_len as u64) < (dict_size as u64)) (preset_len as u64) else (dict_size as u64);
    const max_half: u64 = 0x7FFFFFFFFFFFFFFF;
    if (uncomp_size <= max_half) {
        const min_history: u64 = if (uncomp_size > max_half - preset_clamped) max_half else uncomp_size + preset_clamped;
        if ((dict_size as u64) > min_history) {
            const shrunk: u32 = if (min_history > (DICT_SIZE_MAX as u64)) DICT_SIZE_MAX else @intCast(min_history);
            dict_size = try normalizeDictSize(shrunk);
        }
    }
    return dict_size;
}

export {
    LZ_MIN_GROWTH,
    LZ_DEFAULT_DRAIN_MAX,
    LZ_SPEC_OUTPUT_MAX,
    LZ_MAX_ALLOC_SIZE,
    normalizeDictSize,
    validateDictSize,
    estimateDictMemoryKb,
    computeEffectiveDictSize,
    LzSpeculation,
    LzWindowStats,
    LzCopyResult,
    LzHistoryMatch,
    LzDecoder,
    LzHistoryReader,
};
