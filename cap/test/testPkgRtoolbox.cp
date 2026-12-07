// cap/test/testPkgRtoolbox.cp — Tests for rtoolbox package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Stream,
    streamFd,
    isMsysPtyName,
    is,
    isnt,
    FixLineError,
    fixLineIssuesSlice,
    fixLineIssues,
    BufferWriter,
    printWriter,
    SafeString,
    SerdeError,
    serializeSafeString,
    deserializeSafeString,
    SafeVec,
} from "rtoolbox";

test("rtoolbox: atty helpers and MSYS pty detection", () => {
    expect(streamFd(Stream.Stdin)).toBe(0);
    expect(streamFd(Stream.Stdout)).toBe(1);
    expect(streamFd(Stream.Stderr)).toBe(2);
    expect(is(Stream.Stdout) == !isnt(Stream.Stdout)).toBe(true);
    expect(isMsysPtyName("\\msys-1888ae32e00d56aa-pty0-from-master")).toBe(true);
    expect(isMsysPtyName("\\cygwin-dd50a72ab4668b33-pty1-to-master")).toBe(true);
    expect(isMsysPtyName("regular-file-pty")).toBe(false);
    expect(isMsysPtyName("msys-not-a-terminal")).toBe(false);
});

test("rtoolbox: fixLineIssues LF, CRLF, Ctrl-U, UnexpectedEof", () => {
    const alloc = std.testing.allocator;

    const r1 = try fixLineIssues(alloc, "hello world\n");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "hello world")).toBe(true);

    const r2 = try fixLineIssues(alloc, "secret\r\n");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "secret")).toBe(true);

    // Ctrl-U (0x15) clears earlier input on the line
    const s3 = try fixLineIssuesSlice("wrong\x15right\n");
    expect(std.mem.eql(u8, s3, "right")).toBe(true);

    const s4 = try fixLineIssuesSlice("a\x15b\x15final\r\n");
    expect(std.mem.eql(u8, s4, "final")).toBe(true);

    // Missing trailing newline -> UnexpectedEof
    const err_res = fixLineIssuesSlice("no newline");
    expect(err_res == FixLineError.UnexpectedEof).toBe(true);
});

test("rtoolbox: printWriter", () => {
    const alloc = std.testing.allocator;
    let w = BufferWriter.init(alloc);
    defer w.deinit();

    try printWriter(&w, "Password: ");
    expect(std.mem.eql(u8, w.asSlice(), "Password: ")).toBe(true);
});

test("rtoolbox: SafeString zeroize, intoInner, serde", () => {
    const alloc = std.testing.allocator;
    let s = try SafeString.fromSlice(alloc, "blabla");
    defer s.deinit();

    expect(s.eql("blabla")).toBe(true);
    expect(s.len()).toBe(6);

    const json = try serializeSafeString(alloc, s);
    defer alloc.free(json);
    expect(std.mem.eql(u8, json, "\"blabla\"")).toBe(true);

    let decoded = try deserializeSafeString(alloc, "\"hello\\n\\\"world\\\"\\u0021\"");
    defer decoded.deinit();
    expect(decoded.eql("hello\n\"world\"!")).toBe(true);

    // Invalid JSON
    const bad = deserializeSafeString(alloc, "not-quoted");
    expect(bad == SerdeError.InvalidJson).toBe(true);

    // Zeroize overwrites backing bytes with 0
    s.zeroize();
    for (b of s.asSlice()) {
        expect(b).toBe(0);
    }

    // intoInner transfers ownership
    let s2 = try SafeString.fromSlice(alloc, "move-me");
    defer s2.deinit();
    let owned = s2.intoInner();
    defer owned.deinit(alloc);
    expect(s2.isEmpty()).toBe(true);
    expect(std.mem.eql(u8, owned.items, "move-me")).toBe(true);
});

test("rtoolbox: SafeVec operations and zeroize", () => {
    const alloc = std.testing.allocator;
    let v = try SafeVec.fromSlice(alloc, "key123");
    defer v.deinit();

    try v.append('!');
    expect(v.eql("key123!")).toBe(true);
    expect(v.len()).toBe(7);

    v.zeroize();
    for (b of v.asSlice()) {
        expect(b).toBe(0);
    }
});
