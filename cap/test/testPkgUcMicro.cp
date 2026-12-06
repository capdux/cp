// Tests for uc.micro (npm uc.micro@3.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Category,
    Any,
    Cc,
    Cf,
    P,
    S,
    Z,
    isAny,
    isCc,
    isCf,
    isP,
    isS,
    isZ,
    testAny,
    testCc,
    testCf,
    testP,
    testS,
    testZ,
    classify,
} from "../../packages/uc.micro/src/index.cp";

test("1. uc.micro — Cc (control), Cf (format), Z (separator) codepoint matchers", () => {
    // Cc: 0x00..0x1F and 0x7F..0x9F
    expect(isCc(0x0000)).toBe(true);
    expect(isCc(0x000A)).toBe(true);
    expect(isCc(0x001F)).toBe(true);
    expect(isCc(0x0020)).toBe(false);
    expect(isCc(0x007F)).toBe(true);
    expect(isCc(0x009F)).toBe(true);
    expect(isCc(0x00A0)).toBe(false);

    // Cf: soft hyphen, ZWSP, BOM, and astral SMP format chars
    expect(isCf(0x00AD)).toBe(true);
    expect(isCf(0x200B)).toBe(true);
    expect(isCf(0xFEFF)).toBe(true);
    expect(isCf(0x110BD)).toBe(true);
    expect(isCf(0xE0001)).toBe(true);
    expect(isCf('A')).toBe(false);

    // Z: space, NBSP, Ogham space, em space, ideographic space
    expect(isZ(' ')).toBe(true);
    expect(isZ(0x00A0)).toBe(true);
    expect(isZ(0x1680)).toBe(true);
    expect(isZ(0x2003)).toBe(true);
    expect(isZ(0x3000)).toBe(true);
    expect(isZ('\t')).toBe(false);
});

test("2. uc.micro — P (punctuation) & S (symbols) including astral SMP codepoints", () => {
    // P: ASCII punctuation, smart quotes, CJK punctuation, astral punctuation
    expect(isP('!')).toBe(true);
    expect(isP('.')).toBe(true);
    expect(isP('_')).toBe(true);
    expect(isP(0x2014)).toBe(true); // em dash
    expect(isP(0x3001)).toBe(true); // ideographic comma
    expect(isP(0x10100)).toBe(true); // Aegean word separator line
    expect(isP('a')).toBe(false);
    expect(isP('$')).toBe(false); // currency is S, not P

    // S: currency, math, arrows, box drawing, emoji symbols
    expect(isS('$')).toBe(true);
    expect(isS('+')).toBe(true);
    expect(isS('~')).toBe(true);
    expect(isS(0x20AC)).toBe(true); // Euro sign
    expect(isS(0x2192)).toBe(true); // Rightwards arrow
    expect(isS(0x1F600)).toBe(true); // Grinning face emoji
    expect(isS('Z')).toBe(false);

    // Any
    expect(isAny('A')).toBe(true);
    expect(isAny(0x10FFFF)).toBe(true);
});

test("3. uc.micro — string matchers, namespace API & classify()", () => {
    expect(testAny("abc")).toBe(true);
    expect(testAny("")).toBe(false);
    expect(testCc("hello\nworld")).toBe(true);
    expect(testCc("hello world")).toBe(false);
    expect(testCf("a\u{200B}b")).toBe(true);
    expect(testCf("ab")).toBe(false);
    expect(testP("hello, world")).toBe(true);
    expect(testP("hello world")).toBe(false);
    expect(testS("price: $10")).toBe(true);
    expect(testS("price: 10")).toBe(false);
    expect(testZ("hello world")).toBe(true);
    expect(testZ("helloworld")).toBe(false);

    // Namespace structs matching upstream exports
    expect(Cc.testChar(0x001B)).toBe(true);
    expect(Cf.testChar(0xFEFF)).toBe(true);
    expect(P.testStr("a!b")).toBe(true);
    expect(S.testStr("1+1")).toBe(true);
    expect(Z.testStr("a b")).toBe(true);
    expect(Any.testStr("x")).toBe(true);

    // classify()
    expect(classify(0x0000) == Category.Cc).toBe(true);
    expect(classify(0x200B) == Category.Cf).toBe(true);
    expect(classify(' ') == Category.Z).toBe(true);
    expect(classify('!') == Category.P).toBe(true);
    expect(classify('$') == Category.S).toBe(true);
    expect(classify('A') == Category.Other).toBe(true);
});
