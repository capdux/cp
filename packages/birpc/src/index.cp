// Source: npm/birpc@4.2.0 (https://github.com/antfu-collective/birpc, MIT) | Upstream LOC: 269 -> CP LOC: 292 (108.6%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { JSON, JsonField, JsonTag, JsonValue } from "cap:json";

pub const DEFAULT_TIMEOUT: u64 = 60000;
pub const URL_ALPHABET: []const u8 = "useandom-26T198340PX75pxJACKVERYMINDBUSHWOLF_GQZbfghjklqvwyzrict";

pub const BirpcError = error{
    RpcClosed,
    FunctionNotFound,
    Timeout,
    InvalidFrame,
    Rejected,
};

pub fn nanoid(allocator: std.mem.Allocator, size: usize, seed: *u64): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, size) };
    let state = seed.*;
    if (state == 0) state = 0x9e3779b97f4a7c15;
    for (i of 0..size) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        out[i] = URL_ALPHABET[@as(usize, @intCast(state & 63))];
    }
    seed.* = state;
    return out;
}

pub struct RpcRequest {
    pub method: []const u8,
    pub args: []const u8 = "",
    pub id: ([]const u8)? = null,
    pub optional: bool = false,
}

pub struct RpcResponse {
    pub id: []const u8,
    pub result: ([]const u8)? = null,
    pub err_msg: ([]const u8)? = null,
}

pub union(enum) ParsedFrame {
    Request: RpcRequest,
    Response: RpcResponse,
}

pub fn serializeRequest(allocator: std.mem.Allocator, req: RpcRequest): ([]u8)! {
    let fields = ManagedVec<JsonField>.init(allocator);
    try fields.push(JsonField{ key: "t", value: JsonValue{ tag: JsonTag.String, str_val: "q" } });
    try fields.push(JsonField{ key: "m", value: JsonValue{ tag: JsonTag.String, str_val: req.method } });
    try fields.push(JsonField{ key: "a", value: JsonValue{ tag: JsonTag.String, str_val: req.args } });
    if (id := req.id) {
        try fields.push(JsonField{ key: "i", value: JsonValue{ tag: JsonTag.String, str_val: id } });
    }
    if (req.optional) {
        try fields.push(JsonField{ key: "o", value: JsonValue{ tag: JsonTag.Bool, bool_val: true } });
    }
    return try JSON.stringifyValue(allocator, JsonValue{ tag: JsonTag.Object, obj_val: fields.items });
}

pub fn serializeResponse(allocator: std.mem.Allocator, resp: RpcResponse): ([]u8)! {
    let fields = ManagedVec<JsonField>.init(allocator);
    try fields.push(JsonField{ key: "t", value: JsonValue{ tag: JsonTag.String, str_val: "s" } });
    try fields.push(JsonField{ key: "i", value: JsonValue{ tag: JsonTag.String, str_val: resp.id } });
    if (e := resp.err_msg) {
        try fields.push(JsonField{ key: "e", value: JsonValue{ tag: JsonTag.String, str_val: e } });
    } else if (r := resp.result) {
        try fields.push(JsonField{ key: "r", value: JsonValue{ tag: JsonTag.String, str_val: r } });
    }
    return try JSON.stringifyValue(allocator, JsonValue{ tag: JsonTag.Object, obj_val: fields.items });
}

pub fn deserializeFrame(allocator: std.mem.Allocator, raw: []const u8): ParsedFrame! {
    const val = JSON.parse(allocator, raw) catch return BirpcError.InvalidFrame;
    if (val.tag != JsonTag.Object) return BirpcError.InvalidFrame;
    const t_val = val.get("t") orelse return BirpcError.InvalidFrame;
    const t_str = t_val.asString() orelse return BirpcError.InvalidFrame;

    if (std.mem.eql(u8, t_str, "q")) {
        const m_val = val.get("m") orelse return BirpcError.InvalidFrame;
        const method = m_val.asString() orelse return BirpcError.InvalidFrame;
        let args: []const u8 = "";
        if (a_val := val.get("a")) {
            if (s := a_val.asString()) args = s;
        }
        let id: ([]const u8)? = null;
        if (i_val := val.get("i")) {
            id = i_val.asString();
        }
        let optional = false;
        if (o_val := val.get("o")) {
            if (b := o_val.asBool()) optional = b;
        }
        return ParsedFrame{ Request: RpcRequest{ method: method, args: args, id: id, optional: optional } };
    }
    if (std.mem.eql(u8, t_str, "s")) {
        const i_val = val.get("i") orelse return BirpcError.InvalidFrame;
        const id = i_val.asString() orelse return BirpcError.InvalidFrame;
        let result: ([]const u8)? = null;
        if (r_val := val.get("r")) result = r_val.asString();
        let err_msg: ([]const u8)? = null;
        if (e_val := val.get("e")) err_msg = e_val.asString();
        return ParsedFrame{ Response: RpcResponse{ id: id, result: result, err_msg: err_msg } };
    }
    return BirpcError.InvalidFrame;
}

pub const CtxPtr = (*anyopaque)?;
pub const HandlerFn = *const fn (std.mem.Allocator, []const u8, CtxPtr) anyerror![]u8;
pub const PostFn = *const fn ([]const u8, CtxPtr) anyerror!void;

pub struct HandlerEntry {
    pub func: HandlerFn,
    pub ctx: (*anyopaque)? = null,
}

pub struct PendingCall {
    pub id: []u8,
    pub method: []u8,
    pub settled: bool = false,
    pub resolved: bool = false,
    pub result: ([]u8)? = null,
    pub err_msg: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.id); }
        unsafe { allocator.free(_.method); }
        if (r := _.result) unsafe { allocator.free(r); }
        if (e := _.err_msg) unsafe { allocator.free(e); }
    }
}

pub struct BirpcOptions {
    pub post: PostFn,
    pub post_ctx: (*anyopaque)? = null,
    pub timeout_ms: u64 = DEFAULT_TIMEOUT,
    pub seed: u64 = 0x123456789abcdef0,
}

pub struct Birpc {
    pub allocator: std.mem.Allocator,
    pub post_fn: PostFn,
    pub post_ctx: (*anyopaque)?,
    pub timeout_ms: u64,
    pub closed: bool = false,
    prng_state: u64,
    handlers: std.StringHashMap(HandlerEntry),
    pending: std.StringHashMap(PendingCall),

    pub static fn init(allocator: std.mem.Allocator, options: BirpcOptions): Birpc {
        return Birpc{
            allocator: allocator,
            post_fn: options.post,
            post_ctx: options.post_ctx,
            timeout_ms: options.timeout_ms,
            prng_state: options.seed,
            handlers: std.StringHashMap(HandlerEntry).init(allocator),
            pending: std.StringHashMap(PendingCall).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it = _.pending.valueIterator();
        while (p := it.next()) p.deinit(_.allocator);
        _.pending.deinit();
        _.handlers.deinit();
    }

    pub fn register(*_, method: []const u8, func: HandlerFn, ctx: (*anyopaque)?): void! {
        try _.handlers.put(method, HandlerEntry{ func: func, ctx: ctx });
    }

    pub fn call(*_, method: []const u8, args: []const u8): ([]const u8)! {
        return try _.callRaw(method, args, false, false);
    }

    pub fn callOptional(*_, method: []const u8, args: []const u8): ([]const u8)! {
        return try _.callRaw(method, args, false, true);
    }

    pub fn callEvent(*_, method: []const u8, args: []const u8): void! {
        * = try _.callRaw(method, args, true, false);
    }

    pub fn callRaw(*_, method: []const u8, args: []const u8, event: bool, optional: bool): ([]const u8)! {
        if (_.closed) return BirpcError.RpcClosed;
        if (event) {
            const wire = try serializeRequest(_.allocator, RpcRequest{ method: method, args: args, id: null, optional: optional });
            defer { unsafe { _.allocator.free(wire); } }
            try _.post_fn(wire, _.post_ctx);
            return "";
        }
        const id = try nanoid(_.allocator, 21, &_.prng_state);
        errdefer { unsafe { _.allocator.free(id); } }
        const method_copy = try unsafe { _.allocator.dupe(u8, method) };
        errdefer { unsafe { _.allocator.free(method_copy); } }
        try _.pending.put(id, PendingCall{ id: id, method: method_copy });

        const wire = try serializeRequest(_.allocator, RpcRequest{ method: method, args: args, id: id, optional: optional });
        defer { unsafe { _.allocator.free(wire); } }
        try _.post_fn(wire, _.post_ctx);
        return id;
    }

    pub fn onMessage(*_, raw: []const u8): void! {
        let arena = std.heap.ArenaAllocator.init(_.allocator);
        defer arena.deinit();
        const frame = try deserializeFrame(arena.allocator(), raw);
        switch (frame) {
            ParsedFrame.Request => |req| {
                let result_buf: ([]u8)? = null;
                defer if (r := result_buf) unsafe { _.allocator.free(r); }
                let err_buf: ([]u8)? = null;
                defer if (e := err_buf) unsafe { _.allocator.free(e); }

                if (entry := _.handlers.get(req.method)) {
                    result_buf = entry.func(_.allocator, req.args, entry.ctx) catch |e| blk: {
                        err_buf = try std.fmt.allocPrint(_.allocator, "{s}", .{@errorName(e)});
                        break :blk null;
                    };
                } else if (!req.optional) {
                    err_buf = try std.fmt.allocPrint(_.allocator, "[birpc] function \"{s}\" not found", .{req.method});
                }

                if (req_id := req.id) {
                    const wire = try serializeResponse(_.allocator, RpcResponse{
                        id: req_id,
                        result: result_buf,
                        err_msg: err_buf,
                    });
                    defer { unsafe { _.allocator.free(wire); } }
                    try _.post_fn(wire, _.post_ctx);
                }
            },
            ParsedFrame.Response => |resp| {
                if (pending_ptr := _.pending.getPtr(resp.id)) {
                    pending_ptr.settled = true;
                    if (e := resp.err_msg) {
                        pending_ptr.resolved = false;
                        pending_ptr.err_msg = try unsafe { _.allocator.dupe(u8, e) };
                    } else {
                        pending_ptr.resolved = true;
                        pending_ptr.result = try unsafe { _.allocator.dupe(u8, resp.result orelse "") };
                    }
                }
            },
        }
    }

    pub fn getCall(id: []const u8): PendingCall? {
        return _.pending.get(id);
    }

    pub fn rejectPendingCalls(*_, reason: []const u8): usize! {
        let count: usize = 0;
        let it = _.pending.valueIterator();
        while (p := it.next()) {
            if (!p.settled) {
                p.settled = true;
                p.resolved = false;
                p.err_msg = try unsafe { _.allocator.dupe(u8, reason) };
                count += 1;
            }
        }
        return count;
    }

    pub fn close(*_, reason: ([]const u8)?): usize! {
        _.closed = true;
        return try _.rejectPendingCalls(reason orelse "[birpc] rpc is closed");
    }
}

pub struct BirpcGroup {
    pub allocator: std.mem.Allocator,
    pub clients: std.ArrayList(*Birpc),

    pub static fn init(allocator: std.mem.Allocator): BirpcGroup {
        return BirpcGroup{ allocator: allocator, clients: .empty };
    }

    pub fn deinit(*_) { _.clients.deinit(_.allocator); }

    pub fn addClient(*_, client: *Birpc): void! { try _.clients.append(_.allocator, client); }

    pub fn broadcastEvent(*_, method: []const u8, args: []const u8): void! {
        for (client of _.clients.items) try client.callEvent(method, args);
    }
}
