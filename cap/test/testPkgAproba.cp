// Tests for aproba (npm/aproba@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { ArgKind, ErrorCode, typeLabel, matchesType, validate } from "aproba";

test("aproba: basic type matching and union schemas", () => {
    expect(std.mem.eql(u8, typeLabel('S').?, "string")).toBe(true);
    expect(typeLabel('X') == null).toBe(true);
    expect(matchesType('*', ArgKind.number_val)).toBe(true);
    expect(matchesType('N', ArgKind.number_val)).toBe(true);
    expect(matchesType('S', ArgKind.boolean_val)).toBe(false);

    const args1: [3]ArgKind = [.string_val, .number_val, .function_val];
    expect(validate("SNF", &args1) == null).toBe(true);

    const args2: [2]ArgKind = [.string_val, .function_val];
    expect(validate("SF|SNF", &args2) == null).toBe(true);
});

test("aproba: error schema expansion (E / Z / truncated / empty)", () => {
    const err_only: [1]ArgKind = [.error_val];
    expect(validate("ES", &err_only) == null).toBe(true);

    const null_and_str: [2]ArgKind = [.null_val, .string_val];
    expect(validate("ES", &null_and_str) == null).toBe(true);

    const empty_args: [0]ArgKind = [];
    expect(validate("E", &empty_args) == null).toBe(true);
});

test("aproba: rejects invalid count, invalid type, unknown type, and duplicate E", () => {
    const one_str: [1]ArgKind = [.string_val];

    const e_missing = validate("", &one_str).?;
    expect(e_missing.code == ErrorCode.EMISSINGARG).toBe(true);

    const e_unk = validate("SQ", &one_str).?;
    expect(e_unk.code == ErrorCode.EUNKNOWNTYPE).toBe(true);

    const e_dup = validate("ESE", &one_str).?;
    expect(e_dup.code == ErrorCode.ETOOMANYERRORTYPES).toBe(true);

    const e_cnt = validate("SN", &one_str).?;
    expect(e_cnt.code == ErrorCode.EWRONGARGCOUNT).toBe(true);

    const bad_type: [2]ArgKind = [.string_val, .boolean_val];
    const e_type = validate("SN", &bad_type).?;
    expect(e_type.code == ErrorCode.EINVALIDTYPE).toBe(true);
    expect(e_type.arg_index == 1).toBe(true);
});
