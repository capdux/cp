// cap/test/testPkgEnabled.cp — Tests for enabled package
import { test, expect } from "cap:test";
import { enabled, matchPattern } from "enabled";

test("enabled: disabled by default and exact match", () => {
    expect(enabled("bigpipe", "")).toBe(false);
    expect(enabled("bigpipe", "bigpipe")).toBe(true);
    expect(enabled("other", "bigpipe")).toBe(false);
});

test("enabled: supports wildcards", () => {
    expect(enabled("bigpipe", "b*")).toBe(true);
    expect(enabled("bro-fist", "b*")).toBe(true);
    expect(enabled("ro-fist", "b*")).toBe(false);
    expect(matchPattern("a*b*c", "axxxbyyyc")).toBe(true);
    expect(matchPattern("a*b*c", "axxxbyyy")).toBe(false);
});

test("enabled: can ignore loggers using - prefix", () => {
    const variable = "bigpipe,-primus,sack,-other";
    expect(enabled("bigpipe", variable)).toBe(true);
    expect(enabled("sack", variable)).toBe(true);
    expect(enabled("primus", variable)).toBe(false);
    expect(enabled("other", variable)).toBe(false);
    expect(enabled("unknown", variable)).toBe(false);
});

test("enabled: supports multiple ranges and whitespace/comma delimiters", () => {
    const variable = "bigpipe*,primus*";
    expect(enabled("bigpipe:", variable)).toBe(true);
    expect(enabled("bigpipes", variable)).toBe(true);
    expect(enabled("primus:", variable)).toBe(true);
    expect(enabled("primush", variable)).toBe(true);
    expect(enabled("unknown", variable)).toBe(false);

    const ws_var = "foo*   bar*\tbaz";
    expect(enabled("foobar", ws_var)).toBe(true);
    expect(enabled("bar123", ws_var)).toBe(true);
    expect(enabled("baz", ws_var)).toBe(true);
    expect(enabled("qux", ws_var)).toBe(false);
});
