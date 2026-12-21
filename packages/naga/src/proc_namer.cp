// Unique backend identifier generation avoiding language keywords and collisions.
// Ported from `naga-31.0.1/src/proc/namer.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Handle } from "./arena.cp";
import { KeywordSet, CaseInsensitiveKeywordSet } from "./keywords.cp";
import { Type, TypeInner, ImageClass } from "./ir_types.cp";
import { Constant, Override, GlobalVariable, LocalVariable } from "./ir_expr.cp";
import { Function, Module } from "./ir_stmt.cp";

/// Index of an `EntryPoint` in `Module.entry_points`.
/// Mirrors `naga::proc::EntryPointIndex`.
pub type EntryPointIndex = u16;

/// Component key for lowered external textures.
/// Mirrors `naga::proc::ExternalTextureNameKey`.
pub enum ExternalTextureNameKey {
    Plane: usize,
    Params,

    fn suffix(): string {
        return switch (_) {
            .Plane(0) => "_plane0",
            .Plane(1) => "_plane1",
            .Plane(2) => "_plane2",
            .Plane => "_plane",
            .Params => "_params",
        };
    }

    fn eql(other: ExternalTextureNameKey): bool {
        return std.meta.eql(_, other);
    }
}

/// Unique key identifying any named item in a Naga `Module`.
/// Mirrors `naga::proc::NameKey`.
pub enum NameKey {
    Constant: Handle(Constant),
    Override: Handle(Override),
    GlobalVariable: Handle(GlobalVariable),
    Type: Handle(Type),
    StructMember: {
        ty: Handle(Type),
        member: u32,
    },
    Function: Handle(Function),
    FunctionArgument: {
        func: Handle(Function),
        arg: u32,
    },
    FunctionLocal: {
        func: Handle(Function),
        local: Handle(LocalVariable),
    },
    FunctionOobLocal: {
        func: Handle(Function),
        ty: Handle(Type),
    },
    EntryPoint: EntryPointIndex,
    EntryPointLocal: {
        ep: EntryPointIndex,
        local: Handle(LocalVariable),
    },
    EntryPointArgument: {
        ep: EntryPointIndex,
        arg: u32,
    },
    EntryPointOobLocal: {
        ep: EntryPointIndex,
        ty: Handle(Type),
    },
    ExternalTextureGlobalVariable: {
        global: Handle(GlobalVariable),
        component: ExternalTextureNameKey,
    },
    ExternalTextureFunctionArgument: {
        func: Handle(Function),
        arg: u32,
        component: ExternalTextureNameKey,
    },

    fn eql(other: NameKey): bool {
        return std.meta.eql(_, other);
    }
}

/// Entry storing a resolved name for a `NameKey`.
pub struct NameMapEntry {
    key: NameKey,
    name: []u8,
}

/// Map from `NameKey` to unique sanitized identifier string.
pub struct NameMap {
    entries: std.ArrayListUnmanaged(NameMapEntry) = std.ArrayListUnmanaged(NameMapEntry).empty,

    static fn init(): NameMap {
        return NameMap{
            entries: std.ArrayListUnmanaged(NameMapEntry).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.name); }
        }
        _.entries.deinit(allocator);
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.name); }
        }
        _.entries.clearRetainingCapacity();
    }

    fn put(*_, allocator: std.mem.Allocator, key: NameKey, name: []u8): void! {
        for (*e of _.entries.items) {
            if (e.key.eql(key)) {
                unsafe { allocator.free(e.name); }
                e.name = name;
                return;
            }
        }
        try _.entries.append(allocator, NameMapEntry{ key: key, name: name });
    }

    fn get(key: NameKey): string? {
        for (e of _.entries.items) {
            if (e.key.eql(key)) {
                return e.name;
            }
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

struct CounterEntry {
    base: []u8,
    count: u32,
}

/// Assigns unique, backend-safe identifiers to all items in a `Module`.
/// Mirrors `naga::proc::Namer`.
pub struct Namer {
    unique: std.ArrayListUnmanaged(CounterEntry) = std.ArrayListUnmanaged(CounterEntry).empty,
    keywords: KeywordSet = KeywordSet.empty(),
    builtin_identifiers: KeywordSet = KeywordSet.empty(),
    keywords_case_insensitive: CaseInsensitiveKeywordSet = CaseInsensitiveKeywordSet.empty(),
    reserved_prefixes: []const string = [],

    static fn init(): Namer {
        return Namer{
            unique: std.ArrayListUnmanaged(CounterEntry).empty,
            keywords: KeywordSet.empty(),
            builtin_identifiers: KeywordSet.empty(),
            keywords_case_insensitive: CaseInsensitiveKeywordSet.empty(),
            reserved_prefixes: [],
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.unique.items) {
            unsafe { allocator.free(e.base); }
        }
        _.unique.deinit(allocator);
        _.keywords.deinit(allocator);
        _.builtin_identifiers.deinit(allocator);
        _.keywords_case_insensitive.deinit(allocator);
    }

    /// Resets the namer state with target language keyword sets and reserved prefixes.
    fn reset(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        reserved_prefixes: []const string,
        keywords: KeywordSet,
        keywords_case_insensitive: CaseInsensitiveKeywordSet,
        builtin_identifiers: KeywordSet,
        output: *NameMap,
    ): void! {
        for (e of _.unique.items) {
            unsafe { allocator.free(e.base); }
        }
        _.unique.clearRetainingCapacity();
        output.clear(allocator);

        _.reserved_prefixes = reserved_prefixes;
        _.keywords = keywords;
        _.keywords_case_insensitive = keywords_case_insensitive;
        _.builtin_identifiers = builtin_identifiers;

        // 1. Entry points
        let ep_idx: usize = 0;
        while (ep_idx < module.entry_points.items.len) {
            const ep = module.entry_points.items[ep_idx];
            const ep_key = EntryPointIndex(ep_idx);
            const ep_name = try _.call(allocator, ep.name);
            try output.put(allocator, .EntryPoint(ep_key), ep_name);

            let arg_idx: usize = 0;
            while (arg_idx < ep.function.arguments.items.len) {
                const arg = ep.function.arguments.items[arg_idx];
                const arg_name = try _.callOr(allocator, arg.name, "param");
                try output.put(allocator, .EntryPointArgument { ep: ep_key, arg: u32(arg_idx) }, arg_name);
                arg_idx += 1;
            }

            let lv_idx: usize = 0;
            while (lv_idx < ep.function.local_variables.len()) {
                const lv_handle = Handle(LocalVariable).fromUsize(lv_idx);
                const lv = ep.function.local_variables.get(lv_handle);
                const lv_name = try _.callOr(allocator, lv.name, "local");
                try output.put(allocator, .EntryPointLocal { ep: ep_key, local: lv_handle }, lv_name);
                lv_idx += 1;
            }
            ep_idx += 1;
        }

        // 2. Types and struct members
        let ty_idx: usize = 0;
        while (ty_idx < module.types.len()) {
            const ty_handle = Handle(Type).fromUsize(ty_idx);
            const ty = module.types.get(ty_handle);
            const ty_name = try _.callOr(allocator, ty.name, "type");
            try output.put(allocator, .Type(ty_handle), ty_name);

            switch (ty.inner) {
                .Struct { members } => {
                    let m_idx: usize = 0;
                    while (m_idx < members.len) {
                        const m = members[m_idx];
                        const m_name = try _.callOr(allocator, m.name, "member");
                        try output.put(allocator, .StructMember { ty: ty_handle, member: u32(m_idx) }, m_name);
                        m_idx += 1;
                    }
                },
                else => {},
            }
            ty_idx += 1;
        }

        // 3. Functions
        let fn_idx: usize = 0;
        while (fn_idx < module.functions.len()) {
            const fn_handle = Handle(Function).fromUsize(fn_idx);
            const f = module.functions.getConstPtr(fn_handle);
            const fn_name = try _.callOr(allocator, f.name, "function");
            try output.put(allocator, .Function(fn_handle), fn_name);

            let arg_idx: usize = 0;
            while (arg_idx < f.arguments.items.len) {
                const arg = f.arguments.items[arg_idx];
                const arg_name = try _.callOr(allocator, arg.name, "param");
                try output.put(allocator, .FunctionArgument { func: fn_handle, arg: u32(arg_idx) }, arg_name);
                arg_idx += 1;
            }

            let lv_idx: usize = 0;
            while (lv_idx < f.local_variables.len()) {
                const lv_handle = Handle(LocalVariable).fromUsize(lv_idx);
                const lv = f.local_variables.get(lv_handle);
                const lv_name = try _.callOr(allocator, lv.name, "local");
                try output.put(allocator, .FunctionLocal { func: fn_handle, local: lv_handle }, lv_name);
                lv_idx += 1;
            }
            fn_idx += 1;
        }

        // 4. Global variables
        let gv_idx: usize = 0;
        while (gv_idx < module.global_variables.len()) {
            const gv_handle = Handle(GlobalVariable).fromUsize(gv_idx);
            const gv = module.global_variables.get(gv_handle);
            const gv_name = try _.callOr(allocator, gv.name, "global");
            try output.put(allocator, .GlobalVariable(gv_handle), gv_name);

            const gv_ty = module.types.get(gv.ty);
            switch (gv_ty.inner) {
                .Image { class: img_class } => {
                    if (img_class == .External) {
                        const keys: [4]ExternalTextureNameKey = [.Plane(0), .Plane(1), .Plane(2), .Params];
                        for (k of keys) {
                            const base_s = gv.name ?? "global";
                            const raw = try std.fmt.allocPrint(allocator, "{s}{s}", [base_s, k.suffix()]);
                            defer { unsafe { allocator.free(raw); } }
                            const unique_name = try _.call(allocator, raw);
                            try output.put(
                                allocator,
                                .ExternalTextureGlobalVariable { global: gv_handle, component: k },
                                unique_name,
                            );
                        }
                    }
                },
                else => {},
            }
            gv_idx += 1;
        }

        // 5. Constants
        let c_idx: usize = 0;
        while (c_idx < module.constants.len()) {
            const c_handle = Handle(Constant).fromUsize(c_idx);
            const c = module.constants.get(c_handle);
            const c_name = try _.callOr(allocator, c.name, "const");
            try output.put(allocator, .Constant(c_handle), c_name);
            c_idx += 1;
        }

        // 6. Overrides
        let ov_idx: usize = 0;
        while (ov_idx < module.overrides.len()) {
            const ov_handle = Handle(Override).fromUsize(ov_idx);
            const ov = module.overrides.get(ov_handle);
            const ov_name = try _.callOr(allocator, ov.name, "override");
            try output.put(allocator, .Override(ov_handle), ov_name);
            ov_idx += 1;
        }
    }

    /// Sanitizes `label` and returns a unique identifier guaranteed not to collide with
    /// keywords, reserved prefixes, or previously issued names.
    fn call(*_, allocator: std.mem.Allocator, label: string): ([]u8)! {
        const base = try _.sanitize(allocator, label);
        defer { unsafe { allocator.free(base); } }

        // Check if `base` already exists in `unique`
        for (*entry of _.unique.items) {
            if (std.mem.eql(u8, entry.base, base)) {
                entry.count += 1;
                return try std.fmt.allocPrint(allocator, "{s}_{d}", [base, entry.count]);
            }
        }

        const needs_suffix = _.isReserved(base) || base.len == 0;
        const base_copy = try unsafe { allocator.dupe(u8, base) };
        if (needs_suffix) {
            try _.unique.append(allocator, CounterEntry{ base: base_copy, count: 1 });
            return try std.fmt.allocPrint(allocator, "{s}_1", [base]);
        }
        try _.unique.append(allocator, CounterEntry{ base: base_copy, count: 0 });
        return try unsafe { allocator.dupe(u8, base) };
    }

    fn callOr(*_, allocator: std.mem.Allocator, label: string?, fallback: string): ([]u8)! {
        if (s := label) {
            if (s.len > 0) {
                return try _.call(allocator, s);
            }
        }
        return try _.call(allocator, fallback);
    }

    fn isReserved(ident: string): bool {
        if (_.keywords.contains(ident)) {
            return true;
        }
        if (_.builtin_identifiers.contains(ident)) {
            return true;
        }
        if (_.keywords_case_insensitive.contains(ident)) {
            return true;
        }
        for (prefix of _.reserved_prefixes) {
            if (std.mem.startsWith(u8, ident, prefix)) {
                return true;
            }
        }
        return false;
    }

    /// Sanitizes an arbitrary string into a valid identifier prefix across all backends.
    fn sanitize(allocator: std.mem.Allocator, raw: string): ([]u8)! {
        // Strip leading ASCII digits
        let start: usize = 0;
        while (start < raw.len && std.ascii.isDigit(raw[start])) {
            start += 1;
        }
        // Strip trailing underscores
        let end: usize = raw.len;
        while (end > start && raw[end - 1] == '_') {
            end -= 1;
        }

        let out = OwnedBytes.init(allocator);

        let i: usize = start;
        while (i < end) {
            const raw_c = raw[i];
            const c: u8 = if (raw_c == ':' || raw_c == '<' || raw_c == '>' || raw_c == ',') '_' else raw_c;
            const prev_underscore = out.items.len > 0 && out.items[out.items.len - 1] == '_';
            if (c == '_') {
                if (!prev_underscore) {
                    try out.appendByte('_');
                }
            } else if (std.ascii.isAlphanumeric(c)) {
                try out.appendByte(c);
            } else {
                if (out.items.len > 0 && !prev_underscore) {
                    try out.appendByte('_');
                }
            }
            i += 1;
        }

        // Trim trailing underscores
        while (out.items.len > 0 && out.items[out.items.len - 1] == '_') {
            * = out.pop();
        }
        // Ensure non-empty and not starting with a digit
        if (out.items.len == 0 || std.ascii.isDigit(out.items[0])) {
            try out.insert(0, '_');
        }
        return out.toOwnedSlice();
    }
}
