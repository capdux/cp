// Tests for html-url-attributes (npm html-url-attributes@3.0.1 1:1 port)

import { test, expect } from "cap:test";
import {
    urlAttributes,
    getUrlAttributes,
    lookupUrlAttribute,
    isUrlAttributeName,
    getUrlAttributeElements,
    isUrlAttributeForElement,
} from "../../packages/html-url-attributes/src/index.cp";

test("1. html-url-attributes — all 11 upstream attributes present with exact element lists", () => {
    expect(urlAttributes.len).toEqual(11);
    expect(getUrlAttributes().len).toEqual(11);

    expect(isUrlAttributeName("action")).toBe(true);
    expect(isUrlAttributeName("cite")).toBe(true);
    expect(isUrlAttributeName("data")).toBe(true);
    expect(isUrlAttributeName("formAction")).toBe(true);
    expect(isUrlAttributeName("href")).toBe(true);
    expect(isUrlAttributeName("icon")).toBe(true);
    expect(isUrlAttributeName("itemId")).toBe(true);
    expect(isUrlAttributeName("manifest")).toBe(true);
    expect(isUrlAttributeName("ping")).toBe(true);
    expect(isUrlAttributeName("poster")).toBe(true);
    expect(isUrlAttributeName("src")).toBe(true);
    expect(isUrlAttributeName("class")).toBe(false);
    expect(isUrlAttributeName("style")).toBe(false);

    if (formAction := getUrlAttributeElements("formAction")) {
        expect(formAction.len).toEqual(2);
    } else {
        expect(false).toBe(true);
    }

    if (src := getUrlAttributeElements("src")) {
        expect(src.len).toEqual(9);
    } else {
        expect(false).toBe(true);
    }
});

test("2. html-url-attributes — itemId applies to all elements (null elements list)", () => {
    if (entry := lookupUrlAttribute("itemId")) {
        expect(entry.elements == null).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    expect(isUrlAttributeForElement("itemId", "div")).toBe(true);
    expect(isUrlAttributeForElement("itemId", "custom-element")).toBe(true);
    expect(isUrlAttributeForElement("itemId", "")).toBe(false);
});

test("3. html-url-attributes — element-specific URL attribute matching", () => {
    expect(isUrlAttributeForElement("href", "a")).toBe(true);
    expect(isUrlAttributeForElement("href", "AREA")).toBe(true);
    expect(isUrlAttributeForElement("href", "base")).toBe(true);
    expect(isUrlAttributeForElement("href", "link")).toBe(true);
    expect(isUrlAttributeForElement("href", "div")).toBe(false);

    expect(isUrlAttributeForElement("src", "img")).toBe(true);
    expect(isUrlAttributeForElement("src", "script")).toBe(true);
    expect(isUrlAttributeForElement("src", "video")).toBe(true);
    expect(isUrlAttributeForElement("src", "a")).toBe(false);

    expect(isUrlAttributeForElement("action", "form")).toBe(true);
    expect(isUrlAttributeForElement("action", "button")).toBe(false);

    expect(isUrlAttributeForElement("cite", "blockquote")).toBe(true);
    expect(isUrlAttributeForElement("cite", "q")).toBe(true);
    expect(isUrlAttributeForElement("poster", "video")).toBe(true);
    expect(isUrlAttributeForElement("poster", "img")).toBe(false);
});
