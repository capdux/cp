// cap/test/testPkgTempDir.cp — Tests for temp-dir package
const std = @import("std");
import { test, expect } from "cap:test";
import { temporaryDirectory, osTmpdir, resolveRealpath } from "temp-dir";

test("temp-dir: temporaryDirectory and osTmpdir return non-empty absolute paths", () => {
    const alloc = std.testing.allocator;

    const raw = try osTmpdir(alloc);
    defer alloc.free(raw);
    expect(raw.len > 0).toBe(true);
    expect(raw[0] == '/').toBe(true);

    const real = try temporaryDirectory(alloc);
    defer alloc.free(real);
    expect(real.len > 0).toBe(true);
    expect(real[0] == '/').toBe(true);

    // Realpath of /tmp should resolve cleanly without error
    const resolved_tmp = try resolveRealpath(alloc, "/tmp");
    defer alloc.free(resolved_tmp);
    expect(resolved_tmp.len > 0).toBe(true);
});
