// Source: npm/wbuf@1.7.3 (https://github.com/indutny/wbuf, MIT) | Upstream LOC: 425 -> CP LOC: 467 (109.9%)
const std = @import("std");

pub const WBufError = error {
    Overflow,
    OutOfMemory,
    InvalidRange,
};

pub const Endian = enum {
    le,
    be,
};

/// Chunked write buffer supporting reservation, sub-slicing, skipping, and endian-aware integer encoding.
pub struct WBuf {
    pub allocator: std.mem.Allocator;
    pub buffers: std.ArrayListUnmanaged([]u8) = .empty;
    pub to_reserve: usize = 0;
    pub size: usize = 0;
    pub max_size: usize = 0;
    pub avail: usize = 0;

    pub last: ([]u8)? = null;
    pub offset: usize = 0;

    // Used in slicing
    pub slice_queue: std.ArrayListUnmanaged([]u8) = .empty;
    pub slice_queue_head: usize = 0;

    pub force_reserve: bool = false;
    pub reserve_rate: usize = 64;
    pub owns_buffers: bool = true;

    pub static fn init(allocator: std.mem.Allocator): WBuf {
        return WBuf { allocator: allocator };
    }

    pub fn deinit(*_) {
        if (_.owns_buffers) {
            for (buf of _.buffers.items) {
                unsafe { _.allocator.free(buf); }
            }
        }
        _.buffers.deinit(_.allocator);
        _.slice_queue.deinit(_.allocator);
    }

    pub fn reserve(*_, n: usize) {
        _.to_reserve += n;

        // Force reservation of extra bytes
        if (_.force_reserve) {
            _.to_reserve = @max(_.to_reserve, _.reserve_rate);
        }
    }

    fn ensure(*_, n: usize): WBufError!void {
        if (_.max_size != 0 && _.size + n > _.max_size) {
            return error.Overflow;
        }
        if (_.avail >= n) return;

        if (_.to_reserve == 0) {
            _.to_reserve = _.reserve_rate;
        }

        _.to_reserve = @max(n - _.avail, _.to_reserve);

        if (_.avail == 0) {
            _.next()?;
        }
    }

    fn next(*_): WBufError!void {
        let buf: []u8 = undefined;
        if (_.slice_queue_head >= _.slice_queue.items.len) {
            // Most common case
            buf = unsafe { _.allocator.alloc(u8, _.to_reserve) } catch return error.OutOfMemory;
        } else {
            // Only for `.slice()` results
            buf = _.slice_queue.items[_.slice_queue_head];
            _.slice_queue_head += 1;
            if (_.slice_queue_head >= _.slice_queue.items.len) {
                _.slice_queue.clearRetainingCapacity();
                _.slice_queue_head = 0;
            }
        }

        _.to_reserve = 0;

        _.buffers.append(_.allocator, buf) catch {
            if (_.owns_buffers) unsafe { _.allocator.free(buf); }
            return error.OutOfMemory;
        };
        _.avail = buf.len;
        _.offset = 0;
        _.last = buf;
    }

    fn rangeCheck(*_): WBufError!void {
        if (_.max_size != 0 && _.size > _.max_size) {
            return error.Overflow;
        }
    }

    fn move(*_, n: usize): WBufError!void {
        _.size += n;
        if (_.avail == 0) {
            _.last = null;
        }
        _.rangeCheck()?;
    }

    pub fn slice(*_, start: usize, end: usize): WBufError!WBuf {
        if (start > _.size || end > _.size || start > end) {
            return error.InvalidRange;
        }

        if (_.last == null) {
            _.next()?;
        }

        let res = WBuf.init(_.allocator);
        res.owns_buffers = false;

        // Only last chunk is requested
        if (start >= _.size - _.offset) {
            const last_buf = _.last.?;
            res.buffers.append(_.allocator, last_buf) catch return error.OutOfMemory;
            res.last = last_buf;
            res.offset = start - (_.size - _.offset);
            res.max_size = end - start;
            res.avail = res.max_size;
            return res;
        }

        let start_index: usize = 0;
        let has_start: bool = false;
        let start_offset: usize = 0;
        let end_index: usize = 0;
        let has_end: bool = false;

        // Find buffer indices
        let off: usize = 0;
        for (i of 0.._.buffers.items.len) {
            const buf = _.buffers.items[i];
            const next_off = off + buf.len;

            if (!has_start && start >= off && start <= next_off) {
                start_index = i;
                start_offset = start - off;
                has_start = true;
                if (has_end) break;
            }
            if (!has_end && end >= off && end <= next_off) {
                end_index = i;
                has_end = true;
                if (has_start) break;
            }

            off = next_off;
        }

        res.last = _.buffers.items[start_index];
        res.offset = start_offset;
        res.max_size = end - start;

        // Multi-buffer slice
        if (start_index < end_index) {
            for (j of (start_index + 1)..(end_index + 1)) {
                res.slice_queue.append(_.allocator, _.buffers.items[j]) catch {
                    res.deinit();
                    return error.OutOfMemory;
                };
            }
            const base = res.last.?;
            res.last = base[res.offset..];
            res.offset = 0;
        }

        res.avail = res.last.?.len - res.offset;
        res.buffers.append(_.allocator, res.last.?) catch {
            res.deinit();
            return error.OutOfMemory;
        };

        return res;
    }

    pub fn skip(*_, n: usize): WBufError!WBuf {
        if (n == 0) {
            return _.slice(_.size, _.size);
        }

        _.ensure(n)?;

        let left = n;
        while (left > 0) {
            const to_skip = @min(left, _.avail);
            left -= to_skip;
            _.size += to_skip;
            if (to_skip == _.avail) {
                if (left != 0) {
                    _.next()?;
                } else {
                    _.avail -= to_skip;
                    _.offset += to_skip;
                }
            } else {
                _.offset += to_skip;
                _.avail -= to_skip;
            }
        }

        _.rangeCheck()?;

        return _.slice(_.size - n, _.size);
    }

    pub fn write(*_, str: []const u8): WBufError!void {
        _.reserve(str.len);
        for (c of str) {
            _.writeUInt8(c)?;
        }
    }

    pub fn writeUtf16(*_, codes: []const u16): WBufError!void {
        let total: usize = 0;
        for (c of codes) {
            total += if (c > 255) @as(usize, 2) else @as(usize, 1);
        }
        _.reserve(total);
        for (c of codes) {
            const hi: u8 = @intCast(c >> 8);
            const lo: u8 = @intCast(c & 0xff);
            if (hi != 0) _.writeUInt8(hi)?;
            _.writeUInt8(lo)?;
        }
    }

    pub fn copyFrom(*_, buf: []const u8, start: usize?, end: usize?): WBufError!void {
        let off: usize = start orelse 0;
        const limit: usize = end orelse buf.len;
        if (off > limit || limit > buf.len) return error.InvalidRange;
        if (off == limit) return;

        _.ensure(limit - off)?;
        while (off < limit) {
            const to_copy = @min(limit - off, _.avail);
            let dst = _.last.?;
            @memcpy(dst[_.offset .. _.offset + to_copy], buf[off .. off + to_copy]);
            off += to_copy;
            _.size += to_copy;
            if (to_copy == _.avail) {
                if (off != limit) {
                    _.next()?;
                } else {
                    _.avail = 0;
                    _.offset += to_copy;
                }
            } else {
                _.offset += to_copy;
                _.avail -= to_copy;
            }
        }

        _.rangeCheck()?;
    }

    pub fn writeUInt8(*_, v: u8): WBufError!void {
        _.ensure(1)?;

        let dst = _.last.?;
        dst[_.offset] = v;
        _.offset += 1;
        _.avail -= 1;
        _.move(1)?;
    }

    pub fn writeUInt16BE(*_, v: u16): WBufError!void {
        _.ensure(2)?;

        if (_.avail >= 2) {
            let dst = _.last.?;
            dst[_.offset] = @intCast(v >> 8);
            dst[_.offset + 1] = @intCast(v & 0xff);
            _.offset += 2;
            _.avail -= 2;
        } else {
            let dst = _.last.?;
            dst[_.offset] = @intCast(v >> 8);
            _.next()?;
            let dst2 = _.last.?;
            dst2[_.offset] = @intCast(v & 0xff);
            _.offset += 1;
            _.avail -= 1;
        }

        _.move(2)?;
    }

    pub fn writeUInt24BE(*_, v: u32): WBufError!void {
        _.ensure(3)?;

        if (_.avail >= 3) {
            let dst = _.last.?;
            dst[_.offset] = @intCast((v >> 16) & 0xff);
            dst[_.offset + 1] = @intCast((v >> 8) & 0xff);
            dst[_.offset + 2] = @intCast(v & 0xff);
            _.offset += 3;
            _.avail -= 3;
            _.move(3)?;
        } else if (_.avail >= 2) {
            let dst = _.last.?;
            dst[_.offset] = @intCast((v >> 16) & 0xff);
            dst[_.offset + 1] = @intCast((v >> 8) & 0xff);
            _.next()?;
            let dst2 = _.last.?;
            dst2[_.offset] = @intCast(v & 0xff);
            _.offset += 1;
            _.avail -= 1;
            _.move(3)?;
        } else {
            let dst = _.last.?;
            dst[_.offset] = @intCast((v >> 16) & 0xff);
            _.move(1)?;
            _.next()?;
            _.writeUInt16BE(@intCast(v & 0xffff))?;
        }
    }

    pub fn writeUInt32BE(*_, v: u32): WBufError!void {
        _.ensure(4)?;

        if (_.avail >= 4) {
            let dst = _.last.?;
            dst[_.offset] = @intCast((v >> 24) & 0xff);
            dst[_.offset + 1] = @intCast((v >> 16) & 0xff);
            dst[_.offset + 2] = @intCast((v >> 8) & 0xff);
            dst[_.offset + 3] = @intCast(v & 0xff);
            _.offset += 4;
            _.avail -= 4;
            _.move(4)?;
        } else if (_.avail >= 3) {
            _.writeUInt24BE(v >> 8)?;
            _.next()?;
            let dst = _.last.?;
            dst[_.offset] = @intCast(v & 0xff);
            _.offset += 1;
            _.avail -= 1;
            _.move(1)?;
        } else {
            _.writeUInt16BE(@intCast(v >> 16))?;
            _.writeUInt16BE(@intCast(v & 0xffff))?;
        }
    }

    pub fn writeUInt16LE(*_, num: u16): WBufError!void {
        const r: u16 = ((num & 0xff) << 8) | (num >> 8);
        return _.writeUInt16BE(r);
    }

    pub fn writeUInt24LE(*_, num: u32): WBufError!void {
        const r: u32 = ((num & 0xff) << 16) | (((num >> 8) & 0xff) << 8) | ((num >> 16) & 0xff);
        return _.writeUInt24BE(r);
    }

    pub fn writeUInt32LE(*_, num: u32): WBufError!void {
        _.ensure(4)?;

        if (_.avail >= 4) {
            let dst = _.last.?;
            dst[_.offset] = @intCast(num & 0xff);
            dst[_.offset + 1] = @intCast((num >> 8) & 0xff);
            dst[_.offset + 2] = @intCast((num >> 16) & 0xff);
            dst[_.offset + 3] = @intCast((num >> 24) & 0xff);
            _.offset += 4;
            _.avail -= 4;
            _.move(4)?;
        } else if (_.avail >= 3) {
            _.writeUInt24LE(num & 0xffffff)?;
            _.next()?;
            let dst = _.last.?;
            dst[_.offset] = @intCast(num >> 24);
            _.offset += 1;
            _.avail -= 1;
            _.move(1)?;
        } else {
            _.writeUInt16LE(@intCast(num & 0xffff))?;
            _.writeUInt16LE(@intCast(num >> 16))?;
        }
    }

    pub fn render(allocator: std.mem.Allocator): WBufError!([][]const u8) {
        let left: isize = @intCast(_.size);
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(allocator);

        for (buf of _.buffers.items) {
            if (left <= 0) break;
            left -= @as(isize, @intCast(buf.len));
            if (left >= 0) {
                out.append(allocator, buf) catch return error.OutOfMemory;
            } else {
                const take: usize = @intCast(@as(isize, @intCast(buf.len)) + left);
                out.append(allocator, buf[0..take]) catch return error.OutOfMemory;
            }
        }

        return out.toOwnedSlice(allocator) catch return error.OutOfMemory;
    }

    pub fn renderFlat(allocator: std.mem.Allocator): WBufError!([]u8) {
        const chunks = _.render(allocator)?;
        defer { unsafe { allocator.free(chunks); } }
        let flat = unsafe { allocator.alloc(u8, _.size) } catch return error.OutOfMemory;
        let pos: usize = 0;
        for (c of chunks) {
            @memcpy(flat[pos .. pos + c.len], c);
            pos += c.len;
        }
        return flat;
    }

    // Signed APIs
    pub fn writeInt8(*_, num: i8): WBufError!void {
        return _.writeUInt8(@bitCast(num));
    }

    pub fn writeInt16LE(*_, num: i16): WBufError!void {
        return _.writeUInt16LE(@bitCast(num));
    }

    pub fn writeInt16BE(*_, num: i16): WBufError!void {
        return _.writeUInt16BE(@bitCast(num));
    }

    pub fn writeInt24LE(*_, num: i32): WBufError!void {
        const u: u32 = @bitCast(num);
        return _.writeUInt24LE(u & 0xffffff);
    }

    pub fn writeInt24BE(*_, num: i32): WBufError!void {
        const u: u32 = @bitCast(num);
        return _.writeUInt24BE(u & 0xffffff);
    }

    pub fn writeInt32LE(*_, num: i32): WBufError!void {
        return _.writeUInt32LE(@bitCast(num));
    }

    pub fn writeInt32BE(*_, num: i32): WBufError!void {
        return _.writeUInt32BE(@bitCast(num));
    }

    pub fn writeComb(*_, byte_size: u8, endian: Endian, value: u32): WBufError!void {
        if (byte_size == 1) return _.writeUInt8(@intCast(value & 0xff));

        if (endian == .le) {
            if (byte_size == 2) return _.writeUInt16LE(@intCast(value & 0xffff));
            if (byte_size == 3) return _.writeUInt24LE(value & 0xffffff);
            if (byte_size == 4) return _.writeUInt32LE(value);
        } else {
            if (byte_size == 2) return _.writeUInt16BE(@intCast(value & 0xffff));
            if (byte_size == 3) return _.writeUInt24BE(value & 0xffffff);
            if (byte_size == 4) return _.writeUInt32BE(value);
        }
    }
}
