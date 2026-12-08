// Type definitions for CP

export fn unwrapOr(comptime T: type, opt: T?, fallback: T): T;
export fn unwrapOrElse(comptime T: type, opt: T?, on_none: &() => T): T;
export fn doWhile(comptime Ctx: type, ctx: &mut Ctx, body: &(&mut Ctx) => void, cond: &(&Ctx) => bool): usize;
export fn matchesAny(comptime T: type, value: T, candidates: &[]T): bool;
export fn matchesRange(comptime T: type, value: T, lo: T, hi: T): bool;
export fn matchesSome(comptime T: type, opt: T?, pred: &(T) => bool): bool;
export fn matchesNone(comptime T: type, opt: T?): bool;
export fn matchesBytePrefix(s: &[]u8, prefixes: &[]u8): bool;
export class CowStr {
    bytes: &[]u8,
    owned_buf: ([]u8)?,
    fn borrowed(s: &[]u8): CowStr;
    fn owned(buf: []u8): CowStr;
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn slice(): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatIf(allocator: std.mem.Allocator, enabled: bool, fallback: &[]u8, comptime fmt: &[]u8, args: auto): !CowStr;
export class InspectRecord {
    file: &[]u8,
    line: u32,
    prefix: &[]u8,
    formatted: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn inspectFormat(allocator: std.mem.Allocator, file: &[]u8, line: u32, prefix: &[]u8, value: auto): !InspectRecord;
export fn inspectTap(comptime T: type, allocator: std.mem.Allocator, sink: (&mut std.ArrayListUnmanaged(u8))?, prefix: &[]u8, value: T): !T;
export fn addrOf(ptr_val: auto): usize;
export fn fieldOffset(comptime T: type, comptime field_name: &[]u8): usize;
export fn layoutsMatchField(comptime A: type, comptime B: type, comptime field_a: &[]u8, comptime field_b: &[]u8): bool;
export fn addrsOfPair(ptr_a: auto, ptr_b: auto): [2]usize;
export class TargetCfg {
    os_name: &[]u8,
    arch_name: &[]u8,
    is_unix: bool,
    is_windows: bool,
    is_macos: bool,
    is_linux: bool,
    pointer_width: u16,
    fn host(): TargetCfg;
    fn matchesOs(name: &[]u8): bool;
    fn matchesArch(name: &[]u8): bool;
}

export fn ifCfg(comptime T: type, comptime cond: bool, when_true: T, when_false: T): T;
export fn matchOsCfg(comptime T: type, on_linux: T, on_macos: T, on_windows: T, fallback: T): T;
export class Span {
    start: usize,
    end: usize,
    fn init(start: usize, end: usize): Span;
    fn len(): usize;
}

export class SpanDiagnostic {
    span: Span,
    message: &[]u8,
}

export class ExtCtxt {
    diagnostics: std.ArrayListUnmanaged(SpanDiagnostic),
    fn init(): ExtCtxt;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn spanErr(_: auto, allocator: std.mem.Allocator, sp: Span, msg: &[]u8): !void;
    fn hasErrors(): bool;
    fn errorCount(): usize;
}

export fn extBail(allocator: std.mem.Allocator, cx: &mut ExtCtxt, sp: Span, msg: &[]u8): !void;
export fn extBailIf(allocator: std.mem.Allocator, cond: bool, cx: &mut ExtCtxt, sp: Span, msg: &[]u8): !void;
export fn extExpect(comptime T: type, allocator: std.mem.Allocator, cx: &mut ExtCtxt, sp: Span, opt: T?, msg: &[]u8): !T;
export fn testEq(comptime T: type, left: T, right: T): !void;
export fn testEqSlices(left: &[]u8, right: &[]u8): !void;
export fn testNe(comptime T: type, left: T, right: T): !void;
export fn testTrue(cond: bool): !void;
export fn testFalse(cond: bool): !void;
export fn matchesNoneOf(comptime T: type, value: T, excluded: &[]T): bool;
export fn matchesAll(comptime T: type, items: &[]T, pred: &(T) => bool): bool;
export fn formatIfNonEmpty(allocator: std.mem.Allocator, input: &[]u8, fallback: &[]u8, comptime fmt: &[]u8, args: auto): !CowStr;
