// Type definitions for CP

export class Entry {
    key: &[]u8,
    value: &[]u8,
}

export class CompiledTmpl {
    source: &[]u8,
    fn render(alloc: std.mem.Allocator, data: &[]Entry): ![]u8;
}

export fn compile(str: &[]u8): CompiledTmpl;
export fn tmpl(alloc: std.mem.Allocator, str: &[]u8, data: &[]Entry): ![]u8;
