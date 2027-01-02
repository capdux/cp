// cpc_cp/src/codegen/runtime_emit.cp
// 1:1 lossless port of `cpc/src/codegen/runtime_emit.rs`:
// Feature-gated runtime prelude emission (`RegExp`, `Message`, `Map`/`Dict`/`Set`,
// `VecDeque`/`BinaryHeap`/`BTreeMap`/`BTreeSet`, Reflection, Actor Scheduler/Reactor/Mailboxes,
// Built-in JSON DOM/Scanner/Parser, `cap:sync` Mutex/RwLock/Atomic, Equality/Comparison/Hash/
// Default/Array/Iter/Index/Shift/Unpack/SIMD/SplitAtMut helpers) + `generateSharedRuntime`.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { AstPool } from "../ast_pool.cp";
import { ModuleFeatures, emitEarlyPreludes } from "./prelude.cp";
import { Codegen } from "./state.cp";

// ============================================================================
// Primary Feature-Gated Runtime Prelude Emitter
// ============================================================================

pub fn emitRuntimePreludes(
    cg: *Codegen,
    features: ModuleFeatures,
    suppress_runtime_print: bool,
): RaiiColError!void {
    if (features.needs_regex
        && !cg.class_defs.contains("RegExp")
        && !cg.enum_defs.contains("RegExp")
        && !cg.type_aliases.contains("RegExp")
        && !cg.trait_defs.contains("RegExp"))
    {
        emitRegexPrelude(cg)?;
    }

    if (features.needs_collections || features.needs_actors || features.needs_reflection) {
        emitCollectionsPrelude(cg)?;
    }

    if (features.needs_reflection) {
        emitReflectionPrelude(cg)?;
    }

    if (features.needs_actors) {
        cg.writeln("const PID = struct { node_id: u32, local_id: u32 };")?;
    }

    if (features.needs_json && !features.has_imported_json) {
        emitJsonPrelude(cg)?;
    }

    if (features.needs_sync) {
        emitSyncPrelude(cg)?;
    }

    if (features.needs_collections || features.needs_actors) {
        emitIndexAndMessagePrelude(cg)?;
    }

    if (features.needs_string_helpers || features.needs_unpack) {
        cg.writeln("fn is_string_like(comptime __T: type) bool { if (__T == []const u8 or __T == []u8) return true; if (@typeInfo(__T) == .pointer) { const Child = @typeInfo(__T).pointer.child; if (Child == u8) return true; if (@typeInfo(Child) == .array and @typeInfo(Child).array.child == u8) return true; } return false; }")?;
        cg.writeln("fn to_string_slice(v: anytype) []const u8 { const __T = @TypeOf(v); if (comptime (__T == []const u8 or __T == []u8)) { return v; } else { const cp_str_slice: []const u8 = v; return cp_str_slice; } }")?;
        cg.writeln("fn CpValType(comptime __T: type) type { if (is_string_like(__T)) return []const u8; if (__T == comptime_int) return i32; if (__T == comptime_float) return f32; return __T; }")?;
        cg.writeln("fn cp_val(v: anytype) CpValType(@TypeOf(v)) { const __T = @TypeOf(v); if (comptime is_string_like(__T)) { return to_string_slice(v); } else if (comptime __T == comptime_int) { return @as(i32, v); } else if (comptime __T == comptime_float) { return @as(f32, v); } else { return v; } }")?;
    }

    if (features.needs_add) {
        emitAddHelper(cg, features.needs_collections || features.needs_actors)?;
    }

    if (features.needs_result_error) {
        emitResultErrorHelpers(cg)?;
    }

    if (features.needs_not) {
        cg.writeln("inline fn cp_not(v: anytype) bool { const __T = @TypeOf(v); if (comptime __T == bool) { return !v; } else if (comptime @typeInfo(__T) == .optional) { return v == null; } else if (comptime is_string_like(__T)) { return to_string_slice(v).len == 0; } else if (comptime (@typeInfo(__T) == .int or __T == comptime_int)) { return v == 0; } else { return false; } }")?;
    }

    if (features.needs_null_coalesce) {
        emitNullCoalesceHelpers(cg, features.needs_collections || features.needs_actors)?;
    }

    if (features.needs_fmt) {
        emitFmtHelper(cg, features.needs_collections || features.needs_actors)?;
    }

    if (features.needs_math_random) {
        cg.writeln("fn cp_math_random() f32 { return 0.5; }")?;
    }

    if (features.needs_equality) {
        emitEqualityHelpers(cg, features.needs_collections || features.needs_actors)?;
    }

    if (features.needs_comparison) {
        emitComparisonHelpers(cg)?;
    }

    if (features.needs_hash) {
        emitHashAndDefaultHelpers(cg)?;
    }

    if (features.needs_array_helpers) {
        cg.writeln("fn cp_array_lit(comptime __Elem: type, __init_slice: []const __Elem) []const __Elem { const __buf = std.heap.page_allocator.alloc(__Elem, __init_slice.len) catch unreachable; if (__init_slice.len > 0) @memcpy(__buf, __init_slice); return __buf; }")?;
        cg.writeln("fn CpArrayElemType(comptime __PtrT: type) type { const __S0 = @typeInfo(__PtrT).pointer.child; const __S1 = if (@typeInfo(__S0) == .pointer and @typeInfo(__S0).pointer.size == .one) @typeInfo(__S0).pointer.child else __S0; return @typeInfo(__S1).pointer.child; }")?;
        cg.writeln("fn cp_array_push(__arr_ptr: anytype, __item: anytype) void { const __S0 = @TypeOf(__arr_ptr.*); const __target_ptr = if (comptime (@typeInfo(__S0) == .pointer and @typeInfo(__S0).pointer.size == .one)) __arr_ptr.* else __arr_ptr; const __SliceT = @TypeOf(__target_ptr.*); const __Elem = @typeInfo(__SliceT).pointer.child; const __old_slice = __target_ptr.*; const __new_slice = std.heap.page_allocator.alloc(__Elem, __old_slice.len + 1) catch unreachable; if (__old_slice.len > 0) @memcpy(__new_slice[0..__old_slice.len], __old_slice); __new_slice[__old_slice.len] = @as(__Elem, cp_val(__item)); __target_ptr.* = __new_slice; }")?;
        cg.writeln("fn cp_array_pop(__arr_ptr: anytype) ?CpArrayElemType(@TypeOf(__arr_ptr)) { const __S0 = @TypeOf(__arr_ptr.*); const __target_ptr = if (comptime (@typeInfo(__S0) == .pointer and @typeInfo(__S0).pointer.size == .one)) __arr_ptr.* else __arr_ptr; const __s = __target_ptr.*; if (__s.len == 0) return null; const __last = __s[__s.len - 1]; __target_ptr.* = __s[0 .. __s.len - 1]; return __last; }")?;
        cg.writeln("fn cp_container_clear(__cp_ptr: anytype) void { const __S0 = @TypeOf(__cp_ptr.*); if (comptime (@typeInfo(__S0) == .pointer and @typeInfo(__S0).pointer.size == .one and @typeInfo(@typeInfo(__S0).pointer.child) == .@\"struct\" and @hasDecl(@typeInfo(__S0).pointer.child, \"clear\"))) { __cp_ptr.*.clear(); } else { const __target_ptr = if (comptime (@typeInfo(__S0) == .pointer and @typeInfo(__S0).pointer.size == .one)) __cp_ptr.* else __cp_ptr; __target_ptr.* = __target_ptr.*[0..0]; } }")?;
    }

    if (features.needs_iter_helpers) {
        cg.writeln("fn cp_iter_slice(__cp_val: anytype) switch (@typeInfo(@TypeOf(__cp_val))) { .pointer => |__cp_p| switch (__cp_p.size) { .slice => @TypeOf(__cp_val), .one => switch (@typeInfo(__cp_p.child)) { .array => []const @typeInfo(__cp_p.child).array.child, .pointer => |__cp_sub_p| if (__cp_sub_p.size == .slice) __cp_p.child else @TypeOf(__cp_val), else => @TypeOf(__cp_val), }, else => @TypeOf(__cp_val), }, .array => @TypeOf(__cp_val), else => @TypeOf(__cp_val), } { const __T = @TypeOf(__cp_val); switch (@typeInfo(__T)) { .pointer => |__cp_p| switch (__cp_p.size) { .slice => return __cp_val, .one => switch (@typeInfo(__cp_p.child)) { .array => return __cp_val[0..], .pointer => |__cp_sub_p| if (__cp_sub_p.size == .slice) return __cp_val.* else return __cp_val, else => return __cp_val, }, else => return __cp_val, }, .array => return __cp_val, else => return __cp_val, } }")?;
        cg.writeln("fn cp_mut_slice(__cp_ptr: anytype) switch (@typeInfo(@TypeOf(__cp_ptr.*))) { .array => []@typeInfo(@TypeOf(__cp_ptr.*)).array.child, .pointer => |__cp_p| switch (__cp_p.size) { .slice => []if (@typeInfo(__cp_p.child) == .pointer) @typeInfo(__cp_p.child).pointer.child else __cp_p.child, .one => switch (@typeInfo(__cp_p.child)) { .pointer => |__cp_sub_p| if (__cp_sub_p.size == .slice) []__cp_sub_p.child else @compileError(\"Cannot mutably iterate over non-collection\"), else => @compileError(\"Cannot mutably iterate over non-collection\"), }, else => @compileError(\"Cannot mutably iterate over non-collection\"), }, else => @compileError(\"Cannot mutably iterate over non-collection\"), } { const __ValT = @TypeOf(__cp_ptr.*); switch (@typeInfo(__ValT)) { .array => return __cp_ptr[0..], .pointer => |__cp_p| switch (__cp_p.size) { .slice => return @constCast(__cp_ptr.*), .one => return @constCast(__cp_ptr.*.*), else => unreachable, }, else => unreachable, } }")?;
    }

    if (features.needs_index_helpers) {
        cg.writeln("fn cp_index_of(__container: anytype, __needle: anytype) i32 { const __cp_slice = cp_iter_slice(__container); const __SliceT = @TypeOf(__cp_slice); if (comptime is_string_like(__SliceT) and is_string_like(@TypeOf(__needle))) { if (std.mem.indexOf(u8, to_string_slice(__cp_slice), to_string_slice(__needle))) |__idx| return @intCast(__idx); return -1; } for (__cp_slice, 0..) |__item, __idx| { if (cp_eq(__item, __needle)) return @intCast(__idx); } return -1; }")?;
        cg.writeln("fn cp_last_index_of(__container: anytype, __needle: anytype) i32 { const __cp_slice = cp_iter_slice(__container); const __SliceT = @TypeOf(__cp_slice); if (comptime is_string_like(__SliceT) and is_string_like(@TypeOf(__needle))) { if (std.mem.lastIndexOf(u8, to_string_slice(__cp_slice), to_string_slice(__needle))) |__idx| return @intCast(__idx); return -1; } var __idx: usize = __cp_slice.len; while (__idx > 0) { __idx -= 1; if (cp_eq(__cp_slice[__idx], __needle)) return @intCast(__idx); } return -1; }")?;
        cg.writeln("fn cp_includes(__container: anytype, __needle: anytype) bool { return cp_index_of(__container, __needle) != -1; }")?;
    }

    if (features.needs_shift) {
        emitShiftHelpers(cg)?;
    }

    if (features.needs_actors) {
        emitActorRuntimePrelude(cg, suppress_runtime_print)?;
    }

    if (features.needs_unpack) {
        emitUnpackHelpers(cg, features.needs_collections || features.needs_actors)?;
    }

    if (features.needs_string_helpers || features.needs_fmt) {
        cg.writeln("pub fn cp_string_from(__cp_val: anytype) []const u8 { const __cp_T = @TypeOf(__cp_val); if (comptime __cp_T == []const u8) { return __cp_val; } else if (comptime (__cp_T == [*:0]const u8 or __cp_T == [*:0]u8)) { return std.mem.span(__cp_val); } else if (comptime (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .slice and @typeInfo(__cp_T).pointer.child == u8)) { return __cp_val; } else if (comptime (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .one and @typeInfo(@typeInfo(__cp_T).pointer.child) == .array and @typeInfo(@typeInfo(__cp_T).pointer.child).array.child == u8)) { return __cp_val[0..]; } else if (comptime (@typeInfo(__cp_T) == .@\"enum\")) { if (comptime @hasDecl(__cp_T, \"toString\")) { return __cp_val.toString(); } return @tagName(__cp_val); } else if (comptime __cp_T == bool) { return if (__cp_val) \"true\" else \"false\"; } else if (comptime (@typeInfo(__cp_T) == .int or __cp_T == comptime_int)) { return std.fmt.allocPrint(std.heap.page_allocator, \"{}\", .{__cp_val}) catch \"0\"; } else if (comptime (@typeInfo(__cp_T) == .float or __cp_T == comptime_float)) { return std.fmt.allocPrint(std.heap.page_allocator, \"{d}\", .{__cp_val}) catch \"0.0\"; } else { return @typeName(__cp_T); } }")?;
    }

    if (features.needs_simd_math) {
        cg.writeln("inline fn __cp_simd_elem_type(comptime __T: type) type { const __ti = @typeInfo(__T); if (__ti == .pointer) { if (__ti.pointer.size == .slice) return __ti.pointer.child; if (__ti.pointer.size == .one) { const __sub = @typeInfo(__ti.pointer.child); if (__sub == .array) return __sub.array.child; if (__sub == .pointer and __sub.pointer.size == .slice) return __sub.pointer.child; } } if (__ti == .array) return __ti.array.child; @compileError(\"expected floating-point slice or array for SIMD builtin\"); }")?;
        cg.writeln("inline fn __cp_simd_dot(a_in: anytype, b_in: anytype) __cp_simd_elem_type(@TypeOf(a_in)) { const T = __cp_simd_elem_type(@TypeOf(a_in)); const a: []const T = switch (@typeInfo(@TypeOf(a_in))) { .array => &a_in, .pointer => |p| if (p.size == .one and @typeInfo(p.child) == .pointer) a_in.* else a_in, else => a_in }; const b: []const T = switch (@typeInfo(@TypeOf(b_in))) { .array => &b_in, .pointer => |p| if (p.size == .one and @typeInfo(p.child) == .pointer) b_in.* else b_in, else => b_in }; const n = @min(a.len, b.len); const V: usize = 8; var acc: @Vector(V, T) = @splat(0); var i: usize = 0; while (i + V <= n) : (i += V) { const va: @Vector(V, T) = a[i..][0..V].*; const vb: @Vector(V, T) = b[i..][0..V].*; acc = @mulAdd(@Vector(V, T), va, vb, acc); } var sum: T = @reduce(.Add, acc); while (i < n) : (i += 1) { sum = @mulAdd(T, a[i], b[i], sum); } return sum; }")?;
        cg.writeln("inline fn __cp_simd_l2sq(a_in: anytype, b_in: anytype) __cp_simd_elem_type(@TypeOf(a_in)) { const T = __cp_simd_elem_type(@TypeOf(a_in)); const a: []const T = switch (@typeInfo(@TypeOf(a_in))) { .array => &a_in, .pointer => |p| if (p.size == .one and @typeInfo(p.child) == .pointer) a_in.* else a_in, else => a_in }; const b: []const T = switch (@typeInfo(@TypeOf(b_in))) { .array => &b_in, .pointer => |p| if (p.size == .one and @typeInfo(p.child) == .pointer) b_in.* else b_in, else => b_in }; const n = @min(a.len, b.len); const V: usize = 8; var acc: @Vector(V, T) = @splat(0); var i: usize = 0; while (i + V <= n) : (i += V) { const va: @Vector(V, T) = a[i..][0..V].*; const vb: @Vector(V, T) = b[i..][0..V].*; const diff = va - vb; acc = @mulAdd(@Vector(V, T), diff, diff, acc); } var sum: T = @reduce(.Add, acc); while (i < n) : (i += 1) { const diff = a[i] - b[i]; sum = @mulAdd(T, diff, diff, sum); } return sum; }")?;
    }

    if (features.needs_split_at_mut) {
        cg.writeln("inline fn __cp_split_mut_slice_type(comptime __T: type) type { const __ti = @typeInfo(__T); if (__ti == .pointer) { if (__ti.pointer.size == .slice) return if (__ti.pointer.attrs.@\"const\") []const __ti.pointer.child else []__ti.pointer.child; if (__ti.pointer.size == .one) { const __sub = @typeInfo(__ti.pointer.child); if (__sub == .array) return if (__ti.pointer.attrs.@\"const\") []const __sub.array.child else []__sub.array.child; if (__sub == .pointer and __sub.pointer.size == .slice) return if (__sub.pointer.attrs.@\"const\") []const __sub.pointer.child else []__sub.pointer.child; } } @compileError(\"slice.split(mid) / @splitAtMut requires a slice []T, []const T, or pointer to array *[N]T\"); }")?;
        cg.writeln("inline fn __cp_split_at_mut(s_in: anytype, mid_in: anytype) struct { __cp_split_mut_slice_type(@TypeOf(s_in)), __cp_split_mut_slice_type(@TypeOf(s_in)) } { const S = __cp_split_mut_slice_type(@TypeOf(s_in)); const s: S = switch (@typeInfo(@TypeOf(s_in))) { .pointer => |p| if (p.size == .one and @typeInfo(p.child) == .pointer) s_in.* else s_in, else => s_in }; const mid: usize = if (comptime @TypeOf(mid_in) == usize) mid_in else if (comptime @typeInfo(@TypeOf(mid_in)) == .int and @typeInfo(@TypeOf(mid_in)).int.signedness == .unsigned) @intCast(mid_in) else if (mid_in < 0) 0 else @intCast(mid_in); const m: usize = @min(mid, s.len); return .{ s[0..m], s[m..] }; }")?;
    }
}

// ============================================================================
// Shared Modular Runtime Generator (`generateSharedRuntime`)
// ============================================================================

pub fn generateSharedRuntime(alloc: std.mem.Allocator): RaiiColError!OwnedBytes {
    const features = ModuleFeatures{
        needs_regex: true,
        needs_collections: true,
        needs_actors: true,
        needs_reflection: true,
        needs_unpack: true,
        needs_result_error: true,
        needs_opt_chaining: true,
        needs_null_coalesce: true,
        needs_fmt: true,
        needs_math_random: true,
        needs_equality: true,
        needs_comparison: true,
        needs_hash: true,
        needs_array_helpers: true,
        needs_iter_helpers: true,
        needs_string_helpers: true,
        needs_add: true,
        needs_not: true,
        needs_index_helpers: true,
        needs_shift: true,
        needs_cast_int: true,
        needs_cast_float: true,
        needs_sync: true,
        needs_json: true,
        needs_simd_math: true,
        needs_split_at_mut: true,
        has_imported_json: false,
        has_imported_ptr: false,
        needs_cap_test: true,
        is_lib_mode: false,
    };
    let dummy_pool = AstPool.init(alloc);
    let cg = Codegen.init(alloc, "", &dummy_pool)?;
    let early = OwnedBytes.init(alloc);
    emitEarlyPreludes(&early, features, false, false)?;
    cg.output.pushStr(early.asSlice())?;
    emitRuntimePreludes(&cg, features, false)?;

    let out = OwnedBytes.fromSlice(
        alloc,
        "// Generated by CP Compiler (Shared Modular Runtime)\n" ++
        "const std = @import(\"std\");\n" ++
        "pub const string = []const u8;\n\n" ++
        "pub var global_io: std.Io = undefined;\n" ++
        "pub var __cap_test_total: usize = 0;\n" ++
        "pub var __cap_test_passed: usize = 0;\n" ++
        "pub var __cap_test_failed: usize = 0;\n\n",
    )?;
    const raw = cg.output.asSlice();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) : (i += 1) {
        if (i == raw.len || raw[i] == '\n') {
            const line = raw[start..i];
            start = i + 1;
            const needs_pub = std.mem.startsWith(u8, line, "const ")
                || std.mem.startsWith(u8, line, "var ")
                || std.mem.startsWith(u8, line, "threadlocal var ")
                || std.mem.startsWith(u8, line, "fn ")
                || std.mem.startsWith(u8, line, "inline fn ")
                || std.mem.startsWith(u8, line, "extern \"c\" fn ");
            if (needs_pub) out.appendSlice("pub ")?;
            out.appendSlice(line)?;
            out.appendByte('\n')?;
        }
    }
    return out;
}

// ============================================================================
// Modular Runtime Subsection Emitters
// ============================================================================

fn emitCollectionsPrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "\nconst MessageContext = struct {\n" ++
        "    pub fn hash(__cp_self: @This(), __cp_m: Message) u64 {\n" ++
        "        var __cp_hasher = std.hash.Wyhash.init(0);\n" ++
        "        switch (__cp_m) {\n" ++
        "            .int => |__cp_i| std.hash.autoHash(&__cp_hasher, __cp_i),\n" ++
        "            .float => |__cp_f| std.hash.autoHash(&__cp_hasher, @as(u32, @bitCast(__cp_f))),\n" ++
        "            .string => |__cp_s| __cp_hasher.update(__cp_s),\n" ++
        "            .boolean => |__cp_bl| std.hash.autoHash(&__cp_hasher, __cp_bl),\n" ++
        "            .array => |__cp_arr| { for (__cp_arr) |__cp_item| std.hash.autoHash(&__cp_hasher, __cp_self.hash(__cp_item)); },\n" ++
        "            .any => |__cp_a| std.hash.autoHash(&__cp_hasher, @intFromPtr(__cp_a)),\n" ++
        "        }\n" ++
        "        return __cp_hasher.final();\n" ++
        "    }\n" ++
        "    pub fn eql(__cp_self: @This(), __cp_a: Message, __cp_b: Message) bool {\n" ++
        "        if (std.meta.activeTag(__cp_a) != std.meta.activeTag(__cp_b)) return false;\n" ++
        "        return switch (__cp_a) {\n" ++
        "            .int => |__cp_i| __cp_i == __cp_b.int,\n" ++
        "            .float => |__cp_f| __cp_f == __cp_b.float,\n" ++
        "            .string => |__cp_s| std.mem.eql(u8, __cp_s, __cp_b.string),\n" ++
        "            .boolean => |__cp_bl| __cp_bl == __cp_b.boolean,\n" ++
        "            .array => |__cp_arr| { if (__cp_arr.len != __cp_b.array.len) return false; for (__cp_arr, 0..) |__cp_item, __cp_idx| { if (!__cp_self.eql(__cp_item, __cp_b.array[__cp_idx])) return false; } return true; },\n" ++
        "            .any => |__cp_ptr| __cp_ptr == __cp_b.any,\n" ++
        "        };\n" ++
        "    }\n" ++
        "};\n" ++
        "const Message = union(enum) {\n" ++
        "    int: i32, float: f32, string: []const u8, boolean: bool, array: []Message, any: *anyopaque,\n" ++
        "    pub fn to_string(self: Message) []const u8 { return switch (self) { .string => |__cp_s| __cp_s, else => \"\", }; }\n" ++
        "    pub fn to_int(self: Message) i32 { return switch (self) { .int => |__cp_i| __cp_i, else => 0, }; }\n" ++
        "};\n" ++
        "const MessageEntry = struct { key: Message, value: Message };\n"
    )?;
    if (!cg.class_defs.contains("Map")) {
        cg.writeln(
            "const Map = struct {\n" ++
            "    allocator: std.mem.Allocator,\n" ++
            "    _map: std.HashMap(Message, Message, MessageContext, std.hash_map.default_max_load_percentage),\n" ++
            "    size: i32,\n" ++
            "    __cp_dropped: bool = false,\n" ++
            "    pub fn _create(allocator: std.mem.Allocator) !*Map {\n" ++
            "        const self = try allocator.create(Map);\n" ++
            "        self.* = .{ .allocator = allocator, ._map = std.HashMap(Message, Message, MessageContext, std.hash_map.default_max_load_percentage).init(allocator), .size = 0, .__cp_dropped = false };\n" ++
            "        return self;\n" ++
            "    }\n" ++
            "    pub fn init(self: *Map) void { _ = self; }\n" ++
            "    pub fn __cp_deinit(self: *Map) void { self.release(); }\n" ++
            "    pub fn release(self: *Map) void { if (self.__cp_dropped) return; self.__cp_dropped = true; self._map.deinit(); self.allocator.destroy(self); }\n" ++
            "    pub fn set(self: *Map, key: anytype, value: anytype) *Map { self._map.put(cp_message_from(key), cp_message_from(value)) catch unreachable; self.size = @intCast(self._map.count()); return self; }\n" ++
            "    pub fn get(self: *Map, key: anytype) ?Message { return self._map.get(cp_message_from(key)); }\n" ++
            "    pub fn has(self: *Map, key: anytype) bool { return self._map.contains(cp_message_from(key)); }\n" ++
            "    pub fn delete(self: *Map, key: anytype) bool { const r = self._map.remove(cp_message_from(key)); self.size = @intCast(self._map.count()); return r; }\n" ++
            "    pub fn clear(self: *Map) void { self._map.clearRetainingCapacity(); self.size = 0; }\n" ++
            "};\nconst Dict = Map;\n"
        )?;
    }
    if (!cg.class_defs.contains("Set")) {
        cg.writeln(
            "const Set = struct {\n" ++
            "    allocator: std.mem.Allocator,\n" ++
            "    _map: std.HashMap(Message, void, MessageContext, std.hash_map.default_max_load_percentage),\n" ++
            "    size: i32,\n" ++
            "    __cp_dropped: bool = false,\n" ++
            "    pub fn _create(allocator: std.mem.Allocator) !*Set {\n" ++
            "        const self = try allocator.create(Set);\n" ++
            "        self.* = .{ .allocator = allocator, ._map = std.HashMap(Message, void, MessageContext, std.hash_map.default_max_load_percentage).init(allocator), .size = 0, .__cp_dropped = false };\n" ++
            "        return self;\n" ++
            "    }\n" ++
            "    pub fn init(self: *Set) void { _ = self; }\n" ++
            "    pub fn __cp_deinit(self: *Set) void { self.release(); }\n" ++
            "    pub fn release(self: *Set) void { if (self.__cp_dropped) return; self.__cp_dropped = true; self._map.deinit(); self.allocator.destroy(self); }\n" ++
            "    pub fn add(self: *Set, value: anytype) *Set { self._map.put(cp_message_from(value), {}) catch unreachable; self.size = @intCast(self._map.count()); return self; }\n" ++
            "    pub fn has(self: *Set, value: anytype) bool { return self._map.contains(cp_message_from(value)); }\n" ++
            "    pub fn delete(self: *Set, value: anytype) bool { const r = self._map.remove(cp_message_from(value)); self.size = @intCast(self._map.count()); return r; }\n" ++
            "    pub fn clear(self: *Set) void { self._map.clearRetainingCapacity(); self.size = 0; }\n" ++
            "};\n"
        )?;
    }
    if (!cg.class_defs.contains("Map") && !cg.class_defs.contains("HashMap")) {
        cg.writeln("const HashMap = Map;")?;
    }
    if (!cg.class_defs.contains("Set") && !cg.class_defs.contains("HashSet")) {
        cg.writeln("const HashSet = Set;")?;
    }
}

fn emitReflectionPrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "pub const FieldInfo = struct { name: []const u8, typeName: []const u8, meta: *Map };\n" ++
        "pub const MethodInfo = struct { name: []const u8, returnTypeName: []const u8, paramNames: []const []const u8, isAsync: bool, isStatic: bool, meta: *Map };\n" ++
        "pub const TypeInfo = struct {\n" ++
        "    name: []const u8, isRef: bool, fields: []const FieldInfo, methods: []const MethodInfo, meta: *Map,\n" ++
        "    pub fn getField(self: *const TypeInfo, field_name: []const u8) ?FieldInfo { for (self.fields) |f| { if (std.mem.eql(u8, f.name, field_name)) return f; } return null; }\n" ++
        "    pub fn getMethod(self: *const TypeInfo, method_name: []const u8) ?MethodInfo { for (self.methods) |m| { if (std.mem.eql(u8, m.name, method_name)) return m; } return null; }\n" ++
        "};\n"
    )?;
}

fn emitSyncPrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "// --- Multithreading Synchronization Primitives (cap:sync) ---\n" ++
        "const NativeMutex = struct {\n" ++
        "    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),\n" ++
        "    pub fn lock(self: *NativeMutex) void { var spin: usize = 0; while (true) { if (self.state.cmpxchgWeak(0, 1, .acquire, .monotonic) == null) return; if (spin < 100) { std.atomic.spinLoopHint(); spin += 1; } else { std.Thread.yield() catch {}; } } }\n" ++
        "    pub fn unlock(self: *NativeMutex) void { _ = self.state.swap(0, .release); }\n" ++
        "    pub fn tryLock(self: *NativeMutex) bool { return self.state.cmpxchgWeak(0, 1, .acquire, .monotonic) == null; }\n" ++
        "    pub fn isLocked(self: *NativeMutex) bool { return self.state.load(.monotonic) != 0; }\n" ++
        "};\n" ++
        "const NativeRwLock = struct {\n" ++
        "    state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),\n" ++
        "    const WRITER_BIT: u32 = 1 << 31;\n" ++
        "    const READER_MASK: u32 = ~WRITER_BIT;\n" ++
        "    pub fn lockShared(self: *NativeRwLock) void { var spin: usize = 0; while (true) { const c = self.state.load(.monotonic); if ((c & WRITER_BIT) == 0) { if (self.state.cmpxchgWeak(c, c + 1, .acquire, .monotonic) == null) return; } if (spin < 100) { std.atomic.spinLoopHint(); spin += 1; } else { std.Thread.yield() catch {}; } } }\n" ++
        "    pub fn unlockShared(self: *NativeRwLock) void { while (true) { const c = self.state.load(.monotonic); if ((c & READER_MASK) == 0) return; if (self.state.cmpxchgWeak(c, c - 1, .release, .monotonic) == null) return; } }\n" ++
        "    pub fn tryLockShared(self: *NativeRwLock) bool { const c = self.state.load(.monotonic); if ((c & WRITER_BIT) != 0) return false; return self.state.cmpxchgWeak(c, c + 1, .acquire, .monotonic) == null; }\n" ++
        "    pub fn lockExclusive(self: *NativeRwLock) void { var spin: usize = 0; while (true) { if (self.state.cmpxchgWeak(0, WRITER_BIT, .acquire, .monotonic) == null) return; if (spin < 100) { std.atomic.spinLoopHint(); spin += 1; } else { std.Thread.yield() catch {}; } } }\n" ++
        "    pub fn unlockExclusive(self: *NativeRwLock) void { _ = self.state.cmpxchgStrong(WRITER_BIT, 0, .release, .monotonic); }\n" ++
        "    pub fn tryLockExclusive(self: *NativeRwLock) bool { return self.state.cmpxchgWeak(0, WRITER_BIT, .acquire, .monotonic) == null; }\n" ++
        "    pub fn isReadLocked(self: *NativeRwLock) bool { return (self.state.load(.monotonic) & READER_MASK) > 0; }\n" ++
        "    pub fn isWriteLocked(self: *NativeRwLock) bool { return (self.state.load(.monotonic) & WRITER_BIT) != 0; }\n" ++
        "};\n" ++
        "const CpBareMutex = struct { raw: NativeMutex = .{}, pub fn lock(self: *CpBareMutex) void { self.raw.lock(); } pub fn unlock(self: *CpBareMutex) void { self.raw.unlock(); } pub fn tryLock(self: *CpBareMutex) bool { return self.raw.tryLock(); } pub fn isLocked(self: *CpBareMutex) bool { return self.raw.isLocked(); } };\n" ++
        "const CpBareRwLock = struct { raw: NativeRwLock = .{}, pub fn lock(self: *CpBareRwLock) void { self.raw.lockExclusive(); } pub fn unlock(self: *CpBareRwLock) void { self.raw.unlockExclusive(); } pub fn lockShared(self: *CpBareRwLock) void { self.raw.lockShared(); } pub fn unlockShared(self: *CpBareRwLock) void { self.raw.unlockShared(); } pub fn read(self: *CpBareRwLock) void { self.raw.lockShared(); } pub fn write(self: *CpBareRwLock) void { self.raw.lockExclusive(); } pub fn tryLock(self: *CpBareRwLock) bool { return self.raw.tryLockExclusive(); } pub fn tryLockShared(self: *CpBareRwLock) bool { return self.raw.tryLockShared(); } pub fn tryRead(self: *CpBareRwLock) bool { return self.raw.tryLockShared(); } pub fn tryWrite(self: *CpBareRwLock) bool { return self.raw.tryLockExclusive(); } pub fn isReadLocked(self: *CpBareRwLock) bool { return self.raw.isReadLocked(); } pub fn isWriteLocked(self: *CpBareRwLock) bool { return self.raw.isWriteLocked(); } };\n" ++
        "fn LockGuard(comptime __T: type) type { return struct { const Self = @This(); mutex: *CpMutex(__T), data: *__T, pub fn __cp_deinit(self: Self) void { self.release(); } pub fn release(self: Self) void { self.mutex.raw.unlock(); } pub fn unlock(self: Self) void { self.release(); } }; }\n" ++
        "fn ReadGuard(comptime __T: type) type { return struct { const Self = @This(); rwlock: *CpRwLock(__T), data: *const __T, pub fn __cp_deinit(self: Self) void { self.release(); } pub fn release(self: Self) void { self.rwlock.raw.unlockShared(); } pub fn unlock(self: Self) void { self.release(); } }; }\n" ++
        "fn WriteGuard(comptime __T: type) type { return struct { const Self = @This(); rwlock: *CpRwLock(__T), data: *__T, pub fn __cp_deinit(self: Self) void { self.release(); } pub fn release(self: Self) void { self.rwlock.raw.unlockExclusive(); } pub fn unlock(self: Self) void { self.release(); } }; }\n" ++
        "fn CpMutex(comptime __T: type) type { return struct { const Self = @This(); raw: NativeMutex = .{}, data: __T, pub fn init(val: __T) Self { return .{ .data = val }; } pub fn lock(self: *Self) LockGuard(__T) { self.raw.lock(); return .{ .mutex = self, .data = &self.data }; } pub fn tryLock(self: *Self) ?LockGuard(__T) { if (self.raw.tryLock()) return LockGuard(__T){ .mutex = self, .data = &self.data }; return null; } pub fn isLocked(self: *Self) bool { return self.raw.isLocked(); } }; }\n" ++
        "fn CpRwLock(comptime __T: type) type { return struct { const Self = @This(); raw: NativeRwLock = .{}, data: __T, pub fn init(val: __T) Self { return .{ .data = val }; } pub fn read(self: *Self) ReadGuard(__T) { self.raw.lockShared(); return .{ .rwlock = self, .data = &self.data }; } pub fn tryRead(self: *Self) ?ReadGuard(__T) { if (self.raw.tryLockShared()) return ReadGuard(__T){ .rwlock = self, .data = &self.data }; return null; } pub fn write(self: *Self) WriteGuard(__T) { self.raw.lockExclusive(); return .{ .rwlock = self, .data = &self.data }; } pub fn tryWrite(self: *Self) ?WriteGuard(__T) { if (self.raw.tryLockExclusive()) return WriteGuard(__T){ .rwlock = self, .data = &self.data }; return null; } pub fn isReadLocked(self: *Self) bool { return self.raw.isReadLocked(); } pub fn isWriteLocked(self: *Self) bool { return self.raw.isWriteLocked(); } }; }\n" ++
        "fn CpAtomic(comptime __T: type) type { return struct { const Self = @This(); raw: std.atomic.Value(__T), pub fn init(val: __T) Self { return .{ .raw = std.atomic.Value(__T).init(val) }; } pub fn load(self: *const Self) __T { return self.raw.load(.seq_cst); } pub fn store(self: *Self, val: __T) void { self.raw.store(val, .seq_cst); } pub fn swap(self: *Self, val: __T) __T { return self.raw.swap(val, .seq_cst); } pub fn cas(self: *Self, expected: __T, desired: __T) bool { return self.raw.cmpxchgStrong(expected, desired, .seq_cst, .seq_cst) == null; } pub fn compareAndSwap(self: *Self, expected: __T, desired: __T) bool { return self.cas(expected, desired); } pub fn add(self: *Self, delta: __T) __T { return self.raw.fetchAdd(delta, .seq_cst); } pub fn sub(self: *Self, delta: __T) __T { return self.raw.fetchSub(delta, .seq_cst); } pub fn inc(self: *Self) __T { return self.add(1); } pub fn dec(self: *Self) __T { return self.sub(1); } }; }\n" ++
        "fn cp_make_mutex(val: anytype) CpMutex(@TypeOf(val)) { return CpMutex(@TypeOf(val)).init(val); }\n" ++
        "fn cp_make_rwlock(val: anytype) CpRwLock(@TypeOf(val)) { return CpRwLock(@TypeOf(val)).init(val); }\n" ++
        "fn CpAtomicConcreteType(comptime __T: type) type { if (__T == comptime_int) return i32; if (__T == comptime_float) return f32; return __T; }\n" ++
        "fn cp_make_atomic(val: anytype) CpAtomic(CpAtomicConcreteType(@TypeOf(val))) { const __T = CpAtomicConcreteType(@TypeOf(val)); return CpAtomic(__T).init(@as(__T, val)); }\n"
    )?;
}

fn emitJsonPrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "// --- CP Standard Native Built-in JSON & Zero-Copy DOM ---\n" ++
        "pub const JsonTag = enum(u8) {\n" ++
        "    Null = 0,\n" ++
        "    Bool = 1,\n" ++
        "    Number = 2,\n" ++
        "    String = 3,\n" ++
        "    Array = 4,\n" ++
        "    Object = 5,\n" ++
        "};\n" ++
        "pub const JsonField = struct {\n" ++
        "    key: []const u8 = \"\",\n" ++
        "    value: JsonValue = .{},\n" ++
        "};\n" ++
        "pub const JsonValue = struct {\n" ++
        "    tag: JsonTag = .Null,\n" ++
        "    bool_val: bool = false,\n" ++
        "    num_val: f64 = 0,\n" ++
        "    str_val: []const u8 = \"\",\n" ++
        "    arr_val: []JsonValue = &.{},\n" ++
        "    obj_val: []JsonField = &.{},\n" ++
        "    pub fn isNull(self: *const JsonValue) bool { return self.tag == .Null; }\n" ++
        "    pub fn isBool(self: *const JsonValue) bool { return self.tag == .Bool; }\n" ++
        "    pub fn isNumber(self: *const JsonValue) bool { return self.tag == .Number; }\n" ++
        "    pub fn isString(self: *const JsonValue) bool { return self.tag == .String; }\n" ++
        "    pub fn isArray(self: *const JsonValue) bool { return self.tag == .Array; }\n" ++
        "    pub fn isObject(self: *const JsonValue) bool { return self.tag == .Object; }\n" ++
        "    pub fn asBool(self: *const JsonValue) ?bool { if (self.tag == .Bool) return self.bool_val; return null; }\n" ++
        "    pub fn asNumber(self: *const JsonValue) ?f64 { if (self.tag == .Number) return self.num_val; return null; }\n" ++
        "    pub fn asString(self: *const JsonValue) ?[]const u8 { if (self.tag == .String) return self.str_val; return null; }\n" ++
        "    pub fn asArray(self: *const JsonValue) ?[]JsonValue { if (self.tag == .Array) return self.arr_val; return null; }\n" ++
        "    pub fn asObject(self: *const JsonValue) ?[]JsonField { if (self.tag == .Object) return self.obj_val; return null; }\n" ++
        "    pub fn len(self: *const JsonValue) usize {\n" ++
        "        return switch (self.tag) {\n" ++
        "            .Array => self.arr_val.len,\n" ++
        "            .Object => self.obj_val.len,\n" ++
        "            .String => self.str_val.len,\n" ++
        "            else => 0,\n" ++
        "        };\n" ++
        "    }\n" ++
        "    pub fn get(self: *const JsonValue, key: []const u8) ?JsonValue {\n" ++
        "        if (self.tag != .Object) return null;\n" ++
        "        for (self.obj_val) |field| {\n" ++
        "            if (std.mem.eql(u8, field.key, key)) return field.value;\n" ++
        "        }\n" ++
        "        return null;\n" ++
        "    }\n" ++
        "    pub fn getIndex(self: *const JsonValue, idx: usize) ?JsonValue {\n" ++
        "        if (self.tag != .Array or idx >= self.arr_val.len) return null;\n" ++
        "        return self.arr_val[idx];\n" ++
        "    }\n" ++
        "};\n" ++
        "pub const FastJsonScanner = struct {\n" ++
        "    pub fn indexOfQuoteOrEscape(input: []const u8) ?usize {\n" ++
        "        var i: usize = 0;\n" ++
        "        const n = input.len;\n" ++
        "        const t1: @Vector(16, u8) = @splat('\"');\n" ++
        "        const t2: @Vector(16, u8) = @splat('\\\\');\n" ++
        "        while (i + 16 <= n) {\n" ++
        "            const chunk: @Vector(16, u8) = input[i..][0..16].*;\n" ++
        "            const m1: u16 = @bitCast(chunk == t1);\n" ++
        "            const m2: u16 = @bitCast(chunk == t2);\n" ++
        "            const mask: u16 = m1 | m2;\n" ++
        "            if (mask != 0) {\n" ++
        "                const bit_idx = @ctz(mask);\n" ++
        "                return i + bit_idx;\n" ++
        "            }\n" ++
        "            i += 16;\n" ++
        "        }\n" ++
        "        while (i < n) : (i += 1) {\n" ++
        "            const c = input[i];\n" ++
        "            if (c == '\"' or c == '\\\\') return i;\n" ++
        "        }\n" ++
        "        return null;\n" ++
        "    }\n" ++
        "};\n" ++
        "pub const JsonParser = struct {\n" ++
        "    src: []const u8,\n" ++
        "    pos: usize = 0,\n" ++
        "    allocator: std.mem.Allocator,\n" ++
        "    pub fn init(allocator: std.mem.Allocator, src: []const u8) JsonParser {\n" ++
        "        return JsonParser{ .src = src, .pos = 0, .allocator = allocator };\n" ++
        "    }\n" ++
        "    pub fn skipWhitespace(self: *JsonParser) void {\n" ++
        "        while (self.pos < self.src.len) {\n" ++
        "            const c = self.src[self.pos];\n" ++
        "            if (c == ' ' or c == '\\t' or c == '\\r' or c == '\\n') {\n" ++
        "                self.pos += 1;\n" ++
        "            } else break;\n" ++
        "        }\n" ++
        "    }\n" ++
        "    pub fn parseString(self: *JsonParser) ![]const u8 {\n" ++
        "        self.skipWhitespace();\n" ++
        "        if (self.pos >= self.src.len or self.src[self.pos] != '\"') return error.InvalidToken;\n" ++
        "        self.pos += 1;\n" ++
        "        const start = self.pos;\n" ++
        "        const remaining = self.src[start..];\n" ++
        "        if (FastJsonScanner.indexOfQuoteOrEscape(remaining)) |offset| {\n" ++
        "            if (remaining[offset] == '\"') {\n" ++
        "                self.pos = start + offset + 1;\n" ++
        "                return self.src[start .. start + offset];\n" ++
        "            }\n" ++
        "        }\n" ++
        "        while (self.pos < self.src.len) {\n" ++
        "            const c = self.src[self.pos];\n" ++
        "            if (c == '\\\\') {\n" ++
        "                self.pos += 2;\n" ++
        "            } else if (c == '\"') {\n" ++
        "                const s = self.src[start..self.pos];\n" ++
        "                self.pos += 1;\n" ++
        "                return s;\n" ++
        "            } else {\n" ++
        "                self.pos += 1;\n" ++
        "            }\n" ++
        "        }\n" ++
        "        return error.UnexpectedEof;\n" ++
        "    }\n" ++
        "    pub fn parseNumber(self: *JsonParser) !f64 {\n" ++
        "        self.skipWhitespace();\n" ++
        "        const start = self.pos;\n" ++
        "        if (self.pos < self.src.len and (self.src[self.pos] == '-' or self.src[self.pos] == '+')) {\n" ++
        "            self.pos += 1;\n" ++
        "        }\n" ++
        "        while (self.pos < self.src.len) {\n" ++
        "            const c = self.src[self.pos];\n" ++
        "            if ((c >= '0' and c <= '9') or c == '.' or c == 'e' or c == 'E' or c == '+' or c == '-') {\n" ++
        "                self.pos += 1;\n" ++
        "            } else break;\n" ++
        "        }\n" ++
        "        return std.fmt.parseFloat(f64, self.src[start..self.pos]) catch error.InvalidToken;\n" ++
        "    }\n" ++
        "    pub fn parseValue(self: *JsonParser) anyerror!JsonValue {\n" ++
        "        self.skipWhitespace();\n" ++
        "        if (self.pos >= self.src.len) return error.UnexpectedEof;\n" ++
        "        const ch = self.src[self.pos];\n" ++
        "        if (ch == 'n' and self.pos + 4 <= self.src.len and std.mem.eql(u8, self.src[self.pos .. self.pos + 4], \"null\")) {\n" ++
        "            self.pos += 4;\n" ++
        "            return JsonValue{ .tag = .Null };\n" ++
        "        }\n" ++
        "        if (ch == 't' and self.pos + 4 <= self.src.len and std.mem.eql(u8, self.src[self.pos .. self.pos + 4], \"true\")) {\n" ++
        "            self.pos += 4;\n" ++
        "            return JsonValue{ .tag = .Bool, .bool_val = true };\n" ++
        "        }\n" ++
        "        if (ch == 'f' and self.pos + 5 <= self.src.len and std.mem.eql(u8, self.src[self.pos .. self.pos + 5], \"false\")) {\n" ++
        "            self.pos += 5;\n" ++
        "            return JsonValue{ .tag = .Bool, .bool_val = false };\n" ++
        "        }\n" ++
        "        if (ch == '\"') return JsonValue{ .tag = .String, .str_val = try self.parseString() };\n" ++
        "        if (ch == '-' or (ch >= '0' and ch <= '9')) return JsonValue{ .tag = .Number, .num_val = try self.parseNumber() };\n" ++
        "        if (ch == '[') return self.parseArray();\n" ++
        "        if (ch == '{') return self.parseObject();\n" ++
        "        return error.InvalidToken;\n" ++
        "    }\n" ++
        "    pub fn parseArray(self: *JsonParser) anyerror!JsonValue {\n" ++
        "        self.pos += 1;\n" ++
        "        self.skipWhitespace();\n" ++
        "        var list: std.ArrayList(JsonValue) = .empty;\n" ++
        "        if (self.pos < self.src.len and self.src[self.pos] == ']') {\n" ++
        "            self.pos += 1;\n" ++
        "            return JsonValue{ .tag = .Array, .arr_val = try list.toOwnedSlice(self.allocator) };\n" ++
        "        }\n" ++
        "        while (true) {\n" ++
        "            const val = try self.parseValue();\n" ++
        "            try list.append(self.allocator, val);\n" ++
        "            self.skipWhitespace();\n" ++
        "            if (self.pos >= self.src.len) return error.UnexpectedEof;\n" ++
        "            const sep = self.src[self.pos];\n" ++
        "            if (sep == ']') {\n" ++
        "                self.pos += 1;\n" ++
        "                break;\n" ++
        "            } else if (sep == ',') {\n" ++
        "                self.pos += 1;\n" ++
        "            } else return error.ExpectedComma;\n" ++
        "        }\n" ++
        "        return JsonValue{ .tag = .Array, .arr_val = try list.toOwnedSlice(self.allocator) };\n" ++
        "    }\n" ++
        "    pub fn parseObject(self: *JsonParser) anyerror!JsonValue {\n" ++
        "        self.pos += 1;\n" ++
        "        self.skipWhitespace();\n" ++
        "        var list: std.ArrayList(JsonField) = .empty;\n" ++
        "        if (self.pos < self.src.len and self.src[self.pos] == '}') {\n" ++
        "            self.pos += 1;\n" ++
        "            return JsonValue{ .tag = .Object, .obj_val = try list.toOwnedSlice(self.allocator) };\n" ++
        "        }\n" ++
        "        while (true) {\n" ++
        "            const key = try self.parseString();\n" ++
        "            self.skipWhitespace();\n" ++
        "            if (self.pos >= self.src.len or self.src[self.pos] != ':') return error.ExpectedColon;\n" ++
        "            self.pos += 1;\n" ++
        "            const val = try self.parseValue();\n" ++
        "            try list.append(self.allocator, JsonField{ .key = key, .value = val });\n" ++
        "            self.skipWhitespace();\n" ++
        "            if (self.pos >= self.src.len) return error.UnexpectedEof;\n" ++
        "            const sep = self.src[self.pos];\n" ++
        "            if (sep == '}') {\n" ++
        "                self.pos += 1;\n" ++
        "                break;\n" ++
        "            } else if (sep == ',') {\n" ++
        "                self.pos += 1;\n" ++
        "            } else return error.ExpectedComma;\n" ++
        "        }\n" ++
        "        return JsonValue{ .tag = .Object, .obj_val = try list.toOwnedSlice(self.allocator) };\n" ++
        "    }\n" ++
        "};\n" ++
        "pub const JSON = struct {\n" ++
        "    pub fn parse(allocator: std.mem.Allocator, src: []const u8) anyerror!JsonValue {\n" ++
        "        var p = JsonParser.init(allocator, src);\n" ++
        "        return p.parseValue();\n" ++
        "    }\n" ++
        "    pub fn stringify(obj: anytype) []const u8 { return std.fmt.allocPrint(std.heap.smp_allocator, \"{f}\", .{std.json.fmt(obj, .{})}) catch unreachable; }\n" ++
        "};\n"
    )?;
}

fn emitIndexAndMessagePrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "fn CpIndexReturnType(comptime __T: type) type { if (@typeInfo(__T) == .pointer) { const Child = @typeInfo(__T).pointer.child; if (@typeInfo(Child) == .@\"struct\" and @hasDecl(Child, \"get\")) return ?Message; if (@typeInfo(Child) == .array) return @typeInfo(Child).array.child; if (@typeInfo(Child) == .pointer and @typeInfo(Child).pointer.size == .slice) return @typeInfo(Child).pointer.child; } if (@typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .slice) return @typeInfo(__T).pointer.child; if (@typeInfo(__T) == .array) return @typeInfo(__T).array.child; return ?Message; }\n" ++
        "fn cp_index_get(container: anytype, key: anytype) CpIndexReturnType(@TypeOf(container)) { const __T = @TypeOf(container); if (comptime (@typeInfo(__T) == .pointer and @typeInfo(@typeInfo(__T).pointer.child) == .@\"struct\" and @hasDecl(@typeInfo(__T).pointer.child, \"get\"))) { return container.get(key); } else if (comptime (@typeInfo(__T) == .pointer and @typeInfo(@typeInfo(__T).pointer.child) == .pointer and @typeInfo(@typeInfo(__T).pointer.child).pointer.size == .slice)) { return container.*[@as(usize, @intCast(key))]; } else { return container[@as(usize, @intCast(key))]; } }\n" ++
        "fn cp_index_assign(container: anytype, key: anytype, value: anytype) void { const __T = @TypeOf(container); if (comptime (@typeInfo(__T) == .pointer and @typeInfo(@typeInfo(__T).pointer.child) == .@\"struct\" and @hasDecl(@typeInfo(__T).pointer.child, \"set\"))) { _ = container.set(key, value); } else if (comptime (@typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .slice)) { @constCast(container)[@as(usize, @intCast(key))] = value; } else { container[@as(usize, @intCast(key))] = value; } }\n" ++
        "fn cp_message_from(v: anytype) Message { const __T = @TypeOf(v); if (__T == Message) return v; if (__T == []Message or __T == []const Message) return .{ .array = @constCast(v) }; if (__T == i32 or __T == comptime_int) return .{ .int = @intCast(v) }; if (__T == bool) return .{ .boolean = v }; if (__T == f32 or __T == comptime_float) return .{ .float = @floatCast(v) }; if (__T == []const u8 or __T == []u8) return .{ .string = v }; if (@typeInfo(__T) == .pointer) { const Child = @typeInfo(__T).pointer.child; if (Child == u8) return .{ .string = v }; if (@typeInfo(Child) == .array and @typeInfo(Child).array.child == u8) { const s: []const u8 = v; return .{ .string = s }; } return .{ .any = @ptrCast(@constCast(v)) }; } return .{ .any = @ptrCast(@constCast(&v)) }; }\n"
    )?;
}

fn emitAddHelper(cg: *Codegen, with_msg: bool): RaiiColError!void {
    if (with_msg) {
        cg.writeln("fn CpAddReturn(comptime Ta: type, comptime Tb: type) type { if (Ta == Message and Tb == Message) return i32; if (is_string_like(Ta) or is_string_like(Tb)) return []const u8; if (Ta == comptime_int and Tb == comptime_int) return i32; if (Ta == comptime_int) return Tb; if (Tb == comptime_int) return Ta; return Ta; }")?;
    } else {
        cg.writeln("fn CpAddReturn(comptime Ta: type, comptime Tb: type) type { if (is_string_like(Ta) or is_string_like(Tb)) return []const u8; if (Ta == comptime_int and Tb == comptime_int) return i32; if (Ta == comptime_int) return Tb; if (Tb == comptime_int) return Ta; return Ta; }")?;
    }
    cg.writeln("fn cp_add(__cp_a: anytype, __cp_b: anytype) CpAddReturn(@TypeOf(__cp_a), @TypeOf(__cp_b)) { const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b); if (comptime (is_string_like(__cp_Ta) and is_string_like(__cp_Tb))) { return std.fmt.allocPrint(std.heap.page_allocator, \"{s}{s}\", .{ to_string_slice(__cp_a), to_string_slice(__cp_b) }) catch unreachable; } else if (comptime (@typeInfo(__cp_Ta) == .int and @typeInfo(__cp_Tb) == .int)) { return __cp_a + @as(__cp_Ta, @intCast(__cp_b)); } else { return __cp_a + __cp_b; } }")?;
}

fn emitResultErrorHelpers(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "fn CpUnwrapOkType(comptime __T: type) type { if (is_cp_result(__T)) { const OkT = @FieldType(__T, \"ok\"); if (@typeInfo(OkT) == .optional) return @typeInfo(OkT).optional.child; return OkT; } if (@typeInfo(__T) == .error_union) { const P = @typeInfo(__T).error_union.payload; if (@typeInfo(P) == .optional) return @typeInfo(P).optional.child; return P; } if (@typeInfo(__T) == .optional) return @typeInfo(__T).optional.child; return __T; }\n" ++
        "fn CpUnwrapResultOkType(comptime __T: type) type { if (is_cp_result(__T)) return @FieldType(__T, \"ok\"); if (@typeInfo(__T) == .error_union) return @typeInfo(__T).error_union.payload; if (@typeInfo(__T) == .optional) return @typeInfo(__T).optional.child; return __T; }\n" ++
        "fn CpUnwrapErrType(comptime __T: type) type { if (is_cp_result(__T)) return @FieldType(__T, \"err\"); if (@typeInfo(__T) == .error_union) return @typeInfo(__T).error_union.error_set; return anyerror; }\n" ++
        "fn cp_has_ok_val(v: anytype) bool { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) { if (v != .ok) return false; const OkT = @FieldType(__T, \"ok\"); if (comptime @typeInfo(OkT) == .optional) { return v.ok != null; } else { return true; } } else if (comptime @typeInfo(__T) == .error_union) { const Payload = @typeInfo(__T).error_union.payload; if (comptime @typeInfo(Payload) == .optional) { if (v) |opt_val| return opt_val != null else |_| return false; } else { if (v) |_| return true else |_| return false; } } else if (comptime @typeInfo(__T) == .optional) { return v != null; } else if (comptime @typeInfo(__T) == .error_set) { return false; } else { return true; } }\n" ++
        "fn cp_is_result_ok(v: anytype) bool { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) { return v == .ok; } else if (comptime @typeInfo(__T) == .error_union) { if (v) |_| return true else |_| return false; } else if (comptime @typeInfo(__T) == .optional) { return v != null; } else if (comptime @typeInfo(__T) == .error_set) { return false; } else { return true; } }\n" ++
        "fn cp_unwrap_ok_val(v: anytype) CpUnwrapOkType(@TypeOf(v)) { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) { const OkT = @FieldType(__T, \"ok\"); if (comptime @typeInfo(OkT) == .optional) { return v.ok.?; } else { return v.ok; } } else if (comptime @typeInfo(__T) == .error_union) { const payload = v catch unreachable; if (comptime @typeInfo(@TypeOf(payload)) == .optional) { return payload.?; } else { return payload; } } else if (comptime @typeInfo(__T) == .optional) { return v.?; } else { return v; } }\n" ++
        "fn cp_unwrap_result_ok(v: anytype) CpUnwrapResultOkType(@TypeOf(v)) { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) return v.ok; if (comptime @typeInfo(__T) == .error_union) return v catch unreachable; if (comptime @typeInfo(__T) == .optional) return v.?; return v; }\n" ++
        "fn cp_unwrap_err_val(v: anytype) CpUnwrapErrType(@TypeOf(v)) { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) return v.err; if (comptime @typeInfo(__T) == .error_union) { if (v) |_| unreachable else |e| return e; } return v; }\n" ++
        "fn cp_is_null_val(v: anytype) bool { const __T = @TypeOf(v); if (comptime is_cp_result(__T)) { if (v != .ok) return false; const OkT = @FieldType(__T, \"ok\"); if (comptime @typeInfo(OkT) == .optional) { return v.ok == null; } else { return false; } } else if (comptime @typeInfo(__T) == .optional) { return v == null; } else { return false; } }\n" ++
        "fn cp_convert_err(comptime __CpTargetErr: type, __cp_err_val: anytype) __CpTargetErr { const __CpSrcType = @TypeOf(__cp_err_val); if (comptime __CpSrcType == __CpTargetErr) return __cp_err_val; if (comptime @typeInfo(__CpTargetErr) == .@\"union\" and @hasDecl(__CpTargetErr, \"__from\")) return __CpTargetErr.__from(__cp_err_val); if (comptime @hasDecl(__CpTargetErr, \"from\")) return __CpTargetErr.from(__cp_err_val); return __cp_err_val; }\n" ++
        "fn cp_match_tag(__cp_val: anytype, comptime __cp_tag: anytype) bool { const __T = @TypeOf(__cp_val); if (comptime @typeInfo(__T) == .@\"enum\") return __cp_val == __cp_tag; if (comptime @typeInfo(__T) == .error_set) return __cp_val == @field(anyerror, @tagName(__cp_tag)); if (comptime @typeInfo(__T) == .@\"union\") return std.meta.activeTag(__cp_val) == __cp_tag; return false; }\n"
    )?;
}

fn emitNullCoalesceHelpers(cg: *Codegen, with_msg: bool): RaiiColError!void {
    * = with_msg;
    cg.writeln("fn CpNullCoalesceReturn(comptime TOpt: type, comptime TFb: type) type { if (@typeInfo(TOpt) == .optional) { const Child = @typeInfo(TOpt).optional.child; if (is_string_like(Child)) return []const u8; return Child; } return CpValType(TFb); }")?;
    cg.writeln("fn cp_null_coalesce(opt_val: anytype, fallback: anytype) CpNullCoalesceReturn(@TypeOf(opt_val), @TypeOf(fallback)) { const TOpt = @TypeOf(opt_val); const RType = CpNullCoalesceReturn(TOpt, @TypeOf(fallback)); if (comptime @typeInfo(TOpt) == .optional) { if (opt_val) |v| { return if (comptime is_string_like(RType)) to_string_slice(v) else v; } else { return if (comptime is_string_like(RType)) to_string_slice(fallback) else fallback; } } return cp_val(fallback); }")?;
}

fn emitFmtHelper(cg: *Codegen, with_msg: bool): RaiiColError!void {
    * = with_msg;
    cg.writeln("fn cp_fmt(v: anytype) []const u8 { const __T = @TypeOf(v); if (comptime is_string_like(__T)) { return to_string_slice(v); } else if (comptime __T == bool) { return if (v) \"true\" else \"false\"; } else if (comptime (@typeInfo(__T) == .int or __T == comptime_int)) { return std.fmt.allocPrint(std.heap.page_allocator, \"{d}\", .{v}) catch unreachable; } else if (comptime (@typeInfo(__T) == .float or __T == comptime_float)) { return std.fmt.allocPrint(std.heap.page_allocator, \"{d}\", .{v}) catch unreachable; } else if (comptime @typeInfo(__T) == .@\"enum\") { return @tagName(v); } else if (comptime @typeInfo(__T) == .optional) { if (v) |unwrapped| return cp_fmt(unwrapped); return \"null\"; } else { return std.fmt.allocPrint(std.heap.page_allocator, \"{any}\", .{v}) catch unreachable; } }")?;
}

fn emitEqualityHelpers(cg: *Codegen, with_msg: bool): RaiiColError!void {
    cg.writeln("fn cp_eq_impl(__cp_a: anytype, __cp_b: anytype) bool {")?;
    cg.writeln("    const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b);")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .null and @typeInfo(__cp_Tb) == .null) return true;")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .null) { if (comptime @typeInfo(__cp_Tb) == .optional) return __cp_b == null; return false; }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Tb) == .null) { if (comptime @typeInfo(__cp_Ta) == .optional) return __cp_a == null; return false; }")?;
    if (with_msg) {
        cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .optional and @typeInfo(__cp_Ta).optional.child == Message) { if (__cp_a) |__cp_ua| return cp_eq_impl(__cp_ua, __cp_b); return false; }")?;
        cg.writeln("    if (comptime @typeInfo(__cp_Tb) == .optional and @typeInfo(__cp_Tb).optional.child == Message) { if (__cp_b) |__cp_ub| return cp_eq_impl(__cp_a, __cp_ub); return false; }")?;
        cg.writeln("    if (comptime __cp_Ta == Message and is_string_like(__cp_Tb)) { return switch (__cp_a) { .string => |__cp_s| std.mem.eql(u8, __cp_s, to_string_slice(__cp_b)), else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Tb == Message and is_string_like(__cp_Ta)) { return switch (__cp_b) { .string => |__cp_s| std.mem.eql(u8, to_string_slice(__cp_a), __cp_s), else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Ta == Message and (__cp_Tb == i32 or __cp_Tb == comptime_int)) { return switch (__cp_a) { .int => |__cp_i| __cp_i == __cp_b, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Tb == Message and (__cp_Ta == i32 or __cp_Ta == comptime_int)) { return switch (__cp_b) { .int => |__cp_i| __cp_a == __cp_i, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Ta == Message and (__cp_Tb == f32 or __cp_Tb == comptime_float)) { return switch (__cp_a) { .float => |__cp_f| __cp_f == __cp_b, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Tb == Message and (__cp_Ta == f32 or __cp_Ta == comptime_float)) { return switch (__cp_b) { .float => |__cp_f| __cp_a == __cp_f, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Ta == Message and __cp_Tb == bool) { return switch (__cp_a) { .boolean => |__cp_bl| __cp_bl == __cp_b, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Tb == Message and __cp_Ta == bool) { return switch (__cp_b) { .boolean => |__cp_bl| __cp_a == __cp_bl, else => false, }; }")?;
        cg.writeln("    if (comptime __cp_Ta == Message and __cp_Tb == Message) { return MessageContext.eql(.{}, __cp_a, __cp_b); }")?;
    }
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .pointer and @typeInfo(__cp_Ta).pointer.size == .many and @typeInfo(__cp_Tb) == .pointer and @typeInfo(__cp_Tb).pointer.size == .many) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime is_string_like(__cp_Ta) and is_string_like(__cp_Tb)) { return std.mem.eql(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)); }")?;
    cg.writeln("    if (comptime (@typeInfo(__cp_Ta) == .int or __cp_Ta == comptime_int) and (@typeInfo(__cp_Tb) == .int or __cp_Tb == comptime_int)) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime (@typeInfo(__cp_Ta) == .float or __cp_Ta == comptime_float) and (@typeInfo(__cp_Tb) == .float or __cp_Tb == comptime_float)) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .optional and @typeInfo(__cp_Tb) == .optional) { if (__cp_a) |__cp_va| { if (__cp_b) |__cp_vb| return cp_eq_impl(__cp_va, __cp_vb); return false; } else { return __cp_b == null; } }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .optional) { if (__cp_a) |__cp_va| return cp_eq_impl(__cp_va, __cp_b); return false; }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Tb) == .optional) { if (__cp_b) |__cp_vb| return cp_eq_impl(__cp_a, __cp_vb); return false; }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .error_set and @typeInfo(__cp_Tb) == .error_set) return @as(anyerror, __cp_a) == @as(anyerror, __cp_b);")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .error_union and @typeInfo(__cp_Tb) == .error_set) { if (__cp_a) |_| return false else |err_a| return @as(anyerror, err_a) == @as(anyerror, __cp_b); }")?;
    cg.writeln("    if (comptime @typeInfo(__cp_Ta) == .error_set and @typeInfo(__cp_Tb) == .error_union) { if (__cp_b) |_| return false else |err_b| return @as(anyerror, __cp_a) == @as(anyerror, err_b); }")?;
    cg.writeln("    if (comptime __cp_Ta != __cp_Tb) return false;")?;
    cg.writeln("    return __cp_a == __cp_b;")?;
    cg.writeln("}")?;
    cg.writeln("inline fn cp_eq(__cp_a: anytype, __cp_b: anytype) bool {")?;
    cg.writeln("    const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b);")?;
    cg.writeln("    if (comptime __cp_Ta == type and __cp_Tb == type) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime (@typeInfo(__cp_Ta) == .int or __cp_Ta == comptime_int) and (@typeInfo(__cp_Tb) == .int or __cp_Tb == comptime_int)) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime (@typeInfo(__cp_Ta) == .float or __cp_Ta == comptime_float) and (@typeInfo(__cp_Tb) == .float or __cp_Tb == comptime_float)) { return __cp_a == __cp_b; }")?;
    cg.writeln("    if (comptime __cp_Ta == bool and __cp_Tb == bool) { return __cp_a == __cp_b; }")?;
    cg.writeln("    return cp_eq_impl(__cp_a, __cp_b);")?;
    cg.writeln("}")?;
    cg.writeln("inline fn cp_neq(__cp_a: anytype, __cp_b: anytype) bool { return !cp_eq(__cp_a, __cp_b); }")?;
    cg.writeln("fn cp_eql_raw(__cp_a: anytype, __cp_b: anytype) bool { const __T = @TypeOf(__cp_a); const __Tb = @TypeOf(__cp_b); if (comptime @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .many and @typeInfo(__Tb) == .pointer and @typeInfo(__Tb).pointer.size == .many) { return __cp_a == __cp_b; } if (comptime is_string_like(__T) and is_string_like(__Tb)) { return std.mem.eql(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)); } if (comptime __T != __Tb) { return cp_eq(__cp_a, __cp_b); } switch (comptime @typeInfo(__T)) { .int, .float, .bool, .@\"enum\" => return __cp_a == __cp_b, .optional => { if (__cp_a) |__va| { if (__cp_b) |__vb| return cp_eql_val(__va, __vb); return false; } return __cp_b == null; }, .@\"union\" => |__u| { if (comptime __u.tag_type != null) { if (std.meta.activeTag(__cp_a) != std.meta.activeTag(__cp_b)) return false; switch (__cp_a) { inline else => |__pa, __tag| { if (comptime @TypeOf(__pa) == void) return true; return cp_eql_val(__pa, @field(__cp_b, @tagName(__tag))); }, } } return false; }, .@\"struct\" => |__st| { inline for (__st.field_names, __st.field_attrs) |__fname, __fattr| { if (comptime !__fattr.@\"comptime\") { if (!cp_eql_val(@field(__cp_a, __fname), @field(__cp_b, __fname))) return false; } } return true; }, .array => { for (__cp_a, __cp_b) |__ea, __eb| { if (!cp_eql_val(__ea, __eb)) return false; } return true; }, .pointer => |__p| { if (comptime __p.size == .slice) { if (__cp_a.len != __cp_b.len) return false; for (__cp_a, __cp_b) |__ea, __eb| { if (!cp_eql_val(__ea, __eb)) return false; } return true; } return __cp_a == __cp_b; }, else => return std.meta.eql(__cp_a, __cp_b), } }")?;
    cg.writeln("fn cp_eql_val(__cp_a: anytype, __cp_b: anytype) bool { const __T = @TypeOf(__cp_a); const __Tb = @TypeOf(__cp_b); if (comptime __T == __Tb and (@typeInfo(__T) == .@\"struct\" or @typeInfo(__T) == .@\"enum\" or @typeInfo(__T) == .@\"union\") and @hasDecl(__T, \"eq\")) { return __cp_a.eq(__cp_b); } if (comptime __T == __Tb and @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and (@typeInfo(@typeInfo(__T).pointer.child) == .@\"struct\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"enum\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"union\") and @hasDecl(@typeInfo(__T).pointer.child, \"eq\")) { return __cp_a.eq(__cp_b); } return cp_eql_raw(__cp_a, __cp_b); }")?;
}

fn emitComparisonHelpers(cg: *Codegen): RaiiColError!void {
    cg.writeln("fn cp_lt(__cp_a: anytype, __cp_b: anytype) bool { const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b); if (comptime is_string_like(__cp_Ta) and is_string_like(__cp_Tb)) { return std.mem.order(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)) == .lt; } return __cp_a < __cp_b; }")?;
    cg.writeln("fn cp_gt(__cp_a: anytype, __cp_b: anytype) bool { const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b); if (comptime is_string_like(__cp_Ta) and is_string_like(__cp_Tb)) { return std.mem.order(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)) == .gt; } return __cp_a > __cp_b; }")?;
    cg.writeln("fn cp_lte(__cp_a: anytype, __cp_b: anytype) bool { const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b); if (comptime is_string_like(__cp_Ta) and is_string_like(__cp_Tb)) { const __cp_ord = std.mem.order(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)); return __cp_ord == .lt or __cp_ord == .eq; } return __cp_a <= __cp_b; }")?;
    cg.writeln("fn cp_gte(__cp_a: anytype, __cp_b: anytype) bool { const __cp_Ta = @TypeOf(__cp_a); const __cp_Tb = @TypeOf(__cp_b); if (comptime is_string_like(__cp_Ta) and is_string_like(__cp_Tb)) { const __cp_ord = std.mem.order(u8, to_string_slice(__cp_a), to_string_slice(__cp_b)); return __cp_ord == .gt or __cp_ord == .eq; } return __cp_a >= __cp_b; }")?;
    cg.writeln("fn cp_cmp_raw(__cp_a: anytype, __cp_b: anytype) i32 { const __T = @TypeOf(__cp_a); const __Tb = @TypeOf(__cp_b); if (comptime is_string_like(__T) and is_string_like(__Tb)) { return switch (std.mem.order(u8, to_string_slice(__cp_a), to_string_slice(__cp_b))) { .lt => -1, .gt => 1, .eq => 0 }; } if (comptime __T != __Tb) return 0; switch (comptime @typeInfo(__T)) { .int, .float => { if (__cp_a < __cp_b) return -1; if (__cp_a > __cp_b) return 1; return 0; }, .bool => { if (__cp_a == __cp_b) return 0; return if (!__cp_a and __cp_b) -1 else 1; }, .@\"enum\" => { const __ia = @intFromEnum(__cp_a); const __ib = @intFromEnum(__cp_b); if (__ia < __ib) return -1; if (__ia > __ib) return 1; return 0; }, .optional => { if (__cp_a) |__va| { if (__cp_b) |__vb| return cp_cmp_val(__va, __vb); return 1; } return if (__cp_b != null) -1 else 0; }, .@\"union\" => |__u| { if (comptime __u.tag_type != null) { const __ta = @intFromEnum(std.meta.activeTag(__cp_a)); const __tb = @intFromEnum(std.meta.activeTag(__cp_b)); if (__ta < __tb) return -1; if (__ta > __tb) return 1; switch (__cp_a) { inline else => |__pa, __tag| { if (comptime @TypeOf(__pa) == void) return 0; return cp_cmp_val(__pa, @field(__cp_b, @tagName(__tag))); }, } } return 0; }, .@\"struct\" => |__st| { inline for (__st.field_names, __st.field_attrs) |__fname, __fattr| { if (comptime !__fattr.@\"comptime\") { const __c = cp_cmp_val(@field(__cp_a, __fname), @field(__cp_b, __fname)); if (__c != 0) return __c; } } return 0; }, else => return 0, } }")?;
    cg.writeln("fn cp_cmp_val(__cp_a: anytype, __cp_b: anytype) i32 { const __T = @TypeOf(__cp_a); const __Tb = @TypeOf(__cp_b); if (comptime __T == __Tb and (@typeInfo(__T) == .@\"struct\" or @typeInfo(__T) == .@\"enum\" or @typeInfo(__T) == .@\"union\") and @hasDecl(__T, \"cmp\")) { return __cp_a.cmp(__cp_b); } if (comptime __T == __Tb and @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and (@typeInfo(@typeInfo(__T).pointer.child) == .@\"struct\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"enum\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"union\") and @hasDecl(@typeInfo(__T).pointer.child, \"cmp\")) { return __cp_a.cmp(__cp_b); } return cp_cmp_raw(__cp_a, __cp_b); }")?;
}

fn emitHashAndDefaultHelpers(cg: *Codegen): RaiiColError!void {
    cg.writeln("fn cp_hash_raw(__cp_val: anytype) usize { const __T = @TypeOf(__cp_val); if (comptime is_string_like(__T)) { const __cp_s = to_string_slice(__cp_val); var __cp_h: usize = 2166136261; for (__cp_s) |__cp_byte| { __cp_h = (__cp_h ^ __cp_byte) *% 16777619; } return __cp_h; } switch (comptime @typeInfo(__T)) { .int, .float, .bool => { var __cp_h: usize = 2166136261; const __cp_bytes = std.mem.asBytes(&__cp_val); for (__cp_bytes) |__cp_byte| { __cp_h = (__cp_h ^ __cp_byte) *% 16777619; } return __cp_h; }, .@\"enum\" => { const __cp_tag: usize = @intCast(@intFromEnum(__cp_val)); return (__cp_tag ^ 2166136261) *% 16777619; }, .optional => { if (__cp_val) |__cp_inner| { return (cp_hash_val(__cp_inner) ^ 1) *% 16777619; } return 0; }, .@\"union\" => |__cp_u| { if (comptime __cp_u.tag_type != null) { const __cp_tag: usize = @intCast(@intFromEnum(std.meta.activeTag(__cp_val))); var __cp_h: usize = (__cp_tag ^ 2166136261) *% 16777619; switch (__cp_val) { inline else => |__cp_p| { if (comptime @TypeOf(__cp_p) != void) { __cp_h = (__cp_h *% 16777619) ^ cp_hash_val(__cp_p); } }, } return __cp_h; } return 0; }, .@\"struct\" => |__cp_st| { var __cp_h: usize = 2166136261; inline for (__cp_st.field_names, __cp_st.field_attrs) |__fname, __fattr| { if (comptime !__fattr.@\"comptime\") { __cp_h = (__cp_h *% 16777619) ^ cp_hash_val(@field(__cp_val, __fname)); } } return __cp_h; }, .array => { var __cp_h: usize = 2166136261; for (__cp_val) |__cp_elem| { __cp_h = (__cp_h *% 16777619) ^ cp_hash_val(__cp_elem); } return __cp_h; }, .pointer => |__cp_p| { if (comptime __cp_p.size == .one and (@typeInfo(__cp_p.child) == .@\"struct\" or @typeInfo(__cp_p.child) == .@\"enum\" or @typeInfo(__cp_p.child) == .@\"union\")) { return cp_hash_val(__cp_val.*); } return 0; }, else => return 0, } }")?;
    cg.writeln("fn cp_hash_val(__cp_val: anytype) usize { const __T = @TypeOf(__cp_val); if (comptime (@typeInfo(__T) == .@\"struct\" or @typeInfo(__T) == .@\"enum\" or @typeInfo(__T) == .@\"union\") and @hasDecl(__T, \"hash\")) { return __cp_val.hash(); } if (comptime @typeInfo(__T) == .pointer and @typeInfo(__T).pointer.size == .one and (@typeInfo(@typeInfo(__T).pointer.child) == .@\"struct\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"enum\" or @typeInfo(@typeInfo(__T).pointer.child) == .@\"union\") and @hasDecl(@typeInfo(__T).pointer.child, \"hash\")) { return __cp_val.hash(); } return cp_hash_raw(__cp_val); }")?;
    cg.writeln("fn cp_default_raw(comptime __T: type) __T { switch (comptime @typeInfo(__T)) { .int => return 0, .float => return 0.0, .bool => return false, .optional => return null, .@\"enum\" => |__cp_e| return @field(__T, __cp_e.field_names[0]), .@\"union\" => |__cp_u| { inline for (__cp_u.field_names, __cp_u.field_types) |__uname, __utype| { if (comptime __utype == void) { return @unionInit(__T, __uname, {}); } } return @unionInit(__T, __cp_u.field_names[0], cp_default_val(__cp_u.field_types[0])); }, .@\"struct\" => |__cp_st| { var __cp_res: __T = undefined; inline for (__cp_st.field_names, __cp_st.field_types, __cp_st.field_attrs) |__fname, __ftype, __fattr| { if (comptime !__fattr.@\"comptime\") { if (comptime __fattr.defaultValue(__ftype)) |__cp_dv| { @field(__cp_res, __fname) = __cp_dv; } else { @field(__cp_res, __fname) = cp_default_val(__ftype); } } } return __cp_res; }, .pointer => |__cp_p| { if (comptime __cp_p.size == .slice) return &.{}; return std.mem.zeroes(__T); }, else => return std.mem.zeroes(__T), } }")?;
    cg.writeln("fn cp_default_val(comptime __T: type) __T { if (comptime (@typeInfo(__T) == .@\"struct\" or @typeInfo(__T) == .@\"enum\" or @typeInfo(__T) == .@\"union\") and @hasDecl(__T, \"default\")) { return __T.default(); } return cp_default_raw(__T); }")?;
}

fn emitShiftHelpers(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "fn cp_shl(val: anytype, shift: anytype) if (@typeInfo(@TypeOf(val)) == .comptime_int and @typeInfo(@TypeOf(shift)) != .comptime_int) i64 else @TypeOf(val) { const __T = @TypeOf(val); if (comptime @typeInfo(__T) == .comptime_int) { if (comptime @typeInfo(@TypeOf(shift)) == .comptime_int) return val << shift; const u_s: usize = @intCast(shift); return @as(i64, val) << @as(u6, @truncate(u_s)); } if (comptime @typeInfo(__T) == .int) { const ST = std.math.Log2Int(__T); const u_s: usize = @intCast(shift); return val << @as(ST, @truncate(u_s)); } return val << shift; }\n" ++
        "fn cp_shr(val: anytype, shift: anytype) if (@typeInfo(@TypeOf(val)) == .comptime_int and @typeInfo(@TypeOf(shift)) != .comptime_int) i64 else @TypeOf(val) { const __T = @TypeOf(val); if (comptime @typeInfo(__T) == .comptime_int) { if (comptime @typeInfo(@TypeOf(shift)) == .comptime_int) return val >> shift; const u_s: usize = @intCast(shift); return @as(i64, val) >> @as(u6, @truncate(u_s)); } if (comptime @typeInfo(__T) == .int) { const ST = std.math.Log2Int(__T); const u_s: usize = @intCast(shift); return val >> @as(ST, @truncate(u_s)); } return val >> shift; }\n"
    )?;
}

fn emitUnpackHelpers(cg: *Codegen, has_msg: bool): RaiiColError!void {
    if (!has_msg) {
        cg.writeln("const Message = struct { __cp_no_message_sentinel: void = {} };")?;
        cg.writeln("fn cp_msg_to_val(_: anytype) []const u8 { return \"\"; }")?;
    }
    cg.writeln(
        "pub fn CpUnpackElemType(comptime __cp_T: type, comptime __cp_idx: usize) type { if (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .slice) return @typeInfo(__cp_T).pointer.child; if (@typeInfo(__cp_T) == .array) return @typeInfo(__cp_T).array.child; return @FieldType(__cp_T, std.fmt.comptimePrint(\"{d}\", .{__cp_idx})); }\n" ++
        "pub fn cp_unpack_elem(__cp_v: anytype, comptime __cp_idx: usize) CpUnpackElemType(@TypeOf(__cp_v), __cp_idx) { const __cp_T = @TypeOf(__cp_v); if (comptime (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .slice) or @typeInfo(__cp_T) == .array) return __cp_v[__cp_idx]; return @field(__cp_v, std.fmt.comptimePrint(\"{d}\", .{__cp_idx})); }\n" ++
        "pub fn CpUnpackTailType(comptime __cp_T: type, comptime __cp_off: usize) type { if (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .slice) return @typeInfo(__cp_T).pointer.child; return @FieldType(__cp_T, std.fmt.comptimePrint(\"{d}\", .{__cp_off})); }\n" ++
        "pub fn cp_unpack_tail(__cp_v: anytype, comptime __cp_off: usize) CpUnpackTailType(@TypeOf(__cp_v), __cp_off) { return __cp_v[__cp_v.len - __cp_off]; }\n" ++
        "pub fn CpUnpackSliceType(comptime __cp_T: type, comptime __cp_start: usize) type { _ = __cp_start; if (@typeInfo(__cp_T) == .pointer and @typeInfo(__cp_T).pointer.size == .slice) return __cp_T; return []const i32; }\n" ++
        "pub fn cp_unpack_slice(__cp_v: anytype, comptime __cp_start: usize, comptime __cp_suf: usize) CpUnpackSliceType(@TypeOf(__cp_v), __cp_start) { return __cp_v[__cp_start .. __cp_v.len - __cp_suf]; }\n"
    )?;
}

fn emitActorRuntimePrelude(cg: *Codegen, suppress_runtime_print: bool): RaiiColError!void {
    cg.writeln(
        "\npub const BaseContext = struct { pc: u32 = 0, _self: PID = undefined, _parent: ?*anyopaque = null, _parent_fn: ?*const fn(*anyopaque) anyerror!void = null, arena: ?*std.heap.ArenaAllocator = null, received_msg: ?Message = null, received_sender: ?PID = null, await_result: ?Message = null };\n" ++
        "// --- Native Reactor & Scheduler ---\n" ++
        "threadlocal var poll_fds: ?*[1024]std.posix.pollfd = null;\n" ++
        "threadlocal var fd_to_ctx: ?*[1024]*anyopaque = null;\n" ++
        "threadlocal var fd_to_run: ?*[1024]*const fn(*anyopaque) anyerror!void = null;\n" ++
        "threadlocal var active_fds: usize = 0;\n" ++
        "inline fn get_poll_fds() *[1024]std.posix.pollfd { if (poll_fds) |p| return p; const p = std.heap.page_allocator.create([1024]std.posix.pollfd) catch unreachable; poll_fds = p; return p; }\n" ++
        "inline fn get_fd_to_ctx() *[1024]*anyopaque { if (fd_to_ctx) |p| return p; const p = std.heap.page_allocator.create([1024]*anyopaque) catch unreachable; fd_to_ctx = p; return p; }\n" ++
        "inline fn get_fd_to_run() *[1024]*const fn(*anyopaque) anyerror!void { if (fd_to_run) |p| return p; const p = std.heap.page_allocator.create([1024]*const fn(*anyopaque) anyerror!void) catch unreachable; fd_to_run = p; return p; }\n" ++
        "fn register_fd(__cp_fd: i32, __cp_run: *const fn(*anyopaque) anyerror!void, __cp_ctx: *anyopaque, __cp_events: i16) void { if (active_fds < 1024) { get_poll_fds()[active_fds] = .{ .fd = __cp_fd, .events = __cp_events, .revents = 0 }; get_fd_to_ctx()[active_fds] = __cp_ctx; get_fd_to_run()[active_fds] = __cp_run; active_fds += 1; } }\n" ++
        "const _Task = struct { run: *const fn(*anyopaque) anyerror!void, ctx: *anyopaque };\n" ++
        "const Spinlock = struct { state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0), pub fn acquire(self: *Spinlock) void { while (self.state.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) { std.atomic.spinLoopHint(); } } pub fn release(self: *Spinlock) void { self.state.store(0, .release); } };\n" ++
        "const GlobalTaskQueue = struct { lock: Spinlock = .{}, buffer: [2048]_Task = undefined, head: usize = 0, tail: usize = 0, count: usize = 0, pub fn push(self: *GlobalTaskQueue, item: _Task) void { self.lock.acquire(); defer self.lock.release(); if (self.count >= 2048) return; self.buffer[self.tail] = item; self.tail = (self.tail + 1) % 2048; self.count += 1; } pub fn pop(self: *GlobalTaskQueue) ?_Task { self.lock.acquire(); defer self.lock.release(); if (self.count == 0) return null; const item = self.buffer[self.head]; self.head = (self.head + 1) % 2048; self.count -= 1; return item; } pub fn len(self: *GlobalTaskQueue) usize { self.lock.acquire(); defer self.lock.release(); return self.count; } };\n" ++
        "var global_task_queue: GlobalTaskQueue = .{};\n" ++
        "var global_runtime_shutdown: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);\n" ++
        "var global_active_tasks: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);\n" ++
        "var global_running_workers: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);\n" ++
        "var global_workers_enabled: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);\n" ++
        "var global_workers_started: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);\n" ++
        "var global_workers_init_lock: Spinlock = .{};\n" ++
        "var global_workers_default_spec: []const u8 = \"auto\";\n" ++
        "var global_worker_threads_buf: []std.Thread = &.{};\n" ++
        "var global_worker_thread_count: usize = 0;\n" ++
        "threadlocal var task_queue: ?*[1000]_Task = null;\n" ++
        "threadlocal var queue_len: usize = 0;\n" ++
        "threadlocal var current_node_id: u32 = 0;\n" ++
        "threadlocal var next_local_id: u32 = 1;\n" ++
        "inline fn get_task_queue() *[1000]_Task { if (task_queue) |p| return p; const p = std.heap.page_allocator.create([1000]_Task) catch unreachable; task_queue = p; return p; }\n" ++
        "fn __cp_shutdown_workers() void { global_runtime_shutdown.store(true, .release); global_workers_init_lock.acquire(); const __buf = global_worker_threads_buf; const __cnt = global_worker_thread_count; global_worker_threads_buf = &.{}; global_worker_thread_count = 0; global_workers_init_lock.release(); for (__buf[0..__cnt]) |wt| { wt.join(); } if (__buf.len > 0) std.heap.page_allocator.free(__buf); }\n" ++
        "fn schedule(__cp_run: *const fn(*anyopaque) anyerror!void, __cp_ctx: *anyopaque) void { if (current_node_id == 0) { global_task_queue.push(.{ .run = __cp_run, .ctx = __cp_ctx }); } else if (queue_len < 1000) { get_task_queue()[queue_len] = .{ .run = __cp_run, .ctx = __cp_ctx }; queue_len += 1; } }\n" ++
        "const CrossThreadMessage = struct { target: PID, sender: PID, msg: Message };\n" ++
        "const MailboxItem = struct { sender: PID, msg: Message };\n" ++
        "const MailboxRingBuffer = struct { lock: Spinlock = .{}, buffer: [256]CrossThreadMessage = undefined, head: usize = 0, tail: usize = 0, count: usize = 0, pub fn push(self: *MailboxRingBuffer, item: CrossThreadMessage) bool { self.lock.acquire(); defer self.lock.release(); if (self.count >= 256) return false; self.buffer[self.tail] = item; self.tail = (self.tail + 1) % 256; self.count += 1; return true; } pub fn pop(self: *MailboxRingBuffer) ?CrossThreadMessage { self.lock.acquire(); defer self.lock.release(); if (self.count == 0) return null; const item = self.buffer[self.head]; self.head = (self.head + 1) % 256; self.count -= 1; return item; } };\n" ++
        "var global_worker_mailboxes: [128]MailboxRingBuffer = @splat(.{});\n" ++
        "var global_next_worker_id: std.atomic.Value(u32) = std.atomic.Value(u32).init(1);\n" ++
        "const LocalMailbox = struct { items: [16]MailboxItem = undefined, head: usize = 0, tail: usize = 0, count: usize = 0, pub fn push(self: *LocalMailbox, item: MailboxItem) bool { if (self.count >= 16) return false; self.items[self.tail] = item; self.tail = (self.tail + 1) % 16; self.count += 1; return true; } pub fn pop(self: *LocalMailbox) ?MailboxItem { if (self.count == 0) return null; const item = self.items[self.head]; self.head = (self.head + 1) % 16; self.count -= 1; return item; } };\n" ++
        "threadlocal var local_mailboxes: ?*[1024]LocalMailbox = null;\n" ++
        "threadlocal var waiting_actors: ?*[1024]?*anyopaque = null;\n" ++
        "threadlocal var waiting_actor_fns: ?*[1024]?*const fn(*anyopaque) anyerror!void = null;\n" ++
        "threadlocal var waiting_count: usize = 0;\n" ++
        "inline fn get_local_mailboxes() *[1024]LocalMailbox { if (local_mailboxes) |p| return p; const p = std.heap.page_allocator.create([1024]LocalMailbox) catch unreachable; p.* = @splat(.{}); local_mailboxes = p; return p; }\n" ++
        "inline fn get_waiting_actors() *[1024]?*anyopaque { if (waiting_actors) |p| return p; const p = std.heap.page_allocator.create([1024]?*anyopaque) catch unreachable; p.* = @splat(null); waiting_actors = p; return p; }\n" ++
        "inline fn get_waiting_actor_fns() *[1024]?*const fn(*anyopaque) anyerror!void { if (waiting_actor_fns) |p| return p; const p = std.heap.page_allocator.create([1024]?*const fn(*anyopaque) anyerror!void) catch unreachable; p.* = @splat(null); waiting_actor_fns = p; return p; }\n" ++
        "fn deliver_local(target_local_id: u32, sender_pid: PID, msg: Message) void { const slot = target_local_id % 1024; _ = get_local_mailboxes()[slot].push(.{ .sender = sender_pid, .msg = msg }); const __wa = get_waiting_actors(); if (__wa[slot]) |w_ctx| { const __wf = get_waiting_actor_fns(); const w_fn = __wf[slot].?; __wa[slot] = null; __wf[slot] = null; if (waiting_count > 0) waiting_count -= 1; schedule(w_fn, w_ctx); } }\n" ++
        "fn drain_cross_thread_mailbox() void { const slot = current_node_id % 128; while (global_worker_mailboxes[slot].pop()) |item| { deliver_local(item.target.local_id, item.sender, item.msg); } }\n" ++
        "fn cp_send(sender_pid: PID, target: PID, msg: Message) bool { if (target.node_id == current_node_id) { deliver_local(target.local_id, sender_pid, msg); return true; } else { const slot = target.node_id % 128; return global_worker_mailboxes[slot].push(.{ .target = target, .sender = sender_pid, .msg = msg }); } }\n" ++
        "pub fn cp_resolve_cpu_stack_size(explicit_bytes: usize) usize { if (explicit_bytes > 0) return explicit_bytes; if (std.c.getenv(\"CP_THREAD_STACK_MB\")) |cstr| { const s = std.mem.span(cstr); if (std.fmt.parseInt(usize, s, 10)) |mb| { if (mb > 0 and mb <= 1024) return mb * 1024 * 1024; } else |_| {} } return 0; }\n" ++
        "pub const CpTask = struct { base: BaseContext = .{}, lock: Spinlock = .{}, state: u8 = 0, waiter_ctx: ?*anyopaque = null, waiter_fn: ?*const fn(*anyopaque) anyerror!void = null, join_barrier: ?*JoinBarrier = null, join_idx: usize = 0, arena: ?*std.heap.ArenaAllocator = null, os_thread: ?std.Thread = null, pub fn join(self: *CpTask) void { self.lock.acquire(); const th_opt = self.os_thread; self.os_thread = null; self.lock.release(); if (th_opt) |th| { th.join(); return; } while (true) { self.lock.acquire(); const done = (self.state == 2); self.lock.release(); if (done) break; std.atomic.spinLoopHint(); } } pub fn detach(self: *CpTask) void { self.lock.acquire(); const th_opt = self.os_thread; self.os_thread = null; self.lock.release(); if (th_opt) |th| { th.detach(); } } };\n" ++
        "pub const JoinBarrier = struct { lock: Spinlock = .{}, remaining: usize, total: usize, results: []Message, waiter_ctx: ?*anyopaque = null, waiter_fn: ?*const fn(*anyopaque) anyerror!void = null, pub fn init(allocator: std.mem.Allocator, total: usize) !*JoinBarrier { const __cp_b = try allocator.create(JoinBarrier); __cp_b.* = .{ .remaining = total + 1, .total = total, .results = try allocator.alloc(Message, total), .waiter_ctx = null, .waiter_fn = null }; return __cp_b; } pub fn on_task_done(self: *JoinBarrier, idx: usize, msg: Message) void { self.lock.acquire(); self.results[idx] = msg; self.remaining -= 1; const done = (self.remaining == 0); const w_ctx_opt = self.waiter_ctx; const w_fn_opt = self.waiter_fn; if (done and w_ctx_opt != null) { self.waiter_ctx = null; self.waiter_fn = null; } self.lock.release(); if (done) { if (w_ctx_opt) |w_ctx| { const w_fn = w_fn_opt.?; const base_waiter: *BaseContext = @ptrCast(@alignCast(w_ctx)); const arr_res = std.heap.page_allocator.alloc(Message, self.total) catch unreachable; @memcpy(arr_res, self.results); base_waiter.await_result = Message{ .array = arr_res }; schedule(w_fn, w_ctx); } } } pub fn finish_setup_and_should_suspend(self: *JoinBarrier) bool { self.lock.acquire(); self.remaining -= 1; const done = (self.remaining == 0); if (done) { const base_waiter: *BaseContext = @ptrCast(@alignCast(self.waiter_ctx.?)); const arr_res = std.heap.page_allocator.alloc(Message, self.total) catch unreachable; @memcpy(arr_res, self.results); base_waiter.await_result = Message{ .array = arr_res }; self.waiter_ctx = null; self.waiter_fn = null; } self.lock.release(); return !done; } };\n" ++
        "pub fn __cp_task_bridge(p: *anyopaque) anyerror!void { const t: *CpTask = @ptrCast(@alignCast(p)); t.lock.acquire(); t.state = 2; const jb = t.join_barrier; const j_idx = t.join_idx; const w_ctx_opt = t.waiter_ctx; const w_fn_opt = t.waiter_fn; t.waiter_ctx = null; t.waiter_fn = null; var th_det: ?std.Thread = null; if (jb != null or w_ctx_opt != null) { th_det = t.os_thread; t.os_thread = null; } const res = t.base.await_result; t.lock.release(); if (th_det) |th| { th.detach(); } if (jb) |__cp_b| { __cp_b.on_task_done(j_idx, res orelse Message{ .string = \"\" }); } if (w_ctx_opt) |w_ctx| { const w_fn = w_fn_opt.?; const base_waiter: *BaseContext = @ptrCast(@alignCast(w_ctx)); base_waiter.await_result = res; schedule(w_fn, w_ctx); } _ = global_active_tasks.fetchSub(1, .release); }\n" ++
        "pub fn cp_msg_to_val(m: Message) []const u8 { return cp_fmt(m); }\n"
    )?;
    if (!cg.enum_defs.contains("Task")) {
        cg.writeln("pub const Task = *CpTask;")?;
    }
    if (!suppress_runtime_print) {
        cg.writeln("pub fn print(v: anytype) void { const __T = @TypeOf(v); if (comptime is_string_like(__T)) { std.debug.print(\"{s}\\n\", .{ to_string_slice(v) }); } else { std.debug.print(\"{any}\\n\", .{ v }); } }")?;
    }
}

fn emitRegexPrelude(cg: *Codegen): RaiiColError!void {
    cg.writeln(
        "pub const regex_t = extern struct { __space: [64]usize = undefined };\n" ++
        "pub const regmatch_t = extern struct { rm_so: i32, rm_eo: i32 };\n" ++
        "extern \"c\" fn regcomp(preg: *regex_t, regex: [*:0]const u8, cflags: i32) i32;\n" ++
        "extern \"c\" fn regexec(preg: *const regex_t, string: [*:0]const u8, nmatch: usize, pmatch: [*]regmatch_t, eflags: i32) i32;\n" ++
        "extern \"c\" fn regfree(preg: *regex_t) void;\n" ++
        "pub const RegExp = struct {\n" ++
        "    preg: regex_t, source: []const u8, __cp_dropped: bool = false,\n" ++
        "    pub fn _create(allocator: std.mem.Allocator) !*RegExp { const p = try allocator.create(RegExp); p.* = undefined; p.__cp_dropped = false; return p; }\n" ++
        "    pub fn init(self: *RegExp, pattern: []const u8, flags: []const u8) void { self.source = pattern; var cf: i32 = 1; for (flags) |fc| { if (fc == 'i') cf |= 2; } const cs = std.heap.smp_allocator.allocSentinel(u8, pattern.len, 0) catch unreachable; defer std.heap.smp_allocator.free(cs); @memcpy(cs[0..pattern.len], pattern); if (regcomp(&self.preg, cs.ptr, cf) != 0) @panic(\"Invalid RegExp\"); }\n" ++
        "    pub fn @\"test\"(self: *RegExp, str: []const u8) bool { var pm: [1]regmatch_t = undefined; const cs = std.heap.smp_allocator.allocSentinel(u8, str.len, 0) catch unreachable; defer std.heap.smp_allocator.free(cs); @memcpy(cs[0..str.len], str); return regexec(&self.preg, cs.ptr, 1, &pm, 0) == 0; }\n" ++
        "    pub fn __cp_deinit(self: *RegExp) void { self.release(); }\n" ++
        "    pub fn release(self: *RegExp) void { if (self.__cp_dropped) return; self.__cp_dropped = true; regfree(&self.preg); }\n" ++
        "};\n"
    )?;
}
