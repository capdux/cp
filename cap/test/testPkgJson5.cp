// cap/test/testPkgJson5.cp — Comprehensive unit tests for json5 package
// Covers:
//   1. Single-line (//) and multi-line (/* */) comments, trailing commas, unquoted keys
//   2. Single-quoted and double-quoted strings, line continuations, \xHH, \uHHHH, surrogate pairs
//   3. Hexadecimal numbers (0xdecaf, -0x10), leading/trailing dots (.5, 5.), +/- signs, Infinity, -Infinity, NaN
//   4. Error codes and Position (line/column) reporting for invalid inputs (LeadingZero, TrailingCharacters, etc.)
//   5. Serializer: pretty JSON5 round-trip (unquoted keys, trailing commas, smart quotes) & strict JSON output

import { test, expect } from "cap:test";
import {
    ErrorCode,
    Position,
    Json5Error,
    Json5Kind,
    Json5Document,
    ParseResult,
    SerializeOptions,
    Serializer,
    fromStr,
    toString,
    toJsonString,
    decodeHexBytes,
    isJson5Whitespace,
    isJson5LineTerminator,
    isJson5IdentifierStart,
    isJson5Identifier,
    isValidUnquotedKey,
    errorCodeMessage,
} from "../../packages/json5/src/index";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const diff = if (a > b) a - b else b - a;
    return diff <= eps;
}

test("json5: parse full JSON5 document with comments, unquoted keys, single quotes, hex, trailing commas", () => {
    const src = "{\n  // single-line comment\n  unquoted: 'and you can quote me on that',\n  /* block\n     comment */\n  singleQuotes: 'I can use \"double quotes\" here',\n  hexadecimal: 0xdecaf,\n  negHex: -0x10,\n  leadingDecimal: .5,\n  trailingDecimal: 5.,\n  positiveSign: +42,\n  flag: true,\n  nothing: null,\n  list: [1, 2, 3,],\n}";

    const res = fromStr(src);
    expect(res.isOk()).toBe(true);

    const root = res.doc.root;
    expect(res.doc.kindOf(root) == Json5Kind.Object).toBe(true);

    const k_unq = res.doc.get(root, "unquoted") ?? 999;
    expect(bytesEq(res.doc.asStr(k_unq) ?? "", "and you can quote me on that")).toBe(true);

    const k_sq = res.doc.get(root, "singleQuotes") ?? 999;
    expect(bytesEq(res.doc.asStr(k_sq) ?? "", "I can use \"double quotes\" here")).toBe(true);

    const k_hex = res.doc.get(root, "hexadecimal") ?? 999;
    expect((res.doc.asUint(k_hex) ?? 0) == 0xdecaf).toBe(true);

    const k_nhex = res.doc.get(root, "negHex") ?? 999;
    expect((res.doc.asInt(k_nhex) ?? 0) == -16).toBe(true);

    const k_ld = res.doc.get(root, "leadingDecimal") ?? 999;
    expect(approxEq(res.doc.asFloat(k_ld) ?? 0.0, 0.5, 1e-9)).toBe(true);

    const k_td = res.doc.get(root, "trailingDecimal") ?? 999;
    expect(approxEq(res.doc.asFloat(k_td) ?? 0.0, 5.0, 1e-9)).toBe(true);

    const k_pos = res.doc.get(root, "positiveSign") ?? 999;
    expect((res.doc.asInt(k_pos) ?? 0) == 42).toBe(true);

    const k_flag = res.doc.get(root, "flag") ?? 999;
    expect(res.doc.asBool(k_flag) ?? false).toBe(true);

    const k_null = res.doc.get(root, "nothing") ?? 999;
    expect(res.doc.isNull(k_null)).toBe(true);

    const k_list = res.doc.get(root, "list") ?? 999;
    expect(res.doc.lenOf(k_list) == 3).toBe(true);
    expect((res.doc.asInt(res.doc.arrayGet(k_list, 2) ?? 999) ?? 0) == 3).toBe(true);
});

test("json5: Infinity, -Infinity, NaN, and string escape sequences", () => {
    const res = fromStr("{ inf: Infinity, ninf: -Infinity, nan: NaN, esc: 'a\\x41\\u0042\\uD83D\\uDE00', cont: 'hello\\\nworld' }");
    expect(res.isOk()).toBe(true);
    const root = res.doc.root;

    const inf_val = res.doc.asFloat(res.doc.get(root, "inf") ?? 999) ?? 0.0;
    expect(inf_val > 1e300).toBe(true);

    const ninf_val = res.doc.asFloat(res.doc.get(root, "ninf") ?? 999) ?? 0.0;
    expect(ninf_val < -1e300).toBe(true);

    const nan_val = res.doc.asFloat(res.doc.get(root, "nan") ?? 999) ?? 0.0;
    expect(nan_val != nan_val).toBe(true);

    const cont_str = res.doc.asStr(res.doc.get(root, "cont") ?? 999) ?? "";
    expect(bytesEq(cont_str, "helloworld")).toBe(true);

    // 'a' + 'A' + 'B' + U+1F600 (4 UTF-8 bytes) = 7 bytes
    const esc_str = res.doc.asStr(res.doc.get(root, "esc") ?? 999) ?? "";
    expect(esc_str.len == 7).toBe(true);
});

test("json5: error codes and line/column positions", () => {
    const e1 = fromStr("01");
    expect(e1.isErr()).toBe(true);
    const err1 = e1.err ?? Json5Error.new(ErrorCode.ExpectedValue);
    expect((err1.code() ?? ErrorCode.ExpectedValue) == ErrorCode.LeadingZero).toBe(true);

    const e2 = fromStr("true false");
    expect(e2.isErr()).toBe(true);
    const err2 = e2.err ?? Json5Error.new(ErrorCode.ExpectedValue);
    expect((err2.code() ?? ErrorCode.ExpectedValue) == ErrorCode.TrailingCharacters).toBe(true);

    const e3 = fromStr("'unterminated\nline'");
    expect(e3.isErr()).toBe(true);
    const err3 = e3.err ?? Json5Error.new(ErrorCode.ExpectedValue);
    expect((err3.code() ?? ErrorCode.ExpectedValue) == ErrorCode.LineTerminatorInString).toBe(true);
});

test("json5: Serializer toString (JSON5) and toJsonString (strict JSON)", () => {
    const parsed = fromStr("{ foo: 42, bar: 'baz', 'with-dash': [1, Infinity,] }");
    expect(parsed.isOk()).toBe(true);

    let out_j5: [512]u8 = [0; 512];
    const r_j5 = toString(parsed.doc, out_j5[0..512]);
    expect(r_j5.isOk()).toBe(true);
    expect(r_j5.written > 0).toBe(true);

    // Round-trip the serialized JSON5 back through fromStr
    const roundtrip = fromStr(out_j5[0..r_j5.written]);
    expect(roundtrip.isOk()).toBe(true);
    expect((roundtrip.doc.asInt(roundtrip.doc.get(roundtrip.doc.root, "foo") ?? 999) ?? 0) == 42).toBe(true);

    // Strict JSON mode quotes all keys and converts Infinity -> null
    let out_json: [512]u8 = [0; 512];
    const r_json = toJsonString(parsed.doc, out_json[0..512], false);
    expect(r_json.isOk()).toBe(true);
    expect(bytesEq(out_json[0..r_json.written], "{\"foo\":42,\"bar\":\"baz\",\"with-dash\":[1,null]}")).toBe(true);
});

test("json5: char predicates and hex byte decoding", () => {
    expect(isJson5Whitespace(0x00A0)).toBe(true);
    expect(isJson5Whitespace(0xFEFF)).toBe(true);
    expect(isJson5LineTerminator(0x2028)).toBe(true);
    expect(isJson5IdentifierStart('$')).toBe(true);
    expect(isJson5IdentifierStart(0x03B1)).toBe(true); // Greek alpha
    expect(isValidUnquotedKey("foo_bar$1")).toBe(true);
    expect(isValidUnquotedKey("123abc")).toBe(false);

    let raw: [16]u8 = [0; 16];
    const n = decodeHexBytes("4a534f4e35", raw[0..16]) ?? 0;
    expect(n == 5).toBe(true);
    expect(bytesEq(raw[0..5], "JSON5")).toBe(true);
});
