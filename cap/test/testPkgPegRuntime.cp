// cap/test/testPkgPegRuntime.cp — Tests for peg-runtime package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    RuleResult,
    LineCol,
    ExpectedSet,
    ParseError,
    ErrorState,
    StrInput,
    ByteSliceInput,
    SliceInput,
    callCustomClosure,
} from "peg-runtime";

fn customDigitRule(input: StrInput, pos: usize): RuleResult(u21) {
    const r = input.parseElem(pos);
    return switch (r) {
        .matched => |m| if (m.value >= '0' and m.value <= '9') r else RuleResult(u21).fail(),
        .failed => RuleResult(u21).fail(),
    };
}

test("peg-runtime: StrInput UTF-8 parsing and LineCol", () => {
    const alloc = std.heap.page_allocator;
    const input = StrInput.init("ab\nαβγ\nz");

    expect(input.start()).toBe(0);
    expect(input.isEof(0)).toBe(false);
    expect(input.isEof(input.data.len)).toBe(true);

    // Line 1, col 1 at offset 0
    const lc0 = input.positionRepr(0);
    expect(lc0.line).toBe(1);
    expect(lc0.column).toBe(1);
    expect(lc0.offset).toBe(0);

    // After "ab\n" (offset 3), 'α' is 2 bytes, 'β' is 2 bytes -> offset 7 is 'γ' (line 2, col 3)
    const lc_gamma = input.positionRepr(7);
    expect(lc_gamma.line).toBe(2);
    expect(lc_gamma.column).toBe(3);

    const fmt_lc = try lc_gamma.formatAlloc(alloc);
    defer alloc.free(fmt_lc);
    expect(std.mem.eql(u8, fmt_lc, "2:3")).toBe(true);

    // parseElem decodes multi-byte UTF-8
    const r_alpha = input.parseElem(3);
    expect(r_alpha.isMatched()).toBe(true);
    switch (r_alpha) {
        .matched => |m| {
            expect(m.pos).toBe(5);
            expect(m.value).toBe(0x03B1);
        },
        .failed => expect(false).toBe(true),
    }

    // parseStringLiteral & parseSlice
    expect(input.parseStringLiteral(0, "ab").isMatched()).toBe(true);
    expect(input.parseStringLiteral(0, "ac").isFailed()).toBe(true);
    expect(std.mem.eql(u8, input.parseSlice(0, 2), "ab")).toBe(true);
});

test("peg-runtime: ByteSliceInput, SliceInput, and callCustomClosure", () => {
    const bs = ByteSliceInput.init("hello");
    expect(bs.start()).toBe(0);
    expect(bs.positionRepr(3)).toBe(3);
    expect(bs.parseStringLiteral(1, "ell").isMatched()).toBe(true);
    expect(bs.parseElem(5).isFailed()).toBe(true);

    const nums: [3]i32 = [10, 20, 30];
    const si = SliceInput(i32).init(&nums);
    const e1 = si.parseElem(1);
    expect(e1.isMatched()).toBe(true);
    switch (e1) {
        .matched => |m| {
            expect(m.pos).toBe(2);
            expect(m.value).toBe(20);
        },
        .failed => expect(false).toBe(true),
    }
    expect(si.parseSlice(0, 2).len).toBe(2);

    const s_in = StrInput.init("7x");
    const c1 = callCustomClosure(StrInput, u21, customDigitRule, s_in, 0);
    const c2 = callCustomClosure(StrInput, u21, customDigitRule, s_in, 1);
    expect(c1.isMatched()).toBe(true);
    expect(c2.isFailed()).toBe(true);
});

test("peg-runtime: ExpectedSet and two-pass ErrorState", () => {
    const alloc = std.heap.page_allocator;
    const input = StrInput.init("foo\nbar");

    let es = ErrorState.new(0);
    defer es.deinit(alloc);

    // Pass 1: track max_err_pos, respect suppress_fail
    * = try es.markFailure(alloc, 2, "a");
    es.suppress_fail += 1;
    * = try es.markFailure(alloc, 6, "suppressed");
    es.suppress_fail -= 1;
    * = try es.markFailure(alloc, 5, "b");
    expect(es.max_err_pos).toBe(5);
    expect(es.expected.isEmpty()).toBe(true);

    // Pass 2: reparse to collect sorted unique expected tokens at max_err_pos
    es.reparseForError();
    * = try es.markFailure(alloc, 2, "ignored");
    * = try es.markFailure(alloc, 5, "zeta");
    * = try es.markFailure(alloc, 5, "alpha");
    * = try es.markFailure(alloc, 5, "alpha");

    let perr = es.intoStrParseError(input);
    defer perr.deinit(alloc);
    expect(perr.location.line).toBe(2);
    expect(perr.location.column).toBe(2);
    expect(perr.expected.len()).toBe(2);

    const msg = try perr.formatAlloc(alloc);
    defer alloc.free(msg);
    expect(std.mem.eql(u8, msg, "error at 2:2: expected one of alpha, zeta")).toBe(true);

    let empty = ExpectedSet.init();
    defer empty.deinit(alloc);
    const empty_msg = try empty.formatAlloc(alloc);
    defer alloc.free(empty_msg);
    expect(std.mem.eql(u8, empty_msg, "<unreported>")).toBe(true);
});
