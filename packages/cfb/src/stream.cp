// CFB Stream and StreamBuffer: unified buffered read/write/seek/setLen over
// mini-streams (< 4096B) and regular streams (>= 4096B), with automatic
// mini-to-regular promotion and regular-to-mini demotion.

const std = @import("std");
import {
    MINI_STREAM_CUTOFF,
    END_OF_CHAIN,
    DEFAULT_STREAM_MAX_BUFFER_SIZE,
    CfbError,
    SeekFrom,
} from "./consts.cp";
import { MiniAllocator } from "./minialloc.cp";

// ========================================================================= //
// Stream Buffering Constants
// ========================================================================= //

pub const STREAM_BUFFER_MIN: usize = 1024;
pub const STREAM_BUFFER_GROWTH_FACTOR: usize = 4;

/// Reads and writes at least this large bypass `StreamBuffer` and go straight
/// to the underlying sector/mini-sector chain.
const DIRECT_IO_MIN: usize = 64 * 1024;

/// Maximum chunk size per underlying read during `readToEnd`.
const READ_TO_END_CHUNK: usize = 16 * 1024 * 1024;

// ========================================================================= //
// StreamBuffer (Dynamically Growing Stream I/O Buffer)
// ========================================================================= //

/// A buffer for stream data that starts at `STREAM_BUFFER_MIN` (1 KiB),
/// grows by `STREAM_BUFFER_GROWTH_FACTOR` (4x), and never exceeds `max_size`.
pub struct StreamBuffer {
    data: std.ArrayList(u8),
    pos: usize,
    cap: usize,
    max_size: usize,

    /// Allocates a new `StreamBuffer` with maximum size clamped to at least `STREAM_BUFFER_MIN`.
    pub static fn init(alloc: std.mem.Allocator, max_buffer_size: usize): !StreamBuffer {
        const clamped_max = if (max_buffer_size < STREAM_BUFFER_MIN) STREAM_BUFFER_MIN else max_buffer_size;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try buf.resize(alloc, STREAM_BUFFER_MIN);
        let i: usize = 0;
        while (i < STREAM_BUFFER_MIN) : (i += 1) {
            buf.items[i] = 0;
        }
        return StreamBuffer{
            data: buf,
            pos: 0,
            cap: 0,
            max_size: clamped_max,
        };
    }

    /// Allocates a `StreamBuffer` using `DEFAULT_STREAM_MAX_BUFFER_SIZE` (1 MiB).
    pub static fn initDefault(alloc: std.mem.Allocator): !StreamBuffer {
        return StreamBuffer.init(alloc, DEFAULT_STREAM_MAX_BUFFER_SIZE);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        _.pos = 0;
        _.cap = 0;
    }

    pub fn cursor(): usize {
        return _.pos;
    }

    pub fn filledLen(): usize {
        return _.cap;
    }

    pub fn dataLen(): usize {
        return _.data.items.len;
    }

    pub fn hasRemaining(): bool {
        return _.pos < _.cap;
    }

    pub fn remainingSlice(): []const u8 {
        return _.data.items[_.pos.._.cap];
    }

    pub fn filledSlice(): []const u8 {
        return _.data.items[0.._.cap];
    }

    /// Writes bytes into the buffer at the current cursor.
    /// Returns the number of bytes written, or `null` if the buffer is full and cannot grow.
    pub fn writeBytes(*_, alloc: std.mem.Allocator, input: []const u8): !usize? {
        if (_.pos >= _.data.items.len) {
            const grew = try _.grow(alloc);
            if (!grew) return null;
        }
        const avail = _.data.items.len - _.pos;
        const written = if (input.len < avail) input.len else avail;
        let i: usize = 0;
        while (i < written) : (i += 1) {
            _.data.items[_.pos + i] = input[i];
        }
        _.pos += written;
        if (_.cap < _.pos) {
            _.cap = _.pos;
        }
        return written;
    }

    /// Moves the cursor to an absolute position within the buffer.
    pub fn seek(*_, new_pos: usize) {
        _.pos = new_pos;
        if (_.cap < _.pos) {
            _.cap = _.pos;
        }
    }

    /// Sets the filled byte count, clamping the cursor if necessary.
    pub fn setCap(*_, new_cap: usize) {
        _.cap = new_cap;
        if (_.pos > _.cap) {
            _.pos = _.cap;
        }
    }

    /// Clears the filled region and resets cursor to 0.
    pub fn clear(*_) {
        _.pos = 0;
        _.cap = 0;
    }

    /// Advances the read cursor by `amt` bytes.
    pub fn consume(*_, amt: usize) {
        _.pos += amt;
        if (_.pos > _.cap) {
            _.pos = _.cap;
        }
    }

    /// Attempts to grow the buffer by `STREAM_BUFFER_GROWTH_FACTOR`, returning false if at `max_size`.
    pub fn grow(*_, alloc: std.mem.Allocator): !bool {
        if (_.data.items.len >= _.max_size) {
            return false;
        }
        const old_len = _.data.items.len;
        const candidate = old_len * STREAM_BUFFER_GROWTH_FACTOR;
        const new_len = if (candidate > _.max_size) _.max_size else candidate;
        try _.data.resize(alloc, new_len);
        let i: usize = old_len;
        while (i < new_len) : (i += 1) {
            _.data.items[i] = 0;
        }
        return true;
    }

    /// Grows the buffer ahead of a read refill to accommodate `remaining` bytes (up to `max_size`).
    pub fn growForReadRemaining(*_, alloc: std.mem.Allocator, remaining: u64): !void {
        const current_len = _.data.items.len as u64;
        if (remaining <= current_len) return;
        const rem_usize: usize = if (remaining > (_.max_size as u64))
            _.max_size
        else
            remaining as usize;
        let desired = if (rem_usize < _.max_size) rem_usize else _.max_size;
        if (desired < STREAM_BUFFER_MIN) desired = STREAM_BUFFER_MIN;
        if (desired > _.data.items.len) {
            const old_len = _.data.items.len;
            try _.data.resize(alloc, desired);
            let i: usize = old_len;
            while (i < desired) : (i += 1) {
                _.data.items[i] = 0;
            }
        }
    }
}

// ========================================================================= //
// Stream (Unified Buffered Stream Reader / Writer / Seeker)
// ========================================================================= //

/// A stream entry in a compound file, behaving like a seekable in-archive file.
/// Transparently manages mini-stream (< 4096 bytes) vs regular stream (>= 4096 bytes)
/// storage, including automatic promotion and demotion across the 4096-byte cutoff.
pub struct Stream {
    alloc: std.mem.Allocator,
    minialloc: *MiniAllocator,
    stream_id: u32,
    total_len: u64,
    buffer: StreamBuffer,
    buf_offset_from_start: u64,
    dirty: bool,

    /// Opens a `Stream` handle for `stream_id`.
    pub static fn init(
        alloc: std.mem.Allocator,
        minialloc: *MiniAllocator,
        stream_id: u32,
        max_buffer_size: usize,
    ): !Stream {
        const total_len = minialloc.dirEntry(stream_id).stream_len;
        const buffer = try StreamBuffer.init(alloc, max_buffer_size);
        return Stream{
            alloc: alloc,
            minialloc: minialloc,
            stream_id: stream_id,
            total_len: total_len,
            buffer: buffer,
            buf_offset_from_start: 0,
            dirty: false,
        };
    }

    /// Flushes any pending buffered writes and frees the internal stream buffer.
    pub fn deinit(*_) {
        _.flushChanges() catch {};
        _.buffer.deinit(_.alloc);
    }

    /// Returns the current byte length of the stream.
    pub fn len(): u64 {
        return _.total_len;
    }

    /// Returns true if the stream has length 0.
    pub fn isEmpty(): bool {
        return _.total_len == 0;
    }

    /// Returns the underlying directory stream ID.
    pub fn streamId(): u32 {
        return _.stream_id;
    }

    /// Returns the current read/write cursor offset from the start of the stream.
    pub fn currentPosition(): u64 {
        return _.buf_offset_from_start + (_.buffer.cursor() as u64);
    }

    /// Flushes any dirty bytes in `buffer` to the underlying chain.
    pub fn flushChanges(*_): !void {
        if (!_.dirty) return;
        _.dirty = false;
        try writeDataToStream(
            _.alloc,
            _.minialloc,
            _.stream_id,
            _.buf_offset_from_start,
            _.buffer.filledSlice(),
        );
    }

    /// Flushes buffered stream changes and flushes the underlying `MiniAllocator`.
    pub fn flush(*_): !void {
        try _.flushChanges();
        try _.minialloc.flush();
    }

    /// Truncates or zero-extends the stream to `size` bytes.
    /// Does not change the current position unless truncated below it.
    pub fn setLen(*_, size: u64): !void {
        if (size != _.total_len) {
            const cur_pos = _.currentPosition();
            const new_pos = if (cur_pos < size) cur_pos else size;
            try _.flushChanges();
            try resizeStream(_.alloc, _.minialloc, _.stream_id, size);
            _.total_len = size;
            _.buf_offset_from_start = new_pos;
            _.buffer.clear();
        }
    }

    /// Reads directly from the underlying chain into `buf`, bypassing `StreamBuffer`.
    fn readDirect(*_, buf: []u8): !usize {
        try _.flushChanges();
        const position = _.currentPosition();
        _.buf_offset_from_start = position;
        _.buffer.clear();
        const n = try readDataFromStream(_.alloc, _.minialloc, _.stream_id, position, buf);
        _.buf_offset_from_start += n as u64;
        return n;
    }

    /// Ensures buffered read data is available if not at EOF, returning the unread slice.
    pub fn fillBuf(*_): ![]const u8 {
        if (!_.buffer.hasRemaining() && _.currentPosition() < _.total_len) {
            try _.flushChanges();
            _.buf_offset_from_start += _.buffer.cursor() as u64;
            const remaining = _.total_len - _.buf_offset_from_start;
            _.buffer.pos = 0;
            try _.buffer.growForReadRemaining(_.alloc, remaining);
            const cap = try readDataFromStream(
                _.alloc,
                _.minialloc,
                _.stream_id,
                _.buf_offset_from_start,
                _.buffer.data.items,
            );
            _.buffer.setCap(cap);
        }
        return _.buffer.remainingSlice();
    }

    /// Marks `amt` buffered bytes as consumed.
    pub fn consume(*_, amt: usize) {
        _.buffer.consume(amt);
    }

    /// Reads up to `buf.len` bytes from the stream at the current position.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;
        if (buf.len >= DIRECT_IO_MIN && !_.buffer.hasRemaining()) {
            return _.readDirect(buf);
        }
        const buffered = try _.fillBuf();
        const n = if (buf.len < buffered.len) buf.len else buffered.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            buf[i] = buffered[i];
        }
        _.consume(n);
        return n;
    }

    /// Reads exactly `buf.len` bytes or returns `CfbError.UnexpectedEof`.
    pub fn readExact(*_, buf: []u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.read(buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }

    /// Appends all remaining bytes in the stream into `out`, returning the number of bytes read.
    pub fn readToEnd(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !usize {
        const buffered = _.buffer.remainingSlice();
        const buffered_len = buffered.len;
        if (buffered_len > 0) {
            try out.appendSlice(alloc, buffered);
            _.buffer.consume(buffered_len);
        }
        const position = _.currentPosition();
        if (position >= _.total_len) {
            return buffered_len;
        }
        const remaining_u64 = _.total_len - position;
        const remaining = remaining_u64 as usize;

        const cap_u64 = try streamCapacity(_.alloc, _.minialloc, _.stream_id);
        const cap_rem: usize = if (cap_u64 > position) (cap_u64 - position) as usize else 0;
        const to_reserve = if (remaining < cap_rem) remaining else cap_rem;
        try out.ensureUnusedCapacity(alloc, to_reserve);

        let total: usize = 0;
        while (total < remaining) {
            let chunk = remaining - total;
            if (chunk > READ_TO_END_CHUNK) chunk = READ_TO_END_CHUNK;
            const cap_left: usize = if (cap_rem > total) cap_rem - total else 1;
            if (chunk > cap_left) chunk = cap_left;
            const start = out.items.len;
            try out.resize(alloc, start + chunk);
            const num_bytes = _.readDirect(out.items[start .. start + chunk]) catch |e| {
                out.shrinkRetainingCapacity(start);
                return e;
            };
            out.shrinkRetainingCapacity(start + num_bytes);
            if (num_bytes == 0) break;
            total += num_bytes;
        }
        return buffered_len + total;
    }

    /// Reads all remaining bytes of the stream into a newly allocated `[]u8` slice.
    pub fn readAll(*_, alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        * = try _.readToEnd(alloc, &out);
        return out.toOwnedSlice(alloc);
    }

    /// Seeks to a new byte offset within the stream.
    pub fn seek(*_, pos: SeekFrom): !u64 {
        let new_pos: u64 = 0;
        switch (pos) {
            .Start => |delta| {
                if (delta > _.total_len) return CfbError.SeekOutOfBounds;
                new_pos = delta;
            },
            .End => |delta| {
                if (delta > 0) return CfbError.SeekOutOfBounds;
                const abs_delta = (-delta) as u64;
                if (abs_delta > _.total_len) return CfbError.SeekOutOfBounds;
                new_pos = _.total_len - abs_delta;
            },
            .Current => |delta| {
                const old_pos = _.currentPosition();
                if (delta < 0) {
                    const abs_delta = (-delta) as u64;
                    if (abs_delta > old_pos) return CfbError.SeekOutOfBounds;
                    new_pos = old_pos - abs_delta;
                } else {
                    const add_delta = delta as u64;
                    const rem = _.total_len - old_pos;
                    if (add_delta > rem) return CfbError.SeekOutOfBounds;
                    new_pos = old_pos + add_delta;
                }
            },
        }
        const buf_end = _.buf_offset_from_start + (_.buffer.filledLen() as u64);
        if (new_pos < _.buf_offset_from_start || new_pos > buf_end) {
            try _.flushChanges();
            _.buf_offset_from_start = new_pos;
            _.buffer.clear();
        } else {
            _.buffer.seek((new_pos - _.buf_offset_from_start) as usize);
        }
        return new_pos;
    }

    /// Writes `buf` directly to the underlying chain, bypassing `StreamBuffer`.
    fn writeDirect(*_, buf: []const u8): !usize {
        try _.flushChanges();
        const position = _.currentPosition();
        _.buf_offset_from_start = position;
        _.buffer.clear();
        try writeDataToStream(_.alloc, _.minialloc, _.stream_id, position, buf);
        _.buf_offset_from_start = position + (buf.len as u64);
        if (_.buf_offset_from_start > _.total_len) {
            _.total_len = _.buf_offset_from_start;
        }
        return buf.len;
    }

    /// Writes up to `buf.len` bytes into the stream at the current position.
    pub fn write(*_, buf: []const u8): !usize {
        if (buf.len == 0) return 0;
        if (buf.len >= DIRECT_IO_MIN) {
            return _.writeDirect(buf);
        }
        let num_written: usize = 0;
        if (count := try _.buffer.writeBytes(_.alloc, buf)) {
            num_written = count;
        } else {
            try _.flushChanges();
            _.buf_offset_from_start += _.buffer.cursor() as u64;
            _.buffer.clear();
            num_written = (try _.buffer.writeBytes(_.alloc, buf)) ?? 0;
        }
        if (num_written > 0) {
            _.dirty = true;
            const end_pos = _.buf_offset_from_start + (_.buffer.filledLen() as u64);
            if (end_pos > _.total_len) {
                _.total_len = end_pos;
            }
        }
        return num_written;
    }

    /// Writes all bytes of `buf` into the stream.
    pub fn writeAll(*_, buf: []const u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.write(buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }
}

// ========================================================================= //
// Core Stream Storage Operations (Mini <-> Regular Promotion & Demotion)
// ========================================================================= //

/// Returns the byte capacity of the underlying sector/mini-sector chain for `stream_id`.
pub fn streamCapacity(
    alloc: std.mem.Allocator,
    minialloc: *MiniAllocator,
    stream_id: u32,
): !u64 {
    const entry = minialloc.dirEntry(stream_id);
    if (entry.start_sector == END_OF_CHAIN) {
        return 0;
    }
    if (entry.stream_len < (MINI_STREAM_CUTOFF as u64)) {
        let chain = try minialloc.openMiniChain(alloc, entry.start_sector);
        defer chain.deinit(alloc);
        return chain.len();
    }
    let chain = try minialloc.openChain(alloc, entry.start_sector, .Zero);
    defer chain.deinit(alloc);
    return chain.len();
}

/// Reads bytes from `stream_id` starting at `buf_offset_from_start` into `buf`.
pub fn readDataFromStream(
    alloc: std.mem.Allocator,
    minialloc: *MiniAllocator,
    stream_id: u32,
    buf_offset_from_start: u64,
    buf: []u8,
): !usize {
    const entry = minialloc.dirEntry(stream_id);
    const start_sector = entry.start_sector;
    const stream_len = entry.stream_len;
    let num_bytes: usize = 0;
    if (buf_offset_from_start < stream_len) {
        const rem = stream_len - buf_offset_from_start;
        num_bytes = if (rem < (buf.len as u64)) (rem as usize) else buf.len;
    }
    if (num_bytes > 0) {
        if (stream_len < (MINI_STREAM_CUTOFF as u64)) {
            let chain = try minialloc.openMiniChain(alloc, start_sector);
            defer chain.deinit(alloc);
            * = try chain.seek(SeekFrom{ .Start = buf_offset_from_start });
            try chain.readExact(alloc, buf[0..num_bytes]);
        } else {
            let chain = try minialloc.openChain(alloc, start_sector, .Zero);
            defer chain.deinit(alloc);
            * = try chain.seek(SeekFrom{ .Start = buf_offset_from_start });
            try chain.readExact(buf[0..num_bytes]);
        }
    }
    return num_bytes;
}

/// Writes `buf` into `stream_id` at `buf_offset_from_start`, automatically promoting
/// a mini-stream to a regular sector chain when the new length reaches `MINI_STREAM_CUTOFF`.
pub fn writeDataToStream(
    alloc: std.mem.Allocator,
    minialloc: *MiniAllocator,
    stream_id: u32,
    buf_offset_from_start: u64,
    buf: []const u8,
): !void {
    try minialloc.checkNotShared(stream_id);
    const entry = minialloc.dirEntry(stream_id);
    const old_start_sector = entry.start_sector;
    const old_stream_len = entry.stream_len;
    const end_off = buf_offset_from_start + (buf.len as u64);
    const new_stream_len = if (old_stream_len > end_off) old_stream_len else end_off;

    let new_start_sector: u32 = old_start_sector;

    if (old_start_sector == END_OF_CHAIN) {
        // Case 1: Empty stream with no chain yet.
        if (new_stream_len < (MINI_STREAM_CUTOFF as u64)) {
            // Case 1a: Place in a new mini-chain.
            let chain = try minialloc.openMiniChain(alloc, END_OF_CHAIN);
            defer chain.deinit(alloc);
            try chain.writeAll(alloc, buf);
            new_start_sector = chain.startSectorId();
        } else {
            // Case 1b: Place in a new regular chain.
            let chain = try minialloc.openChain(alloc, END_OF_CHAIN, .Zero);
            defer chain.deinit(alloc);
            try chain.writeAll(alloc, buf);
            new_start_sector = chain.startSectorId();
        }
    } else if (old_stream_len < (MINI_STREAM_CUTOFF as u64)) {
        // Case 2: Stream currently lives in a mini-chain.
        if (new_stream_len < (MINI_STREAM_CUTOFF as u64)) {
            // Case 2a: Stays in existing mini-chain.
            let chain = try minialloc.openMiniChain(alloc, old_start_sector);
            defer chain.deinit(alloc);
            * = try chain.seek(SeekFrom{ .Start = buf_offset_from_start });
            try chain.writeAll(alloc, buf);
            new_start_sector = old_start_sector;
        } else {
            // Case 2b: Promote from mini-stream to a new regular sector chain!
            // Preserve existing bytes [0..old_stream_len] (or prefix up to buf_offset_from_start
            // plus any tail beyond end_off — here end_off >= MINI_STREAM_CUTOFF > old_stream_len,
            // so we only need prefix [0..buf_offset_from_start]).
            let tmp = try unsafe { alloc.alloc(u8, buf_offset_from_start as usize) };
            defer { unsafe { alloc.free(tmp); } }
            {
                let old_chain = try minialloc.openMiniChain(alloc, old_start_sector);
                try old_chain.readExact(alloc, tmp);
                try old_chain.free(alloc);
            }
            let new_chain = try minialloc.openChain(alloc, END_OF_CHAIN, .Zero);
            defer new_chain.deinit(alloc);
            try new_chain.writeAll(alloc, tmp);
            try new_chain.writeAll(alloc, buf);
            new_start_sector = new_chain.startSectorId();
        }
    } else {
        // Case 3: Stream already lives in a regular chain.
        let chain = try minialloc.openChain(alloc, old_start_sector, .Zero);
        defer chain.deinit(alloc);
        * = try chain.seek(SeekFrom{ .Start = buf_offset_from_start });
        try chain.writeAll(alloc, buf);
        new_start_sector = old_start_sector;
    }

    try minialloc.updateStreamLocation(alloc, stream_id, new_start_sector, new_stream_len);
}

/// Resizes `stream_id` to `new_stream_len`, zero-padding on growth, truncating on shrink,
/// and migrating between mini-stream and regular chain when crossing `MINI_STREAM_CUTOFF`.
pub fn resizeStream(
    alloc: std.mem.Allocator,
    minialloc: *MiniAllocator,
    stream_id: u32,
    new_stream_len: u64,
): !void {
    try minialloc.checkNotShared(stream_id);
    const entry = minialloc.dirEntry(stream_id);
    const old_start_sector = entry.start_sector;
    const old_stream_len = entry.stream_len;

    let new_start_sector: u32 = old_start_sector;

    if (old_start_sector == END_OF_CHAIN) {
        // Case 1: Stream currently has no chain.
        if (new_stream_len < (MINI_STREAM_CUTOFF as u64)) {
            let chain = try minialloc.openMiniChain(alloc, END_OF_CHAIN);
            defer chain.deinit(alloc);
            try chain.setLen(alloc, new_stream_len);
            new_start_sector = chain.startSectorId();
        } else {
            let chain = try minialloc.openChain(alloc, END_OF_CHAIN, .Zero);
            defer chain.deinit(alloc);
            try chain.setLen(alloc, new_stream_len);
            new_start_sector = chain.startSectorId();
        }
    } else if (old_stream_len < (MINI_STREAM_CUTOFF as u64)) {
        // Case 2: Stream currently lives in a mini-chain.
        if (new_stream_len == 0) {
            try minialloc.freeMiniChain(alloc, old_start_sector);
            new_start_sector = END_OF_CHAIN;
        } else if (new_stream_len < (MINI_STREAM_CUTOFF as u64)) {
            let chain = try minialloc.openMiniChain(alloc, old_start_sector);
            defer chain.deinit(alloc);
            if (new_stream_len > old_stream_len) {
                try chain.zeroTail(alloc, old_stream_len);
            }
            try chain.setLen(alloc, new_stream_len);
            new_start_sector = old_start_sector;
        } else {
            // Case 2c: Promote from mini-chain to regular chain.
            let tmp = try unsafe { alloc.alloc(u8, old_stream_len as usize) };
            defer { unsafe { alloc.free(tmp); } }
            {
                let old_chain = try minialloc.openMiniChain(alloc, old_start_sector);
                try old_chain.readExact(alloc, tmp);
                try old_chain.free(alloc);
            }
            let new_chain = try minialloc.openChain(alloc, END_OF_CHAIN, .Zero);
            defer new_chain.deinit(alloc);
            try new_chain.writeAll(alloc, tmp);
            try new_chain.setLen(alloc, new_stream_len);
            new_start_sector = new_chain.startSectorId();
        }
    } else {
        // Case 3: Stream currently lives in a regular chain.
        if (new_stream_len == 0) {
            try minialloc.freeChain(alloc, old_start_sector);
            new_start_sector = END_OF_CHAIN;
        } else if (new_stream_len < (MINI_STREAM_CUTOFF as u64)) {
            // Case 3b: Demote from regular chain to mini-chain.
            let tmp = try unsafe { alloc.alloc(u8, new_stream_len as usize) };
            defer { unsafe { alloc.free(tmp); } }
            {
                let old_chain = try minialloc.openChain(alloc, old_start_sector, .Zero);
                try old_chain.readExact(tmp);
                try old_chain.free(alloc);
            }
            let new_chain = try minialloc.openMiniChain(alloc, END_OF_CHAIN);
            defer new_chain.deinit(alloc);
            try new_chain.writeAll(alloc, tmp);
            new_start_sector = new_chain.startSectorId();
        } else {
            let chain = try minialloc.openChain(alloc, old_start_sector, .Zero);
            defer chain.deinit(alloc);
            if (new_stream_len > old_stream_len) {
                try chain.zeroTail(alloc, old_stream_len);
            }
            try chain.setLen(alloc, new_stream_len);
            new_start_sector = old_start_sector;
        }
    }

    try minialloc.updateStreamLocation(alloc, stream_id, new_start_sector, new_stream_len);
}
