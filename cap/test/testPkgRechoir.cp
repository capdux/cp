// Tests for rechoir (npm/rechoir@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LoaderConfig,
    ExtensionMap,
    PrepareStatus,
    RechoirError,
    extension,
    normalize,
    prepare,
} from "rechoir";

fn mockResolver(cwd: []const u8, mod_name: []const u8): ([]const u8)? {
    * = cwd;
    if (std.mem.eql(u8, mod_name, "ts-node/register")) return "/node_modules/ts-node/register.js";
    if (std.mem.eql(u8, mod_name, "babel-register")) return "/node_modules/babel-register/index.js";
    return null;
}

fn okRegister(resolved: []const u8): bool {
    return resolved.len > 0;
}

fn failRegister(resolved: []const u8): bool {
    * = resolved;
    return false;
}

test("rechoir: extension extraction handles multi-dot and dotfiles", () => {
    const alloc = std.testing.allocator;
    let exts = (try extension(alloc, "/dir/config.babel.js")).?;
    defer exts.deinit(alloc);
    expect(exts.items.len).toBe(2);
    expect(std.mem.eql(u8, exts.items[0], ".babel.js")).toBe(true);
    expect(std.mem.eql(u8, exts.items[1], ".js")).toBe(true);

    const dotfile = try extension(alloc, "/dir/.babelrc");
    expect(dotfile == null).toBe(true);

    const trailing_dot = try extension(alloc, "file.");
    expect(trailing_dot == null).toBe(true);

    let dotfile_ext = (try extension(alloc, ".config.ts")).?;
    defer dotfile_ext.deinit(alloc);
    expect(dotfile_ext.items.len).toBe(1);
    expect(std.mem.eql(u8, dotfile_ext.items[0], ".ts")).toBe(true);
});

test("rechoir: prepare resolves fallback loader chain", () => {
    const alloc = std.testing.allocator;
    const ts_loaders: [2]LoaderConfig = [
        normalize("missing-loader"),
        LoaderConfig{ module: "ts-node/register", register_fn: okRegister },
    ];
    const ext_maps: [1]ExtensionMap = [
        ExtensionMap{ ext: ".ts", loaders: &ts_loaders },
    ];
    const registered: [2][]const u8 = [".js", ".json"];

    let res = try prepare(alloc, &ext_maps, &registered, "/app/index.ts", "/app", mockResolver, false);
    defer res.deinit(alloc);
    expect(res.status == .Loaded).toBe(true);
    expect(res.attempts.items.len).toBe(2);
    expect(res.attempts.items[0].err_msg != null).toBe(true);
    expect(res.attempts.items[1].err_msg == null).toBe(true);
});

test("rechoir: prepare already registered, not found, and all failed", () => {
    const alloc = std.testing.allocator;
    const bad_loaders: [1]LoaderConfig = [
        LoaderConfig{ module: "babel-register", register_fn: failRegister },
    ];
    const ext_maps: [1]ExtensionMap = [
        ExtensionMap{ ext: ".jsx", loaders: &bad_loaders },
    ];
    const registered: [1][]const u8 = [".js"];

    let already = try prepare(alloc, &ext_maps, &registered, "/app/main.js", "/app", mockResolver, false);
    defer already.deinit(alloc);
    expect(already.status == .AlreadyRegistered).toBe(true);

    let missing = try prepare(alloc, &ext_maps, &registered, "/app/data.toml", "/app", mockResolver, true);
    defer missing.deinit(alloc);
    expect(missing.status == .NotFound).toBe(true);

    let failed = try prepare(alloc, &ext_maps, &registered, "/app/view.jsx", "/app", mockResolver, true);
    defer failed.deinit(alloc);
    expect(failed.status == .AllFailed).toBe(true);
    expect(failed.attempts.items.len).toBe(1);
});
