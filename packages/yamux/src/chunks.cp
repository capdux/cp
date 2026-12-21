// Chunked byte queue (`Chunk` and `Chunks`) mirroring `yamux/src/chunks.rs`.

const std = @import("std");

let EMPTY_CHUNK_BUF: [0]u8 = [];

fn emptyMutBytes(): []u8 {
    return &EMPTY_CHUNK_BUF;
}

/// A single owned byte buffer with a read cursor offset.
pub struct Chunk {
    pub data: []u8,
    pub pos: usize,

    pub static fn init(data: []u8): Chunk {
        return Chunk {
            data: data,
            pos: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
        _.data = emptyMutBytes();
        _.pos = 0;
    }

    /// Returns `true` if no unread bytes remain in this chunk.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the number of unread bytes remaining in this chunk.
    pub fn len(): usize {
        return _.data.len - _.pos;
    }

    /// Returns the number of bytes already consumed from this chunk.
    pub fn offset(): usize {
        return _.pos;
    }

    /// Advances the read cursor by `amount` bytes.
    pub fn advance(*_, amount: usize) {
        if (_.pos + amount > _.data.len) {
            @panic("yamux Chunk.advance out of bounds");
        }
        _.pos += amount;
    }

    /// Returns a slice of the unread bytes in this chunk.
    pub fn asSlice(): []const u8 {
        return _.data[_.pos..];
    }
}

/// A FIFO sequence of `Chunk`s tracking total unread byte length in O(1).
pub struct Chunks {
    pub seq: std.ArrayList(Chunk),
    pub head: usize,
    pub total_raw_len: usize,

    pub static fn init(): Chunks {
        return Chunks {
            seq: std.ArrayList(Chunk).empty,
            head: 0,
            total_raw_len: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i = _.head;
        while (i < _.seq.items.len) {
            _.seq.items[i].deinit(alloc);
            i += 1;
        }
        _.seq.deinit(alloc);
        _.head = 0;
        _.total_raw_len = 0;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i = _.head;
        while (i < _.seq.items.len) {
            _.seq.items[i].deinit(alloc);
            i += 1;
        }
        _.seq.clearRetainingCapacity();
        _.head = 0;
        _.total_raw_len = 0;
    }

    /// Returns the total unread bytes across all queued chunks.
    pub fn len(): usize {
        if (_.head >= _.seq.items.len) return 0;
        return _.total_raw_len - _.seq.items[_.head].offset();
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Appends an owned byte slice to the back of the queue.
    pub fn pushOwned(*_, alloc: std.mem.Allocator, buf: []u8): !void {
        if (buf.len == 0) {
            unsafe { alloc.free(buf); }
            return;
        }
        _.total_raw_len += buf.len;
        try _.seq.append(alloc, Chunk.init(buf));
    }

    /// Copies `bytes` and appends them as a new chunk.
    pub fn pushCopy(*_, alloc: std.mem.Allocator, bytes: []const u8): !void {
        if (bytes.len == 0) return;
        const dup = try unsafe { alloc.dupe(u8, bytes) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.pushOwned(alloc, dup);
    }

    /// Returns a mutable pointer to the front chunk, if any.
    pub fn frontMut(*_): *Chunk? {
        if (_.head >= _.seq.items.len) return null;
        return &_.seq.items[_.head];
    }

    /// Pops and returns the front chunk, updating `total_raw_len`.
    pub fn pop(*_): Chunk? {
        if (_.head >= _.seq.items.len) return null;
        const c = _.seq.items[_.head];
        _.head += 1;
        _.total_raw_len -= c.data.len;
        if (_.head == _.seq.items.len) {
            _.seq.clearRetainingCapacity();
            _.head = 0;
        } else if (_.head > 64 && _.head * 2 >= _.seq.items.len) {
            const rem = _.seq.items.len - _.head;
            let k: usize = 0;
            while (k < rem) {
                _.seq.items[k] = _.seq.items[_.head + k];
                k += 1;
            }
            _.seq.shrinkRetainingCapacity(rem);
            _.head = 0;
        }
        return c;
    }

    /// Copies up to `dst.len` unread bytes into `dst`, freeing exhausted chunks.
    pub fn readInto(*_, alloc: std.mem.Allocator, dst: []u8): usize {
        let written: usize = 0;
        while (written < dst.len) {
            let front = _.frontMut() orelse break;
            const avail = front.asSlice();
            const take = if (avail.len < dst.len - written) avail.len else dst.len - written;
            @memcpy(dst[written .. written + take], avail[0..take]);
            front.advance(take);
            written += take;
            if (front.isEmpty()) {
                let done_chunk = _.pop().?;
                done_chunk.deinit(alloc);
            }
        }
        return written;
    }
}
