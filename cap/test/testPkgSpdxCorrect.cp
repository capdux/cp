// Tests for spdx-correct (npm/spdx-correct@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CorrectOptions,
    SpdxCorrectError,
    valid,
    upgradeGPLs,
    spdxCorrect,
    correct,
} from "spdx-correct";

test("spdx-correct: valid licenses and case/whitespace fixes", () => {
    const alloc = std.testing.allocator;

    const r1 = (try correct(alloc, "MIT")).?;
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "MIT")).toBe(true);

    const r2 = (try correct(alloc, "mit")).?;
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "MIT")).toBe(true);

    const r3 = (try correct(alloc, "  M.I.T.  ")).?;
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "MIT")).toBe(true);

    const r4 = (try correct(alloc, "Apache 2.0")).?;
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "Apache-2.0")).toBe(true);

    const r5 = (try correct(alloc, "Apache Version 2.0")).?;
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "Apache-2.0")).toBe(true);
});

test("spdx-correct: BSD, transpositions, GPL upgrades, and last resorts", () => {
    const alloc = std.testing.allocator;

    const b1 = (try correct(alloc, "BSD 3")).?;
    defer alloc.free(b1);
    expect(std.mem.eql(u8, b1, "BSD-3-Clause")).toBe(true);

    const b2 = (try correct(alloc, "New BSD license")).?;
    defer alloc.free(b2);
    expect(std.mem.eql(u8, b2, "BSD-3-Clause")).toBe(true);

    const b3 = (try correct(alloc, "Simplified BSD license")).?;
    defer alloc.free(b3);
    expect(std.mem.eql(u8, b3, "BSD-2-Clause")).toBe(true);

    const g1 = (try correct(alloc, "GPL-2.0")).?;
    defer alloc.free(g1);
    expect(std.mem.eql(u8, g1, "GPL-2.0-only")).toBe(true);

    const g2 = (try spdxCorrect(alloc, "GPL-2.0", CorrectOptions { upgrade: false })).?;
    defer alloc.free(g2);
    expect(std.mem.eql(u8, g2, "GPL-2.0")).toBe(true);

    const g3 = (try correct(alloc, "GPL-3.0")).?;
    defer alloc.free(g3);
    expect(std.mem.eql(u8, g3, "GPL-3.0-or-later")).toBe(true);

    const t1 = (try correct(alloc, "MTI")).?;
    defer alloc.free(t1);
    expect(std.mem.eql(u8, t1, "MIT")).toBe(true);

    const lr = (try correct(alloc, "The Unlicense")).?;
    defer alloc.free(lr);
    expect(std.mem.eql(u8, lr, "Unlicense")).toBe(true);

    const none = try correct(alloc, "TotallyUnknownProprietaryFoo");
    expect(none == null).toBe(true);
});

test("spdx-correct: upgradeGPLs and valid helper", () => {
    const alloc = std.testing.allocator;
    expect(valid("MIT")).toBe(true);
    expect(valid("not a license")).toBe(false);

    const u1 = try upgradeGPLs(alloc, "LGPL-2.1+");
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, "LGPL-2.1-or-later")).toBe(true);

    const u2 = try upgradeGPLs(alloc, "AGPL-3.0");
    defer alloc.free(u2);
    expect(std.mem.eql(u8, u2, "AGPL-3.0-or-later")).toBe(true);
});
