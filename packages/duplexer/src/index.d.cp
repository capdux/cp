// Type definitions for CP

import { StreamEndpoint, DuplexError } from "../../duplexer2/src/index.cp";
export enum DuplexEventKind {
    data,
    close,
    end,
    drain,
    paused,
    resumed,
    err
}

export class DuplexEvent {
    kind: DuplexEventKind,
    payload: &[]u8,
}

export class DuplexStream {
    writer: &mut StreamEndpoint,
    reader: &mut StreamEndpoint,
    alloc: std.mem.Allocator,
    writable: bool,
    readable: bool,
    ended: bool,
    paused: bool,
    destroyed: bool,
    closed: bool,
    last_error: (&[]u8)?,
    events: std.ArrayListUnmanaged(DuplexEvent),
    fn init(alloc: std.mem.Allocator, writer: &mut StreamEndpoint, reader: &mut StreamEndpoint): DuplexStream;
    fn deinit(_: auto);
    fn emit(_: auto, kind: DuplexEventKind, payload: &[]u8): !void;
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto);
    fn destroy(_: auto);
    fn pause(_: auto): !void;
    fn unpause(_: auto): !void;
    fn emitDrain(_: auto): !void;
    fn emitClose(_: auto): !void;
    fn pump(_: auto): !usize;
    fn pollError(_: auto): !(&[]u8)?;
}

export fn duplex(alloc: std.mem.Allocator, writer: &mut StreamEndpoint, reader: &mut StreamEndpoint): DuplexStream;
