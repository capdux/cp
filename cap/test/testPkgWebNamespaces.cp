// Tests for web-namespaces (npm web-namespaces@2.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    HTML_NS,
    MATHML_NS,
    SVG_NS,
    XLINK_NS,
    XML_NS,
    XMLNS_NS,
    webNamespaces,
    lookup,
    prefixForUri,
    isWebNamespace,
} from "../../packages/web-namespaces/src/index.cp";

test("1. web-namespaces — all 6 W3C namespace URI constants & webNamespaces struct", () => {
    expect(std.mem.eql(u8, webNamespaces.html, "http://www.w3.org/1999/xhtml")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.mathml, "http://www.w3.org/1998/Math/MathML")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.svg, "http://www.w3.org/2000/svg")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xlink, "http://www.w3.org/1999/xlink")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xml, "http://www.w3.org/XML/1998/namespace")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xmlns, "http://www.w3.org/2000/xmlns/")).toBe(true);

    expect(std.mem.eql(u8, HTML_NS, webNamespaces.html)).toBe(true);
    expect(std.mem.eql(u8, MATHML_NS, webNamespaces.mathml)).toBe(true);
    expect(std.mem.eql(u8, SVG_NS, webNamespaces.svg)).toBe(true);
    expect(std.mem.eql(u8, XLINK_NS, webNamespaces.xlink)).toBe(true);
    expect(std.mem.eql(u8, XML_NS, webNamespaces.xml)).toBe(true);
    expect(std.mem.eql(u8, XMLNS_NS, webNamespaces.xmlns)).toBe(true);
});

test("2. web-namespaces — lookup, prefixForUri & isWebNamespace", () => {
    expect(std.mem.eql(u8, lookup("html") ?? "", HTML_NS)).toBe(true);
    expect(std.mem.eql(u8, lookup("svg") ?? "", SVG_NS)).toBe(true);
    expect(std.mem.eql(u8, lookup("mathml") ?? "", MATHML_NS)).toBe(true);
    expect(std.mem.eql(u8, lookup("xlink") ?? "", XLINK_NS)).toBe(true);
    expect(std.mem.eql(u8, lookup("xml") ?? "", XML_NS)).toBe(true);
    expect(std.mem.eql(u8, lookup("xmlns") ?? "", XMLNS_NS)).toBe(true);
    expect(lookup("unknown") == null).toBe(true);

    expect(std.mem.eql(u8, prefixForUri(SVG_NS) ?? "", "svg")).toBe(true);
    expect(std.mem.eql(u8, prefixForUri(XMLNS_NS) ?? "", "xmlns")).toBe(true);
    expect(prefixForUri("https://example.com/ns") == null).toBe(true);

    expect(isWebNamespace(HTML_NS)).toBe(true);
    expect(isWebNamespace(XML_NS)).toBe(true);
    expect(isWebNamespace("http://example.com")).toBe(false);
});
