// Tests for pkg-up (npm/pkg-up@5.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { FindUpOptions } from "find-up";
import { PKG_JSON, pkgUp, pkgUpSync } from "pkg-up";

test("pkg-up: finds closest package.json walking upward", () => {
    let paths: [2]string = [
        "/workspace/package.json",
        "/workspace/apps/web/package.json",
    ];
    let buf: [256]u8 = undefined;
    const n1 = pkgUpSync("/workspace/apps/web/src/components", paths[0..2], buf[0..256]);
    expect(n1 != null).toBe(true);
    expect(std.mem.eql(u8, buf[0..(n1 ?? 0)], "/workspace/apps/web/package.json")).toBe(true);

    const n2 = pkgUpSync("/workspace/tools/cli", paths[0..2], buf[0..256]);
    expect(n2 != null).toBe(true);
    expect(std.mem.eql(u8, buf[0..(n2 ?? 0)], "/workspace/package.json")).toBe(true);
    expect(std.mem.eql(u8, PKG_JSON, "package.json")).toBe(true);
});

test("pkg-up: respects stop_at boundary and returns null when missing", () => {
    let paths: [1]string = [
        "/workspace/package.json",
    ];
    let buf: [256]u8 = undefined;
    const opts = FindUpOptions {
        cwd: "/workspace/apps/web/src",
        stop_at: "/workspace/apps",
        allow_symlinks: true,
    };
    const res = pkgUp(opts, paths[0..1], buf[0..256]);
    expect(res == null).toBe(true);

    const miss = pkgUpSync("/other/project/src", paths[0..1], buf[0..256]);
    expect(miss == null).toBe(true);
});
