// Source: npm/web-namespaces@2.0.1 (https://github.com/wooorm/web-namespaces, MIT) | Upstream LOC: 13 -> CP LOC: 76 (584.6%)

const std = @import("std");

/// W3C HTML (XHTML) namespace URI.
pub const HTML_NS: []const u8 = "http://www.w3.org/1999/xhtml";

/// W3C MathML namespace URI.
pub const MATHML_NS: []const u8 = "http://www.w3.org/1998/Math/MathML";

/// W3C SVG namespace URI.
pub const SVG_NS: []const u8 = "http://www.w3.org/2000/svg";

/// W3C XLink namespace URI.
pub const XLINK_NS: []const u8 = "http://www.w3.org/1999/xlink";

/// W3C XML namespace URI.
pub const XML_NS: []const u8 = "http://www.w3.org/XML/1998/namespace";

/// W3C XMLNS namespace URI.
pub const XMLNS_NS: []const u8 = "http://www.w3.org/2000/xmlns/";

/// Map of standard W3C web namespace URIs.
pub struct WebNamespaces {
    /// HTML namespace (`http://www.w3.org/1999/xhtml`).
    pub html: []const u8,
    /// MathML namespace (`http://www.w3.org/1998/Math/MathML`).
    pub mathml: []const u8,
    /// SVG namespace (`http://www.w3.org/2000/svg`).
    pub svg: []const u8,
    /// XLink namespace (`http://www.w3.org/1999/xlink`).
    pub xlink: []const u8,
    /// XML namespace (`http://www.w3.org/XML/1998/namespace`).
    pub xml: []const u8,
    /// XMLNS namespace (`http://www.w3.org/2000/xmlns/`).
    pub xmlns: []const u8,
}

/// Map of web namespaces (1:1 mirror of upstream `export const webNamespaces`).
pub const webNamespaces: WebNamespaces = WebNamespaces {
    html: HTML_NS,
    mathml: MATHML_NS,
    svg: SVG_NS,
    xlink: XLINK_NS,
    xml: XML_NS,
    xmlns: XMLNS_NS,
};

/// Look up a W3C namespace URI by its short name (`"html"`, `"mathml"`, `"svg"`,
/// `"xlink"`, `"xml"`, or `"xmlns"`). Returns `null` if unknown.
pub fn lookup(name: []const u8) -> ([]const u8)? {
    if (std.mem.eql(u8, name, "html")) { return webNamespaces.html; }
    if (std.mem.eql(u8, name, "mathml")) { return webNamespaces.mathml; }
    if (std.mem.eql(u8, name, "svg")) { return webNamespaces.svg; }
    if (std.mem.eql(u8, name, "xlink")) { return webNamespaces.xlink; }
    if (std.mem.eql(u8, name, "xml")) { return webNamespaces.xml; }
    if (std.mem.eql(u8, name, "xmlns")) { return webNamespaces.xmlns; }
    return null;
}

/// Reverse-lookup a short namespace key from a W3C namespace URI.
/// Returns `null` if `uri` is not one of the 6 standard web namespaces.
pub fn prefixForUri(uri: []const u8) -> ([]const u8)? {
    if (std.mem.eql(u8, uri, webNamespaces.html)) { return "html"; }
    if (std.mem.eql(u8, uri, webNamespaces.mathml)) { return "mathml"; }
    if (std.mem.eql(u8, uri, webNamespaces.svg)) { return "svg"; }
    if (std.mem.eql(u8, uri, webNamespaces.xlink)) { return "xlink"; }
    if (std.mem.eql(u8, uri, webNamespaces.xml)) { return "xml"; }
    if (std.mem.eql(u8, uri, webNamespaces.xmlns)) { return "xmlns"; }
    return null;
}

/// Returns `true` if `uri` is one of the 6 standard W3C web namespace URIs.
pub fn isWebNamespace(uri: []const u8) -> bool {
    return prefixForUri(uri) != null;
}
