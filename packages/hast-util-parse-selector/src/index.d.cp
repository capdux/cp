// Type definitions for CP

export class HastProperties {
    id: (&[]u8)?,
    class_name: []&[]u8,
    fn hasClass(cls: &[]u8): bool;
    fn classCount(): usize;
}

export class HastElement {
    type_name: &[]u8,
    tag_name: &[]u8,
    properties: HastProperties,
    children: []HastElement,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn findNextDelimiter(value: &[]u8, start: usize): usize?;
export fn parseSelector(alloc: std.mem.Allocator, selector: (&[]u8)?, default_tag_name: (&[]u8)?): !HastElement;
export fn parseSelectorDefault(alloc: std.mem.Allocator, selector: (&[]u8)?): !HastElement;
