// Type definitions for CP

export union SprintfArg {
    str: &[]u8,
    int: i64,
    uint: u64,
    float: f64,
    boolean: bool,
    nil: void,
    undef: void,
    fn s(val: &[]u8): SprintfArg;
    fn d(val: i64): SprintfArg;
    fn u(val: u64): SprintfArg;
    fn f(val: f64): SprintfArg;
    fn b(val: bool): SprintfArg;
    fn nullArg(): SprintfArg;
    fn undefArg(): SprintfArg;
}

export class InfoEntry {
    key: &[]u8,
    value: &[]u8,
    fn new(key: &[]u8, value: &[]u8): InfoEntry;
}

export enum VErrorKind {
    VError,
    SError,
    WError,
    MultiError
}

export class VErrorOptions {
    name: (&[]u8)?,
    cause: (&VError)?,
    strict: bool,
    skipCauseMessage: bool,
    info: &[]InfoEntry,
    stack: (&[]u8)?,
}

export fn appendEscapedJsonString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn formatArgString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, strict: bool): !void;
export fn formatArgInt(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, hex: bool, upper: bool): !void;
export fn formatArgJson(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg): !void;
export fn sprintf(allocator: std.mem.Allocator, fmt: &[]u8, args: &[]SprintfArg, strict: bool): ![]u8;
export fn defaultNameForKind(kind: VErrorKind): &[]u8;
export class VError {
    kind: VErrorKind,
    name: []u8,
    shortMessage: []u8,
    message: []u8,
    stack: []u8,
    causePtr: (&VError)?,
    infoEntries: []InfoEntry,
    multiErrors: []&VError,
    fn initWithKind(allocator: std.mem.Allocator, kind: VErrorKind, options: VErrorOptions, fmt: &[]u8, args: &[]SprintfArg): !VError;
    fn init(allocator: std.mem.Allocator, options: VErrorOptions, fmt: &[]u8, args: &[]SprintfArg): !VError;
    fn fromMessage(allocator: std.mem.Allocator, msg: &[]u8): !VError;
    fn withCause(allocator: std.mem.Allocator, causeErr: &VError, fmt: &[]u8, args: &[]SprintfArg): !VError;
    fn newSError(allocator: std.mem.Allocator, options: VErrorOptions, fmt: &[]u8, args: &[]SprintfArg): !VError;
    fn newWError(allocator: std.mem.Allocator, options: VErrorOptions, fmt: &[]u8, args: &[]SprintfArg): !VError;
    fn newMultiError(allocator: std.mem.Allocator, errs: &[]&VError): !VError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn cause(): (&VError)?;
    fn setCause(_: auto, c: &VError);
    fn errors(): &[]&VError;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn cause(err: &VError): (&VError)?;
export fn info(allocator: std.mem.Allocator, err: &VError): ![]InfoEntry;
export fn collectInfoRecursive(allocator: std.mem.Allocator, entries: &mut std.ArrayList(InfoEntry), err: &VError): !void;
export fn infoGet(entries: &[]InfoEntry, key: &[]u8): (&[]u8)?;
export fn findCauseByName(err: &VError, targetName: &[]u8): (&VError)?;
export fn hasCauseWithName(err: &VError, targetName: &[]u8): bool;
export fn fullStack(allocator: std.mem.Allocator, err: &VError): ![]u8;
export union ErrorListResult {
    none: void,
    single: &VError,
    multi: VError,
}

export fn errorFromList(allocator: std.mem.Allocator, errs: &[]&VError): !ErrorListResult;
export fn errorForEach(comptime Ctx: type, err: &VError, ctx: &mut Ctx, visitor: &(&mut Ctx, &VError) => void);
