// Tests for web-namespaces (npm web-namespaces@2.0.1 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import { webNamespaces } from "../../packages/web-namespaces/src/index.cp";

test("1. web-namespaces — all 6 W3C namespace URIs", () => {
    expect(std.mem.eql(u8, webNamespaces.html, "http://www.w3.org/1999/xhtml")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.mathml, "http://www.w3.org/1998/Math/MathML")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.svg, "http://www.w3.org/2000/svg")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xlink, "http://www.w3.org/1999/xlink")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xml, "http://www.w3.org/XML/1998/namespace")).toBe(true);
    expect(std.mem.eql(u8, webNamespaces.xmlns, "http://www.w3.org/2000/xmlns/")).toBe(true);
});
