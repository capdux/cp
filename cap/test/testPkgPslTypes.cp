// cap/test/testPkgPslTypes.cp — Comprehensive tests for psl-types package
import { test, expect } from "cap:test";
import {
    Type,
    Ordering,
    Info,
    Suffix,
    Domain,
    List,
    ReverseLabelIter,
    bytesEq,
} from "psl-types";

/// Sample PSL implementation matching upstream `psl-types` unit test list
/// (recognizes single TLD and `co.uk` multi-label ICANN suffix, plus `github.io` private suffix).
struct MockPslList implements List {
    pub fn find(labels: *ReverseLabelIter): Info {
        const first = labels.next() ?? return Info.init(0, null);
        if (bytesEq(first, "uk")) {
            if (second := labels.next()) {
                if (bytesEq(second, "co")) {
                    return Info.init(5, Type.Icann);
                }
            }
            return Info.init(2, Type.Icann);
        }
        if (bytesEq(first, "io")) {
            if (second := labels.next()) {
                if (bytesEq(second, "github")) {
                    return Info.init(9, Type.Private);
                }
            }
            return Info.init(2, Type.Icann);
        }
        if (first.len == 0) {
            return Info.init(0, null);
        }
        return Info.init(first.len, Type.Icann);
    }
}

test("psl-types: Suffix construction, trimming, equality, ordering, hash", () => {
    const s1 = Suffix.new("com", Type.Icann);
    const s2 = Suffix.new("com.", Type.Icann);
    expect(s1.isFqdn()).toBe(false);
    expect(s2.isFqdn()).toBe(true);
    expect(s1.isKnown()).toBe(true);
    expect(s1.eq(s2)).toBe(true);
    expect(s2.eqStr("com")).toBe(true);
    expect(s1.hash() == s2.hash()).toBe(true);
    expect(s1.cmp(s2) == Ordering.Equal).toBe(true);

    const s3 = s2.trim();
    expect(s3.isFqdn()).toBe(false);
    expect(bytesEq(s3.asBytes(), "com")).toBe(true);

    const unknown = Suffix.new("local", null);
    expect(unknown.isKnown()).toBe(false);
});

test("psl-types: List.suffix and List.domain on standard, multi-label, and FQDN domains", () => {
    const psl = MockPslList {};

    // Standard ICANN domain
    const d1 = psl.domain("www.example.com") ?? unreachable;
    expect(d1.eqStr("example.com")).toBe(true);
    expect(d1.suffix().eqStr("com")).toBe(true);
    expect(d1.suffix().isFqdn()).toBe(false);

    // FQDN with trailing dot
    const d2 = psl.domain("www.example.com.") ?? unreachable;
    expect(d2.eq(d1)).toBe(true);
    expect(d2.suffix().isFqdn()).toBe(true);
    expect(bytesEq(d2.trim().asBytes(), "example.com")).toBe(true);

    // Multi-label ICANN suffix (`co.uk`)
    const d3 = psl.domain("shop.bbc.co.uk") ?? unreachable;
    expect(d3.eqStr("bbc.co.uk")).toBe(true);
    expect(d3.suffix().eqStr("co.uk")).toBe(true);

    // Private suffix (`github.io`)
    const d4 = psl.domain("myorg.github.io") ?? unreachable;
    expect(d4.eqStr("myorg.github.io")).toBe(true);
    expect(d4.suffix().eqStr("github.io")).toBe(true);
    if (k := d4.suffix().typ()) {
        expect(k == Type.Private).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Bare suffix has no registrable domain
    const none_dom = psl.domain("co.uk");
    expect(none_dom == null).toBe(true);
});
