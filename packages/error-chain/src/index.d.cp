// Type definitions for CP

export class BacktraceFrame {
    ip: usize,
    symbol: []u8,
    file: []u8,
    line: u32,
    column: u32,
    resolved: bool,
    fn unresolved(alloc: std.mem.Allocator, ip: usize): !BacktraceFrame;
    fn fromResolved(alloc: std.mem.Allocator, ip: usize, symbol: &[]u8, file: &[]u8, line: u32, column: u32): !BacktraceFrame;
    fn clone(alloc: std.mem.Allocator): !BacktraceFrame;
    fn resolve(_: auto, alloc: std.mem.Allocator): !void;
    fn formatInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), index: usize): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Backtrace {
    frames: std.ArrayListUnmanaged(BacktraceFrame),
    resolved: bool,
    fn empty(): Backtrace;
    fn newUnresolved(alloc: std.mem.Allocator): !Backtrace;
    fn capture(alloc: std.mem.Allocator): !Backtrace;
    fn pushFrame(_: auto, alloc: std.mem.Allocator, symbol: &[]u8, file: &[]u8, line: u32, column: u32): !void;
    fn pushUnresolved(_: auto, alloc: std.mem.Allocator, ip: usize): !void;
    fn resolve(_: auto, alloc: std.mem.Allocator): !void;
    fn isResolved(): bool;
    fn frameCount(): usize;
    fn clone(alloc: std.mem.Allocator): !Backtrace;
    fn formatInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn setBacktraceEnabledOverride(enabled: bool?);
export fn isBacktraceEnabled(): bool;
export class InternalBacktrace {
    inner: Backtrace?,
    fn none(): InternalBacktrace;
    fn new(alloc: std.mem.Allocator): !InternalBacktrace;
    fn fromBacktrace(bt: Backtrace): InternalBacktrace;
    fn hasBacktrace(): bool;
    fn asBacktrace(_: auto, alloc: std.mem.Allocator): !(&Backtrace)?;
    fn clone(alloc: std.mem.Allocator): !InternalBacktrace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ErrorKindTag {
    Msg,
    Foreign,
    Linked,
    Custom
}

export class ForeignErrorInfo {
    link_name: []u8,
    source_type: []u8,
    message: []u8,
    errno_code: i32?,
    fn init(alloc: std.mem.Allocator, link_name: &[]u8, source_type: &[]u8, message: &[]u8, errno_code: i32?): !ForeignErrorInfo;
    fn clone(alloc: std.mem.Allocator): !ForeignErrorInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CustomErrorVariant {
    variant_name: []u8,
    description_str: []u8,
    display_str: []u8,
    code: u32,
    fn init(alloc: std.mem.Allocator, variant_name: &[]u8, description_str: &[]u8, display_str: &[]u8, code: u32): !CustomErrorVariant;
    fn clone(alloc: std.mem.Allocator): !CustomErrorVariant;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorKind {
    tag: ErrorKindTag,
    msg_text: []u8,
    foreign: ForeignErrorInfo?,
    custom: CustomErrorVariant?,
    link_name: []u8,
    fn msg(alloc: std.mem.Allocator, text: &[]u8): !ErrorKind;
    fn fromForeign(alloc: std.mem.Allocator, link_name: &[]u8, source_type: &[]u8, message: &[]u8, errno_code: i32?): !ErrorKind;
    fn linked(alloc: std.mem.Allocator, link_name: &[]u8, inner_desc: &[]u8): !ErrorKind;
    fn customVariant(alloc: std.mem.Allocator, variant_name: &[]u8, description_str: &[]u8, display_str: &[]u8, code: u32): !ErrorKind;
    fn description(): &[]u8;
    fn displayText(): &[]u8;
    fn variantName(): &[]u8;
    fn isMsg(): bool;
    fn isForeign(): bool;
    fn isLinked(): bool;
    fn isCustom(): bool;
    fn clone(alloc: std.mem.Allocator): !ErrorKind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorNode {
    kind: ErrorKind,
    state: State,
    fn create(alloc: std.mem.Allocator, kind: ErrorKind, state: State): !&mut ErrorNode;
    fn description(): &[]u8;
    fn displayText(): &[]u8;
    fn cause(): (&ErrorNode)?;
    fn destroy(_: auto, alloc: std.mem.Allocator);
}

export class State {
    next_error: (&mut ErrorNode)?,
    internal_backtrace: InternalBacktrace,
    fn defaultState(alloc: std.mem.Allocator): !State;
    fn empty(): State;
    fn withNext(alloc: std.mem.Allocator, next: &mut ErrorNode): !State;
    fn backtrace(_: auto, alloc: std.mem.Allocator): !(&Backtrace)?;
    fn hasBacktrace(): bool;
    fn nextError(): (&ErrorNode)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Iter {
    current: (&ErrorNode)?,
    fn new(start: (&ErrorNode)?): Iter;
    fn next(_: auto): (&ErrorNode)?;
    fn count(_: auto): usize;
    fn last(_: auto): (&ErrorNode)?;
    fn collectMessagesAlloc(_: auto, alloc: std.mem.Allocator): ![]&[]u8;
}

export class ChainError {
    root: &mut ErrorNode,
    fn fromKind(alloc: std.mem.Allocator, k: ErrorKind): !ChainError;
    fn fromMsg(alloc: std.mem.Allocator, msg: &[]u8): !ChainError;
    fn fromForeign(alloc: std.mem.Allocator, link_name: &[]u8, source_type: &[]u8, message: &[]u8, errno_code: i32?): !ChainError;
    fn fromCustom(alloc: std.mem.Allocator, variant_name: &[]u8, description_str: &[]u8, display_str: &[]u8, code: u32): !ChainError;
    fn withChain(alloc: std.mem.Allocator, inner: ChainError, outer_kind: ErrorKind): !ChainError;
    fn withChainMsg(alloc: std.mem.Allocator, inner: ChainError, msg: &[]u8): !ChainError;
    fn chainErr(_: auto, alloc: std.mem.Allocator, outer_kind: ErrorKind): !void;
    fn chainMsg(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn chainLinked(_: auto, alloc: std.mem.Allocator, link_name: &[]u8, desc: &[]u8): !void;
    fn kind(_: auto): &ErrorKind;
    fn description(): &[]u8;
    fn displayText(): &[]u8;
    fn cause(): (&ErrorNode)?;
    fn source(): (&ErrorNode)?;
    fn iter(): Iter;
    fn backtrace(_: auto, alloc: std.mem.Allocator): !(&Backtrace)?;
    fn attachBacktrace(_: auto, alloc: std.mem.Allocator, bt: Backtrace);
    fn chainLen(): usize;
    fn rootCause(): &ErrorNode;
    fn containsMessage(needle: &[]u8): bool;
    fn hasKindTag(tag: ErrorKindTag): bool;
    fn displayChain(_: auto): DisplayChain;
    fn formatChainAlloc(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DisplayChain {
    err_ptr: &mut ChainError,
    fn writeTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn formatCompactAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ChainResult {
    ok_val: T?,
    err_val: ChainError?,
    fn ok(val: T): ChainResult<T>;
    fn err(e: ChainError): ChainResult<T>;
    fn errMsg(alloc: std.mem.Allocator, msg: &[]u8): !ChainResult<T>;
    fn bail(alloc: std.mem.Allocator, msg: &[]u8): !ChainResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): !T;
    fn unwrapOr(default_val: T): T;
    fn chainMsg(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn chainKind(_: auto, alloc: std.mem.Allocator, outer_kind: ErrorKind): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn bailErr(alloc: std.mem.Allocator, msg: &[]u8): !ChainError;
export fn bailKind(alloc: std.mem.Allocator, kind: ErrorKind): !ChainError;
export fn ensure(alloc: std.mem.Allocator, cond: bool, msg: &[]u8): !ChainError?;
export fn ensureKind(alloc: std.mem.Allocator, cond: bool, kind: &ErrorKind): !ChainError?;
export class ForeignLinkSpec {
    variant_name: []u8,
    source_type: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ChainLinkSpec {
    variant_name: []u8,
    target_error_type: []u8,
    target_kind_type: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CustomErrorSpec {
    variant_name: []u8,
    description_template: []u8,
    display_template: []u8,
    code: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorChainDef {
    error_type_name: []u8,
    kind_type_name: []u8,
    result_ext_name: []u8,
    foreign_links: std.ArrayListUnmanaged(ForeignLinkSpec),
    chain_links: std.ArrayListUnmanaged(ChainLinkSpec),
    custom_errors: std.ArrayListUnmanaged(CustomErrorSpec),
    next_code: u32,
    fn init(alloc: std.mem.Allocator): !ErrorChainDef;
    fn withTypes(alloc: std.mem.Allocator, error_type_name: &[]u8, kind_type_name: &[]u8, result_ext_name: &[]u8): !ErrorChainDef;
    fn addForeignLink(_: auto, alloc: std.mem.Allocator, variant_name: &[]u8, source_type: &[]u8): !void;
    fn addChainLink(_: auto, alloc: std.mem.Allocator, variant_name: &[]u8, target_error_type: &[]u8, target_kind_type: &[]u8): !void;
    fn addCustomError(_: auto, alloc: std.mem.Allocator, variant_name: &[]u8, description_template: &[]u8, display_template: &[]u8): !u32;
    fn makeCustom(alloc: std.mem.Allocator, variant_name: &[]u8, arg: (&[]u8)?): !ChainError;
    fn makeForeign(alloc: std.mem.Allocator, variant_name: &[]u8, message: &[]u8, errno_code: i32?): !ChainError;
    fn wrapLinked(alloc: std.mem.Allocator, variant_name: &[]u8, inner: ChainError): !ChainError;
    fn variantCount(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExitCode {
    status: i32,
    fn fromInt(status_code: i32): ExitCode;
    fn ok(): ExitCode;
    fn failure(): ExitCode;
    fn fromBool(success: bool): ExitCode;
    fn code(): i32;
    fn isSuccess(): bool;
}

export class QuickMainOutcome {
    exit_code: i32,
    stderr_output: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn runQuickMainWithBuf(alloc: std.mem.Allocator, res: &mut ChainResult<ExitCode>): !QuickMainOutcome;
export fn runQuickMain(alloc: std.mem.Allocator, res: &mut ChainResult<ExitCode>): i32;
export class CodegenOptions {
    include_backtrace: bool,
    include_result_alias: bool,
    include_deprecated_description: bool,
    doc_comments: bool,
    fn default(): CodegenOptions;
}

export class ErrorChainCodegen {
    opts: CodegenOptions,
    fn init(opts: CodegenOptions): ErrorChainCodegen;
    fn emitModule(alloc: std.mem.Allocator, def: &ErrorChainDef): ![]u8;
    fn emitErrorStruct(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitChainedErrorImpl(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitErrorKindEnum(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitErrorKindImpl(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitFromImpls(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitResultExt(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
    fn emitResultAlias(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), def: &ErrorChainDef): !void;
}

export fn buildInnerExampleDef(alloc: std.mem.Allocator): !ErrorChainDef;
export fn buildOuterExampleDef(alloc: std.mem.Allocator): !ErrorChainDef;
export class MockError {
    fn ioNotFound(alloc: std.mem.Allocator, path: &[]u8): !ChainError;
    fn ioPermissionDenied(alloc: std.mem.Allocator, path: &[]u8): !ChainError;
    fn chainedPipeline(alloc: std.mem.Allocator): !ChainError;
}

