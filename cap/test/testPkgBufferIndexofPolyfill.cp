// Tests for buffer-indexof-polyfill (npm/buffer-indexof-polyfill@1.0.2)
import { test, expect } from "cap:test";
import {
    initBuffer,
    initBufferByte,
    indexOf,
    indexOfByte,
    lastIndexOf,
    lastIndexOfByte,
    includes,
} from "buffer-indexof-polyfill";

test("buffer-indexof-polyfill: indexOf subslice and positive/negative offsets", () => {
    const buf = initBuffer("abcdefabcdef");
    expect(indexOf(buf, "abc", 0)).toBe(0);
    expect(indexOf(buf, "abc", 1)).toBe(6);
    expect(indexOf(buf, "def", 0)).toBe(3);
    expect(indexOf(buf, "def", -4)).toBe(9);
    expect(indexOf(buf, "def", -100)).toBe(3);
    expect(indexOf(buf, "xyz", 0)).toBe(-1);
    expect(indexOf(buf, "", 4)).toBe(4);
    expect(indexOf(buf, "", 999)).toBe(12);
    expect(indexOf(buf, "abc", 10)).toBe(-1);
});

test("buffer-indexof-polyfill: indexOfByte and includes", () => {
    const buf = "hello world";
    const b = initBufferByte('o');
    expect(b[0]).toBe('o');
    expect(indexOfByte(buf, 'o', 0)).toBe(4);
    expect(indexOfByte(buf, 'o', 5)).toBe(7);
    expect(indexOfByte(buf, 'o', -5)).toBe(7);
    expect(indexOfByte(buf, 'z', 0)).toBe(-1);
    expect(includes(buf, "world", 0)).toBe(true);
    expect(includes(buf, "world", 7)).toBe(false);
});

test("buffer-indexof-polyfill: lastIndexOf and lastIndexOfByte", () => {
    const buf = "abcdefabcdef";
    expect(lastIndexOf(buf, "abc", null)).toBe(6);
    expect(lastIndexOf(buf, "abc", 5)).toBe(0);
    expect(lastIndexOf(buf, "abc", -7)).toBe(0);
    expect(lastIndexOf(buf, "abc", -100)).toBe(-1);
    expect(lastIndexOf(buf, "xyz", null)).toBe(-1);
    expect(lastIndexOf("ABC", "ABC", null)).toBe(0);
    expect(lastIndexOfByte(buf, 'f', null)).toBe(11);
    expect(lastIndexOfByte(buf, 'f', 10)).toBe(5);
    expect(lastIndexOfByte(buf, 'z', null)).toBe(-1);
});
