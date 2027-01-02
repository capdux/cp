// cpc_cp/src/codegen/runtime_entry.cp
// Entrypoint & wrapper emission: modular runtime alias importer, C stdlib bridge,
// synthesized AnonSet/Union error sets, BEAM NIF dispatcher, `pub fn main(init)`
// reactor/worker-pool/@arena entry wrapper, and `--fuzz` libFuzzer C-ABI entrypoint.
// Source parity: `cpc/src/codegen/runtime_emit.rs` + `cpc/src/codegen/mod.rs`.

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { NO_NODE } from "../span.cp";
import { Module } from "../ast.cp";
import { ModuleFeatures } from "./prelude.cp";
import { Codegen } from "./state.cp";
import { appendEscapedZigString } from "./zig_escape.cp";
import { mapTypeToOwned } from "./types_map.cp";

// ============================================================================
// C Stdlib Bridge (`@cInclude`) & Synthesized Anon/Union Error Sets
// ============================================================================

pub fn emitCStdlibBridge(cg: *Codegen): RaiiColError!void {
    if (cg.c_includes.len == 0) return;
    cg.writeln(
        "pub const __c_stdlib = struct {\n" ++
        "    pub extern \"c\" fn puts(s: [*c]const u8) c_int;\n" ++
        "    pub extern \"c\" fn printf(fmt: [*c]const u8, ...) c_int;\n" ++
        "    pub extern \"c\" fn snprintf(buf: [*c]u8, size: usize, fmt: [*c]const u8, ...) c_int;\n" ++
        "    pub extern \"c\" fn malloc(size: usize) ?*anyopaque;\n" ++
        "    pub extern \"c\" fn free(ptr: ?*anyopaque) void;\n" ++
        "    pub extern \"c\" fn exit(status: c_int) noreturn;\n" ++
        "    pub extern \"c\" fn getenv(name: [*c]const u8) ?[*c]u8;\n" ++
        "    pub extern \"c\" fn strlen(s: [*c]const u8) usize;\n" ++
        "    pub extern \"c\" fn strcmp(s1: [*c]const u8, s2: [*c]const u8) c_int;\n" ++
        "    pub extern \"c\" fn strncmp(s1: [*c]const u8, s2: [*c]const u8, n: usize) c_int;\n" ++
        "    pub extern \"c\" fn memcpy(dest: ?*anyopaque, src: ?*const anyopaque, n: usize) ?*anyopaque;\n" ++
        "    pub extern \"c\" fn memset(s: ?*anyopaque, c_val: c_int, n: usize) ?*anyopaque;\n" ++
        "};"
    )?;
}

pub fn emitAnonAndUnionErrorSets(cg: *Codegen): RaiiColError!void {
    let i: usize = 0;
    while (i < cg.anon_err_sets.len) : (i += 1) {
        const entry = cg.anon_err_sets.items[i];
        const zname = cg.strSlice(entry.name);
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("pub const {s} = union(enum) {{", .{zname})?;
        cg.writeln(hdr.asSlice())?;
        cg.indent();
        let k: usize = 0;
        while (k < (entry.items.len as usize)) : (k += 1) {
            const v = cg.strSlice(cg.str_list_pool.items[(entry.items.start as usize) + k]);
            let vl = OwnedBytes.init(cg.alloc);
            vl.appendFmt("{s},", .{v})?;
            cg.writeln(vl.asSlice())?;
        }
        cg.writeln("pub fn __from(v: anytype) @This() { return switch (v) { else => unreachable }; }")?;
        cg.dedent();
        cg.writeln("};\n")?;
    }

    let ui: usize = 0;
    while (ui < cg.union_err_sets.len) : (ui += 1) {
        const entry = cg.union_err_sets.items[ui];
        const zname = cg.strSlice(entry.name);
        let hdr = OwnedBytes.init(cg.alloc);
        hdr.appendFmt("pub const {s} = union(enum) {{", .{zname})?;
        cg.writeln(hdr.asSlice())?;
        cg.indent();
        let seen = ManagedStringMap<u8>.init(cg.alloc);
        let k: usize = 0;
        while (k < (entry.items.len as usize)) : (k += 1) {
            const sn = cg.strSlice(cg.str_list_pool.items[(entry.items.start as usize) + k]);
            if (en_id := cg.enum_defs.get(sn)) {
                const vids = cg.pool.getIdSlice(cg.pool.getEnum(en_id).variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const v = cg.pool.getEnumVariant(vids[vi]);
                    const vn = cg.astIdentText(v.ident);
                    if (seen.contains(vn)) continue;
                    seen.put(vn, 1)?;
                    let vl = OwnedBytes.init(cg.alloc);
                    if (v.tuple_type != NO_NODE) {
                        const tty = mapTypeToOwned(cg, v.tuple_type)?;
                        vl.appendFmt("{s}: {s},", .{ vn, tty.asSlice() })?;
                    } else {
                        vl.appendFmt("{s},", .{vn})?;
                    }
                    cg.writeln(vl.asSlice())?;
                }
            } else if (es_id := cg.error_sets.get(sn)) {
                const vids = cg.pool.getIdSlice(cg.pool.getErrorSet(es_id).variants);
                let vi: usize = 0;
                while (vi < vids.len) : (vi += 1) {
                    const vn = cg.astIdentText(cg.pool.getIdent(vids[vi]));
                    if (seen.contains(vn)) continue;
                    seen.put(vn, 1)?;
                    let vl = OwnedBytes.init(cg.alloc);
                    vl.appendFmt("{s},", .{vn})?;
                    cg.writeln(vl.asSlice())?;
                }
            }
        }
        cg.writeln("pub fn __from(v: anytype) @This() { _ = v; unreachable; }")?;
        cg.dedent();
        cg.writeln("};\n")?;
    }
}

// ============================================================================
// Modular Shared-Runtime Symbol Alias Emitter
// ============================================================================

fn emitSingleRtAlias(
    cg: *Codegen,
    emitted: *ManagedStringMap<u8>,
    name: []const u8,
    is_pub: bool,
): RaiiColError!void {
    if (emitted.contains(name)) return;
    emitted.put(name, 1)?;
    let line = OwnedBytes.init(cg.alloc);
    const kw: []const u8 = if (is_pub) "pub const" else "const";
    line.appendFmt("{s} {s} = __cp_rt.{s};", .{ kw, name, name })?;
    cg.writeln(line.asSlice())?;
}

fn emitRtAliasList(
    cg: *Codegen,
    mod: Module,
    emitted: *ManagedStringMap<u8>,
    names: []const ([]const u8),
): RaiiColError!void {
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (!ModuleFeatures.hasTopDecl(cg.alloc, cg.pool, cg.source, mod, names[i])?) {
            emitSingleRtAlias(cg, emitted, names[i], false)?;
        }
    }
}

pub fn emitModularRuntimeAliases(
    cg: *Codegen,
    features: ModuleFeatures,
    mod: Module,
    emitted_top: *ManagedStringMap<u8>,
    has_top_err: bool,
    has_top_error: bool,
    has_user_print: bool,
    declares_print: bool,
    declares_spawn: bool,
    declares_join: bool,
    declares_pid: bool,
    declares_message: bool,
): RaiiColError!void {
    let emitted = ManagedStringMap<u8>.init(cg.alloc);
    emitSingleRtAlias(cg, &emitted, "cp_drop", false)?;
    emitSingleRtAlias(cg, &emitted, "cp_errdrop", false)?;
    if (declares_print) {
        emitSingleRtAlias(cg, &emitted, "print", true)?;
    } else if (!has_user_print) {
        emitSingleRtAlias(cg, &emitted, "print", false)?;
    }
    if (declares_spawn) emitSingleRtAlias(cg, &emitted, "spawn", true)?;
    if (declares_join) emitSingleRtAlias(cg, &emitted, "join", true)?;
    if (declares_pid) emitSingleRtAlias(cg, &emitted, "PID", true)?;
    if (declares_message) emitSingleRtAlias(cg, &emitted, "Message", true)?;

    if (features.needs_result_error) {
        const syms: [14]([]const u8) = [
            "CpResult", "__CpErr", "is_cp_result", "CpUnwrapOkType",
            "CpUnwrapResultOkType", "CpUnwrapErrType", "cp_has_ok_val",
            "cp_is_result_ok", "cp_unwrap_ok_val", "cp_unwrap_result_ok",
            "cp_unwrap_err_val", "cp_is_null_val", "cp_convert_err", "cp_match_tag",
        ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
        if (!has_top_err) emitSingleRtAlias(cg, &emitted, "Err", false)?;
        if (!has_top_error) emitSingleRtAlias(cg, &emitted, "Error", false)?;
    }
    if (features.needs_opt_chaining) {
        const syms: [4]([]const u8) = [ "CpOptType", "CpUnwrapOpt", "cp_opt_is_null", "cp_opt_unwrap" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_cast_int) {
        const syms: [1]([]const u8) = [ "cp_cast_int" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_cast_float) {
        const syms: [1]([]const u8) = [ "cp_cast_float" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_regex) {
        const syms: [3]([]const u8) = [ "regex_t", "regmatch_t", "RegExp" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_collections || features.needs_actors || features.needs_reflection) {
        const syms: [12]([]const u8) = [
            "MessageContext", "Message", "MessageEntry", "Map", "Dict", "Set",
            "HashMap", "HashSet", "CpIndexReturnType", "cp_index_get",
            "cp_index_assign", "cp_message_from",
        ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_actors) {
        const syms: [12]([]const u8) = [
            "PID", "BaseContext", "register_fd", "_Task", "Spinlock",
            "GlobalTaskQueue", "schedule", "drain_cross_thread_mailbox",
            "CpTask", "cp_msg_to_val", "__cp_task_bridge",
            "cp_resolve_cpu_stack_size",
        ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
        if (!cg.enum_defs.contains("Task") && !ModuleFeatures.hasTopDecl(cg.alloc, cg.pool, cg.source, mod, "Task")?) {
            emitSingleRtAlias(cg, &emitted, "Task", false)?;
        }
    }
    if (features.needs_sync) {
        const syms: [14]([]const u8) = [
            "NativeMutex", "NativeRwLock", "CpBareMutex", "CpBareRwLock",
            "LockGuard", "ReadGuard", "WriteGuard", "CpMutex", "CpRwLock",
            "CpAtomic", "cp_make_mutex", "cp_make_rwlock",
            "CpAtomicConcreteType", "cp_make_atomic",
        ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_string_helpers || features.needs_unpack) {
        const syms: [4]([]const u8) = [ "is_string_like", "to_string_slice", "CpValType", "cp_val" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_string_helpers || features.needs_fmt) {
        const syms: [1]([]const u8) = [ "cp_string_from" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_add) {
        const syms: [2]([]const u8) = [ "CpAddReturn", "cp_add" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_not) {
        const syms: [1]([]const u8) = [ "cp_not" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_null_coalesce) {
        const syms: [2]([]const u8) = [ "CpNullCoalesceReturn", "cp_null_coalesce" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_fmt) {
        const syms: [1]([]const u8) = [ "cp_fmt" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_math_random) {
        const syms: [1]([]const u8) = [ "cp_math_random" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_equality) {
        const syms: [4]([]const u8) = [ "cp_eq", "cp_neq", "cp_eql_raw", "cp_eql_val" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_comparison) {
        const syms: [6]([]const u8) = [ "cp_lt", "cp_gt", "cp_lte", "cp_gte", "cp_cmp_raw", "cp_cmp_val" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_hash) {
        const syms: [4]([]const u8) = [ "cp_hash_raw", "cp_hash_val", "cp_default_raw", "cp_default_val" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_array_helpers) {
        const syms: [5]([]const u8) = [ "cp_array_lit", "CpArrayElemType", "cp_array_push", "cp_array_pop", "cp_container_clear" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_iter_helpers) {
        const syms: [2]([]const u8) = [ "cp_iter_slice", "cp_mut_slice" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_index_helpers) {
        const syms: [3]([]const u8) = [ "cp_index_of", "cp_last_index_of", "cp_includes" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_shift) {
        const syms: [2]([]const u8) = [ "cp_shl", "cp_shr" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_unpack) {
        const syms: [6]([]const u8) = [ "CpUnpackElemType", "cp_unpack_elem", "CpUnpackTailType", "cp_unpack_tail", "CpUnpackSliceType", "cp_unpack_slice" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_simd_math) {
        const syms: [2]([]const u8) = [ "__cp_simd_dot", "__cp_simd_l2sq" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_split_at_mut) {
        const syms: [1]([]const u8) = [ "__cp_split_at_mut" ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }
    if (features.needs_json && !features.has_imported_json) {
        const syms: [6]([]const u8) = [
            "JsonTag", "JsonField", "JsonValue", "FastJsonScanner", "JsonParser", "JSON",
        ];
        emitRtAliasList(cg, mod, &emitted, &syms)?;
    }

    let i: usize = 0;
    while (i < emitted.slotCount()) : (i += 1) {
        if (emitted.isOccupied(i)) {
            emitted_top.put(emitted.keyAt(i), 1)?;
        }
    }
}

// ============================================================================
// BEAM NIF Dispatcher, Main Entrypoint & libFuzzer C-ABI Entrypoint
// ============================================================================

pub fn emitBeamNifDispatcher(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "\n// --- BEAM NIF Dispatcher ---\n" ++
        "export fn native_dispatch_nif(env_opt: ?*beam.Env, argc: c_int, argv: [*c]const beam.Term) callconv(.c) beam.Term {\n" ++
        "    const env = env_opt orelse return 0; if (argc != 5) return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    const class_name = beam.Beam.getBinary(env, argv[0]) catch return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    const agent_id = beam.Beam.getInt(env, argv[1]) catch return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    const cp_ctx_bin = beam.Beam.getBinary(env, argv[2]) catch return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    const action_id = beam.Beam.getInt(env, argv[3]) catch return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    const payload = beam.Beam.getBinary(env, argv[4]) catch return beam.Beam.makeAtom(env, \"badarg\");\n" ++
        "    _ = &class_name; _ = &agent_id; _ = &cp_ctx_bin; _ = &action_id; _ = &payload;"
    )?;
    let i: usize = 0;
    while (i < cg.agent_classes.len) : (i += 1) {
        const cls = cg.pool.getClass(cg.agent_classes.items[i]);
        const cname = cg.astIdentText(cls.ident);
        let blk = OwnedBytes.init(cg.alloc);
        blk.appendFmt(
            "    if (std.mem.eql(u8, class_name, \"{s}\")) {{\n" ++
            "        var instance = {s}.init(std.heap.page_allocator) catch return beam.Beam.makeAtom(env, \"error\");\n" ++
            "        instance.id = @intCast(agent_id); instance.env = env;\n" ++
            "        if (cp_ctx_bin.len > 0) {{\n" ++
            "            const ctx_ptr: *{s}.{s}_onMessage_Context = @ptrCast(@alignCast(@constCast(cp_ctx_bin.ptr)));\n" ++
            "            ctx_ptr.received_msg = .{{ .string = payload }};\n" ++
            "            return {s}.onMessage(ctx_ptr) catch return beam.Beam.makeAtom(env, \"error\");\n" ++
            "        }} else {{\n" ++
            "            var ctx_struct = {s}.{s}_onMessage_Context{{ .pc = 0, .self = instance, .received_msg = .{{ .string = payload }}, .action_id = @intCast(action_id), .payload = .{{ .string = payload }} }};\n" ++
            "            return {s}.onMessage(&ctx_struct) catch return beam.Beam.makeAtom(env, \"error\");\n" ++
            "        }}\n    }}",
            .{ cname, cname, cname, cname, cname, cname, cname, cname },
        )?;
        cg.writeln(blk.asSlice())?;
    }
    cg.writeln(
        "    return beam.Beam.makeAtom(env, \"unknown_class\");\n" ++
        "}\n" ++
        "export const _nif_entry = beam.defineNifEntry(\"cp_agents_lib\", &[_]beam.NifFunc{ .{ .name = \"native_dispatch\", .arity = 5, .fptr = @ptrCast(&native_dispatch_nif), .flags = 0 } }, null, null, null);\n" ++
        "export fn nif_init() *beam.NifEntry { return @constCast(&_nif_entry); }"
    )?;
}

pub fn emitMainEntrypoint(cg: *Codegen, features: ModuleFeatures): RaiiColError!void {
    if (!cg.modular_mode) {
        if (!cg.is_lib_mode) {
            cg.writeln("\npub var global_io: std.Io = undefined;")?;
            cg.writeln("pub var __cap_test_total: usize = 0;")?;
            cg.writeln("pub var __cap_test_passed: usize = 0;")?;
            cg.writeln("pub var __cap_test_failed: usize = 0;")?;
        } else {
            if (features.needs_actors) cg.writeln("\npub var global_io: std.Io = undefined;")?;
            if (features.needs_cap_test) {
                cg.writeln("pub var __cap_test_total: usize = 0;")?;
                cg.writeln("pub var __cap_test_passed: usize = 0;")?;
                cg.writeln("pub var __cap_test_failed: usize = 0;")?;
            }
        }
    }

    const has_main = cg.fn_sigs.contains("main") && (!cg.modular_mode || cg.modular_is_entry);
    if (cg.is_lib_mode || cg.is_fuzz_mode || !has_main) return;

    const rt_io = cg.rtSym("global_io")?;
    const rt_we = cg.rtSym("global_workers_enabled")?;
    const rt_ws = cg.rtSym("global_workers_default_spec")?;
    const rt_sd = cg.rtSym("__cp_shutdown_workers")?;
    const rt_pid = cg.rtSym("PID")?;
    const rt_nlid = cg.rtSym("next_local_id")?;
    const rt_drain = cg.rtSym("drain_cross_thread_mailbox")?;
    const rt_gtq = cg.rtSym("global_task_queue")?;
    const rt_rw = cg.rtSym("global_running_workers")?;
    const rt_ql = cg.rtSym("queue_len")?;
    const rt_tq = cg.rtSym("get_task_queue")?;
    const rt_af = cg.rtSym("active_fds")?;
    const rt_wc = cg.rtSym("waiting_count")?;
    const rt_at = cg.rtSym("global_active_tasks")?;
    const rt_pfds = cg.rtSym("get_poll_fds")?;
    const rt_fctx = cg.rtSym("get_fd_to_ctx")?;
    const rt_frun = cg.rtSym("get_fd_to_run")?;
    const rt_sched = cg.rtSym("schedule")?;
    const rt_tt = cg.rtSym("__cap_test_total")?;
    const rt_tp = cg.rtSym("__cap_test_passed")?;
    const rt_tf = cg.rtSym("__cap_test_failed")?;

    let esc_spec = OwnedBytes.init(cg.alloc);
    appendEscapedZigString(&esc_spec, cg.strSlice(cg.resolved_workers_spec))?;

    cg.writeln("pub fn main(init: std.process.Init) !void {")?;
    cg.indent();
    let l1 = OwnedBytes.init(cg.alloc);
    l1.appendFmt("{s} = init.io;", .{rt_io.asSlice()})?;
    cg.writeln(l1.asSlice())?;
    cg.writeln("var arena = std.heap.ArenaAllocator.init(std.heap.page_allocator); defer arena.deinit();")?;
    let l2 = OwnedBytes.init(cg.alloc);
    l2.appendFmt("{s} = \"{s}\";", .{ rt_ws.asSlice(), esc_spec.asSlice() })?;
    cg.writeln(l2.asSlice())?;
    let l3 = OwnedBytes.init(cg.alloc);
    l3.appendFmt("{s}.store(true, .release);", .{rt_we.asSlice()})?;
    cg.writeln(l3.asSlice())?;
    let l4 = OwnedBytes.init(cg.alloc);
    l4.appendFmt("defer {s}();", .{rt_sd.asSlice()})?;
    cg.writeln(l4.asSlice())?;
    let l5 = OwnedBytes.init(cg.alloc);
    l5.appendFmt(
        "var ctx: cp_main_Context = undefined; ctx.pc = 0; ctx._self = {s}{{ .node_id = 0, .local_id = 1 }}; {s} = 2; ctx.arena = &arena; ctx._parent = null; ctx._parent_fn = null; ctx.received_msg = null; ctx.received_sender = null;",
        .{ rt_pid.asSlice(), rt_nlid.asSlice() },
    )?;
    cg.writeln(l5.asSlice())?;
    cg.writeln("try cp_main(&ctx);")?;
    cg.writeln("while (true) {")?;
    cg.indent();
    let w1 = OwnedBytes.init(cg.alloc);
    w1.appendFmt("{s}();", .{rt_drain.asSlice()})?;
    cg.writeln(w1.asSlice())?;
    let w2 = OwnedBytes.init(cg.alloc);
    w2.appendFmt("while ({s}.pop()) |task| {{ _ = {s}.fetchAdd(1, .acquire); try task.run(task.ctx); _ = {s}.fetchSub(1, .release); }}", .{ rt_gtq.asSlice(), rt_rw.asSlice(), rt_rw.asSlice() })?;
    cg.writeln(w2.asSlice())?;
    let w3 = OwnedBytes.init(cg.alloc);
    w3.appendFmt("while ({s} > 0) {{ const __tq = {s}(); const task = __tq[0]; for (__tq[1..{s}], 0..) |t, j| {{ __tq[j] = t; }} {s} -= 1; try task.run(task.ctx); }}", .{ rt_ql.asSlice(), rt_tq.asSlice(), rt_ql.asSlice(), rt_ql.asSlice() })?;
    cg.writeln(w3.asSlice())?;
    cg.writeln(w1.asSlice())?;
    let w4 = OwnedBytes.init(cg.alloc);
    w4.appendFmt("if ({s} == 0 and {s} == 0 and {s}.len() == 0 and {s} == 0 and {s}.load(.acquire) == 0 and {s}.load(.acquire) == 0) break;", .{ rt_af.asSlice(), rt_ql.asSlice(), rt_gtq.asSlice(), rt_wc.asSlice(), rt_at.asSlice(), rt_rw.asSlice() })?;
    cg.writeln(w4.asSlice())?;
    let w5 = OwnedBytes.init(cg.alloc);
    w5.appendFmt("if ({s} > 0) {{ const __pfds = {s}(); const __fctx = {s}(); const __frun = {s}(); const ready = try std.posix.poll(__pfds[0..{s}], 10); if (ready > 0) {{ var i: usize = 0; while (i < {s}) {{ if (__pfds[i].revents != 0) {{ {s}(__frun[i], __fctx[i]); __pfds[i] = __pfds[{s} - 1]; __fctx[i] = __fctx[{s} - 1]; __frun[i] = __frun[{s} - 1]; {s} -= 1; }} else {{ i += 1; }} }} }} }}", .{ rt_af.asSlice(), rt_pfds.asSlice(), rt_fctx.asSlice(), rt_frun.asSlice(), rt_af.asSlice(), rt_af.asSlice(), rt_sched.asSlice(), rt_af.asSlice(), rt_af.asSlice(), rt_af.asSlice(), rt_af.asSlice() })?;
    cg.writeln(w5.asSlice())?;
    cg.dedent();
    cg.writeln("}")?;

    let t_hdr = OwnedBytes.init(cg.alloc);
    t_hdr.appendFmt("if ({s} > 0) {{", .{rt_tt.asSlice()})?;
    cg.writeln(t_hdr.asSlice())?;
    cg.indent();
    cg.writeln("@import(\"std\").debug.print(\"\\n===========================\\n\", .{});")?;
    cg.writeln("@import(\"std\").debug.print(\"    cap:test Summary\\n\", .{});")?;
    cg.writeln("@import(\"std\").debug.print(\"===========================\\n\", .{});")?;
    let t1 = OwnedBytes.init(cg.alloc);
    t1.appendFmt("@import(\"std\").debug.print(\"Total:  {{d}}\\n\", .{{{s}}});", .{rt_tt.asSlice()})?;
    cg.writeln(t1.asSlice())?;
    let t2 = OwnedBytes.init(cg.alloc);
    t2.appendFmt("@import(\"std\").debug.print(\"Passed: {{d}}\\n\", .{{{s}}});", .{rt_tp.asSlice()})?;
    cg.writeln(t2.asSlice())?;
    let t3 = OwnedBytes.init(cg.alloc);
    t3.appendFmt("@import(\"std\").debug.print(\"Failed: {{d}}\\n\", .{{{s}}});", .{rt_tf.asSlice()})?;
    cg.writeln(t3.asSlice())?;
    let t4 = OwnedBytes.init(cg.alloc);
    t4.appendFmt("if ({s} > 0) @import(\"std\").process.exit(1);", .{rt_tf.asSlice()})?;
    cg.writeln(t4.asSlice())?;
    cg.dedent();
    cg.writeln("}")?;

    cg.dedent();
    cg.writeln("}")?;
}

pub fn emitFuzzEntrypoint(cg: *Codegen): RaiiColError!void {
    if (!cg.is_fuzz_mode) return;
    cg.writeln("\n// --- libFuzzer C-ABI Standard Entrypoint ---")?;
    if (cg.fuzz_targets.len == 0) {
        cg.writeln("export fn LLVMFuzzerTestOneInput(data: [*c]const u8, size: usize) callconv(.c) c_int {")?;
        cg.indent();
        cg.writeln("_ = data;")?;
        cg.writeln("_ = size;")?;
        cg.writeln("return 0;")?;
        cg.dedent();
        cg.writeln("}")?;
        return;
    }

    let i: usize = 0;
    while (i < cg.fuzz_targets.len) : (i += 1) {
        const ft = cg.fuzz_targets.items[i];
        const name = cg.strSlice(ft.name);
        const param = cg.strSlice(ft.param_ty);
        const body = cg.strSlice(ft.body);
        let cmt = OwnedBytes.init(cg.alloc);
        cmt.appendFmt("// Fuzz target [{d}]: \"{s}\"", .{ i, name })?;
        cg.writeln(cmt.asSlice())?;
        let fhdr = OwnedBytes.init(cg.alloc);
        fhdr.appendFmt("fn __cp_fuzz_target_{d}(__fuzz_slice: []const u8) void {{", .{i})?;
        cg.writeln(fhdr.asSlice())?;
        cg.indent();
        let bind = OwnedBytes.init(cg.alloc);
        bind.appendFmt("const {s} = __fuzz_slice; _ = &{s};", .{ param, param })?;
        cg.writeln(bind.asSlice())?;
        cg.output.pushStr(body)?;
        cg.dedent();
        cg.writeln("}\n")?;
    }

    cg.writeln("export fn LLVMFuzzerTestOneInput(data: [*c]const u8, size: usize) callconv(.c) c_int {")?;
    cg.indent();
    cg.writeln("if (size == 0 or data == null) return 0;")?;
    cg.writeln("const input = data[0..size];")?;
    const filter = cg.strSlice(cg.fuzz_target_filter);
    i = 0;
    while (i < cg.fuzz_targets.len) : (i += 1) {
        const name = cg.strSlice(cg.fuzz_targets.items[i].name);
        let idx_str = OwnedBytes.init(cg.alloc);
        idx_str.appendFmt("{d}", .{i})?;
        const should_run = filter.len == 0
            || std.mem.eql(u8, filter, name)
            || std.mem.eql(u8, filter, idx_str.asSlice());
        if (should_run) {
            let call = OwnedBytes.init(cg.alloc);
            call.appendFmt("__cp_fuzz_target_{d}(input);", .{i})?;
            cg.writeln(call.asSlice())?;
        }
    }
    cg.writeln("return 0;")?;
    cg.dedent();
    cg.writeln("}")?;
}
