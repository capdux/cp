// Source: npm/streamsearch@1.1.0 (https://github.com/mscdex/streamsearch, MIT) | Upstream LOC: 267 -> CP LOC: 307 (115.0%)

// Based heavily on the Streaming Boyer-Moore-Horspool C++ implementation
// by Hongli Lai at: https://github.com/FooBarWidget/boyer-moore-horspool
// and the Node.js `streamsearch` (SBMH) port by Brian White (mscdex).

const std = @import("std");

/// Callback invoked by `StreamSearch` (`SBMH`) for non-matching data slices and needle matches.
///
/// Parameters:
/// - `ctx`: Optional user context pointer passed at initialization.
/// - `is_match`: `true` if the needle was matched immediately after `data[start..end]`.
/// - `data`: Optional slice containing non-matching bytes preceding the match or chunk boundary.
/// - `start`: Inclusive start offset in `data`.
/// - `end`: Exclusive end offset in `data`.
/// - `is_safe_data`: `true` if `data` comes from the caller's chunk buffer rather than internal lookbehind.
pub type MatchCallback = *const fn ((*anyopaque)?, bool, ([]const u8)?, usize, usize, bool) void;

/// Byte-wise equality comparison between `buf1[pos1 .. pos1 + num]` and `buf2[pos2 .. pos2 + num]`.
/// Mirrors `memcmp(buf1, pos1, buf2, pos2, num)` in upstream `lib/sbmh.js`.
pub fn memcmp(buf1: []const u8, pos1: usize, buf2: []const u8, pos2: usize, num: usize) -> bool {
    let i: usize = 0;
    while (i < num) {
        if (buf1[pos1 + i] != buf2[pos2 + i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Streaming Boyer-Moore-Horspool (`SBMH` / `StreamSearch`) searcher.
///
/// Searches for a fixed byte `needle` across arbitrarily chunked input streams using
/// an O(1)-space 256-entry bad-character occurrence table and a lookbehind buffer of
/// length `needle.len` to seamlessly match needles split across chunk boundaries.
pub struct StreamSearch {
    allocator: std.mem.Allocator,
    /// Maximum number of needle matches to emit before stopping `push` early.
    /// Defaults to `std.math.maxInt(usize)` (unlimited, mirroring JS `Infinity`).
    pub maxMatches: usize,
    /// Total number of needle matches found since creation or last `reset()`.
    pub matches: usize,

    _cb: MatchCallback,
    _ctx: *anyopaque?,
    _lookbehindSize: usize,
    _needle: []u8,
    _bufPos: usize,
    _lookbehind: []u8,
    _occ: [256]usize,

    /// Construct a new `StreamSearch` instance for `needle` and match callback `cb`.
    /// Mirrors `new SBMH(needle, cb)` in npm `streamsearch@1.1.0`.
    pub static fn init(
        allocator: std.mem.Allocator,
        pattern: []const u8,
        cb: MatchCallback,
        ctx: *anyopaque?,
    ) -> !StreamSearch {
        if (pattern.len == 0) {
            return error.EmptyNeedle;
        }
        const needle_copy = try unsafe { allocator.dupe(u8, pattern) };
        errdefer { unsafe { allocator.free(needle_copy); } }

        const lb = try unsafe { allocator.alloc(u8, pattern.len) };
        errdefer { unsafe { allocator.free(lb); } }

        // Initialize 256-entry occurrence table with `pattern.len`.
        let occ: [256]usize = [pattern.len; 256];

        // Populate occurrence table with analysis of the needle, ignoring the last byte.
        if (pattern.len > 1) {
            let i: usize = 0;
            while (i < pattern.len - 1) {
                occ[pattern[i]] = pattern.len - 1 - i;
                i += 1;
            }
        }

        return StreamSearch{
            .allocator = allocator,
            .maxMatches = std.math.maxInt(usize),
            .matches = 0,
            ._cb = cb,
            ._ctx = ctx,
            ._lookbehindSize = 0,
            ._needle = needle_copy,
            ._bufPos = 0,
            ._lookbehind = lb,
            ._occ = occ,
        };
    }

    /// Free internal buffers owned by this `StreamSearch`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._needle); }
        unsafe { _.allocator.free(_._lookbehind); }
    }

    /// Reset internal search state (match counter, lookbehind buffer, and buffer position).
    /// Mirrors `SBMH.prototype.reset()`.
    pub fn reset(*_) {
        _.matches = 0;
        _._lookbehindSize = 0;
        _._bufPos = 0;
    }

    /// Push a chunk of bytes into the searcher starting at byte offset `pos`.
    /// Invokes the match callback for every non-matching segment and needle match.
    /// Returns the number of bytes processed from `chunk`.
    /// Mirrors `SBMH.prototype.push(chunk, pos)`.
    pub fn push(*_, chunk: []const u8, pos: usize) -> usize {
        const chunk_len = chunk.len;
        _._bufPos = pos;
        let result: usize = pos;
        if (chunk_len == 0) {
            return 0;
        }
        while (result != chunk_len && _.matches < _.maxMatches) {
            result = _.feed(chunk);
        }
        return result;
    }

    /// Flush any remaining buffered lookbehind bytes as non-matching data and reset state.
    /// Equivalent to `destroy()`.
    pub fn flush(*_) {
        _.destroy();
    }

    /// Emit any remaining lookbehind bytes as non-matching data and reset the searcher.
    /// Mirrors `SBMH.prototype.destroy()`.
    pub fn destroy(*_) {
        const lb_size = _._lookbehindSize;
        if (lb_size > 0) {
            _._cb(_._ctx, false, _._lookbehind, 0, lb_size, false);
        }
        _.reset();
    }

    /// Return the configured needle bytes.
    pub fn needle() -> []const u8 {
        return _._needle;
    }

    /// Return the current number of bytes buffered in the lookbehind window.
    pub fn lookbehindSize() -> usize {
        return _._lookbehindSize;
    }

    /// Helper matching `len` bytes starting at signed `pos` across `lookbehind` (pos < 0)
    /// and `data` (pos >= 0) against `_._needle[0..len]`.
    fn matchNeedle(data: []const u8, start_pos: i64, match_len: usize) -> bool {
        const lb = _._lookbehind;
        const lb_size: i64 = @intCast(_._lookbehindSize);
        const ndl = _._needle;

        let i: usize = 0;
        let p: i64 = start_pos;
        while (i < match_len) {
            const ch: u8 = if (p < 0)
                lb[@as(usize, @intCast(lb_size + p))]
            else
                data[@as(usize, @intCast(p))];
            if (ch != ndl[i]) {
                return false;
            }
            i += 1;
            p += 1;
        }
        return true;
    }

    /// Core Streaming Boyer-Moore-Horspool step processing `data` from `_._bufPos`.
    /// Mirrors `feed(data)` in upstream `lib/sbmh.js`.
    fn feed(*_, data: []const u8) -> usize {
        const data_len = data.len;
        const ndl = _._needle;
        const needle_len = ndl.len;

        // Positive: points to a position in `data` (`pos == 3` -> `data[3]`).
        // Negative: points to a position in `lookbehind` (`pos == -2` -> `lookbehind[lookbehindSize - 2]`).
        let pos: i64 = -@as(i64, @intCast(_._lookbehindSize));
        const last_needle_char_pos: usize = needle_len - 1;
        const last_needle_char: u8 = ndl[last_needle_char_pos];
        const end: i64 = @as(i64, @intCast(data_len)) - @as(i64, @intCast(needle_len));
        let lb = _._lookbehind;

        if (pos < 0) {
            // Lookbehind buffer is not empty. Perform Boyer-Moore-Horspool
            // search with character lookup spanning both lookbehind and `data`.
            while (pos < 0 && pos <= end) {
                const next_pos: i64 = pos + @as(i64, @intCast(last_needle_char_pos));
                const ch: u8 = if (next_pos < 0)
                    lb[@as(usize, @intCast(@as(i64, @intCast(_._lookbehindSize)) + next_pos))]
                else
                    data[@as(usize, @intCast(next_pos))];

                if (ch == last_needle_char && _.matchNeedle(data, pos, last_needle_char_pos)) {
                    const old_lb_size: i64 = @intCast(_._lookbehindSize);
                    _._lookbehindSize = 0;
                    _.matches += 1;
                    if (pos > -old_lb_size) {
                        _._cb(_._ctx, true, lb, 0, @intCast(old_lb_size + pos), false);
                    } else {
                        _._cb(_._ctx, true, null, 0, 0, true);
                    }
                    const next_buf_pos: usize = @intCast(pos + @as(i64, @intCast(needle_len)));
                    _._bufPos = next_buf_pos;
                    return next_buf_pos;
                }

                pos += @as(i64, @intCast(_._occ[ch]));
            }

            // No match yet. Forward `pos` until the trailing part of
            // `lookbehind + data` matches a prefix of `needle`, or `pos == 0`.
            while (pos < 0 && !_.matchNeedle(data, pos, @intCast(@as(i64, @intCast(data_len)) - pos))) {
                pos += 1;
            }

            if (pos < 0) {
                // Cut off the processed prefix of lookbehind and append `data` into it.
                const bytes_to_cut_off: usize = @intCast(@as(i64, @intCast(_._lookbehindSize)) + pos);
                if (bytes_to_cut_off > 0) {
                    _._cb(_._ctx, false, lb, 0, bytes_to_cut_off, false);
                }

                const remaining = _._lookbehindSize - bytes_to_cut_off;
                let k: usize = 0;
                while (k < remaining) {
                    lb[k] = lb[bytes_to_cut_off + k];
                    k += 1;
                }
                let d: usize = 0;
                while (d < data_len) {
                    lb[remaining + d] = data[d];
                    d += 1;
                }
                _._lookbehindSize = remaining + data_len;
                _._bufPos = data_len;
                return data_len;
            }

            // Discard lookbehind buffer as non-matching data.
            _._cb(_._ctx, false, lb, 0, _._lookbehindSize, false);
            _._lookbehindSize = 0;
        }

        pos += @as(i64, @intCast(_._bufPos));
        const first_needle_char = ndl[0];

        // Lookbehind buffer is now empty. Perform fast Boyer-Moore-Horspool
        // search directly over the current chunk `data`.
        while (pos <= end) {
            const upos: usize = @intCast(pos);
            const ch = data[upos + last_needle_char_pos];

            if (ch == last_needle_char && data[upos] == first_needle_char && memcmp(ndl, 0, data, upos, last_needle_char_pos)) {
                _.matches += 1;
                if (upos > 0) {
                    _._cb(_._ctx, true, data, _._bufPos, upos, true);
                } else {
                    _._cb(_._ctx, true, null, 0, 0, true);
                }
                const next_buf_pos = upos + needle_len;
                _._bufPos = next_buf_pos;
                return next_buf_pos;
            }

            pos += @as(i64, @intCast(_._occ[ch]));
        }

        // No full match found. Check trailing bytes shorter than `needle_len`
        // for a prefix of `needle` and save any matching suffix in `lookbehind`.
        let upos: usize = @intCast(pos);
        while (upos < data_len) {
            if (data[upos] != first_needle_char || !memcmp(data, upos, ndl, 0, data_len - upos)) {
                upos += 1;
                continue;
            }
            const suffix_len = data_len - upos;
            let k: usize = 0;
            while (k < suffix_len) {
                lb[k] = data[upos + k];
                k += 1;
            }
            _._lookbehindSize = suffix_len;
            break;
        }

        // Everything before `upos` is guaranteed not to contain the needle.
        if (upos > 0) {
            const emit_end = if (upos < data_len) upos else data_len;
            _._cb(_._ctx, false, data, _._bufPos, emit_end, true);
        }

        _._bufPos = data_len;
        return data_len;
    }
}

/// Alias matching upstream class name `SBMH`.
pub type SBMH = StreamSearch;
