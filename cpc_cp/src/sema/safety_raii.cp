// cpc_cp/src/sema/safety_raii.cp
// Strict-RAII semantic gate (E0230 manual heap allocation, E0231 unmanaged Zig containers),
// RAII destructor ownership/discard checks (E0220), and AI-First 3-part semantic diagnostic
// helpers complementing `sema/diag.cp` (1:1 parity with `cpc/src/sema/mod.rs` & `safety.rs`).

import std from "std";
import { OwnedBytes, ManagedStringMap, RaiiColError } from "cap:col";
import { Span, NO_NODE } from "../span.cp";
import {
    TypeId, ExprId, Field, CallExpr, MemberExpr,
} from "../ast.cp";
import { SemaTypeId, SemaStr, TY_UNKNOWN } from "./types.cp";
import { Analyzer } from "./state.cp";
import { emitManualHeapAllocation, emitUnmanagedZigContainer } from "./diag.cp";
import { tryInferExprType } from "./type_infer.cp";

// ============================================================================
// String Set Snapshot Helpers (Zero-Leak Flow Analysis Utilities)
// ============================================================================

pub fn cloneStringSet(alloc: std.mem.Allocator, src: &ManagedStringMap<u8>): RaiiColError!ManagedStringMap<u8> {
    let dst = ManagedStringMap<u8>.init(alloc);
    const sc = src.slotCount();
    let i: usize = 0;
    while (i < sc) : (i += 1) {
        if (src.isOccupied(i)) {
            dst.put(src.keyAt(i), src.valueAt(i))?;
        }
    }
    return dst;
}

pub fn restoreStringSet(dst: *ManagedStringMap<u8>, src: &ManagedStringMap<u8>): RaiiColError!void {
    dst.clearRetainingCapacity();
    const sc = src.slotCount();
    let i: usize = 0;
    while (i < sc) : (i += 1) {
        if (src.isOccupied(i)) {
            dst.put(src.keyAt(i), src.valueAt(i))?;
        }
    }
}

pub fn extendStringSet(dst: *ManagedStringMap<u8>, src: &ManagedStringMap<u8>): RaiiColError!void {
    const sc = src.slotCount();
    let i: usize = 0;
    while (i < sc) : (i += 1) {
        if (src.isOccupied(i)) {
            dst.put(src.keyAt(i), src.valueAt(i))?;
        }
    }
}

// ============================================================================
// Owned RAII Destructor Detection & Discard Check (E0220)
// ============================================================================

pub struct OwnedRaiiInfo {
    pub type_name: SemaStr = SemaStr.empty(),
    pub dtor_kind: SemaStr = SemaStr.empty(),
}

pub fn lookupClassDestructor(az: *Analyzer, raw_name: []const u8): RaiiColError!OwnedRaiiInfo? {
    let base_name = raw_name;
    if (lt := std.mem.indexOfScalar(u8, raw_name, '<')) {
        base_name = raw_name[0..lt];
    }
    base_name = std.mem.trim(u8, base_name, " \t");
    let short_name = base_name;
    if (dot := std.mem.lastIndexOfScalar(u8, base_name, '.')) {
        short_name = base_name[dot + 1 ..];
    }
    const cls_idx = az.classes.get(base_name) orelse (az.classes.get(short_name) orelse return null);
    const info = az.class_infos.items[cls_idx as usize];

    if (info.class_id != NO_NODE) {
        const cls = az.pool.getClass(info.class_id);
        const mids = az.pool.getIdSlice(cls.methods);
        let has_deinit = false;
        let has_errdeinit = false;
        let i: usize = 0;
        while (i < mids.len) : (i += 1) {
            const m = az.pool.getFunc(mids[i]);
            if (m.is_static) continue;
            const mname = az.pool.identText(az.source, m.ident);
            if (std.mem.eql(u8, mname, "__cp_deinit") || std.mem.eql(u8, mname, "~init")) {
                has_deinit = true;
            } else if (std.mem.eql(u8, mname, "__cp_errdeinit") || std.mem.eql(u8, mname, "~errinit")) {
                has_errdeinit = true;
            }
        }
        if (has_deinit && has_errdeinit) {
            return OwnedRaiiInfo{
                type_name: info.name,
                dtor_kind: az.ty_pool.internStr("~init() / ~errinit()")?,
            };
        } else if (has_deinit) {
            return OwnedRaiiInfo{
                type_name: info.name,
                dtor_kind: az.ty_pool.internStr("~init()")?,
            };
        } else if (has_errdeinit) {
            return OwnedRaiiInfo{
                type_name: info.name,
                dtor_kind: az.ty_pool.internStr("~errinit()")?,
            };
        }
        return null;
    }

    if (info.has_destructor) {
        const kind_s = if (!info.dtor_kind.isEmpty()) info.dtor_kind else az.ty_pool.internStr("~init()")?;
        return OwnedRaiiInfo{ type_name: info.name, dtor_kind: kind_s };
    }
    return null;
}

pub fn findOwnedRaiiDestructor(az: *Analyzer, ty: SemaTypeId): RaiiColError!OwnedRaiiInfo? {
    let cur = ty;
    let depth: usize = 0;
    while (depth < 16) : (depth += 1) {
        switch (az.ty_pool.get(cur)) {
            .BorrowType, .RawPtr, .ManyRawPtr, .CPtr => return null,
            .Optional => |inner| { cur = inner; },
            .ErrorUnion => |inner| { cur = inner; },
            .ResultType => |rt| { cur = rt.ok_ty; },
            .Ref => |s| return lookupClassDestructor(az, az.ty_pool.strSlice(s)),
            .GenericInstance => |gi| return lookupClassDestructor(az, az.ty_pool.strSlice(gi.name)),
            else => return null,
        }
    }
    return null;
}

pub fn checkDiscardedRaii(az: *Analyzer, ty: SemaTypeId, span: Span): RaiiColError!bool {
    if (info := findOwnedRaiiDestructor(az, ty)?) {
        emitDiscardedRaiiValue(
            az,
            az.ty_pool.strSlice(info.type_name),
            az.ty_pool.strSlice(info.dtor_kind),
            span,
        )?;
        return false;
    }
    return true;
}

// ============================================================================
// Strict-RAII Semantic Gate (E0230 & E0231) — 1:1 parity with `safety.rs`
// ============================================================================

fn isManualAllocMethod(name: []const u8): bool {
    return std.mem.eql(u8, name, "alloc")
        || std.mem.eql(u8, name, "dupe")
        || std.mem.eql(u8, name, "dupeZ")
        || std.mem.eql(u8, name, "free")
        || std.mem.eql(u8, name, "create")
        || std.mem.eql(u8, name, "destroy")
        || std.mem.eql(u8, name, "realloc");
}

fn isAllocatorReceiverName(name: []const u8): bool {
    return std.mem.eql(u8, name, "alloc")
        || std.mem.eql(u8, name, "allocator")
        || std.mem.eql(u8, name, "gpa")
        || std.mem.eql(u8, name, "arena")
        || std.mem.eql(u8, name, "fa");
}

fn isAllocatorReceiver(az: *Analyzer, obj: ExprId, out_desc: *OwnedBytes): RaiiColError!bool {
    if (obj == NO_NODE) return false;
    switch (az.pool.getExpr(obj)) {
        .Ident => |id| {
            const name = az.pool.identText(az.source, id);
            if (isAllocatorReceiverName(name)) {
                out_desc.appendSlice(name)?;
                return true;
            }
        },
        .Member => |mid| {
            if (checkAllocatorMember(az, az.pool.getMemberExpr(mid), out_desc)?) return true;
        },
        .OptMember => |mid| {
            if (checkAllocatorMember(az, az.pool.getMemberExpr(mid), out_desc)?) return true;
        },
        else => {},
    }

    if (obj_ty := tryInferExprType(az, obj)?) {
        let cur = obj_ty;
        let depth: usize = 0;
        while (depth < 16) : (depth += 1) {
            switch (az.ty_pool.get(cur)) {
                .BorrowType => |bt| { cur = bt.inner; },
                .RawPtr => |rp| { cur = rp.inner; },
                .Optional => |inner| { cur = inner; },
                .ErrorUnion => |inner| { cur = inner; },
                else => break,
            }
        }
        switch (az.ty_pool.get(cur)) {
            .Ref => |s| {
                const tname = az.ty_pool.strSlice(s);
                if (std.mem.indexOf(u8, tname, "Allocator") != null) {
                    switch (az.pool.getExpr(obj)) {
                        .Ident => |id| out_desc.appendSlice(az.pool.identText(az.source, id))?,
                        .Member => |mid| out_desc.appendSlice(az.pool.identText(az.source, az.pool.getMemberExpr(mid).prop))?,
                        .OptMember => |mid| out_desc.appendSlice(az.pool.identText(az.source, az.pool.getMemberExpr(mid).prop))?,
                        else => out_desc.appendSlice(tname)?,
                    }
                    return true;
                }
            },
            else => {},
        }
    }
    return false;
}

fn checkAllocatorMember(az: *Analyzer, m: MemberExpr, out_desc: *OwnedBytes): RaiiColError!bool {
    const pname = az.pool.identText(az.source, m.prop);
    if (isAllocatorReceiverName(pname)) {
        out_desc.appendSlice(pname)?;
        return true;
    }
    if (std.mem.endsWith(u8, pname, "_allocator") && m.obj != NO_NODE) {
        let is_std_heap = false;
        switch (az.pool.getExpr(m.obj)) {
            .Member => |outer_id| {
                const outer = az.pool.getMemberExpr(outer_id);
                if (outer.obj != NO_NODE && std.mem.eql(u8, az.pool.identText(az.source, outer.prop), "heap")) {
                    switch (az.pool.getExpr(outer.obj)) {
                        .Ident => |id| { is_std_heap = std.mem.eql(u8, az.pool.identText(az.source, id), "std"); },
                        else => {},
                    }
                }
            },
            .OptMember => |outer_id| {
                const outer = az.pool.getMemberExpr(outer_id);
                if (outer.obj != NO_NODE && std.mem.eql(u8, az.pool.identText(az.source, outer.prop), "heap")) {
                    switch (az.pool.getExpr(outer.obj)) {
                        .Ident => |id| { is_std_heap = std.mem.eql(u8, az.pool.identText(az.source, id), "std"); },
                        else => {},
                    }
                }
            },
            .Ident => |id| { is_std_heap = std.mem.eql(u8, az.pool.identText(az.source, id), "heap"); },
            else => {},
        }
        if (is_std_heap) {
            out_desc.appendFmt("std.heap.{s}", .{pname})?;
            return true;
        }
    }
    return false;
}

pub fn checkStrictRaiiCall(az: *Analyzer, call: CallExpr): RaiiColError!void {
    if (call.callee == NO_NODE) return;
    let mem_id: u32 = NO_NODE;
    switch (az.pool.getExpr(call.callee)) {
        .Member => |mid| { mem_id = mid; },
        .OptMember => |mid| { mem_id = mid; },
        else => { return; },
    }
    const mem = az.pool.getMemberExpr(mem_id);
    const mname = az.pool.identText(az.source, mem.prop);
    if (!isManualAllocMethod(mname)) return;
    let desc = OwnedBytes.init(az.alloc);
    if (isAllocatorReceiver(az, mem.obj, &desc)?) {
        emitManualHeapAllocation(az, desc.asSlice(), mname, call.span)?;
    }
}

fn isUnmanagedZigContainerProp(name: []const u8): bool {
    return std.mem.eql(u8, name, "ArrayListUnmanaged")
        || std.mem.eql(u8, name, "ArrayList")
        || std.mem.eql(u8, name, "StringHashMapUnmanaged")
        || std.mem.eql(u8, name, "AutoHashMapUnmanaged")
        || std.mem.eql(u8, name, "ArrayHashMapUnmanaged");
}

pub fn checkStrictRaiiMember(az: *Analyzer, member: MemberExpr): RaiiColError!void {
    if (member.obj == NO_NODE) return;
    switch (az.pool.getExpr(member.obj)) {
        .Ident => |id| {
            if (std.mem.eql(u8, az.pool.identText(az.source, id), "std")) {
                const pname = az.pool.identText(az.source, member.prop);
                if (isUnmanagedZigContainerProp(pname)) {
                    let full = OwnedBytes.init(az.alloc);
                    full.appendFmt("std.{s}", .{pname})?;
                    emitUnmanagedZigContainer(az, full.asSlice(), member.span)?;
                }
            }
        },
        else => {},
    }
}

fn isIdentByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

pub fn detectUnmanagedZigContainerInSym(sym: []const u8): ([]const u8)? {
    const patterns: [5]([]const u8) = [
        "std.ArrayListUnmanaged",
        "std.StringHashMapUnmanaged",
        "std.AutoHashMapUnmanaged",
        "std.ArrayHashMapUnmanaged",
        "std.ArrayList",
    ];
    let i: usize = 0;
    while (i < patterns.len) : (i += 1) {
        const pat = patterns[i];
        if (pos := std.mem.indexOf(u8, sym, pat)) {
            const before_ok = pos == 0 || !isIdentByte(sym[pos - 1]);
            const after_idx = pos + pat.len;
            const after_ok = after_idx >= sym.len || !isIdentByte(sym[after_idx]);
            if (before_ok && after_ok) return pat;
        }
    }
    return null;
}

pub fn checkStrictRaiiType(az: *Analyzer, ast_ty: TypeId, fallback_span: Span): RaiiColError!void {
    if (ast_ty == NO_NODE) return;
    switch (az.pool.getType(ast_ty)) {
        .Ref => |id| {
            const sym = az.pool.identText(az.source, id);
            if (container := detectUnmanagedZigContainerInSym(sym)) {
                const sp = if (id.span.start == 0 && id.span.end == 0) fallback_span else id.span;
                emitUnmanagedZigContainer(az, container, sp)?;
            }
        },
        .Array => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .FixedArray => |fa| checkStrictRaiiType(az, fa.elem, fallback_span)?,
        .Set => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .ErrorUnion => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .Optional => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .BorrowType => |bt| checkStrictRaiiType(az, bt.inner, fallback_span)?,
        .Shared => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .RawPtr => |rp| checkStrictRaiiType(az, rp.inner, fallback_span)?,
        .ManyRawPtr => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .CPtr => |inner| checkStrictRaiiType(az, inner, fallback_span)?,
        .SentinelPtr => |sp| checkStrictRaiiType(az, sp.inner, fallback_span)?,
        .SentinelSlice => |ss| checkStrictRaiiType(az, ss.inner, fallback_span)?,
        .Aligned => |al| checkStrictRaiiType(az, al.inner, fallback_span)?,
        .Map => |pair| {
            checkStrictRaiiType(az, pair.key, fallback_span)?;
            checkStrictRaiiType(az, pair.val, fallback_span)?;
        },
        .Dict => |pair| {
            checkStrictRaiiType(az, pair.key, fallback_span)?;
            checkStrictRaiiType(az, pair.val, fallback_span)?;
        },
        .Tuple => |tr| {
            const items = az.pool.getIdSlice(tr);
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                checkStrictRaiiType(az, items[i], fallback_span)?;
            }
        },
        .Object => |orng| {
            const fids = az.pool.getIdSlice(orng);
            let i: usize = 0;
            while (i < fids.len) : (i += 1) {
                const f: Field = az.pool.getField(fids[i]);
                checkStrictRaiiType(az, f.ty, f.span)?;
            }
        },
        .Fn => |ft| {
            const pids = az.pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                checkStrictRaiiType(az, pids[i], fallback_span)?;
            }
            checkStrictRaiiType(az, ft.ret, fallback_span)?;
        },
        .CFn => |ft| {
            const pids = az.pool.getIdSlice(ft.params);
            let i: usize = 0;
            while (i < pids.len) : (i += 1) {
                checkStrictRaiiType(az, pids[i], fallback_span)?;
            }
            checkStrictRaiiType(az, ft.ret, fallback_span)?;
        },
        .ResultType => |rt| checkStrictRaiiType(az, rt.ok_ty, fallback_span)?,
        .Conditional => |ct| {
            checkStrictRaiiType(az, ct.then_ty, fallback_span)?;
            checkStrictRaiiType(az, ct.else_ty, fallback_span)?;
        },
        else => {},
    }
}

// ============================================================================
// Extended AI-First 3-Part Semantic Diagnostic Emitters
// ============================================================================

pub fn emitRedundantReadOnlyReceiver(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0123",
        "redundant read-only receiver '_' in method parameter list",
        span,
        "read-only instance methods omit '_' in CP; receiver '_' is implicitly available.",
        "only declare '*_' when the method mutates instance fields.",
        "remove '_' from the parameter list, or change it to '*_' if mutation is required",
    )?;
}

pub fn emitTraitMissingMethod(az: *Analyzer, class_name: []const u8, trait_name: []const u8, missing_method: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("class '{s}' does not satisfy trait '{s}'", .{ class_name, trait_name })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("class '{s}' declares 'implements {s}' but is missing required method '{s}'.", .{ class_name, trait_name, missing_method })?;
    let help = OwnedBytes.init(az.alloc);
    help.appendFmt("all methods declared in trait '{s}' without default implementations must be implemented.", .{trait_name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("implement method '{s}' in class '{s}':\n  fn {s}(...) {{ ... }}", .{ missing_method, class_name, missing_method })?;
    * = az.emitDiag("E0301", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}

pub fn emitDanglingValueReceiverReturn(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0228",
        "cannot return pointer/reference to value receiver '_' (dangling stack pointer)",
        span,
        "methods omitting '*_' receive '_' by value (stack copy); taking '&_.field' returns a pointer to the temporary stack copy that becomes dangling on return.",
        "pass the receiver by pointer using '*_' so returned references point to the caller's instance.",
        "add '*_' as the first method parameter (e.g. 'pub fn iterator(*_): Iter')",
    )?;
}

pub fn emitMissingElseInValueIf(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0133",
        "value-position 'if' expression is missing an 'else' branch",
        span,
        "in CP/Zig, an 'if' used as a value must have an explicit 'else' branch.",
        "add an 'else' branch (for void fields, use 'else @as(void, undefined)' or 'else {}').",
        "append ' else @as(void, undefined)' to the 'if' expression",
    )?;
}

pub fn emitHalfOpenCharSwitchRange(az: *Analyzer, lo: u8, hi: u8, span: Span): RaiiColError!void {
    const lo_s: [1]u8 = [lo];
    const hi_s: [1]u8 = [hi];
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("half-open character range '{s}'..'{s}' in switch excludes '{s}'", .{ &lo_s, &hi_s, &hi_s })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("'..' is half-open and does not include the upper bound character '{s}'.", .{&hi_s})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("replace '{s}'..'{s}' with '{s}'..='{s}'", .{ &lo_s, &hi_s, &lo_s, &hi_s })?;
    * = az.emitWarningDiag("W0134", msg.asSlice(), span, cause.asSlice(), "use inclusive range '..=' in switch/match arms for character ranges.", sug.asSlice())?;
}

pub fn emitReflectNotEnabled(az: *Analyzer, type_name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("type '{s}' cannot be reflected at runtime", .{type_name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("reflection metadata for '{s}' was omitted during compilation.", .{type_name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("add '@reflect' decorator before the definition: '@reflect class {s} {{ ... }}'", .{type_name})?;
    * = az.emitDiag("E0208", msg.asSlice(), span, cause.asSlice(), "CP strips runtime metadata by default. Runtime reflection requires the '@reflect' attribute.", sug.asSlice())?;
}

pub fn emitUnsafeRequired(az: *Analyzer, msg: []const u8, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0209",
        msg,
        span,
        "memory-unsafe operation (e.g. raw pointer dereference or C-FFI call) detected outside unsafe block.",
        "all operations that may violate memory safety must be enclosed in 'unsafe { ... }' blocks or 'unsafe fn'.",
        "wrap the operation in 'unsafe { ... }'",
    )?;
}

pub fn emitMutateWhileBorrowedInFor(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot mutate '{s}' while it is borrowed in 'for ... of' loop", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("collection '{s}' is actively borrowed by the iterator.", .{name})?;
    * = az.emitDiag("E0210", msg.asSlice(), span, cause.asSlice(), "mutating a container during iteration causes iterator invalidation.", "iterate over a cloned collection or use an index-based 'while' loop")?;
}

pub fn emitPrivateAccess(az: *Analyzer, msg: []const u8, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0211",
        msg,
        span,
        "attempted to access a private member outside of its defining class.",
        "class members are private by default in CP. Only members with 'pub' are accessible externally.",
        "add 'pub' modifier to the member declaration, or provide a public getter/method",
    )?;
}

pub fn emitCannotInstantiateStatic(az: *Analyzer, cls_name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot instantiate static class '{s}'", .{cls_name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("class '{s}' is marked with 'static' and cannot be instantiated with 'new'.", .{cls_name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("call static methods directly via '{s}.method(...)' without 'new'", .{cls_name})?;
    * = az.emitDiag("E0212", msg.asSlice(), span, cause.asSlice(), "static classes only act as namespaces for static functions and constants.", sug.asSlice())?;
}

pub fn emitInvalidCast(az: *Analyzer, msg: []const u8, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0213",
        msg,
        span,
        "semantic type conversions are prohibited via raw 'as' cast.",
        "use dedicated parser methods for string-to-number parsing.",
        "use '<Type>.parse(str) ?' instead of 'as'",
    )?;
}

pub fn emitNotAFunction(az: *Analyzer, span: Span): RaiiColError!void {
    * = az.emitDiag(
        "E0216",
        "expression is not a callable function",
        span,
        "attempted to invoke a non-function value with '(...)' call syntax.",
        "verify that the callee is a function, method, or callable object.",
        "",
    )?;
}

pub fn emitCompileTimeIndexOutOfBounds(az: *Analyzer, idx: i64, len: usize, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("index out of bounds: index {d} is out of bounds for buffer of length {d}", .{ idx, len })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("index {d} exceeds compile-time known length {d} of the buffer.", .{ idx, len })?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("ensure index is within 0..{d}, or use safe slicing: 'slice = s[0..max_len]'", .{len})?;
    * = az.emitDiag("E0217", msg.asSlice(), span, cause.asSlice(), "accessing a fixed-size array or known-length buffer beyond its bound is a compile-time fatal error.", sug.asSlice())?;
}

pub fn emitNegativeIndex(az: *Analyzer, idx: i64, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("negative index {d} is invalid for array indexing", .{idx})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("array index {d} is negative.", .{idx})?;
    * = az.emitDiag("E0218", msg.asSlice(), span, cause.asSlice(), "array and buffer indices must be non-negative unsigned integers.", "use a non-negative index value: e.g. 0")?;
}

pub fn emitInstanceMethodCalledOnType(az: *Analyzer, type_name: []const u8, method_name: []const u8, uses_instance_state: bool, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot call instance method '{s}.{s}' on type without a receiver", .{ type_name, method_name })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("'{s}.{s}' is an instance method expecting a receiver as its first argument, but it was invoked on type '{s}' without an instance.", .{ type_name, method_name, type_name })?;
    let help = OwnedBytes.init(az.alloc);
    help.appendFmt("either call it on an instance ('instance.{s}(...)'), or mark '{s}.{s}' as 'static'.", .{ method_name, type_name, method_name })?;
    let sug = OwnedBytes.init(az.alloc);
    if (!uses_instance_state) {
        sug.appendFmt("note: '{s}' does not reference '_' or any instance member; if intended as static, add 'static'", .{method_name})?;
    } else {
        sug.appendFmt("call on an instance: 'instance.{s}(...)' or '{s}.{s}(instance, ...)'", .{ method_name, type_name, method_name })?;
    }
    * = az.emitDiag("E0219", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}

pub fn emitDiscardedRaiiValue(az: *Analyzer, type_name: []const u8, dtor_kind: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("cannot discard RAII value of type '{s}' ({s}) via '* ='", .{ type_name, dtor_kind })?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("type '{s}' defines {s} and owns resources that must be released deterministically.", .{ type_name, dtor_kind })?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("bind to a named variable: 'const guard = ...;' (the compiler will automatically run '{s}' at scope exit)", .{dtor_kind})?;
    * = az.emitDiag("E0220", msg.asSlice(), span, cause.asSlice(), "bind the RAII guard/resource to a named local variable so its destructor runs automatically on scope exit.", sug.asSlice())?;
}

pub fn emitUnboundedRawPointerMutation(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("mutation via unbounded raw pointer or cstr '{s}' requires 'unsafe' block", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("modifying memory via unbounded pointer/cstr '{s}' without statically known length is unsafe.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("wrap the mutation in 'unsafe {{ {s}[...] = ...; }}' or slice it first", .{name})?;
    * = az.emitDiag("E0209", msg.asSlice(), span, cause.asSlice(), "raw pointers and unbounded cstr buffers do not carry runtime length metadata.", sug.asSlice())?;
}

pub fn emitAsyncIsolationViolation(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let cause = OwnedBytes.init(az.alloc);
    let sug = OwnedBytes.init(az.alloc);
    if (name.len > 0) {
        cause.appendFmt("variable '{s}' is a borrowed reference or slice and cannot safely cross async/coroutine boundary.", .{name})?;
        sug.appendFmt("transfer ownership with 'move {s}' or wrap in thread-safe container 'Shared.new({s})'", .{ name, name })?;
    } else {
        cause.appendSlice("borrowed reference or slice cannot safely cross async/coroutine boundary.")?;
        sug.appendSlice("transfer ownership with 'move' or wrap in thread-safe container 'Shared<T>'")?;
    }
    * = az.emitDiag("E0305", "borrowed reference cannot cross async/coroutine boundary without 'move' or 'own'", span, cause.asSlice(), "cross-coroutine boundary transfer requires owned data (move/own) or concurrency-safe types (Shared<T>, Atomic<T>).", sug.asSlice())?;
}

pub fn emitUseOfUninitVar(az: *Analyzer, name: []const u8, span: Span): RaiiColError!void {
    let msg = OwnedBytes.init(az.alloc);
    msg.appendFmt("use of possibly uninitialized variable '{s}'", .{name})?;
    let cause = OwnedBytes.init(az.alloc);
    cause.appendFmt("variable '{s}' was initialized to 'undefined' and is not guaranteed to be assigned on all control-flow paths before being read.", .{name})?;
    let help = OwnedBytes.init(az.alloc);
    help.appendFmt("initialize '{s}' with a concrete value or assign it on all branches before reading.", .{name})?;
    let sug = OwnedBytes.init(az.alloc);
    sug.appendFmt("give '{s}' an initial value at declaration (e.g. 'let {s} = 0;')", .{ name, name })?;
    * = az.emitDiag("E0200", msg.asSlice(), span, cause.asSlice(), help.asSlice(), sug.asSlice())?;
}
