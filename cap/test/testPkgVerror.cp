// Tests for verror (npm/verror@1.10.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SprintfArg,
    InfoEntry,
    VError,
    VErrorOptions,
    VErrorKind,
    sprintf,
    cause,
    info,
    infoGet,
    findCauseByName,
    hasCauseWithName,
    fullStack,
    errorFromList,
    errorForEach,
} from "verror";

test("verror: sprintf formatting and strict mode (SError)", () => {
    const alloc = std.testing.allocator;
    const args: [3]SprintfArg = [SprintfArg.s("disk"), SprintfArg.d(42), SprintfArg.nullArg()];
    const msg = try sprintf(alloc, "device %s code %d val %s %%", &args, false);
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "device disk code 42 val null %")).toBe(true);

    const nilArgs: [1]SprintfArg = [SprintfArg.nullArg()];
    let strictFailed = false;
    * = VError.newSError(alloc, VErrorOptions {}, "bad %s", &nilArgs) catch {
        strictFailed = true;
    };
    expect(strictFailed).toBe(true);

    const okArgs: [2]SprintfArg = [SprintfArg.s("n"), SprintfArg.d(7)];
    let okS = try VError.newSError(alloc, VErrorOptions {}, "ok %s=%d", &okArgs);
    defer okS.deinit(alloc);
    expect(std.mem.eql(u8, okS.message, "ok n=7")).toBe(true);
});

test("verror: cause chain, info merging, findCauseByName, and fullStack", () => {
    const alloc = std.testing.allocator;

    const info1: [2]InfoEntry = [InfoEntry.new("errno", "ENOENT"), InfoEntry.new("path", "/etc/foo")];
    const e1Args: [1]SprintfArg = [SprintfArg.s("/etc/foo")];
    let e1 = try VError.init(alloc, VErrorOptions {
        name: "FsError",
        info: &info1,
        stack: "FsError: open failed\n    at openFile",
    }, "open %s failed", &e1Args);
    defer e1.deinit(alloc);

    const info2: [2]InfoEntry = [InfoEntry.new("path", "/etc/override"), InfoEntry.new("stage", "boot")];
    let e2 = try VError.init(alloc, VErrorOptions {
        name: "ConfigError",
        cause: &e1,
        info: &info2,
        stack: "ConfigError: load config\n    at boot",
    }, "load config", &.{});
    defer e2.deinit(alloc);

    expect(std.mem.eql(u8, e2.message, "load config: open /etc/foo failed")).toBe(true);
    const e1_const: *const VError = &e1;
    expect(cause(&e2).? == e1_const).toBe(true);
    expect(hasCauseWithName(&e2, "FsError")).toBe(true);
    expect(hasCauseWithName(&e2, "MissingError")).toBe(false);
    expect(findCauseByName(&e2, "FsError").? == e1_const).toBe(true);

    const merged = try info(alloc, &e2);
    defer alloc.free(merged);
    expect(std.mem.eql(u8, infoGet(merged, "errno").?, "ENOENT")).toBe(true);
    expect(std.mem.eql(u8, infoGet(merged, "path").?, "/etc/override")).toBe(true);
    expect(std.mem.eql(u8, infoGet(merged, "stage").?, "boot")).toBe(true);

    const st = try fullStack(alloc, &e2);
    defer alloc.free(st);
    expect(std.mem.indexOf(u8, st, "\ncaused by: FsError: open failed") != null).toBe(true);
});

fn countVisitor(counter: *usize, _: *const VError) {
    counter.* += 1;
}

test("verror: WError, MultiError, errorFromList, and errorForEach", () => {
    const alloc = std.testing.allocator;

    let inner = try VError.fromMessage(alloc, "timeout");
    defer inner.deinit(alloc);

    let wrapped = try VError.newWError(alloc, VErrorOptions { cause: &inner }, "request failed", &.{});
    defer wrapped.deinit(alloc);
    expect(std.mem.eql(u8, wrapped.message, "request failed")).toBe(true);
    const wStr = try wrapped.toString(alloc);
    defer alloc.free(wStr);
    expect(std.mem.eql(u8, wStr, "WError: request failed; caused by VError: timeout")).toBe(true);

    let e2 = try VError.fromMessage(alloc, "reset");
    defer e2.deinit(alloc);
    const list: [2]*const VError = [&inner, &e2];
    const res = try errorFromList(alloc, &list);
    switch (res) {
        .multi => |mVal| {
            let m = mVal;
            defer m.deinit(alloc);
            expect(m.kind == VErrorKind.MultiError).toBe(true);
            expect(std.mem.eql(u8, m.message, "first of 2 errors: timeout")).toBe(true);
            expect(m.errors().len).toBe(2);
            let seen: usize = 0;
            errorForEach(usize, &m, &seen, countVisitor);
            expect(seen).toBe(2);
        },
        else => expect(false).toBe(true),
    }
});
