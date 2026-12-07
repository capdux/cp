// Tests for css-in-js-utils (npm/css-in-js-utils@3.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    StyleEntry,
    hyphenateProperty,
    camelCaseProperty,
    isPrefixedProperty,
    isPrefixedValue,
    unprefixProperty,
    unprefixValue,
    normalizeProperty,
    isUnitlessProperty,
    cssifyDeclaration,
    resolveArrayValue,
    cssifyObject,
    assignStyle,
} from "css-in-js-utils";

test("css-in-js-utils: hyphenateProperty and camelCaseProperty", () => {
    const alloc = std.testing.allocator;
    const h1 = try hyphenateProperty(alloc, "backgroundColor");
    defer alloc.free(h1);
    expect(h1).toBe("background-color");

    const h2 = try hyphenateProperty(alloc, "msFlex");
    defer alloc.free(h2);
    expect(h2).toBe("-ms-flex");

    const c1 = try camelCaseProperty(alloc, "background-color");
    defer alloc.free(c1);
    expect(c1).toBe("backgroundColor");

    const c2 = try camelCaseProperty(alloc, "-webkit-transition");
    defer alloc.free(c2);
    expect(c2).toBe("WebkitTransition");

    const c3 = try camelCaseProperty(alloc, "-ms-flex");
    defer alloc.free(c3);
    expect(c3).toBe("msFlex");
});

test("css-in-js-utils: prefix detection, unprefix, and normalizeProperty", () => {
    const alloc = std.testing.allocator;
    expect(isPrefixedProperty("WebkitTransform")).toBe(true);
    expect(isPrefixedProperty("msFlex")).toBe(true);
    expect(isPrefixedProperty("color")).toBe(false);

    expect(isPrefixedValue("-webkit-flex")).toBe(true);
    expect(isPrefixedValue("flex")).toBe(false);

    const up = try unprefixProperty(alloc, "WebkitTransform");
    defer alloc.free(up);
    expect(up).toBe("transform");

    const uv = try unprefixValue(alloc, "-webkit-linear-gradient(left, -moz-calc(1px))");
    defer alloc.free(uv);
    expect(uv).toBe("linear-gradient(left, calc(1px))");

    const np = try normalizeProperty(alloc, "-webkit-border-radius");
    defer alloc.free(np);
    expect(np).toBe("borderRadius");
});

test("css-in-js-utils: isUnitlessProperty", () => {
    expect(isUnitlessProperty("zIndex")).toBe(true);
    expect(isUnitlessProperty("z-index")).toBe(true);
    expect(isUnitlessProperty("WebkitFlex")).toBe(true);
    expect(isUnitlessProperty("-webkit-flex")).toBe(true);
    expect(isUnitlessProperty("-ms-flex-grow")).toBe(true);
    expect(isUnitlessProperty("width")).toBe(false);
    expect(isUnitlessProperty("WebkitOpacity")).toBe(false);
});

test("css-in-js-utils: cssifyDeclaration, resolveArrayValue, cssifyObject, assignStyle", () => {
    const alloc = std.testing.allocator;
    const decl = try cssifyDeclaration(alloc, "fontSize", "12px");
    defer alloc.free(decl);
    expect(decl).toBe("font-size:12px");

    const vals: [2]string = [ "-webkit-flex", "flex" ];
    const rav = try resolveArrayValue(alloc, "display", &vals);
    defer alloc.free(rav);
    expect(rav).toBe("-webkit-flex;display:flex");

    const base: [2]StyleEntry = [
        StyleEntry{ key: "color", value: "red" },
        StyleEntry{ key: "fontSize", value: "12px" },
    ];
    const css = try cssifyObject(alloc, &base);
    defer alloc.free(css);
    expect(css).toBe("color:red;font-size:12px");

    const over: [2]StyleEntry = [
        StyleEntry{ key: "color", value: "blue" },
        StyleEntry{ key: "zIndex", value: "10" },
    ];
    const merged = try assignStyle(alloc, &base, &over);
    defer alloc.free(merged);
    expect(merged.len).toBe(3);
    expect(merged[0].value).toBe("blue");
    expect(merged[2].key).toBe("zIndex");
});
