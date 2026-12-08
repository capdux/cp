import { AbortSignal } from "./state.cp";
import { Readable, Writable } from "./node_streams.cp";
import { ReadableStream, WritableStream } from "./web_streams.cp";
const std = @import("std");

pub fn readableToWeb(r: Readable): ReadableStream {
    return ReadableStream.fromReadable(r);
}

pub fn readableFromWeb(rs: *ReadableStream, encoding: string?, sig: (*const AbortSignal)?): *Readable {
    if (enc := encoding) rs.inner.setEncoding(enc);
    if (s := sig) rs.inner.applyAbortSignal(s);
    return &rs.inner;
}

pub fn writableToWeb(w: Writable): WritableStream {
    return WritableStream.fromWritable(w);
}

pub fn writableFromWeb(ws: *WritableStream, sig: (*const AbortSignal)?): *Writable {
    if (s := sig) ws.inner.applyAbortSignal(s);
    return &ws.inner;
}

pub fn collectReadable(allocator: std.mem.Allocator, r: *Readable): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    while (chunk := r.read()) {
        defer r.allocator.free(chunk);
        try out.appendSlice(allocator, chunk);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn isReadableStreamErrored(rs: *const ReadableStream): bool {
    return rs.isErrored();
}

pub fn isReadableStreamDisturbed(rs: *const ReadableStream): bool {
    return rs.isDisturbed();
}

pub fn isWritableStreamErrored(ws: *const WritableStream): bool {
    return ws.isErrored();
}

pub fn addAbortSignalReadable(sig: *const AbortSignal, r: *Readable): *Readable {
    r.applyAbortSignal(sig);
    return r;
}

pub fn addAbortSignalWritable(sig: *const AbortSignal, w: *Writable): *Writable {
    w.applyAbortSignal(sig);
    return w;
}

pub fn pipeAllReadableStreams(src: *ReadableStream, dst: *WritableStream): !usize {
    return try src.pipeTo(dst);
}
