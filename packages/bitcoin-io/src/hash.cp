// packages/bitcoin-io/src/hash.cp
// I/O hashing writers and hashReader utilities backed by cap:crypto

import { IoError } from "./error.cp";
import { BufReader, Writer, WriteVTable } from "./io.cp";
import { sha256Raw, sha512Raw, sha1Raw, sha384Raw } from "cap:crypto";
const std = @import("std");

/// Streaming SHA-256 writer implementing bitcoin-io Write.
pub struct Sha256Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): Sha256Writer {
        return Sha256Writer { alloc: alloc, buf: std.ArrayListUnmanaged(u8).empty };
    }

    fn write(*_, data: []const u8): usize ! IoError {
        _.buf.appendSlice(_.alloc, data) catch return error.OutOfMemory;
        return data.len;
    }

    fn flush(*_): void ! IoError {}

    fn finalize(): [32]u8 {
        let out: [32]u8 = undefined;
        sha256Raw(&out, _.buf.items);
        return out;
    }

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SHA256_W_VTABLE } };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}

fn sha256WriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const w: *Sha256Writer = unsafe { @ptrCast(@alignCast(ptr)) };
    return w.write(data);
}
fn sha256FlushFn(_ptr: *anyopaque): void ! IoError {
    * = _ptr;
}
const SHA256_W_VTABLE = WriteVTable { writeFn: &sha256WriteFn, flushFn: &sha256FlushFn };

/// Streaming Bitcoin double-SHA256 (sha256d) writer.
pub struct Sha256dWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): Sha256dWriter {
        return Sha256dWriter { alloc: alloc, buf: std.ArrayListUnmanaged(u8).empty };
    }

    fn write(*_, data: []const u8): usize ! IoError {
        _.buf.appendSlice(_.alloc, data) catch return error.OutOfMemory;
        return data.len;
    }

    fn flush(*_): void ! IoError {}

    fn finalize(): [32]u8 {
        let first: [32]u8 = undefined;
        let second: [32]u8 = undefined;
        sha256Raw(&first, _.buf.items);
        sha256Raw(&second, &first);
        return second;
    }

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SHA256D_W_VTABLE } };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}

fn sha256dWriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const w: *Sha256dWriter = unsafe { @ptrCast(@alignCast(ptr)) };
    return w.write(data);
}
const SHA256D_W_VTABLE = WriteVTable { writeFn: &sha256dWriteFn, flushFn: &sha256FlushFn };

/// Streaming SHA-512 writer.
pub struct Sha512Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): Sha512Writer {
        return Sha512Writer { alloc: alloc, buf: std.ArrayListUnmanaged(u8).empty };
    }

    fn write(*_, data: []const u8): usize ! IoError {
        _.buf.appendSlice(_.alloc, data) catch return error.OutOfMemory;
        return data.len;
    }

    fn flush(*_): void ! IoError {}

    fn finalize(): [64]u8 {
        let out: [64]u8 = undefined;
        sha512Raw(&out, _.buf.items);
        return out;
    }

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SHA512_W_VTABLE } };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}

fn sha512WriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const w: *Sha512Writer = unsafe { @ptrCast(@alignCast(ptr)) };
    return w.write(data);
}
const SHA512_W_VTABLE = WriteVTable { writeFn: &sha512WriteFn, flushFn: &sha256FlushFn };

/// Streaming SHA-1 writer.
pub struct Sha1Writer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): Sha1Writer {
        return Sha1Writer { alloc: alloc, buf: std.ArrayListUnmanaged(u8).empty };
    }

    fn write(*_, data: []const u8): usize ! IoError {
        _.buf.appendSlice(_.alloc, data) catch return error.OutOfMemory;
        return data.len;
    }

    fn flush(*_): void ! IoError {}

    fn finalize(): [20]u8 {
        let out: [20]u8 = undefined;
        sha1Raw(&out, _.buf.items);
        return out;
    }

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SHA1_W_VTABLE } };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}

fn sha1WriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const w: *Sha1Writer = unsafe { @ptrCast(@alignCast(ptr)) };
    return w.write(data);
}
const SHA1_W_VTABLE = WriteVTable { writeFn: &sha1WriteFn, flushFn: &sha256FlushFn };

/// Hashes all remaining bytes from a BufReader using SHA-256 (mirrors bitcoin_io::hash_reader).
pub fn hashReaderSha256(alloc: std.mem.Allocator, reader: *BufReader): ([32]u8) ! IoError {
    let hw = Sha256Writer.init(alloc);
    defer hw.deinit();
    while (true) {
        const chunk = try reader.fillBuf();
        if (chunk.len == 0) break;
        * = try hw.write(chunk);
        reader.consume(chunk.len);
    }
    return hw.finalize();
}

/// Hashes all remaining bytes from a BufReader using Bitcoin double-SHA256 (sha256d).
pub fn hashReaderSha256d(alloc: std.mem.Allocator, reader: *BufReader): ([32]u8) ! IoError {
    let hw = Sha256dWriter.init(alloc);
    defer hw.deinit();
    while (true) {
        const chunk = try reader.fillBuf();
        if (chunk.len == 0) break;
        * = try hw.write(chunk);
        reader.consume(chunk.len);
    }
    return hw.finalize();
}

/// Hashes all remaining bytes from a BufReader using SHA-512.
pub fn hashReaderSha512(alloc: std.mem.Allocator, reader: *BufReader): ([64]u8) ! IoError {
    let hw = Sha512Writer.init(alloc);
    defer hw.deinit();
    while (true) {
        const chunk = try reader.fillBuf();
        if (chunk.len == 0) break;
        * = try hw.write(chunk);
        reader.consume(chunk.len);
    }
    return hw.finalize();
}

/// Hashes all remaining bytes from a BufReader using SHA-384.
pub fn hashReaderSha384(alloc: std.mem.Allocator, reader: *BufReader): ([48]u8) ! IoError {
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);
    while (true) {
        const chunk = try reader.fillBuf();
        if (chunk.len == 0) break;
        buf.appendSlice(alloc, chunk) catch return error.OutOfMemory;
        reader.consume(chunk.len);
    }
    let out: [48]u8 = undefined;
    sha384Raw(&out, buf.items);
    return out;
}
