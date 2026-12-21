// Source: npm/buffers@0.1.1 (http://github.com/substack/node-buffers.git, MIT) | Upstream LOC: 269 -> CP LOC: 273 (101.5%)
// Treat a collection of byte buffers as a single contiguous partially mutable Buffer.
const std = @import("std");

pub const BuffersError = error{ OutOfBounds, InvalidEncoding };
pub struct BufferPos { buf: usize, offset: usize }

pub struct Buffers {
    allocator: std.mem.Allocator,
    buffers: std.ArrayList([]u8),
    length: usize,

    pub static fn init(allocator: std.mem.Allocator): Buffers {
        const empty_list: std.ArrayList([]u8) = .empty;
        return Buffers{ allocator: allocator, buffers: empty_list, length: 0 };
    }

    pub static fn fromSlices(allocator: std.mem.Allocator, bufs: []const []const u8): anyerror!Buffers {
        let self = Buffers.init(allocator);
        errdefer self.deinit();
        for (chunk of bufs) * = try self.push(chunk);
        return self;
    }

    pub fn deinit(*_) {
        for (chunk of _.buffers.items) unsafe { _.allocator.free(chunk); }
        _.buffers.deinit(_.allocator);
        _.length = 0;
    }

    pub fn totalLength(): usize { return _.length; }
    pub fn bufferCount(): usize { return _.buffers.items.len; }

    pub fn push(*_, buf: []const u8): anyerror!usize {
        const owned = try unsafe { _.allocator.dupe(u8, buf) };
        errdefer { unsafe { _.allocator.free(owned); } }
        try _.buffers.append(_.allocator, owned);
        _.length += owned.len;
        return _.length;
    }

    pub fn pushMany(*_, bufs: []const []const u8): anyerror!usize {
        for (chunk of bufs) * = try _.push(chunk);
        return _.length;
    }

    pub fn unshift(*_, buf: []const u8): anyerror!usize {
        const owned = try unsafe { _.allocator.dupe(u8, buf) };
        errdefer { unsafe { _.allocator.free(owned); } }
        try _.buffers.insert(_.allocator, 0, owned);
        _.length += owned.len;
        return _.length;
    }

    pub fn unshiftMany(*_, bufs: []const []const u8): anyerror!usize {
        for (chunk of bufs) * = try _.unshift(chunk);
        return _.length;
    }

    pub fn copy(dst: []u8, d_start: usize, start: usize?, end: usize?): anyerror!usize {
        const sliced = try _.slice(start ?? 0, end ?? _.length);
        defer { unsafe { _.allocator.free(sliced); } }
        if (d_start >= dst.len || sliced.len == 0) return 0;
        const count = @min(sliced.len, dst.len - d_start);
        @memcpy(dst[d_start .. d_start + count], sliced[0..count]);
        return count;
    }

    fn insertReps(*_, ii: *usize, reps: []const []const u8): anyerror!void {
        for (rep of reps) {
            const rep_copy = try unsafe { _.allocator.dupe(u8, rep) };
            errdefer { unsafe { _.allocator.free(rep_copy); } }
            try _.buffers.insert(_.allocator, ii.*, rep_copy);
            ii.* += 1;
        }
    }

    pub fn splice(*_, start_idx: i64, how_many_opt: usize?, reps: []const []const u8): anyerror!Buffers {
        let idx: usize = 0;
        if (start_idx >= 0) {
            idx = @as(usize, @intCast(start_idx));
        } else {
            const neg = @as(i64, @intCast(_.length)) + start_idx;
            if (neg > 0) idx = @as(usize, @intCast(neg));
        }
        const clamped_idx = @min(idx, _.length);
        let how_many: usize = @min(how_many_opt ?? (_.length - clamped_idx), _.length - clamped_idx);
        for (rep of reps) _.length += rep.len;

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
                const buf0 = try unsafe { _.allocator.dupe(u8, orig[0..start]) };
                errdefer { unsafe { _.allocator.free(buf0); } }
                const buf1 = try unsafe { _.allocator.dupe(u8, orig[start + how_many .. orig.len]) };
                errdefer { unsafe { _.allocator.free(buf1); } }
                unsafe { _.allocator.free(_.buffers.orderedRemove(ii)); }
                try _.buffers.insert(_.allocator, ii, buf0);
                ii += 1;
                if (reps.len > 0) {
                    try _.insertReps(&ii, reps);
                    reps_inserted = true;
                }
                try _.buffers.insert(_.allocator, ii, buf1);
                ii += 1;
            } else {
                * = try removed.push(orig[start..orig.len]);
                const prefix = try unsafe { _.allocator.dupe(u8, orig[0..start]) };
                unsafe { _.allocator.free(orig); }
                _.buffers.items[ii] = prefix;
                ii += 1;
            }
        }
        if (!reps_inserted && reps.len > 0) try _.insertReps(&ii, reps);

        while (removed.length < how_many && ii < _.buffers.items.len) {
            const cur = _.buffers.items[ii];
            const take = @min(cur.len, how_many - removed.length);
            if (take == cur.len) {
                * = try removed.push(cur);
                unsafe { _.allocator.free(_.buffers.orderedRemove(ii)); }
            } else {
                * = try removed.push(cur[0..take]);
                const tail = try unsafe { _.allocator.dupe(u8, cur[take..cur.len]) };
                unsafe { _.allocator.free(cur); }
                _.buffers.items[ii] = tail;
            }
        }
        _.length -= removed.length;
        return removed;
    }

    pub fn slice(start_opt: usize?, end_opt: usize?): anyerror![]u8 {
        const i = start_opt ?? 0;
        const j = @min(end_opt ?? _.length, _.length);
        if (i >= j) return unsafe { _.allocator.alloc(u8, 0) };

        let start_bytes: usize = 0;
        let si: usize = 0;
        while (si < _.buffers.items.len && start_bytes + _.buffers.items[si].len <= i) {
            start_bytes += _.buffers.items[si].len;
            si += 1;
        }
        const out_len = j - i;
        let target = try unsafe { _.allocator.alloc(u8, out_len) };
        errdefer { unsafe { _.allocator.free(target); } }

        let ti: usize = 0;
        let ii: usize = si;
        while (ti < out_len && ii < _.buffers.items.len) {
            const chunk = _.buffers.items[ii];
            const start = if (ti == 0) i - start_bytes else 0;
            const end = @min(start + (out_len - ti), chunk.len);
            const n = end - start;
            @memcpy(target[ti .. ti + n], chunk[start..end]);
            ti += n;
            ii += 1;
        }
        return target;
    }

    pub fn pos(i: i64): anyerror!BufferPos {
        if (i < 0 || @as(usize, @intCast(i)) >= _.length) return BuffersError.OutOfBounds;
        let l: usize = @as(usize, @intCast(i));
        let bi: usize = 0;
        while (bi < _.buffers.items.len) {
            const bu = _.buffers.items[bi];
            if (l < bu.len) return BufferPos{ buf: bi, offset: l };
            l -= bu.len;
            bi += 1;
        }
        return BuffersError.OutOfBounds;
    }

    pub fn get(i: i64): anyerror!u8 {
        const p = try _.pos(i);
        return _.buffers.items[p.buf][p.offset];
    }

    pub fn set(*_, i: i64, b: u8): anyerror!u8 {
        const p = try _.pos(i);
        let chunk = _.buffers.items[p.buf];
        chunk[p.offset] = b;
        return b;
    }

    pub fn indexOf(needle: []const u8, offset_opt: usize?): anyerror!i64 {
        if (needle.len == 0) return 0;
        if (_.length == 0) return -1;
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
            if (bi >= _.buffers.items.len) return -1;
            if (_.buffers.items[bi][bj] == needle[match_len]) {
                if (match_len == 0) {
                    mstart_i = bi;
                    mstart_j = bj;
                    mstart_pos = cur_pos;
                }
                match_len += 1;
                if (match_len == needle.len) return @as(i64, @intCast(mstart_pos));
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

    pub fn toBuffer(): anyerror![]u8 {
        return _.slice(null, null);
    }

    pub fn toString(encoding_opt: ([]const u8)?, start_opt: usize?, end_opt: usize?): anyerror![]u8 {
        const raw = try _.slice(start_opt, end_opt);
        const enc = encoding_opt ?? "utf8";
        if (std.mem.eql(u8, enc, "utf8") || std.mem.eql(u8, enc, "utf-8") || std.mem.eql(u8, enc, "ascii") || std.mem.eql(u8, enc, "latin1") || std.mem.eql(u8, enc, "binary")) {
            return raw;
        }
        if (std.mem.eql(u8, enc, "hex")) {
            defer { unsafe { _.allocator.free(raw); } }
            const hex_chars = "0123456789abcdef";
            let out = try unsafe { _.allocator.alloc(u8, raw.len * 2) };
            let idx: usize = 0;
            while (idx < raw.len) {
                const b = raw[idx];
                out[idx * 2] = hex_chars[b >> 4];
                out[idx * 2 + 1] = hex_chars[b & 0x0f];
                idx += 1;
            }
            return out;
        }
        unsafe { _.allocator.free(raw); }
        return BuffersError.InvalidEncoding;
    }
}

pub fn createBuffers(allocator: std.mem.Allocator, bufs: []const []const u8): anyerror!Buffers {
    return Buffers.fromSlices(allocator, bufs);
}
