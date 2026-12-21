// Source: npm/select-hose@2.0.0 (https://github.com/indutny/select-hose, MIT) | Upstream LOC: 101 -> CP LOC: 121 (119.8%)
const std = @import("std");

pub const ERR_NOT_ENOUGH_DATA: []const u8 = "Not enough data to recognize protocol";

pub struct FilterDecision {
    pub protocol: ([]const u8)? = null,
    pub err_msg: ([]const u8)? = null,
    pub static fn pending(): FilterDecision { return FilterDecision {}; }
    pub static fn select(proto: []const u8): FilterDecision { return FilterDecision { protocol: proto }; }
    pub static fn fail(msg: []const u8): FilterDecision { return FilterDecision { err_msg: msg }; }
}

pub const FilterFn = *const fn ([]const u8) FilterDecision;
pub const DataListener = *const fn ([]const u8, *anyopaque) void;
pub const SelectListener = *const fn ([]const u8, *HoseSocket, *anyopaque) void;
pub const ErrorListener = *const fn ([]const u8, *anyopaque) void;

pub struct HoseSocket {
    pub paused: bool = false,
    pub attached_hose: bool = false,
    pub supports_unshift: bool = true,
    pub allocator: std.mem.Allocator,
    pub pending_data: std.ArrayListUnmanaged(u8),
    pub data_cb: DataListener? = null,
    pub data_ctx: (*anyopaque)? = null,

    pub static fn init(allocator: std.mem.Allocator): HoseSocket {
        return HoseSocket { allocator: allocator, pending_data: .empty };
    }
    pub fn deinit(*_) { _.pending_data.deinit(_.allocator); }
    pub fn pause(*_) { _.paused = true; }
    pub fn resumeStream(*_) { _.paused = false; }

    pub fn onData(*_, cb: DataListener, ctx: *anyopaque) {
        _.data_cb = cb;
        _.data_ctx = ctx;
    }

    pub fn unshift(*_, chunk: []const u8): !void {
        if (chunk.len == 0) return;
        try _.pending_data.insertSlice(_.allocator, 0, chunk);
    }

    pub fn deliver(*_, chunk: []const u8) {
        if (cb := _.data_cb) { cb(chunk, _.data_ctx.?); }
    }
}

pub struct Hose {
    pub socket: *HoseSocket,
    pub filter: FilterFn,
    pub buffer: std.ArrayListUnmanaged(u8),
    pub detached: bool = false,
    pub select_cb: SelectListener? = null,
    pub select_ctx: (*anyopaque)? = null,
    pub error_cb: ErrorListener? = null,
    pub error_ctx: (*anyopaque)? = null,

    pub static fn create(socket: *HoseSocket, filter: FilterFn): Hose {
        socket.attached_hose = true;
        return Hose { socket: socket, filter: filter, buffer: .empty };
    }
    pub fn deinit(*_) { _.buffer.deinit(_.socket.allocator); }

    pub fn onSelect(*_, cb: SelectListener, ctx: *anyopaque) {
        _.select_cb = cb;
        _.select_ctx = ctx;
    }

    pub fn onErrorListener(*_, cb: ErrorListener, ctx: *anyopaque) {
        _.error_cb = cb;
        _.error_ctx = ctx;
    }

    pub fn detach(*_) {
        _.socket.pause();
        _.socket.attached_hose = false;
        _.detached = true;
    }

    pub fn reemit(*_): !void {
        const buffered = try unsafe { _.socket.allocator.dupe(u8, _.buffer.items) };
        defer { unsafe { _.socket.allocator.free(buffered); } }
        _.buffer.clearRetainingCapacity();
        if (_.socket.supports_unshift) {
            try _.socket.unshift(buffered);
            if (_.socket.data_cb != null) {
                _.socket.resumeStream();
                const all = try unsafe { _.socket.allocator.dupe(u8, _.socket.pending_data.items) };
                defer { unsafe { _.socket.allocator.free(all); } }
                _.socket.pending_data.clearRetainingCapacity();
                _.socket.deliver(all);
            }
            return;
        }
        _.socket.deliver(buffered);
        _.socket.resumeStream();
    }

    pub fn onError(*_, err_msg: []const u8) {
        _.detach();
        if (cb := _.error_cb) { cb(err_msg, _.error_ctx.?); }
    }

    pub fn onData(*_, chunk: []const u8): !void {
        if (_.detached) { _.socket.deliver(chunk); return; }
        try _.buffer.appendSlice(_.socket.allocator, chunk);
        const res = _.filter(_.buffer.items);
        if (msg := res.err_msg) { _.onError(msg); return; }
        if (proto := res.protocol) {
            _.detach();
            if (cb := _.select_cb) { cb(proto, _.socket, _.select_ctx.?); }
            try _.reemit();
        }
    }

    pub fn onEnd(*_) {
        if (!_.detached) _.onError(ERR_NOT_ENOUGH_DATA);
    }
}
