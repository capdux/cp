// Tests for void-elements (npm/void-elements@3.1.0)
import { test, expect } from "cap:test";
import { VOID_ELEMENTS, isVoidElement, lookup } from "void-elements";

test("void-elements: recognizes all 14 HTML void elements", () => {
    expect(VOID_ELEMENTS.len).toBe(14);
    for (el of VOID_ELEMENTS) {
        expect(isVoidElement(el)).toBe(true);
        expect(lookup(el) orelse false).toBe(true);
    }
    expect(isVoidElement("div")).toBe(false);
    expect(isVoidElement("span")).toBe(false);
    expect(isVoidElement("BR")).toBe(false);
    expect(lookup("p") == null).toBe(true);
});
