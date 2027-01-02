// Shared frontend infrastructure: scoped SymbolTable, Typifier wrapper,
// default interpolation rules, atomic upgrade tracker, and special type generators.
// Ported from `naga-31.0.1/src/front/{mod,interpolator,atomic_upgrade,type_gen}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    Binding,
    Interpolation,
    Sampling,
    StructMember,
    ArraySize,
} from "./ir_types.cp";
import { Expression, GlobalVariable } from "./ir_expr.cp";
import { Module, Function } from "./ir_stmt.cp";
import { TypeResolution, ResolveContext, Typifier } from "./proc_typifier.cp";

/// A lexical-scope symbol table supporting nested blocks (`pushScope` / `popScope`)
/// with O(1) rollback and shadowing.
/// Mirrors `naga::front::SymbolTable<K, V>`.
pub fn SymbolTable(comptime V: type): type {
    return struct {
        const Entry = struct {
            name: string,
            value: V,
            scope_depth: usize,
        };

        entries: ManagedVec<Entry> = ManagedVec<Entry>.init(std.heap.page_allocator),
        scope_marks: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

        const Self = @This();

        pub fn init(): Self {
            return Self{
                entries: ManagedVec<Entry>.init(std.heap.page_allocator),
                scope_marks: ManagedVec<usize>.init(std.heap.page_allocator),
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.entries.deinit();
            _.scope_marks.deinit();
        }

        pub fn clear(*_) {
            _.entries.clearRetainingCapacity();
            _.scope_marks.clearRetainingCapacity();
        }

        pub fn depth(): usize {
            return _.scope_marks.items.len;
        }

        /// Enters a new nested lexical scope.
        pub fn pushScope(*_, allocator: std.mem.Allocator): void! {
            if (_.scope_marks.capacity() == 0) {
                _.scope_marks.alloc = allocator;
            }
            try _.scope_marks.push(_.entries.items.len);
        }

        /// Leaves the current lexical scope, discarding all bindings added in it.
        pub fn popScope(*_) {
            if (mark := _.scope_marks.pop()) {
                _.entries.truncate(mark);
            }
        }

        /// Inserts `(name, value)` into the current scope.
        /// Returns the previous value if `name` was already defined in the *same* scope.
        pub fn add(*_, allocator: std.mem.Allocator, name: string, value: V): V?! {
            const current_depth = _.scope_marks.items.len;
            const scope_start: usize = if (current_depth > 0) _.scope_marks.items[current_depth - 1] else 0;
            let i: usize = _.entries.items.len;
            while (i > scope_start) {
                i -= 1;
                if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                    const prev = _.entries.items[i].value;
                    _.entries.items[i].value = value;
                    return prev;
                }
            }
            if (_.entries.capacity() == 0) {
                _.entries.alloc = allocator;
            }
            try _.entries.push(Entry{
                name: name,
                value: value,
                scope_depth: current_depth,
            });
            return null;
        }

        /// Inserts `(name, value)` into the root (outermost) scope.
        pub fn addRoot(*_, allocator: std.mem.Allocator, name: string, value: V): void! {
            if (_.entries.capacity() == 0) {
                _.entries.alloc = allocator;
            }
            try _.entries.insert(0, Entry{
                name: name,
                value: value,
                scope_depth: 0,
            });
            for (*m of _.scope_marks.items) {
                m.* += 1;
            }
        }

        /// Looks up `name` starting from the innermost active scope outward.
        pub fn lookup(name: string): V? {
            let i: usize = _.entries.items.len;
            while (i > 0) {
                i -= 1;
                if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                    return _.entries.items[i].value;
                }
            }
            return null;
        }

        /// Returns true if `name` is defined in the current (innermost) scope.
        pub fn containsInCurrentScope(name: string): bool {
            const current_depth = _.scope_marks.items.len;
            const scope_start: usize = if (current_depth > 0) _.scope_marks.items[current_depth - 1] else 0;
            let i: usize = _.entries.items.len;
            while (i > scope_start) {
                i -= 1;
                if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                    return true;
                }
            }
            return false;
        }
    };
}

/// Applies default WGSL/GLSL interpolation and sampling qualifiers to a `Binding.Location`
/// based on the bound type `ty_inner`.
/// Mirrors `naga::front::interpolator::apply_default_interpolation`.
pub fn applyDefaultInterpolation(binding: *Binding, ty_inner: TypeInner) {
    switch (binding.*) {
        .Location => |*loc| {
            if (loc.interpolation == null) {
                const is_float = switch (ty_inner) {
                    .Scalar(s) => s.kind == .Float,
                    .Vector { scalar: s } => s.kind == .Float,
                    else => false,
                };
                loc.interpolation = if (is_float) .Perspective else .Flat;
            }
            if (loc.sampling == null && loc.interpolation != .Flat) {
                loc.sampling = .Center;
            }
        },
        .BuiltIn => {},
    }
}

/// Generates (or returns cached) the `RayDesc` special struct type in `module`.
/// Mirrors `naga::front::type_gen::generate_ray_desc_type`.
pub fn generateRayDescType(allocator: std.mem.Allocator, module: *Module): Handle(Type)! {
    if (h := module.special_types.ray_desc) {
        return h;
    }
    const u32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.U32)), Span.UNDEFINED);
    const f32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.F32)), Span.UNDEFINED);
    const vec3f_ty = try module.types.insert(
        allocator,
        Type.unnamed(.Vector { size: .Tri, scalar: Scalar.F32 }),
        Span.UNDEFINED,
    );
    let members = try unsafe { allocator.alloc(StructMember, 6) };
    members[0] = StructMember{ name: "flags", ty: u32_ty, binding: null, offset: 0 };
    members[1] = StructMember{ name: "cull_mask", ty: u32_ty, binding: null, offset: 4 };
    members[2] = StructMember{ name: "tmin", ty: f32_ty, binding: null, offset: 8 };
    members[3] = StructMember{ name: "tmax", ty: f32_ty, binding: null, offset: 12 };
    members[4] = StructMember{ name: "origin", ty: vec3f_ty, binding: null, offset: 16 };
    members[5] = StructMember{ name: "dir", ty: vec3f_ty, binding: null, offset: 32 };
    const ray_desc = try module.types.insert(
        allocator,
        Type.named("RayDesc", .Struct { members: members, span: 48 }),
        Span.UNDEFINED,
    );
    module.special_types.ray_desc = ray_desc;
    return ray_desc;
}

/// Generates (or returns cached) the `RayIntersection` special struct type in `module`.
/// Mirrors `naga::front::type_gen::generate_ray_intersection_type`.
pub fn generateRayIntersectionType(allocator: std.mem.Allocator, module: *Module): Handle(Type)! {
    if (h := module.special_types.ray_intersection) {
        return h;
    }
    const u32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.U32)), Span.UNDEFINED);
    const f32_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.F32)), Span.UNDEFINED);
    const bool_ty = try module.types.insert(allocator, Type.unnamed(.Scalar(Scalar.BOOL)), Span.UNDEFINED);
    const vec2f_ty = try module.types.insert(
        allocator,
        Type.unnamed(.Vector { size: .Bi, scalar: Scalar.F32 }),
        Span.UNDEFINED,
    );
    const mat4x3_ty = try module.types.insert(
        allocator,
        Type.unnamed(.Matrix { columns: .Quad, rows: .Tri, scalar: Scalar.F32 }),
        Span.UNDEFINED,
    );
    let members = try unsafe { allocator.alloc(StructMember, 10) };
    members[0] = StructMember{ name: "kind", ty: u32_ty, binding: null, offset: 0 };
    members[1] = StructMember{ name: "t", ty: f32_ty, binding: null, offset: 4 };
    members[2] = StructMember{ name: "instance_custom_data", ty: u32_ty, binding: null, offset: 8 };
    members[3] = StructMember{ name: "instance_index", ty: u32_ty, binding: null, offset: 12 };
    members[4] = StructMember{ name: "sbt_record_offset", ty: u32_ty, binding: null, offset: 16 };
    members[5] = StructMember{ name: "geometry_index", ty: u32_ty, binding: null, offset: 20 };
    members[6] = StructMember{ name: "primitive_index", ty: u32_ty, binding: null, offset: 24 };
    members[7] = StructMember{ name: "barycentrics", ty: vec2f_ty, binding: null, offset: 32 };
    members[8] = StructMember{ name: "front_face", ty: bool_ty, binding: null, offset: 40 };
    members[9] = StructMember{ name: "object_to_world", ty: mat4x3_ty, binding: null, offset: 48 };
    const ray_inter = try module.types.insert(
        allocator,
        Type.named("RayIntersection", .Struct { members: members, span: 112 }),
        Span.UNDEFINED,
    );
    module.special_types.ray_intersection = ray_inter;
    return ray_inter;
}

/// Frontend-convenience wrapper around `Typifier` for resolving expressions during parsing/lowering.
pub struct FrontTypifier {
    inner: Typifier = Typifier.init(),

    static fn init(): FrontTypifier {
        return FrontTypifier{ inner: Typifier.init() };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.inner.deinit(allocator);
    }

    fn clear(*_) {
        _.inner.clear();
    }

    fn grow(
        *_,
        allocator: std.mem.Allocator,
        handle: Handle(Expression),
        expressions: *const Arena(Expression),
        ctx: *const ResolveContext,
    ): void! {
        try _.inner.grow(allocator, handle, expressions, ctx);
    }

    fn get(handle: Handle(Expression)): TypeResolution {
        return _.inner.get(handle);
    }

    fn getInner(handle: Handle(Expression), types: *const UniqueArena(Type)): TypeInner {
        return _.inner.getInner(handle, types);
    }

    /// Registers `TypeResolution` in `module.types` if it is a `Value`, returning a `Handle(Type)`.
    fn registerType(
        *_,
        allocator: std.mem.Allocator,
        handle: Handle(Expression),
        types: *UniqueArena(Type),
    ): Handle(Type)! {
        return switch (_.inner.get(handle)) {
            .Handle(h) => h,
            .Value(inner) => try types.insert(allocator, Type.unnamed(inner), Span.UNDEFINED),
        };
    }
}

/// Tracks global variables whose scalar/array fields must be upgraded to `TypeInner.Atomic`
/// (used by SPIR-V / GLSL frontends where atomics are declared on plain integer storage variables).
/// Mirrors `naga::front::atomic_upgrade::UpgradedGlobals`.
pub struct UpgradedGlobals {
    globals: ManagedVec<Handle(GlobalVariable)> = ManagedVec<Handle(GlobalVariable)>.init(std.heap.page_allocator),

    static fn init(): UpgradedGlobals {
        return UpgradedGlobals{
            globals: ManagedVec<Handle(GlobalVariable)>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.globals.deinit();
    }

    fn insert(*_, allocator: std.mem.Allocator, handle: Handle(GlobalVariable)): void! {
        for (existing of _.globals.items) {
            if (existing.eql(handle)) {
                return;
            }
        }
        if (_.globals.capacity() == 0) {
            _.globals.alloc = allocator;
        }
        try _.globals.push(handle);
    }

    fn contains(handle: Handle(GlobalVariable)): bool {
        for (existing of _.globals.items) {
            if (existing.eql(handle)) {
                return true;
            }
        }
        return false;
    }

    fn isEmpty(): bool {
        return _.globals.items.len == 0;
    }
}
