// Tests for is-arguments (npm/is-arguments@1.2.0)
import { test, expect } from "cap:test";
import { ObjectValue, isArguments, isStandardArguments, isLegacyArguments } from "is-arguments";

test("is-arguments: standard arguments and Symbol.toStringTag spoofing guard", () => {
    const realArgs = ObjectValue.fromTag("[object Arguments]", false);
    expect(isArguments(realArgs)).toBe(true);
    expect(isStandardArguments(realArgs, true)).toBe(true);

    const spoofed = ObjectValue.fromTag("[object Arguments]", true);
    expect(isArguments(spoofed)).toBe(false);
    expect(isStandardArguments(spoofed, false)).toBe(true);

    expect(isArguments(ObjectValue.fromTag("[object Array]", false))).toBe(false);
    expect(isArguments(ObjectValue.nullValue())).toBe(false);
});

test("is-arguments: legacy arguments fallback", () => {
    const legacy = ObjectValue{
        is_null: false, is_object: true, tag: "[object Object]", has_to_string_tag: false,
        has_length: true, length_is_number: true, length: 2, has_callee: true, callee_tag: "[object Function]",
    };
    expect(isStandardArguments(legacy, true)).toBe(false);
    expect(isLegacyArguments(legacy, true)).toBe(true);

    const arrLike = ObjectValue{
        is_null: false, is_object: true, tag: "[object Array]", has_to_string_tag: false,
        has_length: true, length_is_number: true, length: 2, has_callee: true, callee_tag: "[object Function]",
    };
    expect(isLegacyArguments(arrLike, true)).toBe(false);
});
