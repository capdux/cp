// Tests for uc.micro (npm uc.micro@3.0.0 1:1 port)
import { test, expect } from "cap:test";
import { isAny, isCc, isCf, isP, isS, isZ } from "../../packages/uc.micro/src/index.cp";

test("uc.micro — Cc, Cf, Z, P, S, Any Unicode category matchers", () => {
    expect(isCc(0x0000)).toBe(true);
    expect(isCc(0x001F)).toBe(true);
    expect(isCc(0x0020)).toBe(false);
    expect(isCc(0x007F)).toBe(true);
    expect(isCf(0x00AD)).toBe(true);
    expect(isCf(0x200B)).toBe(true);
    expect(isCf(0xFEFF)).toBe(true);
    expect(isCf('A')).toBe(false);
    expect(isZ(' ')).toBe(true);
    expect(isZ(0x00A0)).toBe(true);
    expect(isZ(0x3000)).toBe(true);
    expect(isZ('\t')).toBe(false);
    expect(isP('!')).toBe(true);
    expect(isP(0x2014)).toBe(true);
    expect(isP('$')).toBe(false);
    expect(isS('$')).toBe(true);
    expect(isS(0x20AC)).toBe(true);
    expect(isS(0x1F600)).toBe(true);
    expect(isS('Z')).toBe(false);
    expect(isAny('A')).toBe(true);
    expect(isAny(0x10FFFF)).toBe(true);
});