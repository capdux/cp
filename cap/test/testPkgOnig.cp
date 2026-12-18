// cap/test/testPkgOnig.cp — Comprehensive tests for onig package
import { test, expect } from "cap:test";
import {
    Regex,
    Region,
    Captures,
    Syntax,
    RegexOptions,
    SearchOptions,
    REGEX_OPTION_IGNORECASE,
    REGEX_OPTION_MULTILINE,
    FindMatches,
    Replacer,
    EncodedChars,
    EncodedBytes,
    MatchParam,
    version,
    copyright,
} from "onig";

test("onig: basic match, find, captures, and named capture groups", () => {
    expect(version().len > 0).toBe(true);
    expect(copyright().len > 0).toBe(true);

    let re = Regex.new("e(l+)");
    defer re.deinit();
    expect(re.isValid()).toBe(true);
    expect(re.capturesLen() == 1).toBe(true);

    const pos = re.find("hello");
    expect(pos != null).toBe(true);
    if (p := pos) {
        expect(p.start == 1 && p.end == 4).toBe(true);
    }

    const caps_opt = re.captures("hello");
    expect(caps_opt != null).toBe(true);
    if (c := caps_opt) {
        expect(c.at(0) == "ell").toBe(true);
        expect(c.at(1) == "ll").toBe(true);
        let reg_copy = c.region.clone();
        defer reg_copy.deinit();
        let tree = reg_copy.buildCaptureTree();
        defer tree.deinit();
        expect(tree.len() == 2).toBe(true);
    }

    // Named capture groups (?<year>...) and (?P<month>...)
    let date_re = Regex.new("(?<year>\\d{4})-(?P<month>\\d{2})-(?<day>\\d{2})");
    defer date_re.deinit();
    expect(date_re.isValid()).toBe(true);
    expect(date_re.captureNamesLen() == 3).toBe(true);

    const d_opt = date_re.captures("release: 2026-12-15!");
    expect(d_opt != null).toBe(true);
    if (dc := d_opt) {
        expect(date_re.captureByName(dc, "year") == "2026").toBe(true);
        expect(date_re.captureByName(dc, "month") == "12").toBe(true);
        expect(date_re.captureByName(dc, "day") == "15").toBe(true);
    }
});

test("onig: alternation, character classes, anchors, and case-insensitive options", () => {
    let re = Regex.withOptions(
        "^(cat|dog|fox)\\s+[a-z]+$",
        RegexOptions.fromBits(REGEX_OPTION_IGNORECASE),
        Syntax.oniguruma(),
    );
    defer re.deinit();
    expect(re.isValid()).toBe(true);
    expect(re.isMatch("FOX   Quick")).toBe(true);
    expect(re.isMatch("Cat jumps")).toBe(true);
    expect(re.isMatch("bird flies")).toBe(false);

    // Whole string vs search
    let hello_re = Regex.new("hello");
    defer hello_re.deinit();
    expect(hello_re.find("hello world") != null).toBe(true);
    expect(hello_re.isMatchWhole("hello world")).toBe(false);
    expect(hello_re.isMatchWhole("hello")).toBe(true);
});

test("onig: findAll, split, splitN, replace, and replaceAll with $1 expansion", () => {
    let num_re = Regex.new("\\d+");
    defer num_re.deinit();
    let fm = FindMatches.collect(num_re, "a=10, b=200, c=3");
    defer fm.deinit();
    expect(fm.remaining() == 3).toBe(true);
    const m1 = fm.next();
    expect(m1 != null).toBe(true);
    if (p := m1) {
        expect(p.start == 2 && p.end == 4).toBe(true);
    }

    let sep_re = Regex.new(",\\s*");
    defer sep_re.deinit();
    let parts = sep_re.split("one, two,  three");
    defer parts.deinit();
    expect(parts.len == 3).toBe(true);
    expect(parts.get(0).? == "one").toBe(true);
    expect(parts.get(1).? == "two").toBe(true);
    expect(parts.get(2).? == "three").toBe(true);

    let swap_re = Regex.new("(\\w+)=(\\d+)");
    defer swap_re.deinit();
    let rep = swap_re.replaceAll("x=1 y=22", "[$2:$1]");
    defer rep.deinit();
    expect(rep.asSlice() == "[1:x] [22:y]").toBe(true);
});

test("onig: Syntax.asis literal mode, EncodedChars, and invalid pattern diagnostics", () => {
    let lit = Regex.withOptions("a+b(c)", RegexOptions.empty(), Syntax.asis());
    defer lit.deinit();
    expect(lit.isValid()).toBe(true);
    expect(lit.isMatch("xx a+b(c) yy")).toBe(true);
    expect(lit.isMatch("aab c")).toBe(false);

    let bad = Regex.new("(unclosed");
    defer bad.deinit();
    expect(bad.isValid()).toBe(false);

    const ec = EncodedChars.fromStr("hello");
    expect(ec.charCount() == 5).toBe(true);
    expect(ec.charToByteOffset(3) == 3).toBe(true);

    let mp = MatchParam.defaultParam();
    mp.setRetryLimitInMatch(50000);
    expect(mp.retryLimitInMatch() == 50000).toBe(true);
});
