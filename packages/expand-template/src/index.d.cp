// Type definitions for CP

export class ExpandOptions {
    sep: &[]u8,
}

export class TemplateValue {
    key: &[]u8,
    value: &[]u8,
}

export fn isWhitespace(ch: u8): bool;
export fn replacePlaceholder(alloc: std.mem.Allocator, input: &[]u8, left: &[]u8, right: &[]u8, key: &[]u8, value: &[]u8): ![]u8;
export class TemplateExpander {
    sep: &[]u8,
    left: &[]u8,
    right: &[]u8,
    fn init(opts: ExpandOptions?): TemplateExpander;
    fn leftSep(): &[]u8;
    fn rightSep(): &[]u8;
    fn expandOne(alloc: std.mem.Allocator, template: &[]u8, key: &[]u8, value: &[]u8): ![]u8;
    fn expand(alloc: std.mem.Allocator, template: &[]u8, values: &[]TemplateValue): ![]u8;
}

export fn createExpander(opts: ExpandOptions?): TemplateExpander;
export fn expandTemplate(alloc: std.mem.Allocator, template: &[]u8, values: &[]TemplateValue, opts: ExpandOptions?): ![]u8;
