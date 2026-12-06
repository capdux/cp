// Type definitions for CP

export class HookCallback {
    func: HookCallbackFn,
    ctx: (&mut anyopaque)?,
    once: bool,
    fn call(args: &[]&[]u8);
    fn eql(other: HookCallback): bool;
}

export class HookSpyEvent {
    name: &[]u8,
    args: &[]&[]u8,
    id: usize,
    context_tag: (&[]u8)?,
}

export class SpyCallback {
    func: SpyCallbackFn,
    ctx: (&mut anyopaque)?,
    fn call(event: &mut HookSpyEvent);
    fn eql(other: SpyCallback): bool;
}

export class HookOptions {
    allowDeprecated: bool,
}

export class DeprecatedHook {
    to: &[]u8,
    message: (&[]u8)?,
}

export class DeprecatedHookEntry {
    name: &[]u8,
    deprecated: DeprecatedHook,
}

export class HookEntry {
    name: &[]u8,
    callback: HookCallback,
}

export union NestedHookNode {
    callback: HookCallback,
    group: &[]NestedHookEntry,
}

export class NestedHookEntry {
    key: &[]u8,
    node: NestedHookNode,
}

export class MergedHookGroup {
    name: &[]u8,
    callbacks: []HookCallback,
}

export class HookUnregister {
    name: &[]u8,
    callback: HookCallback,
}

export class HookTask {
    name: &[]u8,
    fn run(callback: HookCallback, args: &[]&[]u8);
}

export fn createTask(name: &[]u8): HookTask;
export fn flatHooksInto(allocator: std.mem.Allocator, entries: &[]NestedHookEntry, out: &mut std.ArrayListUnmanaged(HookEntry), parent_name: (&[]u8)?): !void;
export fn flatHooks(allocator: std.mem.Allocator, configHooks: &[]NestedHookEntry, parentName: (&[]u8)?): ![]HookEntry;
export fn freeFlatHooks(allocator: std.mem.Allocator, entries: []HookEntry);
export fn mergeHooks(allocator: std.mem.Allocator, hookTrees: &[]&[]NestedHookEntry): ![]MergedHookGroup;
export fn freeMergedHooks(allocator: std.mem.Allocator, groups: []MergedHookGroup);
export fn serial(tasks: &[]&[]u8, ctx: (&mut anyopaque)?, func: &((&mut anyopaque)?, &[]u8) => void);
export fn serialCaller(hooks: &[]HookCallback, args: &[]&[]u8);
export fn parallelCaller(hooks: &[]HookCallback, args: &[]&[]u8);
export fn serialTaskCaller(hooks: &[]HookCallback, args: &[]&[]u8, name: &[]u8);
export fn parallelTaskCaller(hooks: &[]HookCallback, args: &[]&[]u8, name: &[]u8);
export fn callEachWith(callbacks: &[]SpyCallback, event: &mut HookSpyEvent);
export class HookBucket {
    name: []u8,
    callbacks: std.ArrayListUnmanaged(HookCallback),
}

export class DeprecatedRecord {
    name: []u8,
    to: []u8,
    message: ([]u8)?,
}

export class Hookable {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(HookBucket),
    before_spies: std.ArrayListUnmanaged(SpyCallback),
    after_spies: std.ArrayListUnmanaged(SpyCallback),
    deprecated_hooks: std.ArrayListUnmanaged(DeprecatedRecord),
    deprecated_messages: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator): Hookable;
    fn deinit(_: auto);
    fn findBucketIndex(name: &[]u8): usize?;
    fn findDeprecatedIndex(name: &[]u8): usize?;
    fn recordDeprecationMessage(_: auto, msg: &[]u8): !void;
    fn hook(_: auto, name: &[]u8, callback: HookCallback, options: HookOptions): !HookUnregister;
    fn hookOnce(_: auto, name: &[]u8, callback: HookCallback): !HookUnregister;
    fn removeHook(_: auto, name: &[]u8, callback: HookCallback);
    fn unregister(_: auto, handle: HookUnregister);
    fn clearHook(_: auto, name: &[]u8);
    fn deprecateHook(_: auto, name: &[]u8, deprecated: DeprecatedHook): !void;
    fn deprecateHooks(_: auto, entries: &[]DeprecatedHookEntry): !void;
    fn addHooks(_: auto, configHooks: &[]NestedHookEntry): ![]HookUnregister;
    fn removeHooks(_: auto, configHooks: &[]NestedHookEntry): !void;
    fn removeAllHooks(_: auto);
    fn callHook(_: auto, name: &[]u8, args: &[]&[]u8): !void;
    fn callHookParallel(_: auto, name: &[]u8, args: &[]&[]u8): !void;
    fn callHookWith(_: auto, caller: HookCallerFn, name: &[]u8, args: &[]&[]u8): !void;
    fn beforeEach(_: auto, spy: SpyCallback): !void;
    fn removeBeforeEach(_: auto, spy: SpyCallback);
    fn afterEach(_: auto, spy: SpyCallback): !void;
    fn removeAfterEach(_: auto, spy: SpyCallback);
    fn hookCount(name: &[]u8): usize;
    fn deprecationWarningCount(): usize;
}

export fn createHooks(allocator: std.mem.Allocator): Hookable;
export class HookableCore {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(HookBucket),
    fn init(allocator: std.mem.Allocator): HookableCore;
    fn deinit(_: auto);
    fn findBucketIndex(name: &[]u8): usize?;
    fn hook(_: auto, name: &[]u8, callback: HookCallback): !HookUnregister;
    fn removeHook(_: auto, name: &[]u8, callback: HookCallback);
    fn callHook(name: &[]u8, args: &[]&[]u8): !void;
}

export class CreateDebuggerOptions {
    tag: (&[]u8)?,
    inspect: bool,
    group: bool,
    filterPrefix: (&[]u8)?,
    filterFn: DebuggerFilterFn?,
}

export class HookDebugger {
    allocator: std.mem.Allocator,
    hooks: &mut Hookable,
    options: CreateDebuggerOptions,
    before_count: usize,
    after_count: usize,
    closed: bool,
    fn matchesFilter(name: &[]u8): bool;
    fn close(_: auto);
    fn destroy(_: auto);
}

export fn debugBeforeSpy(ctx: (&mut anyopaque)?, event: &mut HookSpyEvent);
export fn debugAfterSpy(ctx: (&mut anyopaque)?, event: &mut HookSpyEvent);
export fn createDebugger(allocator: std.mem.Allocator, hooks: &mut Hookable, options: CreateDebuggerOptions): !&mut HookDebugger;
