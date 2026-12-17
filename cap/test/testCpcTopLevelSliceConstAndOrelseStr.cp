import { test, expect_eq } from "cap:test";

const KEYWORDS: []const string = ["fn", "let", "if"];
const BYTES: []const u8 = [1, 2, 3, 4];
const EMPTY_BYTES: []const u8 = [];
const FIXED_WORDS: [3]string = ["alpha", "beta", "gamma"];

fn maybe_slice(flag: bool) -> ([]const u8)? {
    if (flag) {
        return "hello";
    }
    return null;
}

fn maybe_str(flag: bool) -> string? {
    if (flag) {
        return "world";
    }
    return null;
}

test("top-level const slice array literals", () => {
    expect_eq(KEYWORDS.len, 3);
    expect_eq(KEYWORDS[0], "fn");
    expect_eq(KEYWORDS[1], "let");
    expect_eq(KEYWORDS[2], "if");

    expect_eq(BYTES.len, 4);
    expect_eq(BYTES[0], 1);
    expect_eq(BYTES[3], 4);

    expect_eq(EMPTY_BYTES.len, 0);

    expect_eq(FIXED_WORDS.len, 3);
    expect_eq(FIXED_WORDS[0], "alpha");
    expect_eq(FIXED_WORDS[2], "gamma");
});

test("null-coalescing optional slice/string with string literal fallback", () => {
    const opt_slice: ([]const u8)? = maybe_slice(true);
    const opt_none: ([]const u8)? = maybe_slice(false);
    const opt_s: string? = maybe_str(true);
    const opt_s_none: string? = maybe_str(false);

    const n1 = (opt_slice ?? "").len;
    const n2 = (opt_none ?? "").len;
    const n3 = (opt_none ?? "abc").len;
    const s1 = opt_slice ?? "fallback";
    const s2 = opt_none ?? "fallback";
    const s3 = opt_s ?? "default";
    const s4 = opt_s_none ?? "default";

    expect_eq(n1, 5);
    expect_eq(n2, 0);
    expect_eq(n3, 3);
    expect_eq(s1, "hello");
    expect_eq(s2, "fallback");
    expect_eq(s3, "world");
    expect_eq(s4, "default");
});
