// Type definitions for CP

export fn isReserved(name: string): bool;
export fn isProperty(name: string): bool;
export fn isVariable(name: string): bool;
export fn isIdentStart(c: u8): bool;
export fn isIdentPart(c: u8): bool;
export fn isIndentStart(c: u8): bool;
export fn isIndentEnd(c: u8): bool;
export union FormatArg {
    Str: string,
    Int: i64,
    Float: f64,
    Bool: bool,
    Json: string,
}

export fn formatS(alloc: std.mem.Allocator, s: string): ![]u8;
export fn formatD(alloc: std.mem.Allocator, d: i64): ![]u8;
export fn formatJsonString(alloc: std.mem.Allocator, s: string): ![]u8;
export fn utilFormat(alloc: std.mem.Allocator, fmt: string, args: &[]FormatArg): ![]u8;
export fn appendFormatArg(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), arg: FormatArg, spec: u8): !void;
export class VarCounter {
    name: []u8,
    count: usize,
}

export class ScopeEntry {
    key: []u8,
    value: []u8,
}

export class GenFun {
    alloc: std.mem.Allocator,
    lines: std.ArrayListUnmanaged([]u8),
    indent: i32,
    vars: std.ArrayListUnmanaged(VarCounter),
    scope: std.ArrayListUnmanaged(ScopeEntry),
    fn init(alloc: std.mem.Allocator): GenFun;
    fn initWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun;
    fn deinit(_: auto);
    fn pushRaw(_: auto, str: string): !void;
    fn pushLine(_: auto, ln: string): !void;
    fn line(_: auto, src: string): !void;
    fn lineFmt(_: auto, fmt: string, args: &[]FormatArg): !void;
    fn sym(_: auto, name: string?): ![]u8;
    fn property(_: auto, obj: string, name: string): ![]u8;
    fn propertyOnly(_: auto, name: string): ![]u8;
    fn setScope(_: auto, key: string, value: string): !void;
    fn toString(_: auto): ![]u8;
    fn toFunctionSource(_: auto, extra_keys: &[]string): ![]u8;
}

export fn genfun(alloc: std.mem.Allocator): GenFun;
export fn genfunWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun;
