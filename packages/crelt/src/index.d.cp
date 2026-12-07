// Type definitions for CP

export class Attr {
    name: string,
    value: string,
}

export class Element {
    tag: string,
    text: string,
    is_text: bool,
    attrs: std.ArrayList(Attr),
    children: std.ArrayList(*Element),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getAttribute(name: string): string?;
}

export class Child {
    text: string?,
    element: (&mut Element)?,
    list: (&[]Child)?,
}

export fn add(alloc: std.mem.Allocator, elt: &mut Element, child: Child): !void;
export fn crelt(alloc: std.mem.Allocator, tag: string, attrs: &[]Attr, children: &[]Child): !&mut Element;
