// Tests for minimist-options (npm/minimist-options@4.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DefaultValue,
    OptionSpec,
    BuildOptionsInput,
    buildOptions,
    isAvailableType,
    isArrayType,
    resolveDefaultType,
    normalizeExpectedType,
} from "minimist-options";

test("minimist-options: normalizes string, boolean, number, array, alias, default, stopEarly, and arguments", () => {
    const alloc = std.testing.allocator;
    const name_aliases: [1]string = ["n"];
    const flag_aliases: [2]string = ["f", "F"];
    const tag_defaults: [2]string = ["alpha", "beta"];
    const specs: [6]OptionSpec = [
        OptionSpec { key: "name", type_name: "string", default_val: DefaultValue.fromStr("john"), aliases: name_aliases[0..1] },
        OptionSpec { key: "force", type_name: "boolean", default_val: DefaultValue.fromBool(false), aliases: flag_aliases[0..2] },
        OptionSpec { key: "port", type_name: "number", default_val: DefaultValue.fromNum(8080.0) },
        OptionSpec { key: "tags", type_name: "string-array", default_val: DefaultValue.fromStrArray(tag_defaults[0..2]) },
        OptionSpec { key: "items", type_name: "array", default_val: DefaultValue.emptyArray() },
        OptionSpec { key: "arguments", type_name: "string" },
    ];

    let out = try buildOptions(alloc, BuildOptionsInput {
        options: specs[0..6],
        stop_early: true,
        double_dash: true,
        has_unknown: false,
    });
    defer out.deinit(alloc);

    expect(out.stop_early).toBe(true);
    expect(out.double_dash).toBe(true);
    expect(out.has_unknown).toBe(false);

    expect(out.strings.items.len).toBe(usize(2));
    expect(std.mem.eql(u8, out.strings.items[0], "name")).toBe(true);
    expect(std.mem.eql(u8, out.strings.items[1], "_")).toBe(true);

    expect(out.booleans.items.len).toBe(usize(1));
    expect(std.mem.eql(u8, out.booleans.items[0], "force")).toBe(true);

    expect(out.numbers.items.len).toBe(usize(1));
    expect(std.mem.eql(u8, out.numbers.items[0], "port")).toBe(true);

    expect(out.arrays.items.len).toBe(usize(2));
    expect(std.mem.eql(u8, out.arrays.items[0].key, "tags")).toBe(true);
    expect(std.mem.eql(u8, out.arrays.items[0].element_type.?, "string")).toBe(true);
    expect(std.mem.eql(u8, out.arrays.items[1].key, "items")).toBe(true);
    expect(out.arrays.items[1].element_type == null).toBe(true);

    expect(out.aliases.items.len).toBe(usize(3));
    expect(std.mem.eql(u8, out.aliases.items[0].alias, "n")).toBe(true);
    expect(std.mem.eql(u8, out.aliases.items[0].target, "name")).toBe(true);
    expect(std.mem.eql(u8, out.aliases.items[2].alias, "F")).toBe(true);
    expect(std.mem.eql(u8, out.aliases.items[2].target, "force")).toBe(true);

    expect(out.defaults.items.len).toBe(usize(5));
    expect(std.mem.eql(u8, out.defaults.items[0].value.str_val, "john")).toBe(true);
});

test("minimist-options: rejects invalid types and mismatched defaults", () => {
    const alloc = std.testing.allocator;

    expect(isAvailableType("string-array")).toBe(true);
    expect(isAvailableType("object")).toBe(false);
    expect(isArrayType("number-array")).toBe(true);
    expect(isArrayType("array")).toBe(false);
    expect(std.mem.eql(u8, resolveDefaultType(DefaultValue.fromBool(true)), "boolean")).toBe(true);
    expect(std.mem.eql(u8, normalizeExpectedType("array", DefaultValue.emptyArray()), "array")).toBe(true);

    const bad_type: [1]OptionSpec = [OptionSpec { key: "x", type_name: "object" }];
    let bad_type_err = false;
    * = buildOptions(alloc, BuildOptionsInput { options: bad_type[0..1] }) catch { bad_type_err = true; };
    expect(bad_type_err).toBe(true);

    const bad_def: [1]OptionSpec = [OptionSpec { key: "x", type_name: "number", default_val: DefaultValue.fromStr("nope") }];
    let bad_def_err = false;
    * = buildOptions(alloc, BuildOptionsInput { options: bad_def[0..1] }) catch { bad_def_err = true; };
    expect(bad_def_err).toBe(true);
});
