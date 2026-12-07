// cap/test/testPkgNuid.cp — Tests for nuid package
const std = @import("std");
import { test, expect } from "cap:test";
import { NUID, NUIDStr, next, TOTAL_LEN, PRE_LEN, MAX_SEQ, BASE, ALPHABET } from "nuid";

test("nuid: constants and basic generation", () => {
    expect(ALPHABET.len).toBe(BASE);
    expect(TOTAL_LEN).toBe(22);
    expect(PRE_LEN).toBe(12);

    const id1 = next();
    const id2 = next();
    expect(id1.len()).toBe(TOTAL_LEN);
    expect(id2.len()).toBe(TOTAL_LEN);
    expect(id1.eql(id2)).toBe(false);

    const s1 = id1.asStr();
    expect(s1.len).toBe(TOTAL_LEN);
    const bytes = id1.intoBytes();
    expect(std.mem.eql(u8, bytes[0..TOTAL_LEN], s1)).toBe(true);
});

test("nuid: rollover and uniqueness", () => {
    let n = NUID.newWithSeed(0x1234_5678_9ABC_DEF0);
    n.seq = MAX_SEQ;
    const old_pre = n.pre;
    const first = n.next();
    expect(first.len()).toBe(TOTAL_LEN);
    expect(std.mem.eql(u8, n.pre[0..PRE_LEN], old_pre[0..PRE_LEN])).toBe(false);

    let n2 = NUID.new();
    n2.seq = 1;
    n2.inc = 33;
    const pre2 = n2.pre;
    * = n2.next();
    expect(std.mem.eql(u8, n2.pre[0..PRE_LEN], pre2[0..PRE_LEN])).toBe(true);

    // Verify 100 consecutive IDs are distinct
    let gen = NUID.default();
    let prev = gen.next();
    let i: usize = 0;
    while (i < 100) {
        const cur = gen.next();
        expect(cur.eql(prev)).toBe(false);
        prev = cur;
        i += 1;
    }
});
