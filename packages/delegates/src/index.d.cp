// Type definitions for CP

export enum DelegationKind {
    Method,
    Getter,
    Setter,
    Fluent
}

export class DelegationEntry {
    name: &[]u8,
    kind: DelegationKind,
}

export class Delegator {
    alloc: std.mem.Allocator,
    proto: &[]u8,
    target: &[]u8,
    methods: std.ArrayList([]const u8),
    getters: std.ArrayList([]const u8),
    setters: std.ArrayList([]const u8),
    fluents: std.ArrayList([]const u8),
    entries: std.ArrayList(DelegationEntry),
    fn init(alloc: std.mem.Allocator, proto: &[]u8, target: &[]u8): Delegator;
    fn deinit();
    fn method(name: &[]u8): !&mut Delegator;
    fn access(name: &[]u8): !&mut Delegator;
    fn getter(name: &[]u8): !&mut Delegator;
    fn setter(name: &[]u8): !&mut Delegator;
    fn fluent(name: &[]u8): !&mut Delegator;
    fn containsName(list: &[]&[]u8, name: &[]u8): bool;
    fn hasMethod(name: &[]u8): bool;
    fn hasGetter(name: &[]u8): bool;
    fn hasSetter(name: &[]u8): bool;
    fn hasFluent(name: &[]u8): bool;
    fn hasAccess(name: &[]u8): bool;
    fn has(name: &[]u8): bool;
    fn resolveKind(name: &[]u8): DelegationKind?;
    fn formatTargetPath(alloc: std.mem.Allocator, name: &[]u8): ![]u8;
    fn count(): usize;
}

export fn delegate(alloc: std.mem.Allocator, proto: &[]u8, target: &[]u8): Delegator;
