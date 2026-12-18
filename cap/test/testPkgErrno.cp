// Tests for errno (npm/errno@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    all,
    byErrno,
    byCode,
    byCodeIgnoreCase,
    description,
    codeFromErrno,
    errnoFromCode,
    lookup,
    createError,
    createFilesystemError,
} from "../../packages/errno/src/index.cp";

test("errno: table size and exact lookups by errno and code", () => {
    expect(all.len).toBe(60);

    const e_neg2 = byErrno(-2).?;
    expect(std.mem.eql(u8, e_neg2.code, "ENOENT")).toBe(true);
    expect(std.mem.eql(u8, e_neg2.description, "no such file or directory")).toBe(true);

    const e_34 = byErrno(34).?;
    expect(std.mem.eql(u8, e_34.code, "ENOENT")).toBe(true);

    // Matches upstream all.forEach where later ENOENT (34) overwrites code['ENOENT']
    const by_enoent = byCode("ENOENT").?;
    expect(by_enoent.errno).toBe(34);

    const e_eacces = byCode("EACCES").?;
    expect(e_eacces.errno).toBe(3);
    expect(std.mem.eql(u8, e_eacces.description, "permission denied")).toBe(true);

    const e_cancel = byCodeIgnoreCase("ecanceled").?;
    expect(e_cancel.errno).toBe(59);
    expect(std.mem.eql(u8, e_cancel.description, "operation canceled")).toBe(true);

    expect(byErrno(9999) == null).toBe(true);
    expect(byCode("NO_SUCH_CODE") == null).toBe(true);
});

test("errno: helper functions and CLI-style lookup", () => {
    expect(std.mem.eql(u8, description(12).?, "connection refused")).toBe(true);
    expect(std.mem.eql(u8, codeFromErrno(18).?, "EINVAL")).toBe(true);
    expect(errnoFromCode("EEXIST").?).toBe(47);

    const l1 = lookup("40").?;
    expect(std.mem.eql(u8, l1.code, "ETIMEDOUT")).toBe(true);

    const l2 = lookup("-1").?;
    expect(std.mem.eql(u8, l2.code, "UNKNOWN")).toBe(true);

    const l3 = lookup("epipe").?;
    expect(l3.errno).toBe(36);
    expect(lookup("doesnotexist") == null).toBe(true);
});

test("errno: CustomError and FilesystemError formatting", () => {
    const alloc = std.testing.allocator;
    const ce = createError("MyError", "boom", "root cause");
    expect(std.mem.eql(u8, ce.err_type, "MyError")).toBe(true);
    expect(std.mem.eql(u8, ce.message, "boom")).toBe(true);
    expect(std.mem.eql(u8, ce.cause_message.?, "root cause")).toBe(true);

    const fe = try createFilesystemError(alloc, 3, null, "/etc/shadow", "failed");
    defer alloc.free(fe.message);
    expect(std.mem.eql(u8, fe.err_type, "FilesystemError")).toBe(true);
    expect(std.mem.eql(u8, fe.code.?, "EACCES")).toBe(true);
    expect(std.mem.eql(u8, fe.message, "permission denied [/etc/shadow]")).toBe(true);
});
