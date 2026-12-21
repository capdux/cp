// Source: npm/obuf@1.1.2 (https://github.com/indutny/offset-buffer, MIT) | Upstream LOC: 396 -> CP LOC: 432 (109.1%)
const std = @import("std");

pub const OffsetBufferError = error{
    UnsupportedOffset,
    OutOfMemory,
};

fn readU16LEAt(buf: []const u8, off: usize): u16 {
    return (buf[off] as u16) | ((buf[off + 1] as u16) << 8);
}

fn readU32LEAt(buf: []const u8, off: usize): u32 {
    return (buf[off] as u32) |
        ((buf[off + 1] as u32) << 8) |
        ((buf[off + 2] as u32) << 16) |
        ((buf[off + 3] as u32) << 24);
}

fn signedInt8(num: u8): i8 {
    return @bitCast(num);
}

fn signedInt16(num: u16): i16 {
    return @bitCast(num);
}

fn signedInt24(num: u32): i32 {
    if (num >= 0x800000) {
        return -(((0xffffff ^ num) as i32)) - 1;
    }
    return num as i32;
}

fn signedInt32(num: u32): i32 {
    return @bitCast(num);
}

/// Multi-chunk offset buffer supporting zero-copy slicing, skipping, and little/big-endian integer reads.
pub struct OffsetBuffer {
    pub allocator: std.mem.Allocator,
    pub offset: usize,
    pub size: usize,
    pub buffers: std.ArrayListUnmanaged([]const u8),

    pub static fn init(allocator: std.mem.Allocator): OffsetBuffer {
        return OffsetBuffer {
            allocator: allocator,
            offset: 0,
            size: 0,
            buffers: .empty,
        };
    }

    pub fn deinit(*_) {
        _.buffers.deinit(_.allocator);
    }

    fn shiftBuffers(*_, count: usize) {
        if (count == 0) return;
        if (count >= _.buffers.items.len) {
            _.buffers.clearRetainingCapacity();
            return;
        }
        const rem = _.buffers.items.len - count;
        std.mem.copyForwards([]const u8, _.buffers.items[0..rem], _.buffers.items[count..]);
        _.buffers.shrinkRetainingCapacity(rem);
    }

    /// Return `true` when no unread bytes remain.
    pub fn isEmpty(): bool {
        return _.size == 0;
    }

    /// Return a shallow clone of this buffer with the given logical `new_size`.
    pub fn clone(new_size: usize): !OffsetBuffer {
        let r = OffsetBuffer.init(_.allocator);
        errdefer r.deinit();
        r.offset = _.offset;
        r.size = new_size;
        try r.buffers.appendSlice(_.allocator, _.buffers.items);
        return r;
    }

    /// Normalize and return an owned slice of chunk views covering `_.size` bytes.
    pub fn toChunks(*_): ![][]const u8 {
        if (_.size == 0) {
            return try unsafe { _.allocator.alloc([]const u8, 0) };
        }

        if (_.offset != 0) {
            _.buffers.items[0] = _.buffers.items[0][_.offset..];
            _.offset = 0;
        }

        let chunks: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer chunks.deinit(_.allocator);

        let off: usize = 0;
        let i: usize = 0;
        while (off < _.size && i < _.buffers.items.len) {
            let buf = _.buffers.items[i];
            off += buf.len;
            if (off > _.size) {
                buf = buf[0 .. buf.len - (off - _.size)];
                _.buffers.items[i] = buf;
            }
            try chunks.append(_.allocator, buf);
            i += 1;
        }

        if (i < _.buffers.items.len) {
            _.buffers.shrinkRetainingCapacity(i);
        }

        return try chunks.toOwnedSlice(_.allocator);
    }

    /// Concatenate all remaining bytes into a single owned slice.
    pub fn toString(*_): ![]u8 {
        const chunks = try _.toChunks();
        defer { unsafe { _.allocator.free(chunks); } }
        let out = try unsafe { _.allocator.alloc(u8, _.size) };
        let pos: usize = 0;
        for (i of 0..chunks.len) {
            const c = chunks[i];
            std.mem.copyForwards(u8, out[pos .. pos + c.len], c);
            pos += c.len;
        }
        return out;
    }

    /// Replace the buffer contents with a single backing slice at `(off, n)`.
    pub fn use(*_, buf: []const u8, off: usize, n: usize): !void {
        _.buffers.clearRetainingCapacity();
        try _.buffers.append(_.allocator, buf);
        _.offset = off;
        _.size = n;
    }

    /// Append a non-empty chunk to the tail of the buffer.
    pub fn push(*_, data: []const u8): !void {
        if (data.len == 0) {
            return;
        }
        _.size += data.len;
        try _.buffers.append(_.allocator, data);
    }

    /// Return `true` if at least `n` unread bytes are available.
    pub fn has(n: usize): bool {
        return _.size >= n;
    }

    /// Advance the read cursor by `n` bytes without copying.
    pub fn skip(*_, n: usize) {
        if (_.size == 0 || n == 0) {
            return;
        }
        _.size -= n;

        if (_.offset + n < _.buffers.items[0].len) {
            _.offset += n;
            return;
        }

        let left = n - (_.buffers.items[0].len - _.offset);
        _.offset = 0;

        let shift: usize = 1;
        while (left > 0 && shift < _.buffers.items.len) {
            const buf = _.buffers.items[shift];
            if (buf.len > left) {
                _.offset = left;
                break;
            }
            left -= buf.len;
            shift += 1;
        }
        _.shiftBuffers(shift);
    }

    /// Copy `n` bytes starting at `off` (must be 0) into `target[target_off..]`.
    pub fn copy(target: []u8, target_off: usize, off: usize, n: usize): !void {
        if (_.size == 0 || n == 0) {
            return;
        }
        if (off != 0) {
            return OffsetBufferError.UnsupportedOffset;
        }

        let toff = target_off;
        const first = _.buffers.items[0];
        const first_copy = @min(n, first.len - _.offset);
        std.mem.copyForwards(u8, target[toff .. toff + first_copy], first[_.offset .. _.offset + first_copy]);

        toff += first_copy;
        let left = n - first_copy;
        let i: usize = 1;
        while (left > 0 && i < _.buffers.items.len) {
            const buf = _.buffers.items[i];
            const to_copy = @min(left, buf.len);
            std.mem.copyForwards(u8, target[toff .. toff + to_copy], buf[0..to_copy]);
            toff += to_copy;
            left -= to_copy;
            i += 1;
        }
    }

    /// Consume and return an owned slice of `n` bytes.
    pub fn take(*_, n: usize): ![]u8 {
        let out = try unsafe { _.allocator.alloc(u8, n) };
        if (n == 0) {
            return out;
        }
        _.size -= n;

        const first_len = _.buffers.items[0].len - _.offset;
        if (first_len == n) {
            const src = _.buffers.items[0][_.offset .. _.offset + n];
            std.mem.copyForwards(u8, out, src);
            _.offset = 0;
            _.shiftBuffers(1);
            return out;
        } else if (first_len > n) {
            const src = _.buffers.items[0][_.offset .. _.offset + n];
            std.mem.copyForwards(u8, out, src);
            _.offset += n;
            return out;
        }

        let to_off: usize = 0;
        let start_off = _.offset;
        _.offset = 0;
        let i: usize = 0;
        while (to_off != n && i < _.buffers.items.len) {
            const buf = _.buffers.items[i];
            const to_copy = @min(buf.len - start_off, n - to_off);
            std.mem.copyForwards(u8, out[to_off .. to_off + to_copy], buf[start_off .. start_off + to_copy]);
            if (start_off + to_copy < buf.len) {
                _.offset = start_off + to_copy;
                break;
            } else {
                to_off += to_copy;
                start_off = 0;
            }
            i += 1;
        }

        _.shiftBuffers(i);
        if (_.buffers.items.len == 0) {
            _.offset = 0;
        }
        return out;
    }

    /// Peek at the next unsigned byte without advancing.
    pub fn peekUInt8(): u8 {
        return _.buffers.items[0][_.offset];
    }

    /// Read and advance by 1 unsigned byte.
    pub fn readUInt8(*_): u8 {
        _.size -= 1;
        const first = _.buffers.items[0];
        const r = first[_.offset];
        _.offset += 1;
        if (_.offset == first.len) {
            _.offset = 0;
            _.shiftBuffers(1);
        }
        return r;
    }

    /// Read an unsigned 16-bit little-endian integer.
    pub fn readUInt16LE(*_): u16 {
        const first = _.buffers.items[0];
        _.size -= 2;

        let r: u16 = 0;
        let shift: usize = 0;
        if (first.len - _.offset >= 2) {
            r = readU16LEAt(first, _.offset);
            shift = 0;
            _.offset += 2;
        } else {
            r = (first[_.offset] as u16) | ((_.buffers.items[1][0] as u16) << 8);
            shift = 1;
            _.offset = 1;
        }

        if (_.offset == _.buffers.items[shift].len) {
            _.offset = 0;
            shift += 1;
        }
        if (shift != 0) {
            _.shiftBuffers(shift);
        }
        return r;
    }

    /// Read an unsigned 24-bit little-endian integer.
    pub fn readUInt24LE(*_): u32 {
        const first = _.buffers.items[0];
        const first_has = first.len - _.offset;

        let r: u32 = 0;
        let shift: usize = 0;
        if (first_has >= 3) {
            r = (readU16LEAt(first, _.offset) as u32) | ((first[_.offset + 2] as u32) << 16);
            shift = 0;
            _.offset += 3;
        } else if (first_has >= 2) {
            r = (readU16LEAt(first, _.offset) as u32) | ((_.buffers.items[1][0] as u32) << 16);
            shift = 1;
            _.offset = 1;
        } else {
            r = first[_.offset] as u32;
            _.offset = 0;
            _.shiftBuffers(1);
            _.size -= 1;
            r |= (_.readUInt16LE() as u32) << 8;
            return r;
        }

        _.size -= 3;
        if (_.offset == _.buffers.items[shift].len) {
            _.offset = 0;
            shift += 1;
        }
        if (shift != 0) {
            _.shiftBuffers(shift);
        }
        return r;
    }

    /// Read an unsigned 32-bit little-endian integer.
    pub fn readUInt32LE(*_): u32 {
        const first = _.buffers.items[0];
        const first_has = first.len - _.offset;

        let r: u32 = 0;
        let shift: usize = 0;
        if (first_has >= 4) {
            r = readU32LEAt(first, _.offset);
            shift = 0;
            _.offset += 4;
        } else if (first_has >= 3) {
            r = (readU16LEAt(first, _.offset) as u32) |
                ((first[_.offset + 2] as u32) << 16) |
                ((_.buffers.items[1][0] as u32) << 24);
            shift = 1;
            _.offset = 1;
        } else if (first_has >= 2) {
            r = readU16LEAt(first, _.offset) as u32;
            _.offset = 0;
            _.shiftBuffers(1);
            _.size -= 2;
            r |= (_.readUInt16LE() as u32) << 16;
            return r;
        } else {
            r = first[_.offset] as u32;
            _.offset = 0;
            _.shiftBuffers(1);
            _.size -= 1;
            r |= _.readUInt24LE() << 8;
            return r;
        }

        _.size -= 4;
        if (_.offset == _.buffers.items[shift].len) {
            _.offset = 0;
            shift += 1;
        }
        if (shift != 0) {
            _.shiftBuffers(shift);
        }
        return r;
    }

    /// Read an unsigned 16-bit big-endian integer.
    pub fn readUInt16BE(*_): u16 {
        const r = _.readUInt16LE();
        return ((r & 0xff) << 8) | (r >> 8);
    }

    /// Read an unsigned 24-bit big-endian integer.
    pub fn readUInt24BE(*_): u32 {
        const r = _.readUInt24LE();
        return ((r & 0xff) << 16) | (((r >> 8) & 0xff) << 8) | (r >> 16);
    }

    /// Read an unsigned 32-bit big-endian integer.
    pub fn readUInt32BE(*_): u32 {
        const r = _.readUInt32LE();
        return ((r & 0xff) << 24) |
            (((r >> 8) & 0xff) << 16) |
            (((r >> 16) & 0xff) << 8) |
            (r >> 24);
    }

    pub fn peekInt8(): i8 {
        return signedInt8(_.peekUInt8());
    }

    pub fn readInt8(*_): i8 {
        return signedInt8(_.readUInt8());
    }

    pub fn readInt16BE(*_): i16 {
        return signedInt16(_.readUInt16BE());
    }

    pub fn readInt16LE(*_): i16 {
        return signedInt16(_.readUInt16LE());
    }

    pub fn readInt24BE(*_): i32 {
        return signedInt24(_.readUInt24BE());
    }

    pub fn readInt24LE(*_): i32 {
        return signedInt24(_.readUInt24LE());
    }

    pub fn readInt32BE(*_): i32 {
        return signedInt32(_.readUInt32BE());
    }

    pub fn readInt32LE(*_): i32 {
        return signedInt32(_.readUInt32LE());
    }
}
