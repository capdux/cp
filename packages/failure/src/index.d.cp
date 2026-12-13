// Type definitions for CP

export fn setBacktraceEnabledOverride(enabled: bool?);
export fn resetBacktraceCache();
export fn isBacktraceEnabledWith(get_var: EnvLookupFn): bool;
export fn isBacktraceEnabled(): bool;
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
    fn formatToBuf(writer: &mut BufWriter, index: usize);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InternalBacktrace {
    active: bool,
    resolved: bool,
    frames: std.ArrayListUnmanaged(BacktraceFrame),
    fn none(): InternalBacktrace;
    fn new(alloc: std.mem.Allocator): !InternalBacktrace;
    fn fromFrames(alloc: std.mem.Allocator, src_frames: &[]BacktraceFrame): !InternalBacktrace;
    fn isNone(): bool;
    fn isResolved(): bool;
    fn len(): usize;
    fn pushFrame(_: auto, alloc: std.mem.Allocator, frame: BacktraceFrame): !void;
    fn resolve(_: auto, alloc: std.mem.Allocator): !void;
    fn clone(alloc: std.mem.Allocator): !InternalBacktrace;
    fn formatInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn formatToBuf(writer: &mut BufWriter);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Backtrace {
    internal: InternalBacktrace,
    fn new(alloc: std.mem.Allocator): !Backtrace;
    fn none(): Backtrace;
    fn disabled(): Backtrace;
    fn fromFrames(alloc: std.mem.Allocator, src_frames: &[]BacktraceFrame): !Backtrace;
    fn isNone(): bool;
    fn isEmpty(): bool;
    fn len(): usize;
    fn frames(): &[]BacktraceFrame;
    fn pushFrame(_: auto, alloc: std.mem.Allocator, frame: BacktraceFrame): !void;
    fn resolve(_: auto, alloc: std.mem.Allocator): !void;
    fn formatInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn formatToBuf(writer: &mut BufWriter);
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !Backtrace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn typeIdOfName(type_name: &[]u8): u64;
export fn typeIdOf(comptime T: type): u64;
export trait Fail {
    fn name(): (&[]u8)?;
    fn display(): &[]u8;
    fn debug(): &[]u8;
    fn cause(): (&FailNode)?;
    fn backtrace(): (&Backtrace)?;
}

export class FailNode {
    type_id: u64,
    type_name: []u8,
    has_name: bool,
    display_msg: []u8,
    debug_msg: []u8,
    cause_node: (&mut FailNode)?,
    bt: Backtrace,
    has_bt: bool,
    payload: []u8,
    fn init(alloc: std.mem.Allocator, type_id: u64, name_opt: (&[]u8)?, display_msg: &[]u8, debug_msg: &[]u8): !&mut FailNode;
    fn initWithCause(alloc: std.mem.Allocator, type_id: u64, name_opt: (&[]u8)?, display_msg: &[]u8, debug_msg: &[]u8, cause_ptr: &mut FailNode): !&mut FailNode;
    fn initTyped(comptime T: type, alloc: std.mem.Allocator, value: T, name_opt: (&[]u8)?, display_msg: &[]u8, debug_msg: &[]u8): !&mut FailNode;
    fn setBacktrace(_: auto, alloc: std.mem.Allocator, bt: Backtrace);
    fn setCause(_: auto, alloc: std.mem.Allocator, cause_ptr: &mut FailNode);
    fn name(): (&[]u8)?;
    fn typeId(): u64;
    fn display(): &[]u8;
    fn debug(): &[]u8;
    fn cause(): (&FailNode)?;
    fn causeMut(_: auto): (&mut FailNode)?;
    fn backtrace(_: auto): (&Backtrace)?;
    fn isType(comptime T: type): bool;
    fn downcastRef(comptime T: type): T?;
    fn updateTyped(_: auto, comptime T: type, value: T): bool;
    fn payloadBytes(): &[]u8;
    fn findRootCause(_: auto): &FailNode;
    fn rootCause(_: auto): &FailNode;
    fn formatDisplayToBuf(writer: &mut BufWriter);
    fn formatDebugToBuf(writer: &mut BufWriter);
    fn clone(alloc: std.mem.Allocator): !&mut FailNode;
    fn destroy(_: auto, alloc: std.mem.Allocator);
}

export class BoxStd {
    description_msg: []u8,
    debug_msg: []u8,
    source_name: []u8,
    fn init(alloc: std.mem.Allocator, description: &[]u8, debug_repr: &[]u8, source_name: &[]u8): !BoxStd;
    fn fromMessage(alloc: std.mem.Allocator, msg: &[]u8): !BoxStd;
    fn display(): &[]u8;
    fn debug(): &[]u8;
    fn name(): &[]u8;
    fn toFailNode(alloc: std.mem.Allocator): !&mut FailNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AsFail {
    node: &FailNode,
    fn fromNode(node: &FailNode): AsFail;
    fn asFail(): &FailNode;
    fn name(): (&[]u8)?;
    fn display(): &[]u8;
    fn findRootCause(): &FailNode;
}

export class Causes {
    current: (&FailNode)?,
    initial: (&FailNode)?,
    fn init(start: (&FailNode)?): Causes;
    fn next(_: auto): (&FailNode)?;
    fn peek(): (&FailNode)?;
    fn isEmpty(): bool;
    fn reset(_: auto);
    fn count(_: auto): usize;
    fn last(_: auto): (&FailNode)?;
    fn collect(_: auto, alloc: std.mem.Allocator): ![]&FailNode;
}

export fn findRootCause(fail: &FailNode): &FailNode;
export fn iterChain(fail: &FailNode): Causes;
export fn iterCauses(fail: &FailNode): Causes;
export fn formatCauseChain(alloc: std.mem.Allocator, fail: &FailNode): ![]u8;
export fn formatCauseChainToBuf(writer: &mut BufWriter, fail: &FailNode);
export fn Compat(comptime E: type): type;
export enum ContextFailureTag {
    ThisBacktrace = 0,
    ThatFailure = 1
}

export class ContextFailure {
    tag: ContextFailureTag,
    bt: Backtrace,
    cause_node: (&mut FailNode)?,
    fn fromBacktrace(bt: Backtrace): ContextFailure;
    fn fromCause(cause_node: &mut FailNode, fallback_bt: Backtrace): ContextFailure;
    fn backtrace(_: auto): &Backtrace;
    fn asCause(): (&FailNode)?;
    fn hasCause(): bool;
    fn clone(alloc: std.mem.Allocator): !ContextFailure;
    fn formatDebugInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn Context(comptime D: type): type;
export class StringContext {
    context_msg: []u8,
    failure: ContextFailure,
    fn new(alloc: std.mem.Allocator, ctx_msg: &[]u8): !StringContext;
    fn withCauseNode(alloc: std.mem.Allocator, ctx_msg: &[]u8, cause_node: &mut FailNode, fallback_bt: Backtrace): !StringContext;
    fn getContext(): &[]u8;
    fn map(_: auto, alloc: std.mem.Allocator, op: (std.mem.Allocator, &[]u8) => []u8 ! AnyErr): !StringContext;
    fn name(): (&[]u8)?;
    fn cause(): (&FailNode)?;
    fn hasCause(): bool;
    fn backtrace(_: auto): &Backtrace;
    fn iterCauses(): Causes;
    fn toFailNode(alloc: std.mem.Allocator): !&mut FailNode;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn formatToBuf(writer: &mut BufWriter);
    fn clone(alloc: std.mem.Allocator): !StringContext;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorImpl {
    failure_node: &mut FailNode,
    bt: Backtrace,
    fn fromFailNode(alloc: std.mem.Allocator, node: &mut FailNode): !ErrorImpl;
    fn failure(): &FailNode;
    fn failureMut(_: auto): &mut FailNode;
    fn backtrace(_: auto): &Backtrace;
    fn clone(alloc: std.mem.Allocator): !ErrorImpl;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Error {
    imp: ErrorImpl,
    fn fromFailNode(alloc: std.mem.Allocator, node: &mut FailNode): !Error;
    fn fromMessage(alloc: std.mem.Allocator, msg: &[]u8, name_opt: (&[]u8)?): !Error;
    fn fromTyped(comptime T: type, alloc: std.mem.Allocator, value: T, name_opt: (&[]u8)?, display_msg: &[]u8, debug_msg: &[]u8): !Error;
    fn fromBoxedCompat(alloc: std.mem.Allocator, boxed: BoxStd): !Error;
    fn fromStd(alloc: std.mem.Allocator, description: &[]u8, source_name: &[]u8): !Error;
    fn fromContext(alloc: std.mem.Allocator, ctx: &StringContext): !Error;
    fn asFail(): &FailNode;
    fn toAsFail(): AsFail;
    fn name(): (&[]u8)?;
    fn cause(): &FailNode;
    fn backtrace(_: auto): &Backtrace;
    fn context(_: auto, alloc: std.mem.Allocator, ctx_msg: &[]u8): !StringContext;
    fn withContext(_: auto, alloc: std.mem.Allocator, ctx_msg: &[]u8): !Error;
    fn compat(): Compat(Error);
    fn findRootCause(): &FailNode;
    fn rootCause(): &FailNode;
    fn iterCauses(): Causes;
    fn iterChain(): Causes;
    fn causes(): Causes;
    fn isType(comptime T: type): bool;
    fn downcastRef(comptime T: type): T?;
    fn downcastUpdate(_: auto, comptime T: type, value: T): bool;
    fn downcast(_: auto, comptime T: type, alloc: std.mem.Allocator): T?;
    fn display(): &[]u8;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn formatDebug(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn formatChain(alloc: std.mem.Allocator): ![]u8;
    fn formatToBuf(writer: &mut BufWriter);
    fn clone(alloc: std.mem.Allocator): !Error;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SmallErrorInner {
    bt: Backtrace,
    type_tag: u64,
    failure_node: &mut FailNode,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SmallError {
    inner: &mut SmallErrorInner,
    fn isOneWord(): bool;
    fn fromFailNode(alloc: std.mem.Allocator, node: &mut FailNode): !SmallError;
    fn fromMessage(alloc: std.mem.Allocator, msg: &[]u8, name_opt: (&[]u8)?): !SmallError;
    fn fromTyped(comptime T: type, alloc: std.mem.Allocator, value: T, name_opt: (&[]u8)?, display_msg: &[]u8, debug_msg: &[]u8): !SmallError;
    fn asFail(): &FailNode;
    fn cause(): &FailNode;
    fn name(): (&[]u8)?;
    fn typeTag(): u64;
    fn backtrace(_: auto): &Backtrace;
    fn context(alloc: std.mem.Allocator, ctx_msg: &[]u8): !StringContext;
    fn compat(): Compat(SmallError);
    fn findRootCause(): &FailNode;
    fn rootCause(): &FailNode;
    fn iterCauses(): Causes;
    fn iterChain(): Causes;
    fn causes(): Causes;
    fn downcastRef(comptime T: type): T?;
    fn downcastUpdate(_: auto, comptime T: type, value: T): bool;
    fn downcast(_: auto, comptime T: type, alloc: std.mem.Allocator): T?;
    fn display(): &[]u8;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn formatToBuf(writer: &mut BufWriter);
    fn clone(alloc: std.mem.Allocator): !SmallError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ErrorMessage {
    msg: []u8,
    fn init(alloc: std.mem.Allocator, text: &[]u8): !ErrorMessage;
    fn name(): &[]u8;
    fn message(): &[]u8;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn formatDebug(alloc: std.mem.Allocator): ![]u8;
    fn formatToBuf(writer: &mut BufWriter);
    fn toFailNode(alloc: std.mem.Allocator): !&mut FailNode;
    fn toError(alloc: std.mem.Allocator): !FailureError;
    fn clone(alloc: std.mem.Allocator): !ErrorMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn errMsg(alloc: std.mem.Allocator, msg: &[]u8): !FailureError;
export fn formatErr(alloc: std.mem.Allocator, comptime fmt: &[]u8, args: auto): !FailureError;
export fn bail(alloc: std.mem.Allocator, msg: &[]u8): !FailureError;
export fn bailFmt(alloc: std.mem.Allocator, comptime fmt: &[]u8, args: auto): !FailureError;
export fn ensure(alloc: std.mem.Allocator, cond: bool, msg: &[]u8): !FailureError?;
export fn ensureFmt(alloc: std.mem.Allocator, cond: bool, comptime fmt: &[]u8, args: auto): !FailureError?;
export error ResultExtError { UnwrapOnErr, UnwrapErrOnOk }

export fn ContextResult(comptime T: type): type;
export fn CompatResult(comptime T: type): type;
export fn Fallible(comptime T: type): type;
export fn ensureFallible(alloc: std.mem.Allocator, cond: bool, msg: &[]u8): !Fallible(void);
export fn SyncFailure(comptime T: type): type;
