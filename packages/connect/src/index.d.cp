// Type definitions for CP

import { toLowerByte, eqIgnoreCase } from "cap:ascii";
export class Request {
    url: &[]u8,
    original_url: &[]u8,
    method: &[]u8,
}

export class Response {
    status_code: u16,
    ended: bool,
    body: std.ArrayList(u8),
    fn init(): Response;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn end(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
}

export enum NextAction {
    Continue,
    Done,
    Error
}

export class NextResult {
    action: NextAction,
    err_msg: (&[]u8)?,
    fn next(): NextResult;
    fn done(): NextResult;
    fn fail(msg: &[]u8): NextResult;
}

export enum LayerKind {
    Normal,
    ErrorHandler
}

export class Layer {
    route: []u8,
    kind: LayerKind,
    normal_fn: MiddlewareFn?,
    error_fn: ErrorMiddlewareFn?,
}

export fn getProtohost(url: &[]u8): (&[]u8)?;
export fn extractPathname(url: &[]u8): &[]u8;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export class ConnectApp {
    route: &[]u8,
    stack: std.ArrayList(Layer),
    env: &[]u8,
    fn init(): ConnectApp;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, route: &[]u8, handler: MiddlewareFn): !void;
    fn useError(_: auto, allocator: std.mem.Allocator, route: &[]u8, handler: ErrorMiddlewareFn): !void;
    fn handle(_: auto, allocator: std.mem.Allocator, req: &mut Request, res: &mut Response): !(&[]u8)?;
}

export fn createServer(): ConnectApp;
