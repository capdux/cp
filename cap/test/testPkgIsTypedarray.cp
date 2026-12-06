// Tests for is-typedarray (npm is-typedarray@1.0.0 1:1 port)

import { test, expect } from "cap:test";
import {
    TYPED_ARRAY_NAMES,
    TypedArrayKind,
    JsValue,
    isTypedArray,
    isStrictTypedArray,
    isLooseTypedArray,
    strict,
    loose,
    isTypedArrayTag,
} from "../../packages/is-typedarray/src/index.cp";

test("isTypedArray and strict detect all 9 TypedArray kinds", () => {
    const kinds: [9]TypedArrayKind = .{
        .Int8Array,
        .Int16Array,
        .Int32Array,
        .Uint8Array,
        .Uint8ClampedArray,
        .Uint16Array,
        .Uint32Array,
        .Float32Array,
        .Float64Array,
    };
    let i: usize = 0;
    while (i < kinds.len) {
        const v = JsValue.ofKind(kinds[i]);
        expect(isTypedArray(v)).toBe(true);
        expect(isStrictTypedArray(v)).toBe(true);
        expect(strict(v)).toBe(true);
        expect(isLooseTypedArray(v)).toBe(true);
        expect(loose(v)).toBe(true);
        i += 1;
    }
});

test("loose detects cross-realm toString tags while strict returns false", () => {
    let i: usize = 0;
    while (i < TYPED_ARRAY_NAMES.len) {
        const tag = TYPED_ARRAY_NAMES[i];
        const v = JsValue.fromTag(tag);
        expect(isTypedArrayTag(tag)).toBe(true);
        expect(isStrictTypedArray(v)).toBe(false);
        expect(strict(v)).toBe(false);
        expect(isLooseTypedArray(v)).toBe(true);
        expect(loose(v)).toBe(true);
        expect(isTypedArray(v)).toBe(true);
        i += 1;
    }
});

test("rejects non-TypedArray values and tags", () => {
    expect(isTypedArray(JsValue.other())).toBe(false);
    expect(strict(JsValue.other())).toBe(false);
    expect(loose(JsValue.other())).toBe(false);
    expect(isTypedArray(JsValue.fromTag("[object Array]"))).toBe(false);
    expect(isTypedArray(JsValue.fromTag("[object ArrayBuffer]"))).toBe(false);
    expect(isTypedArray(JsValue.fromTag("[object DataView]"))).toBe(false);
    expect(isTypedArrayTag("[object String]")).toBe(false);
    expect(isTypedArrayTag("")).toBe(false);
});
