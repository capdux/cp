import { test, expect } from "cap:test";
import { BpeError } from "cap:bpe";
import { HpackError as MyHpackErr } from "cap:hpack";
import bpeMod from "cap:bpe";

pub error MyErr {
    BadInput,
}

type LocalBpeErr = BpeError;

fn asIpv4(ok: bool): ([4]u8)? {
    if (!ok) {
        return null;
    }
    return [127, 0, 0, 1];
}

fn getRgb(): [3]u8 {
    return [255, 128, 0];
}

fn getZeroQuad(): [4]u8 {
    return [0 as u8; 4];
}

fn getPairFallible(ok: bool): [2]i32 ! MyErr {
    if (!ok) {
        return err(MyErr.BadInput);
    }
    return [10, 20];
}

fn bpePrefix(ok: bool): BpeError!i32 {
    if (!ok) {
        return err(BpeError.InvalidFormat);
    }
    return 41;
}

fn bpePostfix(ok: bool): i32 ! BpeError {
    let v = bpePrefix(ok)?;
    return v + 1;
}

fn hpackAliasPrefix(ok: bool): MyHpackErr!i32 {
    if (!ok) {
        return err(MyHpackErr.InvalidVarint);
    }
    return 99;
}

fn hpackAliasPostfix(ok: bool): i32 ! MyHpackErr {
    let v = hpackAliasPrefix(ok)?;
    return v + 1;
}

fn bpeQualifiedPrefix(ok: bool): bpeMod.BpeError!i32 {
    if (!ok) {
        return err(bpeMod.BpeError.UnknownTokenId);
    }
    return 6;
}

fn bpeQualifiedPostfix(ok: bool): i32 ! bpeMod.BpeError {
    let v = bpeQualifiedPrefix(ok)?;
    return v + 1;
}

fn bpeTypeAliasPostfix(ok: bool): i32 ! LocalBpeErr {
    let v = bpePrefix(ok)?;
    return v + 10;
}

test("fixed-size array returns, var decls, and catch fallbacks", () => {
    let some_ip = asIpv4(true);
    expect(some_ip != null).toBe(true);
    if (ip := some_ip) {
        expect(ip[0]).toBe(127);
        expect(ip[1]).toBe(0);
        expect(ip[2]).toBe(0);
        expect(ip[3]).toBe(1);
    }

    let none_ip = asIpv4(false);
    expect(none_ip == null).toBe(true);

    let rgb = getRgb();
    expect(rgb[0]).toBe(255);
    expect(rgb[1]).toBe(128);
    expect(rgb[2]).toBe(0);

    let zeros = getZeroQuad();
    expect(zeros[0]).toBe(0);
    expect(zeros[3]).toBe(0);

    let opt_var: ([4]u8)? = [10, 0, 0, 1];
    expect(opt_var != null).toBe(true);
    if (v := opt_var) {
        expect(v[0]).toBe(10);
        expect(v[3]).toBe(1);
    }

    let ok_pair = getPairFallible(true) catch [0, 0];
    expect(ok_pair[0]).toBe(10);
    expect(ok_pair[1]).toBe(20);

    let fb_pair = getPairFallible(false) catch [7, 8];
    expect(fb_pair[0]).toBe(7);
    expect(fb_pair[1]).toBe(8);
});

test("cross-module imported pub error / pub err in E!T and T ! E", () => {
    expect(bpePostfix(true) catch -1).toBe(42);
    expect(bpePostfix(false) catch -1).toBe(-1);

    expect(hpackAliasPostfix(true) catch -1).toBe(100);
    expect(hpackAliasPostfix(false) catch -1).toBe(-1);

    expect(bpeQualifiedPostfix(true) catch -1).toBe(7);
    expect(bpeQualifiedPostfix(false) catch -1).toBe(-1);

    expect(bpeTypeAliasPostfix(true) catch -1).toBe(51);
    expect(bpeTypeAliasPostfix(false) catch -1).toBe(-1);
});
