// Type definitions for CP

import { JSON, JsonField, JsonTag, JsonValue } from "cap:json";
export fn nanoid(allocator: std.mem.Allocator, size: usize, seed: &mut u64): ![]u8;
export class RpcRequest {
    method: &[]u8,
    args: &[]u8,
    id: (&[]u8)?,
    optional: bool,
}

export class RpcResponse {
    id: &[]u8,
    result: (&[]u8)?,
    err_msg: (&[]u8)?,
}

export union ParsedFrame {
    Request: RpcRequest,
    Response: RpcResponse,
}

export fn serializeRequest(allocator: std.mem.Allocator, req: RpcRequest): ![]u8;
export fn serializeResponse(allocator: std.mem.Allocator, resp: RpcResponse): ![]u8;
export fn deserializeFrame(allocator: std.mem.Allocator, raw: &[]u8): !ParsedFrame;
export class HandlerEntry {
    func: HandlerFn,
    ctx: (&mut anyopaque)?,
}

export class PendingCall {
    id: []u8,
    method: []u8,
    settled: bool,
    resolved: bool,
    result: ([]u8)?,
    err_msg: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BirpcOptions {
    post: PostFn,
    post_ctx: (&mut anyopaque)?,
    timeout_ms: u64,
    seed: u64,
}

export class Birpc {
    allocator: std.mem.Allocator,
    post_fn: PostFn,
    post_ctx: (&mut anyopaque)?,
    timeout_ms: u64,
    closed: bool,
    prng_state: u64,
    handlers: std.StringHashMap(HandlerEntry),
    pending: std.StringHashMap(PendingCall),
    fn init(allocator: std.mem.Allocator, options: BirpcOptions): Birpc;
    fn deinit(_: auto);
    fn register(_: auto, method: &[]u8, func: HandlerFn, ctx: (&mut anyopaque)?): !void;
    fn call(_: auto, method: &[]u8, args: &[]u8): !&[]u8;
    fn callOptional(_: auto, method: &[]u8, args: &[]u8): !&[]u8;
    fn callEvent(_: auto, method: &[]u8, args: &[]u8): !void;
    fn callRaw(_: auto, method: &[]u8, args: &[]u8, event: bool, optional: bool): !&[]u8;
    fn onMessage(_: auto, raw: &[]u8): !void;
    fn getCall(id: &[]u8): PendingCall?;
    fn rejectPendingCalls(_: auto, reason: &[]u8): !usize;
    fn close(_: auto, reason: (&[]u8)?): !usize;
}

export class BirpcGroup {
    allocator: std.mem.Allocator,
    clients: std.ArrayList(*Birpc),
    fn init(allocator: std.mem.Allocator): BirpcGroup;
    fn deinit(_: auto);
    fn addClient(_: auto, client: &mut Birpc): !void;
    fn broadcastEvent(_: auto, method: &[]u8, args: &[]u8): !void;
}

