// Tests for iovec (crates.io/iovec@0.1.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    MAX_LENGTH,
    IoVec,
    IoVecMut,
    WindowsIoVec,
    WindowsIoVecMut,
    UnknownIoVec,
    UnknownIoVecMut,
    iovecsAsOsSlice,
    iovecsAsOsSliceMut,
    totalBytes,
    gatherInto,
    scatterFrom,
} from "iovec";

test("iovec: fromBytes rejects empty slice and wraps non-empty slice", () => {
    const empty = IoVec.fromBytes("");
    expect(empty == null).toBe(true);

    const v = IoVec.fromBytes("hello world").?;
    expect(v.len() == 11).toBe(true);
    expect(v.isEmpty()).toBe(false);
    expect(std.mem.eql(u8, v.asBytes(), "hello world")).toBe(true);
    expect(MAX_LENGTH > 0).toBe(true);

    const sub = v.subslice(6, 11).?;
    expect(std.mem.eql(u8, sub.asBytes(), "world")).toBe(true);
    expect(v.subslice(5, 5) == null).toBe(true);
});

test("iovec: fromBytesMut allows in-place mutation and OS slice conversion", () => {
    let buf: [11]u8 = undefined;
    @memcpy(&buf, "hello world");
    const m = IoVecMut.fromBytesMut(&buf).?;
    expect(std.mem.eql(u8, m.asBytes(), "hello world")).toBe(true);
    let mut_slice = m.asMutBytes();
    mut_slice[0] = 'H';
    expect(std.mem.eql(u8, buf[0..11], "Hello world")).toBe(true);

    const ro = m.asReadOnly();
    expect(std.mem.eql(u8, ro.asBytes(), "Hello world")).toBe(true);
});

test("iovec: gatherInto, scatterFrom, and POSIX os_slice interop", () => {
    let v1 = IoVec.fromBytes("hello ").?;
    let v2 = IoVec.fromBytes("world").?;
    let vecs: [2]IoVec = [v1, v2];
    expect(totalBytes(&vecs) == 11).toBe(true);

    const os_slice = iovecsAsOsSlice(&vecs);
    expect(os_slice.len == 2).toBe(true);
    expect(os_slice[0].len == 6).toBe(true);
    expect(os_slice[1].len == 5).toBe(true);

    let out: [16]u8 = undefined;
    const copied = gatherInto(&vecs, &out);
    expect(copied == 11).toBe(true);
    expect(std.mem.eql(u8, out[0..copied], "hello world")).toBe(true);

    let a: [5]u8 = undefined;
    let b: [6]u8 = undefined;
    let muts: [2]IoVecMut = [
        IoVecMut.fromBytesMut(&a).?,
        IoVecMut.fromBytesMut(&b).?,
    ];
    const os_mut = iovecsAsOsSliceMut(&muts);
    expect(os_mut.len == 2).toBe(true);
    const scattered = scatterFrom("01234abcdef", &muts);
    expect(scattered == 11).toBe(true);
    expect(std.mem.eql(u8, &a, "01234")).toBe(true);
    expect(std.mem.eql(u8, &b, "abcdef")).toBe(true);
});

test("iovec: Windows WSABUF and Unknown/WASM representations", () => {
    const w = WindowsIoVec.fromBytes("win").?;
    expect(std.mem.eql(u8, w.asBytes(), "win")).toBe(true);
    expect(w.toWsaBuf().len == 3).toBe(true);

    let wbuf: [3]u8 = undefined;
    @memcpy(&wbuf, "abc");
    const wm = WindowsIoVecMut.fromBytesMut(&wbuf).?;
    let ws = wm.asMutBytes();
    ws[1] = 'B';
    expect(std.mem.eql(u8, wm.asBytes(), "aBc")).toBe(true);

    const u = UnknownIoVec.fromBytes("wasm").?;
    expect(std.mem.eql(u8, u.asBytes(), "wasm")).toBe(true);
    let ubuf: [4]u8 = undefined;
    @memcpy(&ubuf, "wasi");
    const um = UnknownIoVecMut.fromBytesMut(&ubuf).?;
    expect(um.byteLen() == 4).toBe(true);
});
