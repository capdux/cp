// Source: npm/web-namespaces@2.0.1 (https://github.com/wooorm/web-namespaces, MIT) | Upstream LOC: 13 -> CP LOC: 14 (107.7%)
pub struct WebNamespaces {
    pub html: []const u8,
    pub mathml: []const u8,
    pub svg: []const u8,
    pub xlink: []const u8,
    pub xml: []const u8,
    pub xmlns: []const u8,
}
pub const webNamespaces: WebNamespaces = WebNamespaces {
    html: "http://www.w3.org/1999/xhtml", mathml: "http://www.w3.org/1998/Math/MathML",
    svg: "http://www.w3.org/2000/svg", xlink: "http://www.w3.org/1999/xlink",
    xml: "http://www.w3.org/XML/1998/namespace", xmlns: "http://www.w3.org/2000/xmlns/",
};
