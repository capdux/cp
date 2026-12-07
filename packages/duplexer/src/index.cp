// Source: npm/duplexer@0.1.2 (https://github.com/Raynos/duplexer, MIT) | Upstream LOC: 87 -> CP LOC: 88 (101.1%)
const std = @import("std");
import { StreamEndpoint, DuplexError } from "../../duplexer2/src/index.cp";

pub const WRITE_METHODS: [3][]const u8 = ["write", "end", "destroy"];
pub const READ_METHODS: [2][]const u8 = ["resume", "pause"];
pub const READ_EVENTS: [2][]const u8 = ["data", "close"];

pub enum DuplexEventKind { data, close, end, drain, paused, resumed, err }
pub struct DuplexEvent {
    pub kind: DuplexEventKind,
    pub payload: []const u8 = "",
}

pub struct DuplexStream {
    pub writer: *StreamEndpoint,
    pub reader: *StreamEndpoint,
    pub alloc: std.mem.Allocator,
    pub writable: bool = true,
    pub readable: bool = true,
    pub ended: bool = false,
    pub paused: bool = false,
    pub destroyed: bool = false,
    pub closed: bool = false,
    pub last_error: ([]const u8)? = null,
    pub events: std.ArrayListUnmanaged(DuplexEvent) = .empty,

    pub static fn init(alloc: std.mem.Allocator, writer: *StreamEndpoint, reader: *StreamEndpoint): DuplexStream {
        return DuplexStream { writer: writer, reader: reader, alloc: alloc, writable: !writer.finished, readable: !reader.ended };
    }
    pub fn deinit(*_) { _.events.deinit(_.alloc); }
    fn emit(*_, kind: DuplexEventKind, payload: []const u8): !void {
        _.events.append(_.alloc, DuplexEvent { kind: kind, payload: payload }) catch return DuplexError.OutOfMemory;
    }
    pub fn write(*_, chunk: []const u8): !bool {
        if (_.destroyed || !_.writable) return DuplexError.StreamEnded;
        const ok = try _.writer.write(chunk);
        if (_.writer.finished) _.writable = false;
        return ok;
    }
    pub fn end(*_) { _.writer.end(); _.writable = false; }
    pub fn destroy(*_) {
        _.destroyed = true;
        _.writable = false;
        _.readable = false;
        _.writer.end();
        _.reader.end();
    }
    pub fn pause(*_): !void { _.paused = true; try _.emit(DuplexEventKind.paused, ""); }
    pub fn unpause(*_): !void { _.paused = false; try _.emit(DuplexEventKind.resumed, ""); }
    pub fn emitDrain(*_): !void { try _.emit(DuplexEventKind.drain, ""); }
    pub fn emitClose(*_): !void { _.closed = true; try _.emit(DuplexEventKind.close, ""); }

    pub fn pump(*_): !usize {
        if (_.paused || _.destroyed) return 0;
        let count: usize = 0;
        while (chunk := _.reader.read()) {
            try _.emit(DuplexEventKind.data, chunk);
            count += 1;
        }
        if (_.reader.ended && !_.ended) {
            _.ended = true;
            _.readable = false;
            try _.emit(DuplexEventKind.end, "");
        }
        return count;
    }

    pub fn pollError(*_): !(([]const u8)?) {
        if (werr := _.writer.last_error) {
            _.writer.last_error = null;
            _.last_error = werr;
            try _.emit(DuplexEventKind.err, werr);
            return werr;
        }
        if (rerr := _.reader.last_error) {
            _.reader.last_error = null;
            _.last_error = rerr;
            try _.emit(DuplexEventKind.err, rerr);
            return rerr;
        }
        return _.last_error;
    }
}

pub fn duplex(alloc: std.mem.Allocator, writer: *StreamEndpoint, reader: *StreamEndpoint): DuplexStream {
    return DuplexStream.init(alloc, writer, reader);
}
