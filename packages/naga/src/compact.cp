// Dead-code elimination and handle compaction for Naga `Module`s.
// Ported from `naga-31.0.1/src/compact/{mod,handle_set_map,expressions,statements,functions,types}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena, HandleSet } from "./arena.cp";
import {
    Type,
    TypeInner,
    ArraySize,
    OverrideRef,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    AtomicFunction,
    SampleLevel,
    ImageQuery,
    GatherMode,
    FunctionRef,
} from "./ir_expr.cp";
import {
    Statement,
    Block,
    SwitchCase,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
    Function,
    EntryPoint,
    Module,
} from "./ir_stmt.cp";

/// Controls whether `compact` keeps or removes unused module-level declarations.
/// Mirrors `naga::compact::KeepUnused`.
pub enum KeepUnused: u8 {
    No = 0,
    Yes = 1,
}

/// Maps old `Handle(T)` indices to compacted `Handle(T)` indices after dead-item removal.
/// Mirrors `naga::compact::HandleMap<T>`.
pub fn HandleMap(comptime T: type): type {
    return struct {
        new_index: ManagedVec<u32?> = ManagedVec<u32?>.init(std.heap.page_allocator),

        const Self = @This();
        const HandleT = Handle(T);
        const OptHandleT = HandleT?;
        const RangeT = Range(T);

        pub fn init(): Self {
            return Self{
                new_index: ManagedVec<u32?>.init(std.heap.page_allocator),
            };
        }

        pub fn deinit(*_, allocator: std.mem.Allocator) {
            * = allocator;
            _.new_index.deinit();
        }

        /// Builds a `HandleMap(T)` from a `HandleSet(T)` of live handles.
        pub fn fromSet(allocator: std.mem.Allocator, set: *const HandleSet(T), total_len: usize): Self! {
            let map = Self{
                new_index: ManagedVec<u32?>.init(allocator),
            };
            errdefer map.deinit(allocator);
            try map.new_index.reserve(total_len);
            let next_id: u32 = 0;
            let i: usize = 0;
            while (i < total_len) {
                if (set.contains(Handle(T).fromUsize(i))) {
                    try map.new_index.push(next_id);
                    next_id += 1;
                } else {
                    try map.new_index.push(null);
                }
                i += 1;
            }
            return map;
        }

        pub fn used(old: Handle(T)): bool {
            const idx = old.index();
            if (idx >= _.new_index.items.len) {
                return false;
            }
            return _.new_index.items[idx] != null;
        }

        pub fn tryAdjust(old: Handle(T)): Handle(T)? {
            const idx = old.index();
            if (idx >= _.new_index.items.len) {
                return null;
            }
            if (mapped := _.new_index.items[idx]) {
                return Handle(T).fromU32(mapped);
            }
            return null;
        }

        pub fn adjust(old: *HandleT) {
            if (mapped := _.tryAdjust(old.*)) {
                old.* = mapped;
            }
        }

        pub fn adjustOpt(old: *OptHandleT) {
            if (h := old.*) {
                if (mapped := _.tryAdjust(h)) {
                    old.* = mapped;
                }
            }
        }

        /// Adjusts a `Range(T)` to cover all live handles within the original range.
        pub fn adjustRange(range: *RangeT) {
            let new_start: u32? = null;
            let new_end: u32 = 0;
            let cur = range.start;
            while (cur < range.end) {
                if (mapped := _.tryAdjust(Handle(T).fromU32(cur))) {
                    if (new_start == null) {
                        new_start = mapped.raw();
                    }
                    new_end = mapped.raw() + 1;
                }
                cur += 1;
            }
            if (s := new_start) {
                range.start = s;
                range.end = new_end;
            } else {
                range.start = 0;
                range.end = 0;
            }
        }
    };
}

/// Collection of `HandleMap`s for all arenas in a `Module`.
/// Mirrors `naga::compact::ModuleMap`.
pub struct ModuleMap {
    types: HandleMap(Type) = HandleMap(Type).init(),
    constants: HandleMap(Constant) = HandleMap(Constant).init(),
    overrides: HandleMap(Override) = HandleMap(Override).init(),
    globals: HandleMap(GlobalVariable) = HandleMap(GlobalVariable).init(),
    global_expressions: HandleMap(Expression) = HandleMap(Expression).init(),
    functions: HandleMap(Function) = HandleMap(Function).init(),

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.types.deinit(allocator);
        _.constants.deinit(allocator);
        _.overrides.deinit(allocator);
        _.globals.deinit(allocator);
        _.global_expressions.deinit(allocator);
        _.functions.deinit(allocator);
    }

    fn adjustType(ty: *Handle(Type)) {
        _.types.adjust(ty);
    }

    fn adjustGlobal(g: *Handle(GlobalVariable)) {
        _.globals.adjust(g);
    }

    fn adjustGlobalExpr(e: *Handle(Expression)) {
        _.global_expressions.adjust(e);
    }

    fn adjustFunction(f: *Handle(Function)) {
        _.functions.adjust(f);
    }
}

/// Reachability tracer for module compaction.
struct ModuleTracer {
    types_used: HandleSet(Type),
    constants_used: HandleSet(Constant),
    overrides_used: HandleSet(Override),
    globals_used: HandleSet(GlobalVariable),
    global_exprs_used: HandleSet(Expression),
    functions_used: HandleSet(Function),

    static fn init(allocator: std.mem.Allocator, module: *const Module): ModuleTracer! {
        return ModuleTracer{
            types_used: try HandleSet(Type).forSize(allocator, module.types.len()),
            constants_used: try HandleSet(Constant).forSize(allocator, module.constants.len()),
            overrides_used: try HandleSet(Override).forSize(allocator, module.overrides.len()),
            globals_used: try HandleSet(GlobalVariable).forSize(allocator, module.global_variables.len()),
            global_exprs_used: try HandleSet(Expression).forSize(allocator, module.global_expressions.len()),
            functions_used: try HandleSet(Function).forSize(allocator, module.functions.len()),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.types_used.deinit(allocator);
        _.constants_used.deinit(allocator);
        _.overrides_used.deinit(allocator);
        _.globals_used.deinit(allocator);
        _.global_exprs_used.deinit(allocator);
        _.functions_used.deinit(allocator);
    }

    fn traceType(*_, module: *const Module, handle: Handle(Type)) {
        if (!_.types_used.insert(handle)) {
            return;
        }
        switch (module.types.get(handle).inner) {
            .Pointer { base } => _.traceType(module, base),
            .Array { base, size } => {
                _.traceType(module, base);
                switch (size) {
                    .Pending(ov_ref) => _.traceOverride(module, Override.fromRef(ov_ref)),
                    else => {},
                }
            },
            .BindingArray { base, size } => {
                _.traceType(module, base);
                switch (size) {
                    .Pending(ov_ref) => _.traceOverride(module, Override.fromRef(ov_ref)),
                    else => {},
                }
            },
            .Struct { members } => {
                for (m of members) {
                    _.traceType(module, m.ty);
                }
            },
            else => {},
        }
    }

    fn traceConstant(*_, module: *const Module, handle: Handle(Constant)) {
        if (!_.constants_used.insert(handle)) {
            return;
        }
        const c = module.constants.get(handle);
        _.traceType(module, c.ty);
        _.traceGlobalExpr(module, c.init);
    }

    fn traceOverride(*_, module: *const Module, handle: Handle(Override)) {
        if (!_.overrides_used.insert(handle)) {
            return;
        }
        const ov = module.overrides.get(handle);
        _.traceType(module, ov.ty);
        if (init_h := ov.init) {
            _.traceGlobalExpr(module, init_h);
        }
    }

    fn traceGlobal(*_, module: *const Module, handle: Handle(GlobalVariable)) {
        if (!_.globals_used.insert(handle)) {
            return;
        }
        const gv = module.global_variables.get(handle);
        _.traceType(module, gv.ty);
        if (init_h := gv.init) {
            _.traceGlobalExpr(module, init_h);
        }
    }

    fn traceGlobalExpr(*_, module: *const Module, handle: Handle(Expression)) {
        if (!_.global_exprs_used.insert(handle)) {
            return;
        }
        _.traceExprRefs(module, &module.global_expressions, handle, true);
    }

    fn traceFunction(*_, module: *const Module, handle: Handle(Function)) {
        if (!_.functions_used.insert(handle)) {
            return;
        }
        const f = module.functions.getConstPtr(handle);
        _.traceFunctionBody(module, f);
    }

    fn traceFunctionBody(*_, module: *const Module, f: *const Function) {
        for (arg of f.arguments.items) {
            _.traceType(module, arg.ty);
        }
        if (res := f.result) {
            _.traceType(module, res.ty);
        }
        let lv_idx: usize = 0;
        while (lv_idx < f.local_variables.len()) {
            const lv = f.local_variables.get(Handle(LocalVariable).fromUsize(lv_idx));
            _.traceType(module, lv.ty);
            lv_idx += 1;
        }
        let e_idx: usize = 0;
        while (e_idx < f.expressions.len()) {
            _.traceExprRefs(module, &f.expressions, Handle(Expression).fromUsize(e_idx), false);
            e_idx += 1;
        }
        _.traceBlock(module, &f.body);
    }

    fn traceBlock(*_, module: *const Module, block: *const Block) {
        for (stmt of block.slice()) {
            switch (stmt) {
                .Block(sub) => _.traceBlock(module, &sub),
                .If { accept, reject } => {
                    _.traceBlock(module, &accept);
                    _.traceBlock(module, &reject);
                },
                .Switch { cases } => {
                    for (c of cases.items) {
                        _.traceBlock(module, &c.body);
                    }
                },
                .Loop { body, continuing } => {
                    _.traceBlock(module, &body);
                    _.traceBlock(module, &continuing);
                },
                .Call { function: fh } => _.traceFunction(module, fh),
                else => {},
            }
        }
    }

    fn traceExprRefs(
        *_,
        module: *const Module,
        arena: *const Arena(Expression),
        handle: Handle(Expression),
        is_global: bool,
    ) {
        switch (arena.get(handle)) {
            .Constant(ch) => _.traceConstant(module, ch),
            .Override(oh) => _.traceOverride(module, oh),
            .ZeroValue(ty) => _.traceType(module, ty),
            .Compose { ty, components } => {
                _.traceType(module, ty);
                if (is_global) {
                    for (c of components) _.traceGlobalExpr(module, c);
                }
            },
            .GlobalVariable(gh) => _.traceGlobal(module, gh),
            .Bitcast { expr: sub, ty } => {
                _.traceType(module, ty);
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .CallResult(fref) => _.traceFunction(module, Function.fromRef(fref)),
            .AtomicResult { ty } => _.traceType(module, ty),
            .WorkGroupUniformLoadResult { ty } => _.traceType(module, ty),
            .SubgroupOperationResult { ty } => _.traceType(module, ty),
            .Unary { expr: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .As { expr: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .Splat { value: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .Swizzle { vector: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .AccessIndex { base: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .Relational { argument: sub } => {
                if (is_global) _.traceGlobalExpr(module, sub);
            },
            .Binary { left, right } => {
                if (is_global) {
                    _.traceGlobalExpr(module, left);
                    _.traceGlobalExpr(module, right);
                }
            },
            .Access { base, index } => {
                if (is_global) {
                    _.traceGlobalExpr(module, base);
                    _.traceGlobalExpr(module, index);
                }
            },
            .Select { condition, accept, reject } => {
                if (is_global) {
                    _.traceGlobalExpr(module, condition);
                    _.traceGlobalExpr(module, accept);
                    _.traceGlobalExpr(module, reject);
                }
            },
            .Math { arg, arg1, arg2, arg3 } => {
                if (is_global) {
                    _.traceGlobalExpr(module, arg);
                    if (a1 := arg1) _.traceGlobalExpr(module, a1);
                    if (a2 := arg2) _.traceGlobalExpr(module, a2);
                    if (a3 := arg3) _.traceGlobalExpr(module, a3);
                }
            },
            else => {},
        }
    }
}

/// Removes unused types, constants, overrides, global variables, global expressions, and functions
/// from `module` and remaps all remaining handles cleanly.
/// Mirrors `naga::compact::compact`.
pub fn compact(
    allocator: std.mem.Allocator,
    module: *Module,
    keep_unused: KeepUnused,
): void! {
    let tracer = try ModuleTracer.init(allocator, module);
    defer tracer.deinit(allocator);

    if (keep_unused == .Yes) {
        tracer.types_used.addAll();
        tracer.constants_used.addAll();
        tracer.overrides_used.addAll();
        tracer.globals_used.addAll();
        tracer.global_exprs_used.addAll();
        tracer.functions_used.addAll();
    } else {
        // Trace from all entry points
        for (ep of module.entry_points.items) {
            tracer.traceFunctionBody(module, &ep.function);
            if (tp := ep.task_payload) tracer.traceGlobal(module, tp);
            if (rp := ep.incoming_ray_payload) tracer.traceGlobal(module, rp);
            if (mi := ep.mesh_info) {
                tracer.traceType(module, mi.vertex_output_type);
                tracer.traceType(module, mi.primitive_output_type);
                tracer.traceGlobal(module, mi.output_variable);
                if (mv := mi.max_vertices_override) tracer.traceGlobalExpr(module, mv);
                if (mp := mi.max_primitives_override) tracer.traceGlobalExpr(module, mp);
            }
            if (wg_ov := ep.workgroup_size_overrides) {
                for (opt_h of wg_ov) {
                    if (h := opt_h) tracer.traceGlobalExpr(module, h);
                }
            }
        }
        // Keep special types referenced by module
        if (h := module.special_types.ray_desc) tracer.traceType(module, h);
        if (h := module.special_types.ray_intersection) tracer.traceType(module, h);
        if (h := module.special_types.ray_vertex_return) tracer.traceType(module, h);
        if (h := module.special_types.external_texture_params) tracer.traceType(module, h);
        if (h := module.special_types.external_texture_transfer_function) tracer.traceType(module, h);
        for (pe of module.special_types.predeclared_types.items) {
            tracer.traceType(module, pe.handle);
        }
    }

    let map = ModuleMap{
        types: try HandleMap(Type).fromSet(allocator, &tracer.types_used, module.types.len()),
        constants: try HandleMap(Constant).fromSet(allocator, &tracer.constants_used, module.constants.len()),
        overrides: try HandleMap(Override).fromSet(allocator, &tracer.overrides_used, module.overrides.len()),
        globals: try HandleMap(GlobalVariable).fromSet(allocator, &tracer.globals_used, module.global_variables.len()),
        global_expressions: try HandleMap(Expression).fromSet(allocator, &tracer.global_exprs_used, module.global_expressions.len()),
        functions: try HandleMap(Function).fromSet(allocator, &tracer.functions_used, module.functions.len()),
    };
    defer map.deinit(allocator);

    // Compact arenas
    try compactUniqueArena(Type, allocator, &module.types, &map.types);
    try compactArena(Constant, allocator, &module.constants, &map.constants);
    try compactArena(Override, allocator, &module.overrides, &map.overrides);
    try compactArena(GlobalVariable, allocator, &module.global_variables, &map.globals);
    try compactArena(Expression, allocator, &module.global_expressions, &map.global_expressions);
    try compactArena(Function, allocator, &module.functions, &map.functions);

    // Adjust handles in types
    for (*ty of module.types.sliceMut()) {
        adjustTypeInner(&ty.inner, &map);
    }

    // Adjust special types
    map.types.adjustOpt(&module.special_types.ray_desc);
    map.types.adjustOpt(&module.special_types.ray_intersection);
    map.types.adjustOpt(&module.special_types.ray_vertex_return);
    map.types.adjustOpt(&module.special_types.external_texture_params);
    map.types.adjustOpt(&module.special_types.external_texture_transfer_function);
    for (*pe of module.special_types.predeclared_types.items) {
        map.types.adjust(&pe.handle);
    }

    // Adjust constants, overrides, globals, global_expressions
    for (*c of module.constants.sliceMut()) {
        map.types.adjust(&c.ty);
        map.global_expressions.adjust(&c.init);
    }
    for (*ov of module.overrides.sliceMut()) {
        map.types.adjust(&ov.ty);
        map.global_expressions.adjustOpt(&ov.init);
    }
    for (*gv of module.global_variables.sliceMut()) {
        map.types.adjust(&gv.ty);
        map.global_expressions.adjustOpt(&gv.init);
    }
    for (*ge of module.global_expressions.sliceMut()) {
        adjustExpression(ge, &map, &map.global_expressions);
    }

    // Adjust functions and entry points
    for (*f of module.functions.sliceMut()) {
        adjustFunction(f, &map);
    }
    for (*ep of module.entry_points.items) {
        adjustFunction(&ep.function, &map);
        map.globals.adjustOpt(&ep.task_payload);
        map.globals.adjustOpt(&ep.incoming_ray_payload);
    }
}

fn compactArena(
    comptime T: type,
    allocator: std.mem.Allocator,
    arena: *Arena(T),
    map: *const HandleMap(T),
): void! {
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < arena.data.items.len) {
        if (map.used(Handle(T).fromUsize(read_idx))) {
            if (write_idx != read_idx) {
                arena.data.items[write_idx] = arena.data.items[read_idx];
                arena.span_info.items[write_idx] = arena.span_info.items[read_idx];
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    arena.data.items.len = write_idx;
    arena.span_info.items.len = write_idx;
    * = allocator;
}

fn compactUniqueArena(
    comptime T: type,
    allocator: std.mem.Allocator,
    arena: *UniqueArena(T),
    map: *const HandleMap(T),
): void! {
    let write_idx: usize = 0;
    let read_idx: usize = 0;
    while (read_idx < arena.data.items.len) {
        if (map.used(Handle(T).fromUsize(read_idx))) {
            if (write_idx != read_idx) {
                arena.data.items[write_idx] = arena.data.items[read_idx];
                arena.span_info.items[write_idx] = arena.span_info.items[read_idx];
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    arena.data.items.len = write_idx;
    arena.span_info.items.len = write_idx;
    * = allocator;
}

fn adjustTypeInner(inner: *TypeInner, map: *const ModuleMap) {
    switch (inner.*) {
        .Pointer => |*p| map.types.adjust(&p.base),
        .Array => |*a| {
            map.types.adjust(&a.base);
            switch (a.size) {
                .Pending(ov_ref) => {
                    let oh = Override.fromRef(ov_ref);
                    map.overrides.adjust(&oh);
                    a.size = .Pending(OverrideRef.fromU32(oh.raw()));
                },
                else => {},
            }
        },
        .BindingArray => |*ba| {
            map.types.adjust(&ba.base);
            switch (ba.size) {
                .Pending(ov_ref) => {
                    let oh = Override.fromRef(ov_ref);
                    map.overrides.adjust(&oh);
                    ba.size = .Pending(OverrideRef.fromU32(oh.raw()));
                },
                else => {},
            }
        },
        else => {},
    }
}

fn adjustExpression(
    expr: *Expression,
    map: *const ModuleMap,
    expr_map: (*const HandleMap(Expression))?,
) {
    switch (expr.*) {
        .Constant => |*ch| map.constants.adjust(ch),
        .Override => |*oh| map.overrides.adjust(oh),
        .ZeroValue => |*ty| map.types.adjust(ty),
        .Compose => |*c| map.types.adjust(&c.ty),
        .GlobalVariable => |*gh| map.globals.adjust(gh),
        .Bitcast => |*bc| {
            map.types.adjust(&bc.ty);
            if (em := expr_map) em.adjust(&bc.expr);
        },
        .CallResult => |*fref| {
            let fh = Function.fromRef(fref.*);
            map.functions.adjust(&fh);
            fref.* = FunctionRef.fromU32(fh.raw());
        },
        .AtomicResult => |*ar| map.types.adjust(&ar.ty),
        .WorkGroupUniformLoadResult => |*wr| map.types.adjust(&wr.ty),
        .SubgroupOperationResult => |*sr| map.types.adjust(&sr.ty),
        else => {},
    }
}

fn adjustFunction(f: *Function, map: *const ModuleMap) {
    for (*arg of f.arguments.items) {
        map.types.adjust(&arg.ty);
    }
    if (f.result != null) {
        map.types.adjust(&f.result.?.ty);
    }
    for (*lv of f.local_variables.sliceMut()) {
        map.types.adjust(&lv.ty);
    }
    for (*e of f.expressions.sliceMut()) {
        adjustExpression(e, map, null);
    }
    adjustBlock(&f.body, map);
}

fn adjustBlock(block: *Block, map: *const ModuleMap) {
    for (*stmt of block.sliceMut()) {
        switch (stmt.*) {
            .Block => |*b| adjustBlock(b, map),
            .If => |*i| {
                adjustBlock(&i.accept, map);
                adjustBlock(&i.reject, map);
            },
            .Switch => |*sw| {
                for (*c of sw.cases.items) {
                    adjustBlock(&c.body, map);
                }
            },
            .Loop => |*lp| {
                adjustBlock(&lp.body, map);
                adjustBlock(&lp.continuing, map);
            },
            .Call => |*c| map.functions.adjust(&c.function),
            else => {},
        }
    }
}
