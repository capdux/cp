// WGSL backend top-level writer: module declarations, structs, globals, functions,
// entry points, statement emission, and `writeWgslString`.
// Ported from `naga-31.0.1/src/back/wgsl/{mod,writer}.rs`.

const std = @import("std");
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import { KeywordSet, CaseInsensitiveKeywordSet, WGSL_RESERVED } from "./keywords.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    BuiltIn,
    Binding,
    StorageAccess,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    AtomicFunction,
    GatherMode,
    Direction,
    SubgroupOperation,
    CollectiveOperation,
    BallotFindBitOrder,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
    ConservativeDepth,
    EarlyDepthTest,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
} from "./ir_stmt.cp";
import {
    addressSpaceToWgsl,
    storageAccessToWgsl,
    shaderStageName,
} from "./common.cp";
import { Namer, NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { Layouter } from "./proc_layouter.cp";
import {
    Level,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
} from "./back_common.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    moduleUsesF16,
    moduleUsesDualSourceBlending,
    moduleUsesSubgroups,
    moduleUsesClipDistances,
    moduleUsesPrimitiveIndex,
} from "./proc_extra.cp";
import {
    WGSL_BAKE_PREFIX,
    WgslWriterFlags,
    WgslBackError,
    wgslSupportedCapabilities,
    atomicFunctionToWgsl,
    wgslAppendFmt,
    writeWgslDiagnosticFilter,
    writeWgslBindingAttributes,
    writeWgslTypeHandle,
    writeWgslTypeInner,
    writeWgslTypeResolution,
    writeWgslGlobalExpression,
    WgslExprEmitter,
    BakedNameEntry,
} from "./back_wgsl_writer_expr.cp";

/// Reserved identifier prefixes for WGSL code generation.
const WGSL_RESERVED_PREFIXES: []const string = [WGSL_BAKE_PREFIX, "__"];

/// WGSL text writer that translates a validated Naga `Module` into WGSL source code.
/// Mirrors `naga::back::wgsl::Writer`.
pub struct WgslWriter {
    out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    flags: WgslWriterFlags = WgslWriterFlags.EMPTY,
    namer: Namer = Namer.init(),
    names: NameMap = NameMap.init(),
    need_bake_expressions: NeedBakeExpressions = NeedBakeExpressions.init(),
    baked_names: std.ArrayListUnmanaged(BakedNameEntry) = std.ArrayListUnmanaged(BakedNameEntry).empty,
    layouter: Layouter = Layouter.init(),

    static fn init(flags: WgslWriterFlags): WgslWriter {
        return WgslWriter{
            out: std.ArrayListUnmanaged(u8).empty,
            flags: flags,
            namer: Namer.init(),
            names: NameMap.init(),
            need_bake_expressions: NeedBakeExpressions.init(),
            baked_names: std.ArrayListUnmanaged(BakedNameEntry).empty,
            layouter: Layouter.init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.clearBakedNames(allocator);
        _.baked_names.deinit(allocator);
        _.need_bake_expressions.deinit(allocator);
        _.names.deinit(allocator);
        _.namer.deinit(allocator);
        _.layouter.deinit(allocator);
        _.out.deinit(allocator);
    }

    fn clearBakedNames(*_, allocator: std.mem.Allocator) {
        for (e of _.baked_names.items) {
            unsafe { allocator.free(e.name); }
        }
        _.baked_names.clearRetainingCapacity();
    }

    fn registerBakedName(*_, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): void! {
        for (*e of _.baked_names.items) {
            if (e.handle.eql(handle)) {
                unsafe { allocator.free(e.name); }
                e.name = name;
                return;
            }
        }
        try _.baked_names.append(allocator, BakedNameEntry{ handle: handle, name: name });
    }

    fn makeExprEmitter(*_): WgslExprEmitter {
        return WgslExprEmitter{
            names: &_.names,
            need_bake: &_.need_bake_expressions,
            baked_names: &_.baked_names,
            flags: _.flags,
        };
    }

    /// Consumes the internal buffer and returns the generated WGSL source slice.
    fn finish(*_, allocator: std.mem.Allocator): ([]u8)! {
        return _.out.toOwnedSlice(allocator);
    }

    /// Writes the entire `module` (validated as `info`) into the writer's output buffer.
    /// Mirrors `naga::back::wgsl::Writer::write`.
    fn write(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        info: *const ModuleInfo,
    ): void! {
        _.out.clearRetainingCapacity();
        _.clearBakedNames(allocator);

        // 1. Initialize Namer with WGSL reserved keywords
        let kw = KeywordSet.empty();
        try kw.insertSlice(allocator, WGSL_RESERVED);
        let kw_ci = CaseInsensitiveKeywordSet.empty();
        let builtins = KeywordSet.empty();
        try _.namer.reset(
            allocator,
            module,
            WGSL_RESERVED_PREFIXES,
            kw,
            kw_ci,
            builtins,
            &_.names,
        );

        // 2. Compute struct/type layouts for @align/@size emission
        try _.layouter.update(allocator, module);

        // 3. Emit `enable` directives
        try _.writeEnableDirectives(allocator, module);

        // 4. Emit module-level `diagnostic(...)` directives
        try _.writeModuleDiagnosticFilters(allocator, module);

        // 5. Emit struct declarations
        try _.writeStructDeclarations(allocator, module);

        // 6. Emit module-scope constants
        try _.writeConstants(allocator, module);

        // 7. Emit module-scope overrides
        try _.writeOverrides(allocator, module);

        // 8. Emit global variables
        try _.writeGlobalVariables(allocator, module);

        // 9. Emit regular functions
        let fi: usize = 0;
        while (fi < module.functions.len()) {
            const fh = Handle(Function).fromUsize(fi);
            const func = module.functions.getConstPtr(fh);
            const func_info = info.functions.getConstPtr(fh);
            try _.writeFunction(allocator, module, func, .Function(fh), func_info, null);
            fi += 1;
        }

        // 10. Emit entry points
        let epi: usize = 0;
        while (epi < module.entry_points.items.len) {
            const ep = &module.entry_points.items[epi];
            const ep_info = &info.entry_points.items[epi];
            try _.writeEntryPoint(allocator, module, EntryPointIndex(epi), ep, ep_info);
            epi += 1;
        }
    }

    fn writeEnableDirectives(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let wrote_any = false;
        if (moduleUsesF16(module)) {
            try _.out.appendSlice(allocator, "enable f16;\n");
            wrote_any = true;
        }
        if (moduleUsesDualSourceBlending(module)) {
            try _.out.appendSlice(allocator, "enable dual_source_blending;\n");
            wrote_any = true;
        }
        if (moduleUsesSubgroups(module)) {
            try _.out.appendSlice(allocator, "enable subgroups;\n");
            wrote_any = true;
        }
        if (moduleUsesClipDistances(module)) {
            try _.out.appendSlice(allocator, "enable clip_distances;\n");
            wrote_any = true;
        }
        if (moduleUsesPrimitiveIndex(module)) {
            try _.out.appendSlice(allocator, "enable primitive_index;\n");
            wrote_any = true;
        }
        if (wrote_any) {
            try _.out.append(allocator, '\n');
        }
    }

    fn writeModuleDiagnosticFilters(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let cur = module.diagnostic_filter_leaf;
        let wrote_any = false;
        while (h := cur) {
            const node = module.diagnostic_filters.get(h);
            try writeWgslDiagnosticFilter(allocator, &_.out, node.inner, false);
            wrote_any = true;
            cur = node.parent;
        }
        if (wrote_any) {
            try _.out.append(allocator, '\n');
        }
    }

    fn writeStructDeclarations(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let ti: usize = 0;
        while (ti < module.types.len()) {
            const th = Handle(Type).fromUsize(ti);
            const ty = module.types.get(th);
            switch (ty.inner) {
                .Struct { members, span } => {
                    // Skip predeclared built-in structs (modf/frexp/atomicCompareExchangeWeak)
                    if (_.isPredeclaredType(module, th)) {
                        ti += 1;
                        continue;
                    }
                    const sname = _.names.get(.Type(th)) ?? (ty.name ?? "Struct");
                    try wgslAppendFmt(allocator, &_.out, "struct {s} {{\n", [sname]);
                    let mi: usize = 0;
                    let expected_offset: u32 = 0;
                    while (mi < members.len) {
                        const m = members[mi];
                        const mname = _.names.get(.StructMember { ty: th, member: u32(mi) }) ?? (m.name ?? "member");
                        try Level.init(1).write(allocator, &_.out);
                        if (b := m.binding) {
                            try writeWgslBindingAttributes(allocator, &_.out, b, null);
                        } else if (m.offset > expected_offset) {
                            // Emit explicit @align or @size if layout requires padding
                            const m_layout = _.layouter.get(m.ty);
                            const natural_off = if (m_layout.alignment.value > 0)
                                ((expected_offset + m_layout.alignment.value - 1) / m_layout.alignment.value) * m_layout.alignment.value
                            else
                                expected_offset;
                            if (m.offset > natural_off && m.offset % 16 == 0) {
                                try _.out.appendSlice(allocator, "@align(16) ");
                            }
                        }
                        try wgslAppendFmt(allocator, &_.out, "{s}: ", [mname]);
                        try writeWgslTypeHandle(allocator, &_.out, module, &_.names, m.ty);
                        try _.out.appendSlice(allocator, ",\n");
                        const m_size = _.layouter.get(m.ty).size;
                        expected_offset = m.offset + m_size;
                        mi += 1;
                    }
                    * = span;
                    try _.out.appendSlice(allocator, "}\n\n");
                },
                else => {},
            }
            ti += 1;
        }
    }

    fn isPredeclaredType(module: *const Module, handle: Handle(Type)): bool {
        for (entry of module.special_types.predeclared_types.items) {
            if (entry.handle.eql(handle)) {
                return true;
            }
        }
        return false;
    }

    fn writeConstants(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let ci: usize = 0;
        let wrote_any = false;
        while (ci < module.constants.len()) {
            const ch = Handle(Constant).fromUsize(ci);
            const c = module.constants.get(ch);
            if (c.name != null) {
                const cname = _.names.get(.Constant(ch)) ?? "const_val";
                try wgslAppendFmt(allocator, &_.out, "const {s}: ", [cname]);
                try writeWgslTypeHandle(allocator, &_.out, module, &_.names, c.ty);
                try _.out.appendSlice(allocator, " = ");
                try writeWgslGlobalExpression(allocator, &_.out, module, &_.names, c.init);
                try _.out.appendSlice(allocator, ";\n");
                wrote_any = true;
            }
            ci += 1;
        }
        if (wrote_any) {
            try _.out.append(allocator, '\n');
        }
    }

    fn writeOverrides(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let oi: usize = 0;
        let wrote_any = false;
        while (oi < module.overrides.len()) {
            const oh = Handle(Override).fromUsize(oi);
            const ov = module.overrides.get(oh);
            if (id := ov.id) {
                try wgslAppendFmt(allocator, &_.out, "@id({d}) ", [id]);
            }
            const oname = _.names.get(.Override(oh)) ?? "override_val";
            try wgslAppendFmt(allocator, &_.out, "override {s}: ", [oname]);
            try writeWgslTypeHandle(allocator, &_.out, module, &_.names, ov.ty);
            if (init_h := ov.init) {
                try _.out.appendSlice(allocator, " = ");
                try writeWgslGlobalExpression(allocator, &_.out, module, &_.names, init_h);
            }
            try _.out.appendSlice(allocator, ";\n");
            wrote_any = true;
            oi += 1;
        }
        if (wrote_any) {
            try _.out.append(allocator, '\n');
        }
    }

    fn writeGlobalVariables(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        let gi: usize = 0;
        let wrote_any = false;
        while (gi < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromUsize(gi);
            const gv = module.global_variables.get(gh);
            if (b := gv.binding) {
                try wgslAppendFmt(allocator, &_.out, "@group({d}) @binding({d}) ", [b.group, b.binding]);
            }
            try _.out.appendSlice(allocator, "var");
            switch (gv.space) {
                .Handle => {},
                .Storage { access } => {
                    if (access.contains(StorageAccess.STORE)) {
                        try wgslAppendFmt(allocator, &_.out, "<storage, {s}>", [storageAccessToWgsl(access)]);
                    } else {
                        try _.out.appendSlice(allocator, "<storage>");
                    }
                },
                else => {
                    try wgslAppendFmt(allocator, &_.out, "<{s}>", [addressSpaceToWgsl(gv.space)]);
                },
            }
            const gname = _.names.get(.GlobalVariable(gh)) ?? "global_var";
            try wgslAppendFmt(allocator, &_.out, " {s}: ", [gname]);
            try writeWgslTypeHandle(allocator, &_.out, module, &_.names, gv.ty);
            if (init_h := gv.init) {
                try _.out.appendSlice(allocator, " = ");
                try writeWgslGlobalExpression(allocator, &_.out, module, &_.names, init_h);
            }
            try _.out.appendSlice(allocator, ";\n");
            wrote_any = true;
            gi += 1;
        }
        if (wrote_any) {
            try _.out.append(allocator, '\n');
        }
    }

    fn writeEntryPoint(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep_index: EntryPointIndex,
        ep: *const EntryPoint,
        ep_info: *const FunctionInfo,
    ): void! {
        switch (ep.stage) {
            .Vertex => try _.out.appendSlice(allocator, "@vertex\n"),
            .Fragment => {
                if (edt := ep.early_depth_test) {
                    if (cons := edt.conservative) {
                        const mode: string = switch (cons) {
                            .GreaterEqual => "greater_equal",
                            .LessEqual => "less_equal",
                            .Unchanged => "unchanged",
                        };
                        try wgslAppendFmt(allocator, &_.out, "@early_depth_test({s})\n", [mode]);
                    } else {
                        try _.out.appendSlice(allocator, "@early_depth_test\n");
                    }
                }
                try _.out.appendSlice(allocator, "@fragment\n");
            },
            .Compute => {
                try wgslAppendFmt(
                    allocator,
                    &_.out,
                    "@compute @workgroup_size({d}, {d}, {d})\n",
                    [ep.workgroup_size[0], ep.workgroup_size[1], ep.workgroup_size[2]],
                );
            },
            else => {
                try wgslAppendFmt(allocator, &_.out, "@{s}\n", [shaderStageName(ep.stage)]);
            },
        }
        try _.writeFunction(allocator, module, &ep.function, .EntryPoint(ep_index), ep_info, ep.stage);
    }

    fn writeFunction(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func: *const Function,
        func_ty: FunctionType,
        func_info: *const FunctionInfo,
        stage: ShaderStage?,
    ): void! {
        _.clearBakedNames(allocator);
        try _.need_bake_expressions.collectFromInfo(allocator, func, func_info);

        const func_ctx = FunctionCtx{
            ty: func_ty,
            info: func_info,
            expressions: &func.expressions,
            named_expressions: &func.named_expressions,
        };

        // Function-level diagnostic filter attribute, if any
        if (df_h := func.diagnostic_filter_leaf) {
            const node = module.diagnostic_filters.get(df_h);
            try writeWgslDiagnosticFilter(allocator, &_.out, node.inner, true);
        }

        const fn_name: string = switch (func_ty) {
            .Function(fh) => _.names.get(.Function(fh)) ?? (func.name ?? "func"),
            .EntryPoint(ep_idx) => _.names.get(.EntryPoint(ep_idx)) ?? "main",
        };

        try wgslAppendFmt(allocator, &_.out, "fn {s}(", [fn_name]);

        let ai: usize = 0;
        while (ai < func.arguments.items.len) {
            if (ai > 0) {
                try _.out.appendSlice(allocator, ", ");
            }
            const arg = func.arguments.items[ai];
            if (b := arg.binding) {
                try writeWgslBindingAttributes(allocator, &_.out, b, stage);
            }
            const arg_key: NameKey = switch (func_ty) {
                .Function(fh) => .FunctionArgument { func: fh, arg: u32(ai) },
                .EntryPoint(ep_idx) => .EntryPointArgument { ep: ep_idx, arg: u32(ai) },
            };
            const arg_name = _.names.get(arg_key) ?? "param";
            try wgslAppendFmt(allocator, &_.out, "{s}: ", [arg_name]);
            try writeWgslTypeHandle(allocator, &_.out, module, &_.names, arg.ty);
            ai += 1;
        }

        try _.out.append(allocator, ')');

        if (res := func.result) {
            try _.out.appendSlice(allocator, " -> ");
            if (b := res.binding) {
                try writeWgslBindingAttributes(allocator, &_.out, b, stage);
            }
            try writeWgslTypeHandle(allocator, &_.out, module, &_.names, res.ty);
        }

        try _.out.appendSlice(allocator, " {\n");

        // Emit local variable declarations
        let li: usize = 0;
        while (li < func.local_variables.len()) {
            const lh = Handle(LocalVariable).fromUsize(li);
            const lv = func.local_variables.get(lh);
            const lv_key: NameKey = switch (func_ty) {
                .Function(fh) => .FunctionLocal { func: fh, local: lh },
                .EntryPoint(ep_idx) => .EntryPointLocal { ep: ep_idx, local: lh },
            };
            const lv_name = _.names.get(lv_key) ?? "local";
            try Level.init(1).write(allocator, &_.out);
            try wgslAppendFmt(allocator, &_.out, "var {s}: ", [lv_name]);
            try writeWgslTypeHandle(allocator, &_.out, module, &_.names, lv.ty);
            if (init_h := lv.init) {
                try _.out.appendSlice(allocator, " = ");
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, &func_ctx, init_h);
            }
            try _.out.appendSlice(allocator, ";\n");
            li += 1;
        }

        // Emit body block
        try _.writeBlock(allocator, module, &func_ctx, &func.body, Level.init(1));

        try _.out.appendSlice(allocator, "}\n\n");
    }

    fn writeBlock(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        block: *const Block,
        level: Level,
    ): void! {
        let si: usize = 0;
        while (si < block.body.items.len) {
            try _.writeStatement(allocator, module, func_ctx, &block.body.items[si], level);
            si += 1;
        }
    }

    fn writeStatement(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        stmt: *const Statement,
        level: Level,
    ): void! {
        switch (stmt.*) {
            .Emit(range) => {
                let it = range.iter();
                while (h := it.next()) {
                    const is_named = func_ctx.isNamed(h);
                    if (is_named || _.need_bake_expressions.contains(h)) {
                        try _.bakeExpression(allocator, module, func_ctx, h, level);
                    }
                }
            },
            .Block => |*b| {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "{\n");
                try _.writeBlock(allocator, module, func_ctx, b, level.next());
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "}\n");
            },
            .If => |*if_stmt| {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "if ");
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, if_stmt.condition);
                try _.out.appendSlice(allocator, " {\n");
                try _.writeBlock(allocator, module, func_ctx, &if_stmt.accept, level.next());
                try level.write(allocator, &_.out);
                if (if_stmt.reject.isEmpty()) {
                    try _.out.appendSlice(allocator, "}\n");
                } else {
                    try _.out.appendSlice(allocator, "} else {\n");
                    try _.writeBlock(allocator, module, func_ctx, &if_stmt.reject, level.next());
                    try level.write(allocator, &_.out);
                    try _.out.appendSlice(allocator, "}\n");
                }
            },
            .Switch => |*sw| {
                try _.writeSwitch(allocator, module, func_ctx, sw.selector, sw.cases.items, level);
            },
            .Loop => |*lp| {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "loop {\n");
                try _.writeBlock(allocator, module, func_ctx, &lp.body, level.next());
                if (!lp.continuing.isEmpty() || lp.break_if != null) {
                    try level.next().write(allocator, &_.out);
                    try _.out.appendSlice(allocator, "continuing {\n");
                    try _.writeBlock(allocator, module, func_ctx, &lp.continuing, level.next().next());
                    if (bif := lp.break_if) {
                        try level.next().next().write(allocator, &_.out);
                        try _.out.appendSlice(allocator, "break if ");
                        const emitter = _.makeExprEmitter();
                        try emitter.writeExpr(allocator, &_.out, module, func_ctx, bif);
                        try _.out.appendSlice(allocator, ";\n");
                    }
                    try level.next().write(allocator, &_.out);
                    try _.out.appendSlice(allocator, "}\n");
                }
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "}\n");
            },
            .Break => {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "break;\n");
            },
            .Continue => {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "continue;\n");
            },
            .Return => |*ret| {
                try level.write(allocator, &_.out);
                if (v := ret.value) {
                    try _.out.appendSlice(allocator, "return ");
                    const emitter = _.makeExprEmitter();
                    try emitter.writeExpr(allocator, &_.out, module, func_ctx, v);
                    try _.out.appendSlice(allocator, ";\n");
                } else {
                    try _.out.appendSlice(allocator, "return;\n");
                }
            },
            .Kill => {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "discard;\n");
            },
            .ControlBarrier(barrier) => {
                try _.writeBarrier(allocator, barrier, level);
            },
            .MemoryBarrier(barrier) => {
                try _.writeBarrier(allocator, barrier, level);
            },
            .Store => |*st| {
                try level.write(allocator, &_.out);
                const emitter = _.makeExprEmitter();
                if (emitter.isPointerParam(func_ctx, module, st.pointer)) {
                    try _.out.append(allocator, '*');
                }
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, st.pointer);
                try _.out.appendSlice(allocator, " = ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, st.value);
                try _.out.appendSlice(allocator, ";\n");
            },
            .ImageStore => |*ist| {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "textureStore(");
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ist.image);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ist.coordinate);
                if (ai := ist.array_index) {
                    try _.out.appendSlice(allocator, ", ");
                    try emitter.writeExpr(allocator, &_.out, module, func_ctx, ai);
                }
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ist.value);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Atomic => |*at| {
                try level.write(allocator, &_.out);
                if (res := at.result) {
                    try _.writeResultPrefix(allocator, module, func_ctx, res);
                }
                try wgslAppendFmt(allocator, &_.out, "atomic{s}(&", [atomicFunctionToWgsl(at.fun)]);
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, at.pointer);
                switch (at.fun) {
                    .Exchange { compare } => {
                        if (cmp := compare) {
                            try _.out.appendSlice(allocator, ", ");
                            try emitter.writeExpr(allocator, &_.out, module, func_ctx, cmp);
                        }
                    },
                    else => {},
                }
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, at.value);
                try _.out.appendSlice(allocator, ");\n");
            },
            .ImageAtomic => |*ia| {
                try level.write(allocator, &_.out);
                try wgslAppendFmt(allocator, &_.out, "textureAtomic{s}(", [atomicFunctionToWgsl(ia.fun)]);
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ia.image);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ia.coordinate);
                if (ai := ia.array_index) {
                    try _.out.appendSlice(allocator, ", ");
                    try emitter.writeExpr(allocator, &_.out, module, func_ctx, ai);
                }
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, ia.value);
                try _.out.appendSlice(allocator, ");\n");
            },
            .WorkGroupUniformLoad => |*wg| {
                try level.write(allocator, &_.out);
                try _.writeResultPrefix(allocator, module, func_ctx, wg.result);
                try _.out.appendSlice(allocator, "workgroupUniformLoad(&");
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, wg.pointer);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Call => |*c| {
                try level.write(allocator, &_.out);
                if (res := c.result) {
                    try _.writeResultPrefix(allocator, module, func_ctx, res);
                }
                const target_name = _.names.get(.Function(c.function)) ?? "func";
                try wgslAppendFmt(allocator, &_.out, "{s}(", [target_name]);
                const emitter = _.makeExprEmitter();
                let ai: usize = 0;
                while (ai < c.arguments.items.len) {
                    if (ai > 0) {
                        try _.out.appendSlice(allocator, ", ");
                    }
                    const arg_h = c.arguments.items[ai];
                    const arg_inner = func_ctx.resolveType(arg_h, &module.types);
                    const needs_ref = switch (arg_inner) {
                        .Pointer | .ValuePointer => !emitter.isPointerParam(func_ctx, module, arg_h),
                        else => false,
                    };
                    if (needs_ref) {
                        try _.out.append(allocator, '&');
                    }
                    try emitter.writeExpr(allocator, &_.out, module, func_ctx, arg_h);
                    ai += 1;
                }
                try _.out.appendSlice(allocator, ");\n");
            },
            .RayQuery => |*rq| {
                try _.writeRayQuery(allocator, module, func_ctx, rq.query, rq.fun, level);
            },
            .RayPipelineFunction => |*rpf| {
                try level.write(allocator, &_.out);
                switch (rpf.*) {
                    .TraceRay => try _.out.appendSlice(allocator, "traceRay(/* pipeline */);\n"),
                }
            },
            .HitObject => {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "/* hit_object op */\n");
            },
            .SubgroupBallot => |*sb| {
                try level.write(allocator, &_.out);
                try _.writeResultPrefix(allocator, module, func_ctx, sb.result);
                try _.out.appendSlice(allocator, "subgroupBallot(");
                if (pred := sb.predicate) {
                    const emitter = _.makeExprEmitter();
                    try emitter.writeExpr(allocator, &_.out, module, func_ctx, pred);
                } else {
                    try _.out.appendSlice(allocator, "true");
                }
                try _.out.appendSlice(allocator, ");\n");
            },
            .SubgroupGather => |*sg| {
                try _.writeSubgroupGather(allocator, module, func_ctx, sg.mode, sg.argument, sg.result, level);
            },
            .SubgroupCollectiveOperation => |*sc| {
                try _.writeSubgroupCollective(allocator, module, func_ctx, sc.op, sc.collective_op, sc.argument, sc.result, level);
            },
            .SubgroupBallotFindBit => |*sbf| {
                try level.write(allocator, &_.out);
                try _.writeResultPrefix(allocator, module, func_ctx, sbf.result);
                const fn_name: string = switch (sbf.order) {
                    .Lsb => "subgroupBallotFindLSB",
                    .Msb => "subgroupBallotFindMSB",
                };
                try wgslAppendFmt(allocator, &_.out, "{s}(", [fn_name]);
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, sbf.argument);
                try _.out.appendSlice(allocator, ");\n");
            },
            .CooperativeStore => |*cs| {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "coopStoreT(");
                const emitter = _.makeExprEmitter();
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, cs.target);
                try _.out.appendSlice(allocator, ", &");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, cs.data.pointer);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, cs.data.stride);
                try wgslAppendFmt(allocator, &_.out, ", {s});\n", [if (cs.data.row_major) "true" else "false"]);
            },
            .DebugPrintf => {
                try level.write(allocator, &_.out);
                try _.out.appendSlice(allocator, "/* debugPrintf */\n");
            },
        }
    }

    fn bakeExpression(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        handle: Handle(Expression),
        level: Level,
    ): void! {
        try level.write(allocator, &_.out);
        const var_name = try _.allocateBakeName(allocator, func_ctx, handle);
        try wgslAppendFmt(allocator, &_.out, "let {s}", [var_name]);
        if (_.flags.contains(WgslWriterFlags.EXPLICIT_TYPES)) {
            try _.out.appendSlice(allocator, ": ");
            try writeWgslTypeResolution(allocator, &_.out, module, &_.names, func_ctx.resolveTypeResolution(handle));
        }
        try _.out.appendSlice(allocator, " = ");
        const emitter = _.makeExprEmitter();
        try emitter.writeExprInner(allocator, &_.out, module, func_ctx, handle);
        try _.out.appendSlice(allocator, ";\n");
        try _.registerBakedName(allocator, handle, var_name);
    }

    fn allocateBakeName(
        *_,
        allocator: std.mem.Allocator,
        func_ctx: *const FunctionCtx,
        handle: Handle(Expression),
    ): ([]u8)! {
        if (named := func_ctx.named_expressions.get(handle)) {
            return try _.namer.call(allocator, named);
        }
        return try std.fmt.allocPrint(allocator, "{s}{d}", [WGSL_BAKE_PREFIX, handle.index()]);
    }

    fn writeResultPrefix(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        result: Handle(Expression),
    ): void! {
        const var_name = try _.allocateBakeName(allocator, func_ctx, result);
        try wgslAppendFmt(allocator, &_.out, "let {s}", [var_name]);
        if (_.flags.contains(WgslWriterFlags.EXPLICIT_TYPES)) {
            try _.out.appendSlice(allocator, ": ");
            try writeWgslTypeResolution(allocator, &_.out, module, &_.names, func_ctx.resolveTypeResolution(result));
        }
        try _.out.appendSlice(allocator, " = ");
        try _.registerBakedName(allocator, result, var_name);
    }

    fn writeSwitch(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        selector: Handle(Expression),
        cases: []const SwitchCase,
        level: Level,
    ): void! {
        try level.write(allocator, &_.out);
        try _.out.appendSlice(allocator, "switch ");
        const emitter = _.makeExprEmitter();
        try emitter.writeExpr(allocator, &_.out, module, func_ctx, selector);
        try _.out.appendSlice(allocator, " {\n");

        let i: usize = 0;
        while (i < cases.len) {
            try level.next().write(allocator, &_.out);
            let is_default_only = false;
            if (cases[i].value == .Default && !cases[i].fall_through) {
                is_default_only = true;
            }
            if (is_default_only) {
                try _.out.appendSlice(allocator, "default: {\n");
            } else {
                try _.out.appendSlice(allocator, "case ");
                let first = true;
                while (true) {
                    if (!first) {
                        try _.out.appendSlice(allocator, ", ");
                    }
                    first = false;
                    switch (cases[i].value) {
                        .I32(v) => try wgslAppendFmt(allocator, &_.out, "{d}i", [v]),
                        .U32(v) => try wgslAppendFmt(allocator, &_.out, "{d}u", [v]),
                        .Default => try _.out.appendSlice(allocator, "default"),
                    }
                    if (cases[i].fall_through && cases[i].body.isEmpty() && i + 1 < cases.len) {
                        i += 1;
                    } else {
                        break;
                    }
                }
                try _.out.appendSlice(allocator, ": {\n");
            }
            try _.writeBlock(allocator, module, func_ctx, &cases[i].body, level.next().next());
            try level.next().write(allocator, &_.out);
            try _.out.appendSlice(allocator, "}\n");
            i += 1;
        }

        try level.write(allocator, &_.out);
        try _.out.appendSlice(allocator, "}\n");
    }

    fn writeBarrier(*_, allocator: std.mem.Allocator, barrier: Barrier, level: Level): void! {
        if (barrier.contains(Barrier.STORAGE)) {
            try level.write(allocator, &_.out);
            try _.out.appendSlice(allocator, "storageBarrier();\n");
        }
        if (barrier.contains(Barrier.WORK_GROUP)) {
            try level.write(allocator, &_.out);
            try _.out.appendSlice(allocator, "workgroupBarrier();\n");
        }
        if (barrier.contains(Barrier.SUB_GROUP)) {
            try level.write(allocator, &_.out);
            try _.out.appendSlice(allocator, "subgroupBarrier();\n");
        }
        if (barrier.contains(Barrier.TEXTURE)) {
            try level.write(allocator, &_.out);
            try _.out.appendSlice(allocator, "textureBarrier();\n");
        }
    }

    fn writeRayQuery(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        query: Handle(Expression),
        fun: RayQueryFunction,
        level: Level,
    ): void! {
        const emitter = _.makeExprEmitter();
        try level.write(allocator, &_.out);
        switch (fun) {
            .Initialize { acceleration_structure, descriptor } => {
                try _.out.appendSlice(allocator, "rayQueryInitialize(&");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, query);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, acceleration_structure);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, descriptor);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Proceed { result } => {
                try _.writeResultPrefix(allocator, module, func_ctx, result);
                try _.out.appendSlice(allocator, "rayQueryProceed(&");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, query);
                try _.out.appendSlice(allocator, ");\n");
            },
            .GenerateIntersection { hit_t } => {
                try _.out.appendSlice(allocator, "rayQueryGenerateIntersection(&");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, query);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, hit_t);
                try _.out.appendSlice(allocator, ");\n");
            },
            .ConfirmIntersection => {
                try _.out.appendSlice(allocator, "rayQueryConfirmIntersection(&");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, query);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Terminate => {
                try _.out.appendSlice(allocator, "rayQueryTerminate(&");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, query);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Begin => {},
        }
    }

    fn writeSubgroupGather(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        mode: GatherMode,
        argument: Handle(Expression),
        result: Handle(Expression),
        level: Level,
    ): void! {
        try level.write(allocator, &_.out);
        try _.writeResultPrefix(allocator, module, func_ctx, result);
        const emitter = _.makeExprEmitter();
        switch (mode) {
            .BroadcastFirst => {
                try _.out.appendSlice(allocator, "subgroupBroadcastFirst(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Broadcast(idx) => {
                try _.out.appendSlice(allocator, "subgroupBroadcast(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, idx);
                try _.out.appendSlice(allocator, ");\n");
            },
            .Shuffle(idx) => {
                try _.out.appendSlice(allocator, "subgroupShuffle(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, idx);
                try _.out.appendSlice(allocator, ");\n");
            },
            .ShuffleDown(delta) => {
                try _.out.appendSlice(allocator, "subgroupShuffleDown(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, delta);
                try _.out.appendSlice(allocator, ");\n");
            },
            .ShuffleUp(delta) => {
                try _.out.appendSlice(allocator, "subgroupShuffleUp(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, delta);
                try _.out.appendSlice(allocator, ");\n");
            },
            .ShuffleXor(mask) => {
                try _.out.appendSlice(allocator, "subgroupShuffleXor(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, mask);
                try _.out.appendSlice(allocator, ");\n");
            },
            .QuadBroadcast(id) => {
                try _.out.appendSlice(allocator, "quadBroadcast(");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ", ");
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, id);
                try _.out.appendSlice(allocator, ");\n");
            },
            .QuadSwap(dir) => {
                const fn_name: string = switch (dir) {
                    .X => "quadSwapX",
                    .Y => "quadSwapY",
                    .Diagonal => "quadSwapDiagonal",
                };
                try wgslAppendFmt(allocator, &_.out, "{s}(", [fn_name]);
                try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
                try _.out.appendSlice(allocator, ");\n");
            },
        }
    }

    fn writeSubgroupCollective(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        func_ctx: *const FunctionCtx,
        op: SubgroupOperation,
        collective_op: CollectiveOperation,
        argument: Handle(Expression),
        result: Handle(Expression),
        level: Level,
    ): void! {
        try level.write(allocator, &_.out);
        try _.writeResultPrefix(allocator, module, func_ctx, result);
        const fn_name: string = switch (collective_op) {
            .Reduce => switch (op) {
                .All => "subgroupAll",
                .Any => "subgroupAny",
                .Add => "subgroupAdd",
                .Mul => "subgroupMul",
                .Min => "subgroupMin",
                .Max => "subgroupMax",
                .And => "subgroupAnd",
                .Or => "subgroupOr",
                .Xor => "subgroupXor",
            },
            .InclusiveScan => switch (op) {
                .Add => "subgroupInclusiveAdd",
                .Mul => "subgroupInclusiveMul",
                else => "subgroupInclusiveAdd",
            },
            .ExclusiveScan => switch (op) {
                .Add => "subgroupExclusiveAdd",
                .Mul => "subgroupExclusiveMul",
                else => "subgroupExclusiveAdd",
            },
        };
        try wgslAppendFmt(allocator, &_.out, "{s}(", [fn_name]);
        const emitter = _.makeExprEmitter();
        try emitter.writeExpr(allocator, &_.out, module, func_ctx, argument);
        try _.out.appendSlice(allocator, ");\n");
    }
}

/// Convenience entry point that writes a validated Naga `Module` to a WGSL source string.
/// Mirrors `naga::back::wgsl::write_string`.
pub fn writeWgslString(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: *const ModuleInfo,
    flags: WgslWriterFlags,
): ([]u8)! {
    let writer = WgslWriter.init(flags);
    defer writer.deinit(allocator);
    try writer.write(allocator, module, info);
    return try writer.finish(allocator);
}
