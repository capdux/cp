// Tests for unic-langid (crates.io/unic-langid@0.9.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LanguageIdentifier,
    Language,
    Script,
    Region,
    Variant,
    CharacterDirection,
    canonicalize,
    langid,
    lang,
    script,
    region,
    variant,
} from "unic-langid";

test("unic-langid: parse, canonicalize, and subtag casing", () => {
    const alloc = std.testing.allocator;

    let li = try LanguageIdentifier.fromStr(alloc, "eN_latn_Us-Valencia");
    defer li.deinit(alloc);

    expect(li.language.eqlStr("en")).toBe(true);
    expect(li.script != null).toBe(true);
    if (s := li.script) {
        expect(s.eqlStr("Latn")).toBe(true);
    }
    expect(li.region != null).toBe(true);
    if (r := li.region) {
        expect(r.eqlStr("US")).toBe(true);
    }
    expect(li.variants().len).toBe(1);
    expect(li.variants()[0].eqlStr("valencia")).toBe(true);

    const formatted = try li.toString(alloc);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "en-Latn-US-valencia")).toBe(true);

    const canon = try canonicalize(alloc, "pL_latn_pl");
    defer alloc.free(canon);
    expect(std.mem.eql(u8, canon, "pl-Latn-PL")).toBe(true);
});

test("unic-langid: wildcard matches and variants sorting/dedup", () => {
    const alloc = std.testing.allocator;

    let li1 = try langid(alloc, "en");
    defer li1.deinit(alloc);
    let li2 = try langid(alloc, "en-US");
    defer li2.deinit(alloc);

    expect(li1.eql(li2)).toBe(false);
    expect(li1.matches(li2, false, false)).toBe(false);
    expect(li1.matches(li2, true, false)).toBe(true);
    expect(li1.matches(li2, false, true)).toBe(false);
    expect(li1.matches(li2, true, true)).toBe(true);

    let li_var = try langid(alloc, "ca-ES-valencia-macos-valencia");
    defer li_var.deinit(alloc);
    const s = try li_var.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "ca-ES-macos-valencia")).toBe(true);
    expect(li_var.hasVariant(try variant("macos"))).toBe(true);
    expect(li_var.hasVariant(try variant("1996"))).toBe(false);

    li_var.clearVariants(alloc);
    expect(li_var.variants().len).toBe(0);
});

test("unic-langid: character direction and invalid subtag rejection", () => {
    const alloc = std.testing.allocator;

    let es = try langid(alloc, "es-AR");
    defer es.deinit(alloc);
    expect(es.characterDirection() == CharacterDirection.LTR).toBe(true);

    let fa = try langid(alloc, "fa");
    defer fa.deinit(alloc);
    expect(fa.characterDirection() == CharacterDirection.RTL).toBe(true);

    let ar_latn = try langid(alloc, "ar-Latn");
    defer ar_latn.deinit(alloc);
    expect(ar_latn.characterDirection() == CharacterDirection.LTR).toBe(true);

    let mn_mong = try langid(alloc, "mn-Mong");
    defer mn_mong.deinit(alloc);
    expect(mn_mong.characterDirection() == CharacterDirection.TTB).toBe(true);

    // Numeric UN M.49 region
    const r419 = try region("419");
    expect(r419.eqlStr("419")).toBe(true);

    // Undetermined language
    const und = try lang("UND");
    expect(und.isEmpty()).toBe(true);
    expect(und.eqlStr("und")).toBe(true);

    // Reject non-ASCII subtags
    let rejected = false;
    if (bad := LanguageIdentifier.fromBytes(alloc, "en-ÁÁÁÁ") catch null) {
        let mut_bad = bad;
        mut_bad.deinit(alloc);
    } else {
        rejected = true;
    }
    expect(rejected).toBe(true);
});
