// cap/test/testPkgGixQuote.cp — Comprehensive tests for gix-quote package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    single,
    forDisplay,
    for_display,
    QuoteCow,
    UndoErrorKind,
    UndoError,
    UndoResult,
    quote,
    undo,
} from "gix-quote";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("gix-quote: single shell quoting", () => {
    let q1 = single("hello it's git!");
    defer q1.deinit();
    expect(bytesEq(q1.asSlice(), "'hello it'\\''s git'\\!''")).toBe(true);

    let q2 = single("plain");
    defer q2.deinit();
    expect(bytesEq(q2.asSlice(), "'plain'")).toBe(true);

    let q3 = single("");
    defer q3.deinit();
    expect(bytesEq(q3.asSlice(), "''")).toBe(true);
});

test("gix-quote: forDisplay / for_display safe vs escaped", () => {
    let scratch: CpVec<u8> = CpVec<u8>.new();
    defer scratch.deinit();

    const safe = forDisplay("hello world", &scratch);
    expect(bytesEq(safe, "hello world")).toBe(true);

    const escaped = for_display("hello\nworld", &scratch);
    expect(bytesEq(escaped, "\"hello\\nworld\"")).toBe(true);

    const quoted = forDisplay("say \"hi\"", &scratch);
    expect(bytesEq(quoted, "\"say \\\"hi\\\"\"")).toBe(true);
});

test("gix-quote: ansi_c quote and undo roundtrip", () => {
    // Plain printable ASCII borrows without allocation
    let c1 = quote("hello world");
    defer c1.deinit();
    expect(c1.isBorrowed()).toBe(true);
    expect(bytesEq(c1.asSlice(), "hello world")).toBe(true);

    // Control characters and quotes produce ANSI-C quoted string
    let c2 = quote("line\nbreak\t\"\\");
    defer c2.deinit();
    expect(c2.isOwned()).toBe(true);
    expect(bytesEq(c2.asSlice(), "\"line\\nbreak\\t\\\"\\\\\"")).toBe(true);

    // Undo roundtrip
    let u1 = undo(c2.asSlice());
    defer u1.deinit();
    expect(u1.isOk()).toBe(true);
    expect(u1.consumed == c2.asSlice().len).toBe(true);
    expect(bytesEq(u1.value.asSlice(), "line\nbreak\t\"\\")).toBe(true);

    // Unquoted input returns borrowed unaltered
    let u2 = undo("unquoted");
    defer u2.deinit();
    expect(u2.isOk()).toBe(true);
    expect(u2.value.isBorrowed()).toBe(true);
    expect(u2.consumed == 8).toBe(true);
    expect(bytesEq(u2.value.asSlice(), "unquoted")).toBe(true);

    // Octal escape roundtrip
    const octInput = "\"\\303\\244\"";
    let u3 = undo(octInput);
    defer u3.deinit();
    expect(u3.isOk()).toBe(true);
    expect(u3.value.asSlice().len == 2).toBe(true);
    expect(u3.value.asSlice()[0] == 0xc3).toBe(true);
    expect(u3.value.asSlice()[1] == 0xa4).toBe(true);
});

test("gix-quote: ansi_c undo error cases", () => {
    let e1 = undo("\"");
    defer e1.deinit();
    expect(e1.isErr()).toBe(true);
    expect(e1.err.kind == UndoErrorKind.InputTooShort).toBe(true);

    let e2 = undo("\"unclosed");
    defer e2.deinit();
    expect(e2.isErr()).toBe(true);
    expect(e2.err.kind == UndoErrorKind.MissingClosingQuote).toBe(true);

    let e3 = undo("\"\\q\"");
    defer e3.deinit();
    expect(e3.isErr()).toBe(true);
    expect(e3.err.kind == UndoErrorKind.InvalidEscapedValue).toBe(true);

    let e4 = undo("\"\\1\"");
    defer e4.deinit();
    expect(e4.isErr()).toBe(true);
    expect(e4.err.kind == UndoErrorKind.UnexpectedEndOfInput).toBe(true);
});
