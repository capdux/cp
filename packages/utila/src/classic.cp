// Classic mixin composition helpers ported from utila/lib/classic.js
const std = @import("std");

pub const CtxPtr = (*anyopaque)?;
pub const MixinHook = *const fn (CtxPtr) void;

pub struct MixinMember {
    name: []const u8 = "",
    tag: []const u8 = "",
    hook: MixinHook? = null,
}

pub struct ClassDescriptor {
    alloc: std.mem.Allocator,
    name: []const u8 = "",
    members: std.ArrayList(MixinMember) = .empty,
    initializers: std.ArrayList(MixinHook) = .empty,
    cloners: std.ArrayList(MixinHook) = .empty,
    quitters: std.ArrayList(MixinHook) = .empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): ClassDescriptor {
        return ClassDescriptor { alloc: alloc, name: name };
    }

    pub fn deinit(*_) {
        _.members.deinit(_.alloc);
        _.initializers.deinit(_.alloc);
        _.cloners.deinit(_.alloc);
        _.quitters.deinit(_.alloc);
    }

    pub fn addMember(*_, member: MixinMember): !void {
        try _.members.append(_.alloc, member);
    }

    pub fn hasMember(member_name: []const u8): bool {
        for (m of _.members.items) {
            if (std.mem.eql(u8, m.name, member_name)) return true;
        }
        return false;
    }

    pub fn getMember(member_name: []const u8): MixinMember? {
        for (m of _.members.items) {
            if (std.mem.eql(u8, m.name, member_name)) return m;
        }
        return null;
    }

    pub fn initMixinsFor(instance: CtxPtr) {
        for (hook of _.initializers.items) {
            hook(instance);
        }
    }

    pub fn applyClonersFor(instance: CtxPtr) {
        for (hook of _.cloners.items) {
            hook(instance);
        }
    }

    pub fn applyQuittersFor(instance: CtxPtr) {
        for (hook of _.quitters.items) {
            hook(instance);
        }
    }
}

/// Copies missing prototype members from mixins onto target class descriptor
pub fn implement(target: *ClassDescriptor, mixins: []const *const ClassDescriptor): !*ClassDescriptor {
    for (mixin of mixins) {
        for (m of mixin.members.items) {
            if (!target.hasMember(m.name)) {
                try target.members.append(target.alloc, m);
            }
        }
    }
    return target;
}

/// Mixes mixins into target, separating __initMixin / __clonerFor / __quitterFor lifecycle hooks
pub fn mix(target: *ClassDescriptor, mixins: []const *const ClassDescriptor): !*ClassDescriptor {
    for (mixin of mixins) {
        for (m of mixin.members.items) {
            if (std.mem.startsWith(u8, m.name, "__initMixin")) {
                if (h := m.hook) try target.initializers.append(target.alloc, h);
                continue;
            }
            if (std.mem.startsWith(u8, m.name, "__clonerFor")) {
                if (h := m.hook) try target.cloners.append(target.alloc, h);
                continue;
            }
            if (std.mem.startsWith(u8, m.name, "__quitterFor")) {
                if (h := m.hook) try target.quitters.append(target.alloc, h);
                continue;
            }
            if (!target.hasMember(m.name)) {
                try target.members.append(target.alloc, m);
            }
        }
    }
    return target;
}
