// Tests for is-unc-path (npm/is-unc-path@1.0.0)
import { test, expect } from "cap:test";
import { isUncPath, isUncPathOpt, UncPathError } from "is-unc-path";

test("is-unc-path: returns true for UNC paths", () => {
    expect(isUncPath("\\\\server\\share")).toBe(true);
    expect(isUncPath("\\\\server\\share\\path\\to\\file")).toBe(true);
    expect(isUncPath("//server/share")).toBe(true);
    expect(isUncPath("\\\\?\\UNC\\server\\share")).toBe(true);
});

test("is-unc-path: returns false for non-UNC paths", () => {
    expect(isUncPath("")).toBe(false);
    expect(isUncPath("/foo/bar")).toBe(false);
    expect(isUncPath("C:\\foo\\bar")).toBe(false);
    expect(isUncPath("\\\\server")).toBe(false);
    expect(isUncPath("foo\\bar")).toBe(false);
});

test("is-unc-path: isUncPathOpt rejects null with ExpectedString", () => {
    expect(try isUncPathOpt("\\\\host\\share")).toBe(true);
    expect(try isUncPathOpt("/local/path")).toBe(false);
    * = isUncPathOpt(null) catch |e| {
        expect(e == UncPathError.ExpectedString).toBe(true);
        return;
    };
    expect(false).toBe(true);
});
