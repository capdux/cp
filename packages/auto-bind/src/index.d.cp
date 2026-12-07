// Type definitions for CP

export class Pattern {
    kind: PatternKind,
    value: &[]u8,
    fn exact(v: &[]u8): Pattern;
    fn prefix(v: &[]u8): Pattern;
    fn suffix(v: &[]u8): Pattern;
    fn contains(v: &[]u8): Pattern;
    fn matches(key: &[]u8): bool;
}

export class Options {
    include: (&[]Pattern)?,
    exclude: (&[]Pattern)?,
}

export class PropertyDesc {
    name: &[]u8,
    is_function: bool,
}

export fn matchesAny(patterns: &[]Pattern, key: &[]u8): bool;
export fn shouldBind(key: &[]u8, opts: Options): bool;
export fn autoBind(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;
export fn autoBindReact(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;
