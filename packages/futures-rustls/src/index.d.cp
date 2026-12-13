// Type definitions for CP

import { MemoryTransport, PollSize, PollStatus, TlsSession } from "./common.cp";
import { ClientTlsStream } from "./client.cp";
import { ServerTlsStream } from "./server.cp";
export enum TlsStreamKind {
    Client,
    Server
}

export class TlsStream {
    kind: TlsStreamKind,
    client_stream: ClientTlsStream?,
    server_stream: ServerTlsStream?,
    fn fromClient(s: ClientTlsStream): TlsStream;
    fn fromServer(s: ServerTlsStream): TlsStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isClient(): bool;
    fn isServer(): bool;
    fn sessionMut(_: auto): &mut TlsSession;
    fn ioMut(_: auto): &mut MemoryTransport;
    fn pollRead(_: auto, allocator: std.mem.Allocator, buf: []u8): !PollSize;
    fn pollWrite(_: auto, allocator: std.mem.Allocator, buf: &[]u8): !PollSize;
    fn pollWriteVectored(_: auto, allocator: std.mem.Allocator, bufs: &[]&[]u8): !PollSize;
    fn pollFlush(_: auto, allocator: std.mem.Allocator): !PollStatus;
    fn pollClose(_: auto, allocator: std.mem.Allocator): !PollStatus;
}

export fn pumpWire(allocator: std.mem.Allocator, src: &mut MemoryTransport, dst: &mut MemoryTransport): !usize;
