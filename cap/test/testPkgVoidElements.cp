// Tests for void-elements (npm/void-elements@3.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    VOID_ELEMENTS,
    VoidElements,
    voidElements,
    isVoidElement,
    isVoidElementIgnoreCase,
    allVoidElements,
    lookup,
} from "void-elements";

test("void-elements: contains all 14 HTML void elements", () => {
    expect(VOID_ELEMENTS.len == 14).toBe(true);
    expect(voidElements.count() == 14).toBe(true);
    expect(allVoidElements().len == 14).toBe(true);

    expect(voidElements.area).toBe(true);
    expect(voidElements.base).toBe(true);
    expect(voidElements.br).toBe(true);
    expect(voidElements.col).toBe(true);
    expect(voidElements.embed).toBe(true);
    expect(voidElements.hr).toBe(true);
    expect(voidElements.img).toBe(true);
    expect(voidElements.input).toBe(true);
    expect(voidElements.link).toBe(true);
    expect(voidElements.meta).toBe(true);
    expect(voidElements.param).toBe(true);
    expect(voidElements.source).toBe(true);
    expect(voidElements.track).toBe(true);
    expect(voidElements.wbr).toBe(true);

    for (el of VOID_ELEMENTS) {
        expect(isVoidElement(el)).toBe(true);
        expect(voidElements.has(el)).toBe(true);
        expect(lookup(el) == true).toBe(true);
    }
});

test("void-elements: rejects non-void elements and handles case sensitivity", () => {
    expect(isVoidElement("div")).toBe(false);
    expect(isVoidElement("span")).toBe(false);
    expect(isVoidElement("p")).toBe(false);
    expect(isVoidElement("script")).toBe(false);
    expect(isVoidElement("")).toBe(false);
    expect(isVoidElement("IMG")).toBe(false);
    expect(lookup("div") == null).toBe(true);

    expect(isVoidElementIgnoreCase("IMG")).toBe(true);
    expect(isVoidElementIgnoreCase("Br")).toBe(true);
    expect(isVoidElementIgnoreCase("INPUT")).toBe(true);
    expect(isVoidElementIgnoreCase("DIV")).toBe(false);

    const ve = VoidElements.init();
    expect(ve.has("meta")).toBe(true);
    expect(ve.has("body")).toBe(false);
});
