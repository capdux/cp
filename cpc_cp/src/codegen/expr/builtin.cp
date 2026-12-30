// cpc_cp/src/codegen/expr/builtin.cp
// 1:1 lossless port of `cpc/src/codegen/expr/builtin.rs`.
// Lowers CP compiler builtins (`@print`, `@panic`, `@fs_exists`, `@fs_is_dir`,
// `@dot`, `@fma`, `@l2sq`, `@workers`, `@build_profile`, `@cImport`, `@spawn`,
// `@send`, `@receive`, `@reply`, `@http_serve`, `@expect_eq`, `@assertLayout`,
// `@cAbiCheck`, `@import`, `@tagName`, and Zig `@builtins`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { NO_NODE } from "../../span.cp";
import { ExprId, Lit, BinaryOp, ArrowBody } from "../../ast.cp";
import { stripRedundantComptime } from "../zig_escape.cp";
import { Codegen } from "../state.cp";
import { emitStmt } from "../stmt.cp";
import { emitArrowCaptures } from "./call_spawn.cp";
import {
    emitExprToOwned, lowerTemplateStream, escapeZigStringCompat,
} from "./mod.cp";

pub fn emitCurrentCase(cg: *Codegen): RaiiColError!void {
    let case_str = OwnedBytes.init(cg.alloc);
    let i: u32 = 0;
    while (i < cg.indent_level) : (i += 1) {
        case_str.appendSlice("    ")?;
    }
    case_str.appendFmt("{d} => {{\n", .{cg.pc_counter})?;
    case_str.appendSlice(cg.current_case_content.asSlice())?;
    const trimmed = std.mem.trimEnd(u8, cg.current_case_content.asSlice(), " \t\r\n");
    if (cg.is_state_machine
        && !std.mem.endsWith(u8, trimmed, "return;")
        && !std.mem.endsWith(u8, trimmed, "continue;")
        && !std.mem.endsWith(u8, trimmed, "return"))
    {
        let j: u32 = 0;
        while (j < cg.indent_level) : (j += 1) {
            case_str.appendSlice("    ")?;
        }
        if (cg.is_main) {
            case_str.appendSlice("    return;\n")?;
        } else if (cg.is_beam_mode) {
            case_str.appendSlice("    return beam.Beam.makeAtom(ctx.self.env.?, \"ok\");\n")?;
        } else {
            case_str.appendSlice(
                "    if (ctx._parent) |__cp_parent| { schedule(ctx._parent_fn.?, __cp_parent); } return;\n",
            )?;
        }
    }
    let k: u32 = 0;
    while (k < cg.indent_level) : (k += 1) {
        case_str.appendSlice("    ")?;
    }
    case_str.appendSlice("},\n")?;
    cg.cases.push(cg.internStr(case_str.asSlice())?)?;
    cg.current_case_content.clear();
}

pub fn advanceState(cg: *Codegen): RaiiColError!u32 {
    emitCurrentCase(cg)?;
    cg.pc_counter += 1;
    return cg.pc_counter;
}

fn currentAsyncFnName(cg: *Codegen): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(cg.alloc);
    if (!cg.current_class_name.isEmpty()) {
        out.appendSlice(cg.strSlice(cg.current_class_name))?;
        out.appendByte('.')?;
        out.appendSlice(cg.strSlice(cg.current_fn_zig_name))?;
    } else {
        out.appendSlice(cg.strSlice(cg.current_zig_fn_name))?;
    }
    return out;
}

fn isFmaNumLit(cg: *Codegen, eid: ExprId): bool {
    if (eid == NO_NODE) return false;
    switch (cg.pool.getExpr(eid)) {
        .Lit => |l| return switch (l) {
            .Float, .Int => true,
            else => false,
        },
        .Neg => |inner| {
            if (inner == NO_NODE) return false;
            return switch (cg.pool.getExpr(inner)) {
                .Lit => |l| switch (l) {
                    .Float, .Int => true,
                    else => false,
                },
                else => false,
            };
        },
        .Bin => |b| {
            if (b.op != BinaryOp.Sub || b.left == NO_NODE || b.right == NO_NODE) return false;
            const l_zero = switch (cg.pool.getExpr(b.left)) {
                .Lit => |l| switch (l) {
                    .Int => |n| n == 0,
                    else => false,
                },
                else => false,
            };
            const r_num = switch (cg.pool.getExpr(b.right)) {
                .Lit => |l| switch (l) {
                    .Float, .Int => true,
                    else => false,
                },
                else => false,
            };
            return l_zero && r_num;
        },
        else => return false,
    }
}

fn emitPrintLikeArgs(
    cg: *Codegen,
    aids: []const u32,
    out: *OwnedBytes,
): RaiiColError!void {
    out.appendSlice(".{ ")?;
    let idx: usize = 1;
    while (idx < aids.len) : (idx += 1) {
        if (idx > 1) out.appendSlice(", ")?;
        let arg = emitExprToOwned(cg, aids[idx])?;
        out.appendSlice(arg.asSlice())?;
    }
    out.appendSlice(" }")?;
}

fn isFirstArgTypeBuiltin(name: []const u8): bool {
    return std.mem.eql(u8, name, "@as")
        || std.mem.eql(u8, name, "@bitSizeOf")
        || std.mem.eql(u8, name, "@typeInfo")
        || std.mem.eql(u8, name, "@hasDecl")
        || std.mem.eql(u8, name, "@offsetOf")
        || std.mem.eql(u8, name, "@FieldType")
        || std.mem.eql(u8, name, "@Child");
}

pub fn emitExprBuiltin(
    cg: *Codegen,
    expr_id: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    @setEvalBranchQuota(20000);
    if (expr_id == NO_NODE) {
        out.appendByte('0')?;
        return;
    }
    const call = switch (cg.pool.getExpr(expr_id)) {
        .Builtin => |b| b,
        else => {
            out.appendByte('0')?;
            return;
        },
    };
    const name = cg.astStrText(call.name);
    const aids = cg.pool.getIdSlice(call.args);

    if (std.mem.eql(u8, name, "@hash")) {
        if (aids.len == 0) {
            out.appendByte('0')?;
        } else if (aids.len == 1) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_hash_val({s})", .{a0.asSlice()})?;
        } else {
            out.appendSlice("(blk: { var _h: usize = 2166136261; ")?;
            let i: usize = 0;
            while (i < aids.len) : (i += 1) {
                let gen = emitExprToOwned(cg, aids[i])?;
                out.appendFmt("_h = (_h *% 16777619) ^ cp_hash_val({s}); ", .{gen.asSlice()})?;
            }
            out.appendSlice("break :blk _h; })")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@hash_raw")) {
        if (aids.len == 0) {
            out.appendByte('0')?;
        } else {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_hash_raw({s})", .{a0.asSlice()})?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@eql")) {
        if (aids.len == 2) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("cp_eql_val({s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
        } else {
            out.appendSlice("true")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@eql_raw")) {
        if (aids.len == 2) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("cp_eql_raw({s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
        } else {
            out.appendSlice("true")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cmp")) {
        if (aids.len == 2) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("cp_cmp_val({s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
        } else {
            out.appendByte('0')?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cmp_raw")) {
        if (aids.len == 2) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            let a1 = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("cp_cmp_raw({s}, {s})", .{ a0.asSlice(), a1.asSlice() })?;
        } else {
            out.appendByte('0')?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cp_clone")) {
        if (aids.len == 1) {
            let inner = emitExprToOwned(cg, aids[0])?;
            out.appendFmt(
                "(if (comptime @typeInfo(@TypeOf({s})) == .pointer) {s}.* else {s})",
                .{ inner.asSlice(), inner.asSlice(), inner.asSlice() },
            )?;
        } else {
            out.appendSlice("undefined")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cp_default")) {
        if (aids.len == 1) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_default_val({s})", .{a0.asSlice()})?;
        } else {
            out.appendSlice("undefined")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cp_default_raw")) {
        if (aids.len == 1) {
            let a0 = emitExprToOwned(cg, aids[0])?;
            out.appendFmt("cp_default_raw({s})", .{a0.asSlice()})?;
        } else {
            out.appendSlice("undefined")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cp_default_field")) {
        if (aids.len == 2) {
            let ty_expr = emitExprToOwned(cg, aids[0])?;
            let field_lit = emitExprToOwned(cg, aids[1])?;
            out.appendFmt("cp_default_val(@FieldType({s}, {s}))", .{ ty_expr.asSlice(), field_lit.asSlice() })?;
        } else {
            out.appendSlice("undefined")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@not") && aids.len >= 1) {
        let inner = emitExprToOwned(cg, aids[0])?;
        if (cg.is_lib_mode) {
            out.appendFmt("(!{s})", .{inner.asSlice()})?;
        } else {
            out.appendFmt("cp_not({s})", .{inner.asSlice()})?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@print") && aids.len >= 1) {
        if (aids.len == 1) {
            switch (cg.pool.getExpr(aids[0])) {
                .Template => |tid| {
                    let pat = OwnedBytes.init(cg.alloc);
                    let args_str = OwnedBytes.init(cg.alloc);
                    lowerTemplateStream(cg, tid, &pat, &args_str)?;
                    if (args_str.isEmpty()) {
                        out.appendFmt("std.debug.print(\"{s}\\n\", .{{}})", .{pat.asSlice()})?;
                    } else {
                        out.appendFmt("std.debug.print(\"{s}\\n\", .{{ {s}}})", .{ pat.asSlice(), args_str.asSlice() })?;
                    }
                    return;
                },
                else => {},
            }
        }
        let fmt = emitExprToOwned(cg, aids[0])?;
        if (aids.len == 1) {
            out.appendFmt("std.debug.print(\"{{s}}\\n\", .{{ {s} }})", .{fmt.asSlice()})?;
        } else {
            let args_buf = OwnedBytes.init(cg.alloc);
            emitPrintLikeArgs(cg, aids, &args_buf)?;
            out.appendFmt("std.debug.print({s} ++ \"\\n\", {s})", .{ fmt.asSlice(), args_buf.asSlice() })?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@print_err") && aids.len >= 1) {
        if (aids.len == 1) {
            switch (cg.pool.getExpr(aids[0])) {
                .Template => |tid| {
                    let pat = OwnedBytes.init(cg.alloc);
                    let args_str = OwnedBytes.init(cg.alloc);
                    lowerTemplateStream(cg, tid, &pat, &args_str)?;
                    if (args_str.isEmpty()) {
                        out.appendFmt("std.debug.print(\"{s}\\n\", .{{}})", .{pat.asSlice()})?;
                    } else {
                        out.appendFmt("std.debug.print(\"{s}\\n\", .{{ {s}}})", .{ pat.asSlice(), args_str.asSlice() })?;
                    }
                    return;
                },
                else => {},
            }
        }
        let fmt = emitExprToOwned(cg, aids[0])?;
        let args_buf = OwnedBytes.init(cg.alloc);
        emitPrintLikeArgs(cg, aids, &args_buf)?;
        out.appendFmt("std.debug.print({s} ++ \"\\n\", {s})", .{ fmt.asSlice(), args_buf.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@io_write_stdout") && aids.len >= 1) {
        if (aids.len == 1) {
            switch (cg.pool.getExpr(aids[0])) {
                .Template => |tid| {
                    let pat = OwnedBytes.init(cg.alloc);
                    let args_str = OwnedBytes.init(cg.alloc);
                    lowerTemplateStream(cg, tid, &pat, &args_str)?;
                    if (args_str.isEmpty()) {
                        out.appendFmt("(blk: {{ const out = std.io.getStdOut().writer(); try out.print(\"{s}\\n\", .{{}}); break :blk {{}}; }})", .{pat.asSlice()})?;
                    } else {
                        out.appendFmt("(blk: {{ const out = std.io.getStdOut().writer(); try out.print(\"{s}\\n\", .{{ {s}}}); break :blk {{}}; }})", .{ pat.asSlice(), args_str.asSlice() })?;
                    }
                    return;
                },
                else => {},
            }
        }
        let fmt = emitExprToOwned(cg, aids[0])?;
        let args_buf = OwnedBytes.init(cg.alloc);
        emitPrintLikeArgs(cg, aids, &args_buf)?;
        out.appendFmt("(blk: {{ const out = std.io.getStdOut().writer(); try out.print({s} ++ \"\\n\", {s}); break :blk {{}}; }})", .{ fmt.asSlice(), args_buf.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@io_write_stderr") && aids.len >= 1) {
        if (aids.len == 1) {
            switch (cg.pool.getExpr(aids[0])) {
                .Template => |tid| {
                    let pat = OwnedBytes.init(cg.alloc);
                    let args_str = OwnedBytes.init(cg.alloc);
                    lowerTemplateStream(cg, tid, &pat, &args_str)?;
                    if (args_str.isEmpty()) {
                        out.appendFmt("(blk: {{ const err_w = std.io.getStdErr().writer(); try err_w.print(\"{s}\\n\", .{{}}); break :blk {{}}; }})", .{pat.asSlice()})?;
                    } else {
                        out.appendFmt("(blk: {{ const err_w = std.io.getStdErr().writer(); try err_w.print(\"{s}\\n\", .{{ {s}}}); break :blk {{}}; }})", .{ pat.asSlice(), args_str.asSlice() })?;
                    }
                    return;
                },
                else => {},
            }
        }
        let fmt = emitExprToOwned(cg, aids[0])?;
        let args_buf = OwnedBytes.init(cg.alloc);
        emitPrintLikeArgs(cg, aids, &args_buf)?;
        out.appendFmt("(blk: {{ const err_w = std.io.getStdErr().writer(); try err_w.print({s} ++ \"\\n\", {s}); break :blk {{}}; }})", .{ fmt.asSlice(), args_buf.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@io_read_stdin_line")) {
        out.appendSlice("(blk: { var buf: [1024]u8 = undefined; const line = (try std.io.getStdIn().reader().readUntilDelimiterOrEof(&buf, '\\n')) orelse \"\"; break :blk try std.heap.page_allocator.dupe(u8, line); })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@spawn") && aids.len >= 1) {
        let callee_buf = OwnedBytes.init(cg.alloc);
        let captures = OwnedBytes.init(cg.alloc);
        switch (cg.pool.getExpr(aids[0])) {
            .Ident => |id| {
                callee_buf.appendSlice(cg.astIdentText(id))?;
            },
            .Arrow => |aid| {
                emitArrowCaptures(cg, aid, &captures, "Actor @spawn")?;
                let l_name = emitExprToOwned(cg, aids[0])?;
                callee_buf.appendSlice(l_name.asSlice())?;
            },
            else => {
                callee_buf.appendSlice("Unknown")?;
            },
        }
        out.appendFmt(
            "(blk: {{ const arena_ptr = std.heap.page_allocator.create(std.heap.ArenaAllocator) catch unreachable; arena_ptr.* = std.heap.ArenaAllocator.init(std.heap.page_allocator); const sub_ctx = arena_ptr.allocator().create({s}_Context) catch unreachable; sub_ctx.* = undefined; sub_ctx.pc = 0; sub_ctx.arena = arena_ptr; sub_ctx._parent = null; sub_ctx._parent_fn = null; {s} const p = PID{{ .node_id = current_node_id, .local_id = next_local_id }}; next_local_id += 1; sub_ctx._self = p; schedule(@ptrCast(&{s}), @ptrCast(sub_ctx)); break :blk p; }})",
            .{ callee_buf.asSlice(), captures.asSlice(), callee_buf.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_accept_async") && aids.len >= 1) {
        if (!cg.is_state_machine) {
            out.appendByte('0')?;
            return;
        }
        let handle = emitExprToOwned(cg, aids[0])?;
        const next_pc = cg.pc_counter + 1;
        let cur_fn = currentAsyncFnName(cg)?;
        if (cg.is_beam_mode) {
            cg.writeToCase("unreachable;")?;
        } else {
            let logic = OwnedBytes.init(cg.alloc);
            logic.appendFmt(
                "const h: std.posix.fd_t = @intCast({s}); const rc = std.os.linux.accept4(h, null, null, std.posix.SOCK.NONBLOCK | std.posix.SOCK.CLOEXEC); const err = std.posix.errno(rc); if (err == .SUCCESS) {{ ctx.received_msg = .{{ .int = @intCast(rc) }}; ctx.pc = {d}; continue; }} else if (err == .AGAIN or err == .WOULDBLOCK) {{ register_fd(h, @ptrCast(&{s}), @ptrCast(ctx), std.posix.POLL.IN); return; }} else {{ schedule(@ptrCast(&{s}), @ptrCast(ctx)); return; }}",
                .{ handle.asSlice(), next_pc, cur_fn.asSlice(), cur_fn.asSlice() },
            )?;
            cg.writeToCase(logic.asSlice())?;
        }
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.int")?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_read_async") && aids.len >= 1) {
        if (!cg.is_state_machine) {
            out.appendByte('0')?;
            return;
        }
        let handle = emitExprToOwned(cg, aids[0])?;
        const next_pc = cg.pc_counter + 1;
        let cur_fn = currentAsyncFnName(cg)?;
        if (cg.is_beam_mode) {
            cg.writeToCase("unreachable;")?;
        } else {
            let logic = OwnedBytes.init(cg.alloc);
            logic.appendFmt(
                "const h: std.posix.fd_t = @intCast({s}); var buf = ctx.arena.?.allocator().alloc(u8, 4096) catch unreachable; if (std.posix.read(h, buf)) |bytes_read| {{ if (bytes_read > 0) {{ ctx.received_msg = .{{ .string = buf[0..bytes_read] }}; ctx.pc = {d}; continue; }} else {{ schedule(@ptrCast(&{s}), @ptrCast(ctx)); return; }} }} else |err| switch (err) {{ error.WouldBlock => {{ register_fd(h, @ptrCast(&{s}), @ptrCast(ctx), std.posix.POLL.IN); return; }}, else => {{ schedule(@ptrCast(&{s}), @ptrCast(ctx)); return; }}, }}",
                .{ handle.asSlice(), next_pc, cur_fn.asSlice(), cur_fn.asSlice(), cur_fn.asSlice() },
            )?;
            cg.writeToCase(logic.asSlice())?;
        }
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.string")?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_write_async") && aids.len >= 2) {
        if (!cg.is_state_machine) {
            out.appendByte('0')?;
            return;
        }
        let handle = emitExprToOwned(cg, aids[0])?;
        let data = emitExprToOwned(cg, aids[1])?;
        const next_pc = cg.pc_counter + 1;
        let cur_fn = currentAsyncFnName(cg)?;
        if (cg.is_beam_mode) {
            cg.writeToCase("unreachable;")?;
        } else {
            let logic = OwnedBytes.init(cg.alloc);
            logic.appendFmt(
                "const h: std.posix.fd_t = @intCast({s}); const data_slice: []const u8 = {s}; const rc = std.os.linux.write(h, data_slice.ptr, data_slice.len); const err = std.posix.errno(rc); if (err == .SUCCESS) {{ ctx.received_msg = .{{ .int = @intCast(rc) }}; ctx.pc = {d}; continue; }} else if (err == .AGAIN or err == .WOULDBLOCK) {{ register_fd(h, @ptrCast(&{s}), @ptrCast(ctx), std.posix.POLL.OUT); return; }} else {{ schedule(@ptrCast(&{s}), @ptrCast(ctx)); return; }}",
                .{ handle.asSlice(), data.asSlice(), next_pc, cur_fn.asSlice(), cur_fn.asSlice() },
            )?;
            cg.writeToCase(logic.asSlice())?;
        }
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.int")?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_read_async") && aids.len >= 1) {
        if (!cg.is_state_machine) {
            out.appendByte('0')?;
            return;
        }
        let path = emitExprToOwned(cg, aids[0])?;
        const next_pc = cg.pc_counter + 1;
        let logic = OwnedBytes.init(cg.alloc);
        if (cg.is_beam_mode) {
            logic.appendFmt(
                "const io_msg = try beam.Beam.makeFastMessage(ctx.self.env.?, 99990001, @intFromEnum(beam.SystemAction.FS_READ), {s}); ctx.pc = {d}; const ctx_bin = try beam.Beam.makeBinary(ctx.self.env.?, std.mem.asBytes(ctx)); return beam.Beam.makeTuple(ctx.self.env.?, &[_]beam.Term{{ beam.Beam.makeAtom(ctx.self.env.?, \"yield\"), io_msg, ctx_bin }});",
                .{ path.asSlice(), next_pc },
            )?;
        } else {
            let rt_io = cg.rtSym("global_io")?;
            logic.appendFmt(
                "const f = @import(\"std\").Io.Dir.openFile(.cwd(), {s}, {s}, .{{}}) catch unreachable; defer @import(\"std\").Io.File.close(f, {s}); const stat = @import(\"std\").Io.File.stat(f, {s}) catch unreachable; const data = ctx.arena.?.allocator().alloc(u8, @intCast(stat.size)) catch unreachable; _ = @import(\"std\").Io.File.readPositionalAll(f, {s}, data, 0) catch unreachable; ctx.received_msg = .{{ .string = data }}; ctx.pc = {d}; continue;",
                .{ rt_io.asSlice(), path.asSlice(), rt_io.asSlice(), rt_io.asSlice(), rt_io.asSlice(), next_pc },
            )?;
        }
        cg.writeToCase(logic.asSlice())?;
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.string")?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_listen") && aids.len >= 1) {
        let port = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const addr = @import(\"std\").Io.net.IpAddress.parse(\"127.0.0.1\", @intCast({s})) catch unreachable; const _server = addr.listen({s}, .{{}}) catch unreachable; break :blk @as(i32, @intCast(_server.socket.handle)); }})",
            .{ port.asSlice(), rt_io.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_close") && aids.len >= 1) {
        let handle = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{ const h: std.posix.fd_t = @intCast({s}); _ = @import(\"std\").os.linux.close(h); break :blk {{}}; }})",
            .{handle.asSlice()},
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@yield_to_beam") && aids.len >= 2) {
        if (!cg.is_state_machine || !cg.is_beam_mode) {
            out.appendByte('0')?;
            return;
        }
        let action_id = emitExprToOwned(cg, aids[0])?;
        let payload = emitExprToOwned(cg, aids[1])?;
        const next_pc = cg.pc_counter + 1;
        let logic = OwnedBytes.init(cg.alloc);
        logic.appendFmt(
            "const io_msg = try beam.Beam.makeFastMessage(ctx.self.env.?, 99990001, @intCast({s}), {s}); ctx.pc = {d}; const ctx_bin = try beam.Beam.makeBinary(ctx.self.env.?, std.mem.asBytes(ctx)); return beam.Beam.makeTuple(ctx.self.env.?, &[_]beam.Term{{ beam.Beam.makeAtom(ctx.self.env.?, \"yield\"), io_msg, ctx_bin }});",
            .{ action_id.asSlice(), payload.asSlice(), next_pc },
        )?;
        cg.writeToCase(logic.asSlice())?;
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.string")?;
        return;
    }
    if (std.mem.eql(u8, name, "@http_fetch") && aids.len >= 1) {
        if (!cg.is_state_machine) {
            out.appendByte('0')?;
            return;
        }
        let url = emitExprToOwned(cg, aids[0])?;
        const next_pc = cg.pc_counter + 1;
        let logic = OwnedBytes.init(cg.alloc);
        if (cg.is_beam_mode) {
            logic.appendFmt(
                "const payload_bin = try beam.Beam.makeBinary(ctx.self.env.?, {s}); const io_msg = try beam.Beam.makeFastMessage(ctx.self.env.?, 99990001, @intFromEnum(beam.SystemAction.HTTP_FETCH), payload_bin); ctx.pc = {d}; const ctx_bin = try beam.Beam.makeBinary(ctx.self.env.?, std.mem.asBytes(ctx)); return beam.Beam.makeTuple(ctx.self.env.?, &[_]beam.Term{{ beam.Beam.makeAtom(ctx.self.env.?, \"yield\"), io_msg, ctx_bin }});",
                .{ url.asSlice(), next_pc },
            )?;
        } else {
            logic.appendFmt(
                "ctx.received_msg = .{{ .string = \"Mock HTTP Res\" }}; ctx.pc = {d}; continue;",
                .{next_pc},
            )?;
        }
        cg.writeToCase(logic.asSlice())?;
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?.string")?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_write_file") && aids.len >= 2) {
        let p = emitExprToOwned(cg, aids[0])?;
        let d = emitExprToOwned(cg, aids[1])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const file_out = @import(\"std\").Io.Dir.createFile(.cwd(), {s}, {s}, .{{}}) catch unreachable; defer @import(\"std\").Io.File.close(file_out, {s}); @import(\"std\").Io.File.writeStreamingAll(file_out, {s}, {s}) catch unreachable; break :blk {{}}; }})",
            .{ rt_io.asSlice(), p.asSlice(), rt_io.asSlice(), rt_io.asSlice(), d.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_mkdir") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ @import(\"std\").Io.Dir.createDirPath(.cwd(), {s}, {s}) catch unreachable; break :blk {{}}; }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_stat_size") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const stat = @import(\"std\").Io.Dir.statFile(.cwd(), {s}, {s}, .{{}}) catch unreachable; break :blk @as(i32, @intCast(stat.size)); }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_is_dir") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const is_dir = if (@import(\"std\").Io.Dir.statFile(.cwd(), {s}, {s}, .{{}})) |stat| stat.kind == .directory else |_| false; break :blk is_dir; }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_remove") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ @import(\"std\").Io.Dir.deleteFile(.cwd(), {s}, {s}) catch unreachable; break :blk {{}}; }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_rmdir") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ @import(\"std\").Io.Dir.deleteDir(.cwd(), {s}, {s}) catch unreachable; break :blk {{}}; }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_rename") && aids.len >= 2) {
        let old_p = emitExprToOwned(cg, aids[0])?;
        let new_p = emitExprToOwned(cg, aids[1])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ @import(\"std\").Io.Dir.rename(.cwd(), {s}, .cwd(), {s}, {s}) catch unreachable; break :blk {{}}; }})",
            .{ old_p.asSlice(), new_p.asSlice(), rt_io.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_copy_file") && aids.len >= 2) {
        let src = emitExprToOwned(cg, aids[0])?;
        let dest = emitExprToOwned(cg, aids[1])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ @import(\"std\").Io.Dir.copyFile(.cwd(), {s}, .cwd(), {s}, {s}, .{{}}) catch unreachable; break :blk {{}}; }})",
            .{ src.asSlice(), dest.asSlice(), rt_io.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_exists") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const is_exists = if (@import(\"std\").Io.Dir.statFile(.cwd(), {s}, {s}, .{{}})) |_| true else |_| false; break :blk is_exists; }})",
            .{ rt_io.asSlice(), p.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@fs_read_file") && aids.len >= 1) {
        let p = emitExprToOwned(cg, aids[0])?;
        let rt_io = cg.rtSym("global_io")?;
        out.appendFmt(
            "(blk: {{ const file_in = @import(\"std\").Io.Dir.openFile(.cwd(), {s}, {s}, .{{}}) catch unreachable; defer @import(\"std\").Io.File.close(file_in, {s}); const stat = @import(\"std\").Io.File.stat(file_in, {s}) catch unreachable; const data = std.heap.page_allocator.alloc(u8, @intCast(stat.size)) catch unreachable; _ = @import(\"std\").Io.File.readPositionalAll(file_in, {s}, data, 0) catch unreachable; break :blk data; }})",
            .{ rt_io.asSlice(), p.asSlice(), rt_io.asSlice(), rt_io.asSlice(), rt_io.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@crypto_uuid")) {
        const allocator: []const u8 = if (cg.is_state_machine) "ctx.arena.?.allocator()" else "std.heap.page_allocator";
        out.appendFmt(
            "(blk: {{ var uuid: [16]u8 = undefined; _ = @import(\"std\").os.linux.getrandom(&uuid, 16, 0); uuid[6] = (uuid[6] & 0x0f) | 0x40; uuid[8] = (uuid[8] & 0x3f) | 0x80; const s = @import(\"std\").fmt.allocPrint({s}, \"{{x:0>2}}{{x:0>2}}{{x:0>2}}{{x:0>2}}-{{x:0>2}}{{x:0>2}}-{{x:0>2}}{{x:0>2}}-{{x:0>2}}{{x:0>2}}-{{x:0>2}}{{x:0>2}}{{x:0>2}}{{x:0>2}}{{x:0>2}}{{x:0>2}}\", .{{ uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7], uuid[8], uuid[9], uuid[10], uuid[11], uuid[12], uuid[13], uuid[14], uuid[15] }}) catch unreachable; break :blk s; }})",
            .{allocator},
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@crypto_hash") && aids.len >= 1) {
        const allocator: []const u8 = if (cg.is_state_machine) "ctx.arena.?.allocator()" else "std.heap.page_allocator";
        let data = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{ var out: [32]u8 = undefined; @import(\"std\").crypto.hash.sha2.Sha256.hash({s}, &out, .{{}}); const hex = @import(\"std\").fmt.bytesToHex(out, .lower); const hex_str = {s}.dupe(u8, &hex) catch unreachable; break :blk hex_str; }})",
            .{ data.asSlice(), allocator },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_connect")) {
        out.appendSlice("(blk: { break :blk 1; })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@net_send")) {
        out.appendSlice("(blk: { break :blk {}; })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@worker_spawn") && aids.len >= 1) {
        let entry = emitExprToOwned(cg, aids[0])?;
        let rt_next_wid = cg.rtSym("global_next_worker_id")?;
        let rt_cur_nid = cg.rtSym("current_node_id")?;
        let rt_next_lid = cg.rtSym("next_local_id")?;
        let rt_q_len = cg.rtSym("queue_len")?;
        let rt_tq = cg.rtSym("get_task_queue")?;
        let rt_active_fds = cg.rtSym("active_fds")?;
        let rt_wait_cnt = cg.rtSym("waiting_count")?;
        let rt_poll_fds = cg.rtSym("get_poll_fds")?;
        let rt_fd_run = cg.rtSym("get_fd_to_run")?;
        let rt_fd_ctx = cg.rtSym("get_fd_to_ctx")?;
        out.appendFmt(
            "(blk: {{ const wid = {s}.fetchAdd(1, .monotonic); const _Runner = struct {{ pub fn run(w_id: u32) void {{ {s} = w_id; {s} = 2; const worker_ctx = std.heap.page_allocator.create({s}_Context) catch unreachable; worker_ctx.* = undefined; worker_ctx.pc = 0; worker_ctx._self = PID{{ .node_id = w_id, .local_id = 1 }}; worker_ctx.arena = null; worker_ctx._parent = null; worker_ctx._parent_fn = null; worker_ctx.received_msg = null; worker_ctx.received_sender = null; schedule(@ptrCast(&{s}), @ptrCast(worker_ctx)); while (true) {{ drain_cross_thread_mailbox(); while ({s} > 0) {{ const __tq = {s}(); const task = __tq[0]; for (__tq[1..{s}], 0..) |t, j| {{ __tq[j] = t; }} {s} -= 1; task.run(task.ctx) catch unreachable; }} drain_cross_thread_mailbox(); if ({s} == 0 and {s} == 0 and {s} == 0) break; if ({s} == 0 and {s} > 0 and {s} == 0) {{ const ts = std.os.linux.timespec{{ .sec = 0, .nsec = 500_000 }}; _ = std.os.linux.nanosleep(&ts, null); }} if ({s} > 0) {{ const __pfds = {s}(); const __frun = {s}(); const __fctx = {s}(); const ready_count = std.posix.poll(__pfds[0..{s}], 10) catch 0; if (ready_count > 0) {{ var i: usize = 0; while (i < {s}) {{ if (__pfds[i].revents != 0) {{ schedule(__frun[i], __fctx[i]); __pfds[i] = __pfds[{s} - 1]; __fctx[i] = __fctx[{s} - 1]; __frun[i] = __frun[{s} - 1]; {s} -= 1; }} else {{ i += 1; }} }} }} }} }} }} }}; const _t = @import(\"std\").Thread.spawn(.{{}}, _Runner.run, .{{wid}}) catch unreachable; _t.detach(); break :blk PID{{ .node_id = wid, .local_id = 1 }}; }})",
            .{
                rt_next_wid.asSlice(), rt_cur_nid.asSlice(), rt_next_lid.asSlice(),
                entry.asSlice(), entry.asSlice(),
                rt_q_len.asSlice(), rt_tq.asSlice(), rt_q_len.asSlice(), rt_q_len.asSlice(),
                rt_active_fds.asSlice(), rt_q_len.asSlice(), rt_wait_cnt.asSlice(),
                rt_q_len.asSlice(), rt_wait_cnt.asSlice(), rt_active_fds.asSlice(),
                rt_active_fds.asSlice(), rt_poll_fds.asSlice(), rt_fd_run.asSlice(), rt_fd_ctx.asSlice(),
                rt_active_fds.asSlice(), rt_active_fds.asSlice(),
                rt_active_fds.asSlice(), rt_active_fds.asSlice(), rt_active_fds.asSlice(), rt_active_fds.asSlice(),
            },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@create_pending_task")) {
        out.appendSlice("(blk: { const task_ptr = std.heap.page_allocator.create(CpTask) catch unreachable; task_ptr.* = .{}; break :blk task_ptr; })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@complete_task") && aids.len >= 2) {
        let task = emitExprToOwned(cg, aids[0])?;
        let val = emitExprToOwned(cg, aids[1])?;
        out.appendFmt(
            "(blk: {{ const __cp_target_task: *CpTask = @ptrCast(@alignCast({s})); __cp_target_task.lock.acquire(); __cp_target_task.state = 2; __cp_target_task.base.await_result = cp_message_from({s}); const __jb = __cp_target_task.join_barrier; const __j_idx = __cp_target_task.join_idx; const __w_ctx_opt = __cp_target_task.waiter_ctx; const __w_fn_opt = __cp_target_task.waiter_fn; __cp_target_task.waiter_ctx = null; __cp_target_task.waiter_fn = null; const __res = __cp_target_task.base.await_result; __cp_target_task.lock.release(); if (__jb) |b| {{ b.on_task_done(__j_idx, __res orelse Message{{ .string = \"\" }}); }} if (__w_ctx_opt) |w_ctx| {{ const w_fn = __w_fn_opt.?; const base_waiter: *BaseContext = @ptrCast(@alignCast(w_ctx)); base_waiter.await_result = __res; schedule(w_fn, w_ctx); }} break :blk {{}}; }})",
            .{ task.asSlice(), val.asSlice() },
        )?;
        return;
    }
    if ((std.mem.eql(u8, name, "@send") || std.mem.eql(u8, name, "@reply")) && aids.len >= 2) {
        let target = emitExprToOwned(cg, aids[0])?;
        let msg = emitExprToOwned(cg, aids[1])?;
        if (cg.is_state_machine) {
            out.appendFmt("cp_send(ctx._self, {s}, cp_message_from({s}))", .{ target.asSlice(), msg.asSlice() })?;
        } else {
            let rt_nid = cg.rtSym("current_node_id")?;
            out.appendFmt(
                "cp_send(PID{{ .node_id = {s}, .local_id = 1 }}, {s}, cp_message_from({s}))",
                .{ rt_nid.asSlice(), target.asSlice(), msg.asSlice() },
            )?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@self")) {
        if (cg.is_state_machine) {
            out.appendSlice("ctx._self")?;
        } else {
            let rt_nid = cg.rtSym("current_node_id")?;
            out.appendFmt("PID{{ .node_id = {s}, .local_id = 1 }}", .{rt_nid.asSlice()})?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@sender")) {
        if (cg.is_state_machine) {
            out.appendSlice("ctx.received_sender.?")?;
        } else {
            out.appendSlice("PID{ .node_id = 0, .local_id = 0 }")?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@workers")) {
        out.appendSlice("@as([]const u8, \"")?;
        escapeZigStringCompat(cg.strSlice(cg.resolved_workers_spec), out)?;
        out.appendSlice("\")")?;
        return;
    }
    if (std.mem.eql(u8, name, "@build_profile")) {
        out.appendSlice("@as([]const u8, \"")?;
        escapeZigStringCompat(cg.strSlice(cg.build_profile), out)?;
        out.appendSlice("\")")?;
        return;
    }
    if (std.mem.eql(u8, name, "@http_serve") && aids.len >= 1) {
        emitHttpServe(cg, aids[0], out)?;
        return;
    }
    if (std.mem.eql(u8, name, "@receive")) {
        if (!cg.is_state_machine) {
            out.appendSlice("null")?;
            return;
        }
        const check_pc = cg.pc_counter + 1;
        let step1 = OwnedBytes.init(cg.alloc);
        step1.appendFmt("ctx.pc = {d}; continue;", .{check_pc})?;
        cg.writeToCase(step1.asSlice())?;
        * = advanceState(cg)?;
        const resume_pc = check_pc + 1;
        let logic = OwnedBytes.init(cg.alloc);
        if (cg.is_beam_mode) {
            logic.appendFmt(
                "ctx.pc = {d}; const ctx_bin = try beam.Beam.makeBinary(ctx.self.env.?, std.mem.asBytes(ctx)); return beam.Beam.makeTuple(ctx.self.env.?, &[_]beam.Term{{ beam.Beam.makeAtom(ctx.self.env.?, \"yield\"), beam.Beam.makeAtom(ctx.self.env.?, \"receive\"), ctx_bin }});",
                .{resume_pc},
            )?;
        } else {
            let rt_mb = cg.rtSym("get_local_mailboxes")?;
            let rt_wa = cg.rtSym("get_waiting_actors")?;
            let rt_wf = cg.rtSym("get_waiting_actor_fns")?;
            let rt_wc = cg.rtSym("waiting_count")?;
            logic.appendFmt(
                "if ({s}()[ctx._self.local_id % 1024].pop()) |item| {{ ctx.received_msg = item.msg; ctx.received_sender = item.sender; ctx.pc = {d}; continue; }} else {{ ctx.received_msg = null; ctx.received_sender = null; {s}()[ctx._self.local_id % 1024] = ctx; {s}()[ctx._self.local_id % 1024] = @ptrCast(&{s}); {s} += 1; ctx.pc = {d}; return; }}",
                .{
                    rt_mb.asSlice(), resume_pc, rt_wa.asSlice(), rt_wf.asSlice(),
                    cg.strSlice(cg.current_zig_fn_name), rt_wc.asSlice(), check_pc,
                },
            )?;
        }
        cg.writeToCase(logic.asSlice())?;
        * = advanceState(cg)?;
        out.appendSlice("ctx.received_msg.?")?;
        return;
    }
    if (std.mem.eql(u8, name, "@alloc") && aids.len >= 1) {
        let s = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{ const __alloc_res = {s}.alloc(u8, {s}) catch unreachable; break :blk __alloc_res.ptr; }})",
            .{ cg.currentAllocator(), s.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@free")) {
        out.appendSlice("(blk: { break :blk {}; })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@expect_eq") && aids.len == 2) {
        let a = emitExprToOwned(cg, aids[0])?;
        let b = emitExprToOwned(cg, aids[1])?;
        let rt_fail = cg.rtSym("__cap_test_failed")?;
        let rt_cp_eq = cg.rtSym("cp_eq")?;
        out.appendFmt(
            "(blk: {{ const _a = {s}; const _b = {s}; const is_eq = {s}(_a, _b); if (!is_eq) {{ @import(\"std\").debug.print(\"\\n    ❌ Assertion Failed!\\n    Expected: {{any}}\\n    Got:      {{any}}\\n\", .{{ _b, _a }}); {s} += 1; return error.TestFailed; }} break :blk {{}}; }})",
            .{ a.asSlice(), b.asSlice(), rt_cp_eq.asSlice(), rt_fail.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@test") && aids.len == 2) {
        let tn = emitExprToOwned(cg, aids[0])?;
        let lam = emitExprToOwned(cg, aids[1])?;
        out.appendFmt("(blk: {{ _ = {s}; _ = {s}; break :blk {{}}; }})", .{ tn.asSlice(), lam.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@get_arena") || std.mem.eql(u8, name, "@arena")) {
        out.appendFmt("(blk: {{ break :blk {s}; }})", .{cg.currentAllocator()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@shared_tensor_init")) {
        out.appendSlice("(blk: { break :blk 0; })")?;
        return;
    }
    if (std.mem.eql(u8, name, "@json_parse") && aids.len >= 1) {
        let json_str = emitExprToOwned(cg, aids[0])?;
        let type_name: []const u8 = "std.json.Value";
        if (aids.len > 1) {
            switch (cg.pool.getExpr(aids[1])) {
                .Ident => |id| {
                    type_name = cg.astIdentText(id);
                },
                else => {},
            }
        }
        if (std.mem.eql(u8, type_name, "std.json.Value")) {
            out.appendFmt(
                "(blk: {{ const parsed = try @import(\"std\").json.parseFromSlice(std.json.Value, std.heap.page_allocator, {s}, .{{ .ignore_unknown_fields = true }}); break :blk parsed.value; }})",
                .{json_str.asSlice()},
            )?;
        } else {
            out.appendFmt(
                "(blk: {{ const parsed = try @import(\"std\").json.parseFromSlice({s}, std.heap.page_allocator, {s}, .{{ .ignore_unknown_fields = true }}); const json_ptr = try std.heap.page_allocator.create({s}); json_ptr.* = parsed.value; break :blk json_ptr; }})",
                .{ type_name, json_str.asSlice(), type_name },
            )?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@json_stringify") && aids.len >= 1) {
        let obj = emitExprToOwned(cg, aids[0])?;
        out.appendFmt(
            "(blk: {{ break :blk try @import(\"std\").fmt.allocPrint(std.heap.page_allocator, \"{{f}}\", .{{@import(\"std\").json.fmt({s}.*, .{{}})}}); }})",
            .{obj.asSlice()},
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@compileError") && aids.len >= 1) {
        let msg = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@compileError({s})", .{msg.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@comptime") && aids.len == 1) {
        let e = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("comptime ({s})", .{e.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@compileLog")) {
        out.appendSlice("@compileLog(")?;
        let i: usize = 0;
        while (i < aids.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            let a = emitExprToOwned(cg, aids[i])?;
            out.appendSlice(a.asSlice())?;
        }
        out.appendByte(')')?;
        return;
    }
    if (std.mem.eql(u8, name, "@typeOf") && aids.len >= 1) {
        let val = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@TypeOf({s})", .{val.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@typeName") && aids.len >= 1) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt("@typeName({s})", .{t.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@fieldsOf") && aids.len >= 1) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt("@typeInfo({s}).@\"struct\".fields", .{t.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@field") && aids.len >= 2) {
        let obj = emitExprToOwned(cg, aids[0])?;
        let f_raw = emitExprToOwned(cg, aids[1])?;
        let f = stripRedundantComptime(cg.alloc, f_raw.asSlice())?;
        out.appendFmt("@field({s}, {s})", .{ obj.asSlice(), f.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@hasField") && aids.len >= 2) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        let f_raw = emitExprToOwned(cg, aids[1])?;
        let f = stripRedundantComptime(cg.alloc, f_raw.asSlice())?;
        out.appendFmt("@hasField({s}, {s})", .{ t.asSlice(), f.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@sizeOf") && aids.len >= 1) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt("@sizeOf({s})", .{t.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@fma") && aids.len == 3) {
        let a = emitExprToOwned(cg, aids[0])?;
        let b = emitExprToOwned(cg, aids[1])?;
        let c = emitExprToOwned(cg, aids[2])?;
        if (isFmaNumLit(cg, aids[0]) && isFmaNumLit(cg, aids[1]) && isFmaNumLit(cg, aids[2])) {
            out.appendFmt("@mulAdd(f64, {s}, {s}, {s})", .{ a.asSlice(), b.asSlice(), c.asSlice() })?;
        } else {
            out.appendFmt(
                "@mulAdd(@TypeOf({s}, {s}, {s}), {s}, {s}, {s})",
                .{ a.asSlice(), b.asSlice(), c.asSlice(), a.asSlice(), b.asSlice(), c.asSlice() },
            )?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@dot") && aids.len == 2) {
        let a = emitExprToOwned(cg, aids[0])?;
        let b = emitExprToOwned(cg, aids[1])?;
        out.appendFmt("__cp_simd_dot({s}, {s})", .{ a.asSlice(), b.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@l2sq") && aids.len == 2) {
        let a = emitExprToOwned(cg, aids[0])?;
        let b = emitExprToOwned(cg, aids[1])?;
        out.appendFmt("__cp_simd_l2sq({s}, {s})", .{ a.asSlice(), b.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@splitAtMut") && aids.len == 2) {
        let s = emitExprToOwned(cg, aids[0])?;
        let mid = emitExprToOwned(cg, aids[1])?;
        out.appendFmt("__cp_split_at_mut({s}, {s})", .{ s.asSlice(), mid.asSlice() })?;
        return;
    }
    if (std.mem.eql(u8, name, "@alignOf") && aids.len >= 1) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt("@alignOf({s})", .{t.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@assertLayout") && (aids.len == 2 || aids.len == 3)) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let t = emitExprToOwned(cg, aids[0])?;
        cg.in_type_expr_ctx = saved;
        let exp_size = emitExprToOwned(cg, aids[1])?;
        if (aids.len == 3) {
            let exp_align = emitExprToOwned(cg, aids[2])?;
            out.appendFmt(
                "comptime {{ if (@sizeOf({s}) != {s}) @compileError(\"ABI size mismatch for {s}: expected {s}\"); if (@alignOf({s}) != {s}) @compileError(\"ABI align mismatch for {s}: expected {s}\"); }}",
                .{
                    t.asSlice(), exp_size.asSlice(), t.asSlice(), exp_size.asSlice(),
                    t.asSlice(), exp_align.asSlice(), t.asSlice(), exp_align.asSlice(),
                },
            )?;
        } else {
            out.appendFmt(
                "comptime {{ if (@sizeOf({s}) != {s}) @compileError(\"ABI size mismatch for {s}: expected {s}\"); }}",
                .{ t.asSlice(), exp_size.asSlice(), t.asSlice(), exp_size.asSlice() },
            )?;
        }
        return;
    }
    if (std.mem.eql(u8, name, "@cAbiCheck") && aids.len == 2) {
        const saved = cg.in_type_expr_ctx;
        cg.in_type_expr_ctx = true;
        let local_t = emitExprToOwned(cg, aids[0])?;
        let c_t = emitExprToOwned(cg, aids[1])?;
        cg.in_type_expr_ctx = saved;
        out.appendFmt(
            "comptime {{ if (@sizeOf({s}) != @sizeOf({s}) or @alignOf({s}) != @alignOf({s})) @compileError(\"Cross-language @c FFI ABI layout mismatch between {s} and {s}\"); }}",
            .{ local_t.asSlice(), c_t.asSlice(), local_t.asSlice(), c_t.asSlice(), local_t.asSlice(), c_t.asSlice() },
        )?;
        return;
    }
    if (std.mem.eql(u8, name, "@import") && aids.len == 1) {
        switch (cg.pool.getExpr(aids[0])) {
            .Lit => |l| {
                switch (l) {
                    .Str => |sr| {
                        const src = cg.astStrText(sr);
                        if (std.mem.eql(u8, src, "cap") || std.mem.eql(u8, src, "cap:core")) {
                            if (cg.modular_mode) {
                                if (std.mem.eql(u8, cg.strSlice(cg.modular_runtime_import), "__cap_hub_rt")) {
                                    out.appendSlice("__cap_hub")?;
                                    return;
                                }
                                if (cg.single_file_cap_submod) {
                                    out.appendSlice("@import(\"./index.zig\")")?;
                                    return;
                                }
                                if (mapped := cg.modular_import_map.get(src)) {
                                    out.appendFmt("@import(\"{s}\")", .{cg.strSlice(mapped)})?;
                                    return;
                                }
                            } else {
                                out.appendSlice("__cap_hub")?;
                                return;
                            }
                        } else if (cg.modular_mode) {
                            if (mapped := cg.modular_import_map.get(src)) {
                                out.appendFmt("@import(\"{s}\")", .{cg.strSlice(mapped)})?;
                                return;
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        let a0 = emitExprToOwned(cg, aids[0])?;
        out.appendFmt("@import({s})", .{a0.asSlice()})?;
        return;
    }
    if (std.mem.eql(u8, name, "@tagName") && aids.len == 1) {
        let arg = emitExprToOwned(cg, aids[0])?;
        if (local_ty := cg.getLocalZigType(arg.asSlice())) {
            if (local_ty.len > 0 && local_ty[0] == '*' && !std.mem.startsWith(u8, local_ty, "[*")) {
                out.appendFmt("@tagName({s}.*)", .{arg.asSlice()})?;
                return;
            }
            if (!std.mem.eql(u8, local_ty, "anytype")) {
                out.appendFmt("@tagName({s})", .{arg.asSlice()})?;
                return;
            }
        }
        out.appendFmt(
            "@tagName(if (comptime @typeInfo(@TypeOf({s})) == .pointer) {s}.* else {s})",
            .{ arg.asSlice(), arg.asSlice(), arg.asSlice() },
        )?;
        return;
    }

    // Generic Zig `@builtin(...)` (including `@panic`, `@cImport`, `@as`, etc.)
    const first_is_ty = isFirstArgTypeBuiltin(name);
    out.appendSlice(name)?;
    out.appendByte('(')?;
    let idx: usize = 0;
    while (idx < aids.len) : (idx += 1) {
        if (idx > 0) out.appendSlice(", ")?;
        if (idx == 0 && first_is_ty) {
            const saved = cg.in_type_expr_ctx;
            cg.in_type_expr_ctx = true;
            let a = emitExprToOwned(cg, aids[idx])?;
            cg.in_type_expr_ctx = saved;
            out.appendSlice(a.asSlice())?;
        } else {
            let a = emitExprToOwned(cg, aids[idx])?;
            out.appendSlice(a.asSlice())?;
        }
    }
    out.appendByte(')')?;
}

pub fn emitHttpServe(
    cg: *Codegen,
    call_arg: ExprId,
    out: *OwnedBytes,
): RaiiColError!void {
    let port_buf = OwnedBytes.fromSlice(cg.alloc, "3000")?;
    let fetch_buf = OwnedBytes.init(cg.alloc);

    if (call_arg != NO_NODE) {
        switch (cg.pool.getExpr(call_arg)) {
            .Object => |fields| {
                const fids = cg.pool.getIdSlice(fields);
                let i: usize = 0;
                while (i < fids.len) : (i += 1) {
                    const f = cg.pool.getObjectField(fids[i]);
                    if (key := f.key) {
                        const ksym = cg.astIdentText(key);
                        if (std.mem.eql(u8, ksym, "port")) {
                            port_buf.clear();
                            let pv = emitExprToOwned(cg, f.val)?;
                            port_buf.appendSlice(pv.asSlice())?;
                        } else if (std.mem.eql(u8, ksym, "fetch")) {
                            switch (cg.pool.getExpr(f.val)) {
                                .Ident => |id| {
                                    fetch_buf.clear();
                                    fetch_buf.appendSlice(cg.astIdentText(id))?;
                                },
                                .Arrow => |aid| {
                                    const arrow = cg.pool.getArrowExpr(aid);
                                    const hid = cg.nextLambda();
                                    let hname = OwnedBytes.init(cg.alloc);
                                    hname.appendFmt("http_handler_{d}", .{hid})?;

                                    let param_name: []const u8 = "req";
                                    const pids = cg.pool.getIdSlice(arrow.params);
                                    if (pids.len > 0) {
                                        switch (cg.pool.getPattern(pids[0])) {
                                            .Ident => |pid| {
                                                param_name = cg.astIdentText(pid);
                                            },
                                            else => {},
                                        }
                                    }

                                    let handler_out = OwnedBytes.init(cg.alloc);
                                    handler_out.appendFmt(
                                        "pub fn {s}({s}: *Request) *Response {{\n    _ = &{s};\n",
                                        .{ hname.asSlice(), param_name, param_name },
                                    )?;

                                    const saved_sm = cg.is_state_machine;
                                    const saved_fn = cg.current_zig_fn_name;
                                    cg.is_state_machine = false;
                                    cg.current_zig_fn_name = cg.internStr(hname.asSlice())?;
                                    cg.pushScope()?;
                                    cg.setLocalZigType(param_name, "*Request")?;

                                    switch (arrow.body) {
                                        .Expr => |e| {
                                            let ret = emitExprToOwned(cg, e)?;
                                            handler_out.appendFmt("    return {s};\n", .{ret.asSlice()})?;
                                        },
                                        .Block => |b| {
                                            const case_start = cg.current_case_content.content.len;
                                            const case_nl = cg.current_case_content.newline_count;
                                            const sids = cg.pool.getIdSlice(b.body);
                                            let si: usize = 0;
                                            while (si < sids.len) : (si += 1) {
                                                emitStmt(cg, sids[si])?;
                                            }
                                            handler_out.appendSlice(cg.current_case_content.asSlice()[case_start..])?;
                                            cg.current_case_content.content.truncate(case_start);
                                            cg.current_case_content.newline_count = case_nl;
                                        },
                                    }
                                    cg.popScope();
                                    cg.is_state_machine = saved_sm;
                                    cg.current_zig_fn_name = saved_fn;

                                    handler_out.appendSlice("}\n\n")?;
                                    cg.lambda_funcs.push(cg.internStr(handler_out.asSlice())?)?;
                                    fetch_buf.clear();
                                    fetch_buf.appendSlice(hname.asSlice())?;
                                },
                                else => {
                                    fetch_buf.clear();
                                    let fv = emitExprToOwned(cg, f.val)?;
                                    fetch_buf.appendSlice(fv.asSlice())?;
                                },
                            }
                        }
                    }
                }
            },
            .Ident => |id| {
                fetch_buf.appendSlice(cg.astIdentText(id))?;
            },
            else => {
                let fv = emitExprToOwned(cg, call_arg)?;
                fetch_buf.appendSlice(fv.asSlice())?;
            },
        }
    }

    let rt_io = cg.rtSym("global_io")?;
    out.appendFmt(
        "(blk: {{\n" ++
        "    const _port: u16 = @intCast({s});\n" ++
        "    const _addr = @import(\"std\").Io.net.IpAddress.parse(\"0.0.0.0\", _port) catch unreachable;\n" ++
        "    const _listener = _addr.listen({s}, .{{ .reuse_address = true }}) catch unreachable;\n" ++
        "    const _s_fd: i32 = @intCast(_listener.socket.handle);\n" ++
        "    const _HttpState = struct {{\n" ++
        "        server_fd: i32,\n" ++
        "        pub fn on_accept(s_ptr: *anyopaque) anyerror!void {{\n" ++
        "            const self_state: *@This() = @ptrCast(@alignCast(s_ptr));\n" ++
        "            var client_addr: std.os.linux.sockaddr = undefined;\n" ++
        "            var client_addr_len: std.os.linux.socklen_t = @sizeOf(std.os.linux.sockaddr);\n" ++
        "            const flags = std.os.linux.SOCK.CLOEXEC;\n" ++
        "            const rc = std.os.linux.accept4(self_state.server_fd, &client_addr, &client_addr_len, flags);\n" ++
        "            register_fd(self_state.server_fd, &on_accept, s_ptr, std.posix.POLL.IN);\n" ++
        "            if (rc > 65535) return;\n" ++
        "            const client_fd: i32 = @intCast(rc);\n" ++
        "            defer _ = std.os.linux.close(client_fd);\n" ++
        "            var buf: [4096]u8 = undefined;\n" ++
        "            const n = std.os.linux.read(client_fd, &buf, buf.len);\n" ++
        "            if (n == 0 or n > buf.len) return;\n" ++
        "            const raw_req = buf[0..n];\n" ++
        "            var method: []const u8 = \"GET\";\n" ++
        "            var path: []const u8 = \"/\";\n" ++
        "            var body: []const u8 = \"\";\n" ++
        "            var iter = std.mem.splitScalar(u8, raw_req, '\\r');\n" ++
        "            if (iter.next()) |first_line| {{\n" ++
        "                var parts = std.mem.splitScalar(u8, first_line, ' ');\n" ++
        "                if (parts.next()) |m| {{ method = m; }}\n" ++
        "                if (parts.next()) |p| {{ path = p; }}\n" ++
        "            }}\n" ++
        "            if (std.mem.indexOf(u8, raw_req, \"\\r\\n\\r\\n\")) |body_idx| {{\n" ++
        "                body = raw_req[body_idx + 4..];\n" ++
        "            }}\n" ++
        "            const req_obj = try Request._create(std.heap.page_allocator);\n" ++
        "            req_obj.method = method;\n" ++
        "            req_obj.url = path;\n" ++
        "            req_obj.body = body;\n" ++
        "            const res_obj: *Response = {s}(req_obj);\n" ++
        "            const status_text = switch (res_obj.status) {{\n" ++
        "                200 => \"OK\",\n" ++
        "                201 => \"Created\",\n" ++
        "                204 => \"No Content\",\n" ++
        "                400 => \"Bad Request\",\n" ++
        "                401 => \"Unauthorized\",\n" ++
        "                403 => \"Forbidden\",\n" ++
        "                404 => \"Not Found\",\n" ++
        "                500 => \"Internal Server Error\",\n" ++
        "                else => \"OK\",\n" ++
        "            }};\n" ++
        "            const response_str = try std.fmt.allocPrint(std.heap.page_allocator,\n" ++
        "                \"HTTP/1.1 {{d}} {{s}}\\r\\nContent-Type: {{s}}\\r\\nContent-Length: {{d}}\\r\\nConnection: close\\r\\n\\r\\n{{s}}\",\n" ++
        "                .{{ res_obj.status, status_text, res_obj.contentType, res_obj.body.len, res_obj.body }}\n" ++
        "            );\n" ++
        "            defer std.heap.page_allocator.free(response_str);\n" ++
        "            _ = std.os.linux.write(client_fd, response_str.ptr, response_str.len);\n" ++
        "        }}\n" ++
        "    }};\n" ++
        "    const state_ptr = std.heap.page_allocator.create(_HttpState) catch unreachable;\n" ++
        "    state_ptr.* = .{{ .server_fd = _s_fd }};\n" ++
        "    register_fd(_s_fd, &_HttpState.on_accept, state_ptr, std.posix.POLL.IN);\n" ++
        "    const s_obj = HttpServer._create(std.heap.page_allocator) catch unreachable;\n" ++
        "    s_obj.port = _port;\n" ++
        "    s_obj.fd = _s_fd;\n" ++
        "    break :blk s_obj;\n" ++
        "}})",
        .{ port_buf.asSlice(), rt_io.asSlice(), fetch_buf.asSlice() },
    )?;
}
