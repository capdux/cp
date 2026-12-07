// Source: npm/buffers@0.1.1 (http://github.com/substack/node-buffers.git, MIT) | Upstream LOC: 269 -> CP LOC: 406 (150.9%)
// Pure CP 1:1 port of buffers (index.js): treat a collection of byte buffers as a single contiguous partially mutable Buffer.

const std = @import("std");

/// Error set returned by `Buffers` operations.
pub const BuffersError = error{
    /// Byte index or offset is out of bounds (`Error('oob')` in upstream).
    OutOfBounds,
    /// Invalid encoding requested in `toString`.
    InvalidEncoding,
};

/// Result of `Buffers.pos(i)`: identifies which underlying buffer and local byte offset
/// correspond to a virtual byte index `i`.
pub struct BufferPos {
    /// Zero-based index into `Buffers.buffers`.
    buf: usize,
    /// Zero-based byte offset within `Buffers.buffers.items[buf]`.
    offset: usize,
}

/// Treat a collection of byte buffers as a single contiguous, partially mutable Buffer.
///
/// Each pushed or spliced chunk is owned by this `Buffers` instance and freed on `deinit`.
pub struct Buffers {
    allocator: std.mem.Allocator,
    buffers: std.ArrayList([]u8),
    length: usize,

    /// Construct an empty `Buffers` collection.
    pub static fn init(allocator: std.mem.Allocator): Buffers {
        let empty_list: std.ArrayList([]u8) = .empty;
        return Buffers{
            allocator: allocator,
            buffers: empty_list,
            length: 0,
        };
    }

    /// Construct a `Buffers` collection pre-populated with copies of `bufs`.
    pub static fn fromSlices(allocator: std.mem.Allocator, bufs: []const []const u8): anyerror!Buffers {
        let self = Buffers.init(allocator);
        errdefer self.deinit();
        for (chunk of bufs) {
            * = try self.push(chunk);
        }
        return self;
    }

    /// Free all owned buffer chunks and the backing list.
    pub fn deinit(*_) {
        for (chunk of _.buffers.items) {
            _.allocator.free(chunk);
        }
        _.buffers.deinit(_.allocator);
        _.length = 0;
    }

    /// Return the total byte length across all constituent buffers.
    pub fn totalLength(): usize {
        return _.length;
    }

    /// Return the number of underlying buffer chunks.
    pub fn bufferCount(): usize {
        return _.buffers.items.len;
    }

    /// Append a single buffer chunk to the end, returning the new total length.
    pub fn push(*_, buf: []const u8): anyerror!usize {
        const owned = try _.allocator.dupe(u8, buf);
        errdefer _.allocator.free(owned);
        try _.buffers.append(_.allocator, owned);
        _.length += owned.len;
        return _.length;
    }

    /// Append multiple buffer chunks to the end in order, returning the new total length.
    pub fn pushMany(*_, bufs: []const []const u8): anyerror!usize {
        for (chunk of bufs) {
            * = try _.push(chunk);
        }
        return _.length;
    }

    /// Prepend a single buffer chunk to the front, returning the new total length.
    pub fn unshift(*_, buf: []const u8): anyerror!usize {
        const owned = try _.allocator.dupe(u8, buf);
        errdefer _.allocator.free(owned);
        try _.buffers.insert(_.allocator, 0, owned);
        _.length += owned.len;
        return _.length;
    }

    /// Prepend multiple buffer chunks, mirroring upstream `Buffers.prototype.unshift`
    /// which calls `this.buffers.unshift(arguments[i])` for `i = 0..arguments.length`.
    pub fn unshiftMany(*_, bufs: []const []const u8): anyerror!usize {
        for (chunk of bufs) {
            * = try _.unshift(chunk);
        }
        return _.length;
    }

    /// Copy bytes from virtual range `[start, end)` into `dst` starting at `d_start`.
    /// Returns the number of bytes copied.
    pub fn copy(dst: []u8, d_start: usize, start: usize?, end: usize?): anyerror!usize {
        const s = start ?? 0;
        const e = end ?? _.length;
        const sliced = try _.slice(s, e);
        defer _.allocator.free(sliced);

        if (d_start >= dst.len || sliced.len == 0) {
            return 0;
        }
        const avail = dst.len - d_start;
        const count = if (sliced.len < avail) sliced.len else avail;
        let idx: usize = 0;
        while (idx < count) {
            dst[d_start + idx] = sliced[idx];
            idx += 1;
        }
        return count;
    }

    /// Remove `how_many` bytes starting at virtual index `start_idx` and optionally
    /// insert `reps` replacement buffers at that position.
    ///
    /// Returns a new `Buffers` instance containing the removed bytes.
    pub fn splice(*_, start_idx: i64, how_many_opt: usize?, reps: []const []const u8): anyerror!Buffers {
        let idx: usize = 0;
        if (start_idx >= 0) {
            idx = @as(usize, @intCast(start_idx));
        } else {
            const neg = @as(i64, @intCast(_.length)) + start_idx;
            if (neg > 0) {
                idx = @as(usize, @intCast(neg));
            }
        }

        const clamped_idx = if (idx > _.length) _.length else idx;
        let how_many: usize = how_many_opt ?? (_.length - clamped_idx);
        if (how_many > _.length - clamped_idx) {
            how_many = _.length - clamped_idx;
        }

        let reps_total: usize = 0;
        for (rep of reps) {
            reps_total += rep.len;
        }
        _.length += reps_total;

        let removed = Buffers.init(_.allocator);
        errdefer removed.deinit();

        let start_bytes: usize = 0;
        let ii: usize = 0;
        while (ii < _.buffers.items.len && start_bytes + _.buffers.items[ii].len < clamped_idx) {
            start_bytes += _.buffers.items[ii].len;
            ii += 1;
        }

        let reps_inserted = false;

        if (clamped_idx > start_bytes && ii < _.buffers.items.len) {
            const start = clamped_idx - start_bytes;
            const orig = _.buffers.items[ii];

            if (start + how_many < orig.len) {
                * = try removed.push(orig[start .. start + how_many]);

                const buf0 = try _.allocator.dupe(u8, orig[0..start]);
                errdefer _.allocator.free(buf0);
                const buf1 = try _.allocator.dupe(u8, orig[start + how_many .. orig.len]);
                errdefer _.allocator.free(buf1);

                const old_chunk = _.buffers.orderedRemove(ii);
                _.allocator.free(old_chunk);

                try _.buffers.insert(_.allocator, ii, buf0);
                ii += 1;

                if (reps.len > 0) {
                    for (rep of reps) {
                        const rep_copy = try _.allocator.dupe(u8, rep);
                        errdefer _.allocator.free(rep_copy);
                        try _.buffers.insert(_.allocator, ii, rep_copy);
                        ii += 1;
                    }
                    reps_inserted = true;
                }

                try _.buffers.insert(_.allocator, ii, buf1);
                ii += 1;
            } else {
                * = try removed.push(orig[start..orig.len]);
                const prefix = try _.allocator.dupe(u8, orig[0..start]);
                _.allocator.free(orig);
                _.buffers.items[ii] = prefix;
                ii += 1;
            }
        }

        if (!reps_inserted && reps.len > 0) {
            for (rep of reps) {
                const rep_copy = try _.allocator.dupe(u8, rep);
                errdefer _.allocator.free(rep_copy);
                try _.buffers.insert(_.allocator, ii, rep_copy);
                ii += 1;
            }
        }

        while (removed.length < how_many && ii < _.buffers.items.len) {
            const cur = _.buffers.items[ii];
            const cur_len = cur.len;
            const remaining = how_many - removed.length;
            const take = if (cur_len < remaining) cur_len else remaining;

            if (take == cur_len) {
                * = try removed.push(cur);
                const dead = _.buffers.orderedRemove(ii);
                _.allocator.free(dead);
            } else {
                * = try removed.push(cur[0..take]);
                const tail = try _.allocator.dupe(u8, cur[take..cur_len]);
                _.allocator.free(cur);
                _.buffers.items[ii] = tail;
            }
        }

        _.length -= removed.length;
        return removed;
    }

    /// Return a newly allocated contiguous `[]u8` containing bytes in `[start_opt, end_opt)`.
    /// Defaults to `[0, self.length)`.
    pub fn slice(start_opt: usize?, end_opt: usize?): anyerror![]u8 {
        const i = start_opt ?? 0;
        let j = end_opt ?? _.length;
        if (j > _.length) {
            j = _.length;
        }
        if (i >= j) {
            return _.allocator.alloc(u8, 0);
        }

        let start_bytes: usize = 0;
        let si: usize = 0;
        while (si < _.buffers.items.len && start_bytes + _.buffers.items[si].len <= i) {
            start_bytes += _.buffers.items[si].len;
            si += 1;
        }

        const out_len = j - i;
        let target = try _.allocator.alloc(u8, out_len);
        errdefer _.allocator.free(target);

        let ti: usize = 0;
        let ii: usize = si;
        while (ti < out_len && ii < _.buffers.items.len) {
            const chunk = _.buffers.items[ii];
            const chunk_len = chunk.len;
            const start = if (ti == 0) i - start_bytes else 0;
            const need = out_len - ti;
            const end = if (start + need < chunk_len) start + need else chunk_len;

            let k: usize = 0;
            while (start + k < end) {
                target[ti + k] = chunk[start + k];
                k += 1;
            }
            ti += end - start;
            ii += 1;
        }

        return target;
    }

    /// Locate the buffer index and local byte offset for virtual index `i`.
    /// Returns `BuffersError.OutOfBounds` if `i < 0` or `i >= self.length`.
    pub fn pos(i: i64): anyerror!BufferPos {
        if (i < 0 || @as(usize, @intCast(i)) >= _.length) {
            return BuffersError.OutOfBounds;
        }
        let l: usize = @as(usize, @intCast(i));
        let bi: usize = 0;
        while (bi < _.buffers.items.len) {
            const bu = _.buffers.items[bi];
            if (l < bu.len) {
                return BufferPos{ buf: bi, offset: l };
            }
            l -= bu.len;
            bi += 1;
        }
        return BuffersError.OutOfBounds;
    }

    /// Read a single byte at virtual index `i`.
    pub fn get(i: i64): anyerror!u8 {
        const p = try _.pos(i);
        return _.buffers.items[p.buf][p.offset];
    }

    /// Write byte `b` at virtual index `i`, returning `b`.
    pub fn set(*_, i: i64, b: u8): anyerror!u8 {
        const p = try _.pos(i);
        let chunk = _.buffers.items[p.buf];
        chunk[p.offset] = b;
        return b;
    }

    /// Find the first virtual byte index of `needle` starting at optional `offset`.
    /// Returns `0` for an empty needle, or `-1` if not found.
    pub fn indexOf(needle: []const u8, offset_opt: usize?): anyerror!i64 {
        if (needle.len == 0) {
            return 0;
        }
        if (_.length == 0) {
            return -1;
        }

        let bi: usize = 0;
        let bj: usize = 0;
        let match_len: usize = 0;
        let mstart_i: usize = 0;
        let mstart_j: usize = 0;
        let mstart_pos: usize = 0;
        let cur_pos: usize = 0;

        if (off := offset_opt) {
            if (off > 0) {
                const p = try _.pos(@as(i64, @intCast(off)));
                bi = p.buf;
                bj = p.offset;
                cur_pos = off;
            }
        }

        while (true) {
            while (bi < _.buffers.items.len && bj >= _.buffers.items[bi].len) {
                bj = 0;
                bi += 1;
            }
            if (bi >= _.buffers.items.len) {
                return -1;
            }

            const ch = _.buffers.items[bi][bj];
            if (ch == needle[match_len]) {
                if (match_len == 0) {
                    mstart_i = bi;
                    mstart_j = bj;
                    mstart_pos = cur_pos;
                }
                match_len += 1;
                if (match_len == needle.len) {
                    return @as(i64, @intCast(mstart_pos));
                }
            } else if (match_len != 0) {
                bi = mstart_i;
                bj = mstart_j;
                cur_pos = mstart_pos;
                match_len = 0;
            }

            bj += 1;
            cur_pos += 1;
        }
    }

    /// Concatenate all constituent buffers into a single contiguous newly allocated `[]u8`.
    pub fn toBuffer(): anyerror![]u8 {
        return _.slice(null, null);
    }

    /// Convert virtual range `[start_opt, end_opt)` to a string using the requested `encoding`
    /// (`"utf8"` / `"utf-8"` / `"ascii"` / `"latin1"` / `"binary"` / `"hex"`).
    pub fn toString(encoding_opt: ([]const u8)?, start_opt: usize?, end_opt: usize?): anyerror![]u8 {
        const raw = try _.slice(start_opt, end_opt);
        const enc = encoding_opt ?? "utf8";

        if (std.mem.eql(u8, enc, "utf8") || std.mem.eql(u8, enc, "utf-8") || std.mem.eql(u8, enc, "ascii") || std.mem.eql(u8, enc, "latin1") || std.mem.eql(u8, enc, "binary")) {
            return raw;
        }
        if (std.mem.eql(u8, enc, "hex")) {
            defer _.allocator.free(raw);
            const hex_chars = "0123456789abcdef";
            let out = try _.allocator.alloc(u8, raw.len * 2);
            let idx: usize = 0;
            while (idx < raw.len) {
                const b = raw[idx];
                out[idx * 2] = hex_chars[b >> 4];
                out[idx * 2 + 1] = hex_chars[b & 0x0f];
                idx += 1;
            }
            return out;
        }
        _.allocator.free(raw);
        return BuffersError.InvalidEncoding;
    }
}

/// Factory helper mirroring `Buffers(bufs)` in upstream JS.
pub fn createBuffers(allocator: std.mem.Allocator, bufs: []const []const u8): anyerror!Buffers {
    return Buffers.fromSlices(allocator, bufs);
}
