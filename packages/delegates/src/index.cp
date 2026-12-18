// Source: npm/delegates@1.0.0 (https://github.com/visionmedia/node-delegates, MIT) | Upstream LOC: 121 -> CP LOC: 120 (99.2%)
const std = @import("std");

pub enum DelegationKind {
    Method,
    Getter,
    Setter,
    Fluent,
}

pub struct DelegationEntry {
    name: []const u8 = "",
    kind: DelegationKind = .Method,
}

pub struct Delegator {
    alloc: std.mem.Allocator,
    proto: []const u8 = "",
    target: []const u8 = "",
    methods: std.ArrayList([]const u8) = .empty,
    getters: std.ArrayList([]const u8) = .empty,
    setters: std.ArrayList([]const u8) = .empty,
    fluents: std.ArrayList([]const u8) = .empty,
    entries: std.ArrayList(DelegationEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator, proto: []const u8, target: []const u8): Delegator {
        return Delegator {
            alloc: alloc,
            proto: proto,
            target: target,
        };
    }

    pub fn deinit(*_) {
        _.methods.deinit(_.alloc);
        _.getters.deinit(_.alloc);
        _.setters.deinit(_.alloc);
        _.fluents.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn method(*_, name: []const u8): !*Delegator {
        try _.methods.append(_.alloc, name);
        try _.entries.append(_.alloc, DelegationEntry { name: name, kind: .Method });
        return _;
    }

    pub fn access(*_, name: []const u8): !*Delegator {
        * = try _.getter(name);
        return try _.setter(name);
    }

    pub fn getter(*_, name: []const u8): !*Delegator {
        try _.getters.append(_.alloc, name);
        try _.entries.append(_.alloc, DelegationEntry { name: name, kind: .Getter });
        return _;
    }

    pub fn setter(*_, name: []const u8): !*Delegator {
        try _.setters.append(_.alloc, name);
        try _.entries.append(_.alloc, DelegationEntry { name: name, kind: .Setter });
        return _;
    }

    pub fn fluent(*_, name: []const u8): !*Delegator {
        try _.fluents.append(_.alloc, name);
        try _.entries.append(_.alloc, DelegationEntry { name: name, kind: .Fluent });
        return _;
    }

    static fn containsName(list: []const []const u8, name: []const u8): bool {
        for (item of list) {
            if (std.mem.eql(u8, item, name)) return true;
        }
        return false;
    }

    pub fn hasMethod(name: []const u8): bool {
        return Delegator.containsName(_.methods.items, name);
    }

    pub fn hasGetter(name: []const u8): bool {
        return Delegator.containsName(_.getters.items, name);
    }

    pub fn hasSetter(name: []const u8): bool {
        return Delegator.containsName(_.setters.items, name);
    }

    pub fn hasFluent(name: []const u8): bool {
        return Delegator.containsName(_.fluents.items, name);
    }

    pub fn hasAccess(name: []const u8): bool {
        return _.hasGetter(name) && _.hasSetter(name);
    }

    pub fn has(name: []const u8): bool {
        return _.hasMethod(name) || _.hasGetter(name) || _.hasSetter(name) || _.hasFluent(name);
    }

    pub fn resolveKind(name: []const u8): DelegationKind? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.name, name)) return entry.kind;
        }
        return null;
    }

    pub fn formatTargetPath(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}.{s}.{s}", .{ _.proto, _.target, name });
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

pub fn delegate(alloc: std.mem.Allocator, proto: []const u8, target: []const u8): Delegator {
    return Delegator.init(alloc, proto, target);
}
