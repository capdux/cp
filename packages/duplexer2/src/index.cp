// Source: npm/duplexer2@0.1.4 (https://github.com/deoxxa/duplexer2, BSD-3-Clause) | Upstream LOC: 76 -> CP LOC: 84 (110.5%)
const std = @import("std");
pub const DuplexError = error { StreamEnded, OutOfMemory };
pub struct DuplexOptions {
    bubble_errors: bool = true,
    object_mode: bool = false,
    high_water_mark: usize = 16384,
}
pub struct StreamEndpoint {
    items: std.ArrayListUnmanaged([]const u8),
    head: usize = 0,
    alloc: std.mem.Allocator,
    finished: bool = false,
    ended: bool = false,
    last_error: ([]const u8)? = null,

    pub static fn init(alloc: std.mem.Allocator): StreamEndpoint { return StreamEndpoint { items: .empty, alloc: alloc }; }
    pub fn deinit(*_) { _.items.deinit(_.alloc); }
    pub fn write(*_, chunk: []const u8): !bool {
        if (_.finished) return DuplexError.StreamEnded;
        _.items.append(_.alloc, chunk) catch return DuplexError.OutOfMemory;
        return true;
    }
    pub fn push(*_, chunk: ([]const u8)?): !void {
        if (c := chunk) { _.items.append(_.alloc, c) catch return DuplexError.OutOfMemory; } else { _.ended = true; }
    }
    pub fn read(*_): ([]const u8)? {
        if (_.head >= _.items.items.len) return null;
        const c = _.items.items[_.head];
        _.head += 1;
        if (_.head == _.items.items.len) { _.items.clearRetainingCapacity(); _.head = 0; }
        return c;
    }
    pub fn end(*_) { _.finished = true; _.ended = true; }
    pub fn emitError(*_, msg: []const u8) { _.last_error = msg; }
}

pub struct DuplexWrapper {
    writable: *StreamEndpoint,
    readable: *StreamEndpoint,
    output: StreamEndpoint,
    options: DuplexOptions,
    waiting: bool = false,
    finished: bool = false,
    ended: bool = false,
    last_error: ([]const u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, options: DuplexOptions?, writable: *StreamEndpoint, readable: *StreamEndpoint): DuplexWrapper {
        return DuplexWrapper { writable: writable, readable: readable, output: StreamEndpoint.init(alloc), options: options ?? DuplexOptions {} };
    }
    pub fn deinit(*_) { _.output.deinit(); }
    pub fn write(*_, chunk: []const u8): !bool {
        if (_.finished) return DuplexError.StreamEnded;
        const ok = try _.writable.write(chunk);
        if (_.writable.finished) _.finished = true;
        return ok;
    }
    pub fn end(*_) { _.finished = true; _.writable.end(); }
    pub fn syncFinish(*_) { if (_.writable.finished && !_.finished) _.finished = true; }
    pub fn pumpRead(*_): !usize {
        let reads: usize = 0;
        while (buf := _.readable.read()) { try _.output.push(buf); reads += 1; }
        if (reads == 0) _.waiting = true;
        if (_.readable.ended) _.ended = true;
        return reads;
    }
    pub fn notifyReadable(*_): !void {
        if (_.waiting) { _.waiting = false; * = try _.pumpRead(); }
    }
    pub fn read(*_): !(([]const u8)?) {
        if (_.output.head >= _.output.items.items.len) * = try _.pumpRead();
        return _.output.read();
    }
    pub fn pollError(*_): ([]const u8)? {
        if (!_.options.bubble_errors) return _.last_error;
        if (err := _.writable.last_error) { _.last_error = err; return err; }
        if (err := _.readable.last_error) { _.last_error = err; return err; }
        return _.last_error;
    }
}

pub fn duplex2(alloc: std.mem.Allocator, options: DuplexOptions?, writable: *StreamEndpoint, readable: *StreamEndpoint): DuplexWrapper {
    return DuplexWrapper.init(alloc, options, writable, readable);
}
