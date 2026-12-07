// Type definitions for CP

import { toLowerByte, eqIgnoreCase } from "cap:ascii";
export class HeaderInput {
    name: &[]u8,
    value: &[]u8,
}

export class HeaderEntry {
    name: []u8,
    value: []u8,
}

export class ResponseOptions {
    status_code: u16,
    headers: &[]HeaderInput,
    body: &[]u8,
    url: &[]u8,
}

export class Response {
    allocator: std.mem.Allocator,
    status_code: u16,
    headers: std.ArrayListUnmanaged(HeaderEntry),
    body: []u8,
    url: []u8,
    complete: bool,
    body_pushed: bool,
    fn init(allocator: std.mem.Allocator, opts: ResponseOptions): !Response;
    fn read(_: auto): (&[]u8)?;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn deinit(_: auto);
}

