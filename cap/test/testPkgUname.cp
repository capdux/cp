// Tests for uname (crates.io/uname@0.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { Info, uname } from "uname";

test("uname: Info.new and uname() return valid POSIX fields", () => {
    const alloc = std.testing.allocator;
    let info = try uname(alloc);
    defer info.deinit();

    expect(info.sysname.len > 0).toBe(true);
    expect(info.nodename.len > 0).toBe(true);
    expect(info.release.len > 0).toBe(true);
    expect(info.version.len > 0).toBe(true);
    expect(info.machine.len > 0).toBe(true);

    let info2 = try Info.new(alloc);
    defer info2.deinit();
    expect(std.mem.eql(u8, info.sysname, info2.sysname)).toBe(true);
    expect(std.mem.eql(u8, info.machine, info2.machine)).toBe(true);
});
