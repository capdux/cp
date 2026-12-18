// cap/test/testPkgUnicCharRange.cp — Comprehensive tests for unic-char-range package
import { test, expect } from "cap:test";
import {
    PKG_NAME,
    PKG_VERSION,
    CHAR_MIN,
    CHAR_MAX,
    BEFORE_SURROGATE,
    AFTER_SURROGATE,
    SURROGATE_LEN,
    TOTAL_UNICODE_SCALARS,
    isValidScalar,
    stepForward,
    stepBackward,
    Ordering,
    BoundKind,
    CharBound,
    CharRange,
    CharIter,
    RevCharIter,
    CompactRange,
    charsClosed,
    charsOpenRight,
    charsAll,
} from "unic-char-range";

test("unic-char-range: constructors (closed, openRight, openLeft, open, bound, all)", () => {
    // 'a' = 97, 'd' = 100
    let it_c = CharRange.closed(97, 100).iter(); let c = it_c.collect();
    defer c.deinit();
    expect(c.len == 4).toBe(true);
    expect(c.asSlice()[0] == 97).toBe(true);
    expect(c.asSlice()[3] == 100).toBe(true);

    let it_or = CharRange.openRight(97, 100).iter(); let or_v = it_or.collect();
    defer or_v.deinit();
    expect(or_v.len == 3).toBe(true);
    expect(or_v.asSlice()[0] == 97).toBe(true);
    expect(or_v.asSlice()[2] == 99).toBe(true);

    let it_ol = CharRange.openLeft(97, 100).iter(); let ol_v = it_ol.collect();
    defer ol_v.deinit();
    expect(ol_v.len == 3).toBe(true);
    expect(ol_v.asSlice()[0] == 98).toBe(true);
    expect(ol_v.asSlice()[2] == 100).toBe(true);

    let it_op = CharRange.open(97, 100).iter(); let op_v = it_op.collect();
    defer op_v.deinit();
    expect(op_v.len == 2).toBe(true);
    expect(op_v.asSlice()[0] == 98).toBe(true);
    expect(op_v.asSlice()[1] == 99).toBe(true);

    // bound()
    const b1 = CharRange.bound(CharBound.included(97), CharBound.excluded(100));
    expect(b1.equals(CharRange.openRight(97, 100))).toBe(true);
    const b_all = CharRange.bound(CharBound.unbounded(), CharBound.unbounded());
    expect(b_all.equals(CharRange.all())).toBe(true);
    expect(b_all.len() == TOTAL_UNICODE_SCALARS).toBe(true);
});

test("unic-char-range: surrogate range U+D800..U+DFFF skipping forward and backward", () => {
    expect(isValidScalar(0xD7FF)).toBe(true);
    expect(isValidScalar(0xD800)).toBe(false);
    expect(isValidScalar(0xDFFF)).toBe(false);
    expect(isValidScalar(0xE000)).toBe(true);
    expect(isValidScalar(0x10FFFF)).toBe(true);
    expect(isValidScalar(0x110000)).toBe(false);

    expect(stepForward(BEFORE_SURROGATE) == AFTER_SURROGATE).toBe(true);
    expect(stepBackward(AFTER_SURROGATE) == BEFORE_SURROGATE).toBe(true);

    // Range spanning across surrogates: 0xD7FE..=0xE001 should have exactly 4 scalars
    const r = CharRange.closed(0xD7FE, 0xE001);
    expect(r.len() == 4).toBe(true);

    let it_f = r.iter(); let fwd = it_f.collect();
    defer fwd.deinit();
    expect(fwd.len == 4).toBe(true);
    expect(fwd.asSlice()[0] == 0xD7FE).toBe(true);
    expect(fwd.asSlice()[1] == 0xD7FF).toBe(true);
    expect(fwd.asSlice()[2] == 0xE000).toBe(true);
    expect(fwd.asSlice()[3] == 0xE001).toBe(true);

    let it_rev = r.iter().rev(); let rev = it_rev.collect();
    defer rev.deinit();
    expect(rev.len == 4).toBe(true);
    expect(rev.asSlice()[0] == 0xE001).toBe(true);
    expect(rev.asSlice()[1] == 0xE000).toBe(true);
    expect(rev.asSlice()[2] == 0xD7FF).toBe(true);
    expect(rev.asSlice()[3] == 0xD7FE).toBe(true);
});

test("unic-char-range: empty ranges, contains, cmpChar, nth, splitAt, boundary exhaustion", () => {
    // All empty ranges are equal
    const e1 = CharRange.closed(122, 97);
    const e2 = CharRange.open(97, 97);
    const e3 = CharRange.empty();
    expect(e1.isEmpty()).toBe(true);
    expect(e2.isEmpty()).toBe(true);
    expect(e1.equals(e2)).toBe(true);
    expect(e1.equals(e3)).toBe(true);
    expect(e1.len() == 0).toBe(true);

    // contains & cmpChar
    const ag = CharRange.closed(97, 103);
    expect(ag.contains(100)).toBe(true);
    expect(ag.contains(122)).toBe(false);
    expect(ag.cmpChar(100) == Ordering.Equal).toBe(true);
    expect(ag.cmpChar(122) == Ordering.Less).toBe(true);
    expect(ag.cmpChar(65) == Ordering.Greater).toBe(true);

    // Extreme boundaries: CHAR_MIN and CHAR_MAX single-element iteration
    let it_min = CharRange.single(CHAR_MIN).iter();
    expect(it_min.nextBack() == CHAR_MIN).toBe(true);
    expect(it_min.isFinished()).toBe(true);
    expect(it_min.nextBack() == null).toBe(true);

    let it_max = CharRange.single(CHAR_MAX).iter();
    expect(it_max.next() == CHAR_MAX).toBe(true);
    expect(it_max.isFinished()).toBe(true);
    expect(it_max.next() == null).toBe(true);

    // nth & splitAt across surrogates
    const span = CharRange.closed(0xD7FE, 0xE001);
    expect(span.nth(0) == 0xD7FE).toBe(true);
    expect(span.nth(1) == 0xD7FF).toBe(true);
    expect(span.nth(2) == 0xE000).toBe(true);
    expect(span.nth(3) == 0xE001).toBe(true);
    expect(span.nth(4) == null).toBe(true);

    const parts = span.splitAt(2);
    expect(parts.left.len() == 2).toBe(true);
    expect(parts.right.len() == 2).toBe(true);
    expect(parts.left.high == 0xD7FF).toBe(true);
    expect(parts.right.low == 0xE000).toBe(true);

    expect(charsAll().len() == TOTAL_UNICODE_SCALARS).toBe(true);
});
