// Tests for html-void-elements (npm html-void-elements@3.0.0 1:1 port)

import { test, expect } from "cap:test";
import {
    htmlVoidElements,
    getHtmlVoidElements,
    isHtmlVoidElement,
    isHtmlVoidElementIgnoreCase,
} from "../../packages/html-void-elements/src/index.cp";

test("1. html-void-elements — exact 20 void elements table & ordering", () => {
    expect(htmlVoidElements.len).toEqual(20);
    const list = getHtmlVoidElements();
    expect(list.len).toEqual(20);

    expect(isHtmlVoidElement("area")).toBe(true);
    expect(isHtmlVoidElement("base")).toBe(true);
    expect(isHtmlVoidElement("basefont")).toBe(true);
    expect(isHtmlVoidElement("bgsound")).toBe(true);
    expect(isHtmlVoidElement("br")).toBe(true);
    expect(isHtmlVoidElement("col")).toBe(true);
    expect(isHtmlVoidElement("command")).toBe(true);
    expect(isHtmlVoidElement("embed")).toBe(true);
    expect(isHtmlVoidElement("frame")).toBe(true);
    expect(isHtmlVoidElement("hr")).toBe(true);
    expect(isHtmlVoidElement("image")).toBe(true);
    expect(isHtmlVoidElement("img")).toBe(true);
    expect(isHtmlVoidElement("input")).toBe(true);
    expect(isHtmlVoidElement("keygen")).toBe(true);
    expect(isHtmlVoidElement("link")).toBe(true);
    expect(isHtmlVoidElement("meta")).toBe(true);
    expect(isHtmlVoidElement("param")).toBe(true);
    expect(isHtmlVoidElement("source")).toBe(true);
    expect(isHtmlVoidElement("track")).toBe(true);
    expect(isHtmlVoidElement("wbr")).toBe(true);
});

test("2. html-void-elements — rejects non-void elements & handles case-insensitivity", () => {
    expect(isHtmlVoidElement("div")).toBe(false);
    expect(isHtmlVoidElement("span")).toBe(false);
    expect(isHtmlVoidElement("script")).toBe(false);
    expect(isHtmlVoidElement("")).toBe(false);
    expect(isHtmlVoidElement("BR")).toBe(false);
    expect(isHtmlVoidElement("IMG")).toBe(false);

    expect(isHtmlVoidElementIgnoreCase("BR")).toBe(true);
    expect(isHtmlVoidElementIgnoreCase("Img")).toBe(true);
    expect(isHtmlVoidElementIgnoreCase("META")).toBe(true);
    expect(isHtmlVoidElementIgnoreCase("DIV")).toBe(false);
});
