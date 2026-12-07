// Tests for nullthrows (npm/nullthrows@1.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { nullthrows, nullthrowsWithMessage, nullthrowsStr, NullError, NullThrowsError } from "nullthrows";

test("nullthrows: unwraps non-null values and rejects null", () => {
    const ok_val: i32? = 42;
    const unwrapped = try nullthrows(i32, ok_val);
    expect(unwrapped == 42).toBe(true);

    const none_val: i32? = null;
    let err_info = NullError.init(null);
    const res = nullthrowsWithMessage(i32, none_val, "expected user id", &err_info);
    expect(res == NullThrowsError.GotUnexpectedNull).toBe(true);
    expect(std.mem.eql(u8, err_info.message, "expected user id")).toBe(true);
    expect(err_info.frames_to_pop == 1).toBe(true);

    const s = try nullthrowsStr("hello");
    expect(std.mem.eql(u8, s, "hello")).toBe(true);
});
