// Tests for configstore (npm/configstore@8.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { remove, writeFileSync, exists } from "cap:fs";
import { JsonField, JsonTag, JsonValue } from "cap:json";
import {
    Configstore,
    ConfigstoreOptions,
    isSafeFilename,
    getConfigDirectory,
} from "configstore";

test("configstore: isSafeFilename and getConfigDirectory", () => {
    expect(isSafeFilename("my-app")).toBe(true);
    expect(isSafeFilename("")).toBe(false);
    expect(isSafeFilename("..")).toBe(false);
    expect(isSafeFilename("a/b")).toBe(false);

    const alloc = std.testing.allocator;
    const p1 = try getConfigDirectory(alloc, "demo-app", false);
    defer alloc.free(p1);
    expect(std.mem.endsWith(u8, p1, "configstore/demo-app.json")).toBe(true);

    const p2 = try getConfigDirectory(alloc, "demo-app", true);
    defer alloc.free(p2);
    expect(std.mem.endsWith(u8, p2, "demo-app/config.json")).toBe(true);
});

test("configstore: get, set, has, delete, clear, size, defaults, dot-prop", () => {
    const alloc = std.testing.allocator;
    const tmp_path = "/tmp/cp_test_configstore_800.json";
    if (exists(tmp_path)) remove(tmp_path);
    defer {
        if (exists(tmp_path)) remove(tmp_path);
    }

    const defaults: [2]JsonField = [
        JsonField{ key: "foo", value: JsonValue{ tag: JsonTag.String, str_val: "bar" } },
        JsonField{ key: "count", value: JsonValue{ tag: JsonTag.Number, num_val: 42 } },
    ];
    let store = try Configstore.init(alloc, "test-pkg", &defaults, ConfigstoreOptions{
        config_path: tmp_path,
    });
    defer store.deinit();

    expect(std.mem.eql(u8, store.path(), tmp_path)).toBe(true);
    expect(try store.size()).toBe(2);
    expect(try store.has("foo")).toBe(true);
    expect(try store.has("missing")).toBe(false);

    const foo_val = (try store.get("foo")).?;
    expect(std.mem.eql(u8, foo_val.asString().?, "bar")).toBe(true);

    // Nested dot-prop set & get
    try store.set("nested.key", JsonValue{ tag: JsonTag.String, str_val: "hello" });
    expect(try store.has("nested.key")).toBe(true);
    const nested = (try store.get("nested.key")).?;
    expect(std.mem.eql(u8, nested.asString().?, "hello")).toBe(true);

    // Delete & clear
    try store.delete("foo");
    expect(try store.has("foo")).toBe(false);
    try store.clear();
    expect(try store.size()).toBe(0);
});

test("configstore: clearInvalidConfig handling", () => {
    const alloc = std.testing.allocator;
    const tmp_path = "/tmp/cp_test_configstore_invalid.json";
    writeFileSync(tmp_path, "{broken json!!!");
    defer {
        if (exists(tmp_path)) remove(tmp_path);
    }

    let store = try Configstore.init(alloc, "invalid-test", null, ConfigstoreOptions{
        config_path: tmp_path,
        clear_invalid_config: true,
    });
    defer store.deinit();
    expect(try store.size()).toBe(0);
});
