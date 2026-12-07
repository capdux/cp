// Source: npm/crelt@1.0.7 (https://code.haverbeke.berlin/marijn/crelt, MIT) | Upstream LOC: 28 -> CP LOC: 31 (110.7%)
const std = @import("std");
pub struct Attr { name: string, value: string }
pub struct Element {
    tag: string, text: string, is_text: bool,
    attrs: std.ArrayList(Attr), children: std.ArrayList(*Element),
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.children.items) { c.deinit(alloc); alloc.destroy(c); }
        _.attrs.deinit(alloc); _.children.deinit(alloc);
    }
    pub fn getAttribute(name: string): string? {
        for (a of _.attrs.items) { if (std.mem.eql(u8, a.name, name)) return a.value; }
        return null;
    }
}
pub struct Child { text: string? = null, element: (*Element)? = null, list: ([]const Child)? = null }
pub fn add(alloc: std.mem.Allocator, elt: *Element, child: Child): !void {
    if (t := child.text) {
        let tn = try alloc.create(Element);
        tn.* = Element { tag: "", text: t, is_text: true, attrs: .empty, children: .empty };
        try elt.children.append(alloc, tn);
    } else if (e := child.element) { try elt.children.append(alloc, e); }
    else if (ls := child.list) { for (c of ls) try add(alloc, elt, c); }
}
pub fn crelt(alloc: std.mem.Allocator, tag: string, attrs: []const Attr, children: []const Child): !*Element {
    let elt = try alloc.create(Element);
    elt.* = Element { tag: tag, text: "", is_text: false, attrs: .empty, children: .empty };
    for (a of attrs) try elt.attrs.append(alloc, a);
    for (c of children) try add(alloc, elt, c);
    return elt;
}
