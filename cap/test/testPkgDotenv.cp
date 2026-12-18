// cap/test/testPkgDotenv.cp — Tests for dotenv package
import { test, expect } from "cap:test";
import { exists, mkdir, writeFileSync, remove } from "cap:fs";
import {
    DotenvError,
    DotenvErrorKind,
    SubstitutionMap,
    parseLine,
    Iter,
    Finder,
    find,
    fromPath,
    fromFilenameIn,
    fromRead,
    getProcessEnv,
    setProcessEnv,
} from "../../packages/dotenv/src/index.cp";

const std = @import("std");

test("dotenv: parseLine basic, quotes, escapes, export prefix, and comments", () => {
    const alloc = std.heap.page_allocator;
    let sub = SubstitutionMap.init(alloc);
    defer sub.deinit();

    // Basic unquoted
    let r1 = parseLine(alloc, "FOO=bar", &sub);
    defer r1.deinit();
    expect(r1.isOk()).toBe(true);
    expect(r1.has_item).toBe(true);
    expect(std.mem.eql(u8, r1.key, "FOO")).toBe(true);
    expect(std.mem.eql(u8, r1.value, "bar")).toBe(true);

    // Export prefix + weak quotes + escapes
    let r2 = parseLine(alloc, "export GREETING=\"hello\\nworld \\\"cp\\\"\"", &sub);
    defer r2.deinit();
    expect(r2.isOk()).toBe(true);
    expect(std.mem.eql(u8, r2.key, "GREETING")).toBe(true);
    expect(std.mem.eql(u8, r2.value, "hello\nworld \"cp\"")).toBe(true);

    // Strong quotes inhibit substitution and escapes
    let r3 = parseLine(alloc, "RAW='literal $FOO \\n'", &sub);
    defer r3.deinit();
    expect(r3.isOk()).toBe(true);
    expect(std.mem.eql(u8, r3.value, "literal $FOO \\n")).toBe(true);

    // Variable substitution ($FOO and ${FOO})
    let r4 = parseLine(alloc, "COMBINED=$FOO-${FOO}_end # inline comment", &sub);
    defer r4.deinit();
    expect(r4.isOk()).toBe(true);
    expect(std.mem.eql(u8, r4.value, "bar-bar_end")).toBe(true);

    // Comment line skipped
    let r5 = parseLine(alloc, "   # comment line", &sub);
    defer r5.deinit();
    expect(r5.isOk()).toBe(true);
    expect(r5.has_item).toBe(false);

    // Invalid line yields LineParse error
    let r6 = parseLine(alloc, "BAD=\"unterminated", &sub);
    defer r6.deinit();
    expect(r6.isOk()).toBe(false);
    expect(r6.err.kind == DotenvErrorKind.LineParse).toBe(true);
});

test("dotenv: Iter, fromPath, and upward find", () => {
    const alloc = std.heap.page_allocator;
    const base_dir = "/tmp/cp_test_dotenv_pkg";
    const sub_dir = "/tmp/cp_test_dotenv_pkg/nested";
    const env_file = "/tmp/cp_test_dotenv_pkg/.env.test";
    mkdir(base_dir);
    mkdir(sub_dir);
    writeFileSync(env_file, "CP_DOTENV_A=alpha\nCP_DOTENV_B=\"${CP_DOTENV_A}_beta\"\n");
    defer {
        if (exists(env_file)) remove(env_file);
    }

    // Upward find from nested dir
    let found = find(alloc, sub_dir, ".env.test");
    defer found.deinit();
    expect(found.isOk()).toBe(true);
    expect(std.mem.eql(u8, found.path, env_file)).toBe(true);

    // Load into process env via fromFilenameIn
    let loaded = fromFilenameIn(alloc, sub_dir, ".env.test");
    defer loaded.deinit();
    expect(loaded.isOk()).toBe(true);

    const a = getProcessEnv(alloc, "CP_DOTENV_A");
    const b = getProcessEnv(alloc, "CP_DOTENV_B");
    expect(a != null).toBe(true);
    expect(b != null).toBe(true);
    expect(std.mem.eql(u8, a.?, "alpha")).toBe(true);
    expect(std.mem.eql(u8, b.?, "alpha_beta")).toBe(true);

    // Missing file returns notFound() == true
    let missing = fromPath(alloc, "/tmp/cp_test_dotenv_does_not_exist_12345");
    defer missing.deinit();
    expect(missing.notFound()).toBe(true);
});
