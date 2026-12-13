// Type definitions for CP

export fn repeat(alloc: std.mem.Allocator, ch: &[]u8, count: usize): ![]u8;
export fn pad(alloc: std.mem.Allocator, text: &[]u8, width: usize, pad_str: &[]u8): ![]u8;
export fn padInt(alloc: std.mem.Allocator, n: i64, width: usize, pad_str: &[]u8): ![]u8;
export fn padZero(alloc: std.mem.Allocator, text: &[]u8, width: usize): ![]u8;
export fn clamp(value: f64, min_val: f64, max_val: f64): f64;
export fn clampInt(value: i64, min_val: i64, max_val: i64): i64;
export fn isFractional(n: f64): bool;
export fn numberIsInt(n: f64): bool;
export fn valueIsInt(val: JsonValue): bool;
export enum ValueKind {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
    Element,
    TextNode,
    Whitespace
}

export fn isBareObject(val: JsonValue): bool;
export fn isInstance(val: JsonValue): bool;
export fn typeOfKind(item: JsonValue): ValueKind;
export fn typeOf(item: JsonValue): &[]u8;
export fn clone(alloc: std.mem.Allocator, item: JsonValue): JsonValue ! AnyErr;
export fn cloneArray(alloc: std.mem.Allocator, item: JsonValue): JsonValue ! AnyErr;
export fn cloneObject(alloc: std.mem.Allocator, item: JsonValue): JsonValue ! AnyErr;
export fn valueEquals(a: JsonValue, b: JsonValue): bool;
export fn simpleClone(alloc: std.mem.Allocator, a: &[]JsonValue): !std.ArrayList(JsonValue);
export fn shallowEqual(a1: &[]JsonValue, a2: &[]JsonValue): bool;
export fn arrayEqual(a1: &[]JsonValue, a2: &[]JsonValue): bool;
export fn pluck(list: &mut std.ArrayList(JsonValue), idx: usize);
export fn pluckItem(list: &mut std.ArrayList(JsonValue), item: JsonValue);
export fn pluckOneItem(list: &mut std.ArrayList(JsonValue), item: JsonValue);
export fn pluckByCallback(list: &mut std.ArrayList(JsonValue), cb: &(JsonValue, usize, CtxPtr) => bool, ctx: CtxPtr);
export fn pluckMultiple(alloc: std.mem.Allocator, list: &mut std.ArrayList(JsonValue), indexes: &[]usize): !void;
export fn injectInIndex(alloc: std.mem.Allocator, list: &mut std.ArrayList(JsonValue), idx: usize, to_inject: JsonValue): !void;
export fn injectByCallback(alloc: std.mem.Allocator, list: &mut std.ArrayList(JsonValue), to_inject: JsonValue, should_inject: &(OptValue, JsonValue, JsonValue, CtxPtr) => bool, ctx: CtxPtr): !void;
export enum GroupMatcherKind {
    Exact,
    Prefix,
    Predicate
}

export class GroupMatcher {
    kind: GroupMatcherKind,
    pattern: &[]u8,
    predicate: KeyPredicate?,
    fn matches(key: &[]u8): bool;
}

export class GroupRule {
    name: &[]u8,
    matchers: &[]GroupMatcher,
}

export fn emptyObject(alloc: std.mem.Allocator): !JsonValue;
export fn empty(obj: &mut JsonValue);
export fn fastEmpty(obj: &mut JsonValue);
export fn overrideOnto(alloc: std.mem.Allocator, base: &mut JsonValue, new_values: JsonValue): void ! AnyErr;
export fn override(alloc: std.mem.Allocator, base: JsonValue, new_values: JsonValue): JsonValue ! AnyErr;
export fn appendOnto(alloc: std.mem.Allocator, base: &mut JsonValue, to_append: JsonValue): void ! AnyErr;
export fn append(alloc: std.mem.Allocator, base: JsonValue, to_append: JsonValue): JsonValue ! AnyErr;
export fn groupProps(alloc: std.mem.Allocator, obj: JsonValue, rules: &[]GroupRule): !JsonValue;
export class MixinMember {
    name: &[]u8,
    tag: &[]u8,
    hook: MixinHook?,
}

export class ClassDescriptor {
    alloc: std.mem.Allocator,
    name: &[]u8,
    members: std.ArrayList(MixinMember),
    initializers: std.ArrayList(MixinHook),
    cloners: std.ArrayList(MixinHook),
    quitters: std.ArrayList(MixinHook),
    fn init(alloc: std.mem.Allocator, name: &[]u8): ClassDescriptor;
    fn deinit(_: auto);
    fn addMember(_: auto, member: MixinMember): !void;
    fn hasMember(member_name: &[]u8): bool;
    fn getMember(member_name: &[]u8): MixinMember?;
    fn initMixinsFor(instance: CtxPtr);
    fn applyClonersFor(instance: CtxPtr);
    fn applyQuittersFor(instance: CtxPtr);
}

export fn implement(target: &mut ClassDescriptor, mixins: &[]&ClassDescriptor): !&mut ClassDescriptor;
export fn mix(target: &mut ClassDescriptor, mixins: &[]&ClassDescriptor): !&mut ClassDescriptor;
export class ListenerEntry {
    event_name: &[]u8,
    callback: ListenerFn,
    ctx: CtxPtr,
    once_only: bool,
    fired: bool,
}

export class AnyListenerEntry {
    callback: AnyListenerFn,
    ctx: CtxPtr,
}

export class LiteEmitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry),
    fn init(alloc: std.mem.Allocator): LiteEmitter;
    fn deinit(_: auto);
    fn on(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut LiteEmitter;
    fn once(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut LiteEmitter;
    fn off(_: auto, event_name: &[]u8, cb: ListenerFn): &mut LiteEmitter;
    fn emit(_: auto, event_name: &[]u8, data: JsonValue);
}

export class Emitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry),
    any_listeners: std.ArrayList(AnyListenerEntry),
    disabled_events: std.ArrayList([]const u8),
    fn init(alloc: std.mem.Allocator): Emitter;
    fn deinit(_: auto);
    fn on(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut Emitter;
    fn once(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut Emitter;
    fn onAnyEvent(_: auto, cb: AnyListenerFn, ctx: CtxPtr): !&mut Emitter;
    fn removeEvent(_: auto, event_name: &[]u8, cb: ListenerFn): &mut Emitter;
    fn removeListeners(_: auto, event_name: &[]u8): &mut Emitter;
    fn removeAllListeners(_: auto): &mut Emitter;
    fn disableEmitter(_: auto, event_name: &[]u8): !void;
    fn enableEmitter(_: auto, event_name: &[]u8): !void;
    fn isDisabled(event_name: &[]u8): bool;
    fn emit(_: auto, event_name: &[]u8, data: JsonValue);
}

export class PipingEmitter {
    alloc: std.mem.Allocator,
    base: Emitter,
    pipes: std.ArrayList(*PipingEmitter),
    fn init(alloc: std.mem.Allocator): PipingEmitter;
    fn deinit(_: auto);
    fn on(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut PipingEmitter;
    fn once(_: auto, event_name: &[]u8, cb: ListenerFn, ctx: CtxPtr): !&mut PipingEmitter;
    fn onAnyEvent(_: auto, cb: AnyListenerFn, ctx: CtxPtr): !&mut PipingEmitter;
    fn off(_: auto, event_name: &[]u8, cb: ListenerFn): &mut PipingEmitter;
    fn pipe(_: auto, target: &mut PipingEmitter): !&mut PipingEmitter;
    fn unpipe(_: auto, target: &mut PipingEmitter): &mut PipingEmitter;
    fn emit(_: auto, event_name: &[]u8, data: JsonValue);
}

