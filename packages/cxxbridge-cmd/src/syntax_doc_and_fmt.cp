// Doxygen comment converter, minimal-diff nested C++ namespace transition manager,
// and canonical Rust `#[cxx::bridge]` AST pretty-printer.
// 1:1 port of dtolnay/cxx `bridge/nested.rs`, `syntax/doc.rs`, and round-trip formatters.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Doc, IncludeKind, Lang, Namespace, Safety } from "./syntax_atom.cp";
import { ApiKind, BridgeFile, EnumItem, ExternFnItem, StructItem } from "./syntax_types.cp";

pub struct NestedNamespaceWriter {
    pub current: std.ArrayList([]u8);

    pub static fn init(): NestedNamespaceWriter {
        return NestedNamespaceWriter{
            .current = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.current.items) unsafe { alloc.free(s); }
        _.current.deinit(alloc);
    }

    /// Transitions from the currently open namespace stack to `target` with minimal
    /// closing and opening braces (mirrors `bridge/nested.rs`).
    pub fn transitionTo(*_, alloc: std.mem.Allocator, buf: *std.ArrayList(u8), target: Namespace): !void {
        let common: usize = 0;
        while (common < _.current.items.len && common < target.segments.items.len) {
            if (std.mem.eql(u8, _.current.items[common], target.segments.items[common])) {
                common += 1;
            } else {
                break;
            }
        }

        // Close diverging inner namespaces
        while (_.current.items.len > common) {
            const popped = _.current.pop().?;
            defer { unsafe { alloc.free(popped); } }
            try buf.appendSlice(alloc, "} // namespace ");
            try buf.appendSlice(alloc, popped);
            try buf.append(alloc, '\n');
        }

        // Open new nested namespaces
        let i = common;
        while (i < target.segments.items.len) {
            const seg = target.segments.items[i];
            try _.current.append(alloc, try unsafe { alloc.dupe(u8, seg) });
            try buf.appendSlice(alloc, "namespace ");
            try buf.appendSlice(alloc, seg);
            try buf.appendSlice(alloc, " {\n");
            i += 1;
        }
    }

    pub fn closeAll(*_, alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        const empty_ns = Namespace.root();
        try _.transitionTo(alloc, buf, empty_ns);
    }

    pub fn depth(): usize {
        return _.current.items.len;
    }
}

/// Converts Rust `///` doc fragments into C++ Doxygen block comments (`/** ... */`)
/// escaping nested `*/` sequences safely.
pub fn formatDoxygenBlockAlloc(alloc: std.mem.Allocator, doc: Doc, indent: []const u8): ![]u8 {
    if (doc.isEmpty() || doc.hidden) {
        return try unsafe { alloc.dupe(u8, "") };
    }
    let buf = OwnedBytes.init(alloc);

    try buf.appendSlice(indent);
    try buf.appendSlice("/**\n");
    for (frag of doc.fragments.items) {
        try buf.appendSlice(indent);
        try buf.appendSlice(" * ");
        let i: usize = 0;
        while (i < frag.len) {
            if (i + 1 < frag.len && frag[i] == '*' && frag[i + 1] == '/') {
                try buf.appendSlice("*\\/");
                i += 2;
            } else {
                try buf.appendByte(frag[i]);
                i += 1;
            }
        }
        try buf.appendByte('\n');
    }
    try buf.appendSlice(indent);
    try buf.appendSlice(" */\n");
    return try buf.toOwnedSlice();
}

/// Pretty-prints a parsed `BridgeFile` AST back into canonical `#[cxx::bridge]` Rust syntax.
pub fn formatBridgeAstAlloc(alloc: std.mem.Allocator, bridge: BridgeFile): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    if (bridge.namespace.isEmpty()) {
        try buf.appendSlice(alloc, "#[cxx::bridge]\n");
    } else {
        const ns_str = try bridge.namespace.formatJoinedAlloc(alloc, "::");
        defer { unsafe { alloc.free(ns_str); } }
        const attr = try std.fmt.allocPrint(alloc, "#[cxx::bridge(namespace = \"{s}\")]\n", .{ns_str});
        defer { unsafe { alloc.free(attr); } }
        try buf.appendSlice(alloc, attr);
    }

    const mod_hdr = try std.fmt.allocPrint(alloc, "mod {s} {{\n", .{bridge.module_name});
    defer { unsafe { alloc.free(mod_hdr); } }
    try buf.appendSlice(alloc, mod_hdr);

    for (api of bridge.apis.items) {
        switch (api.kind) {
            ApiKind.Struct => {
                if (st := api.struct_item) {
                    try formatStructAst(alloc, &buf, st);
                }
            },
            ApiKind.Enum => {
                if (en := api.enum_item) {
                    try formatEnumAst(alloc, &buf, en);
                }
            },
            else => {},
        }
    }

    // Extern "Rust" block
    let has_rust = false;
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.RustType || api.kind == ApiKind.RustFunction) {
            has_rust = true;
            break;
        }
    }
    if (has_rust) {
        try buf.appendSlice(alloc, "    extern \"Rust\" {\n");
        for (api of bridge.apis.items) {
            if (api.kind == ApiKind.RustType) {
                if (et := api.extern_type) {
                    const line = try std.fmt.allocPrint(alloc, "        type {s};\n", .{et.name.rust});
                    defer { unsafe { alloc.free(line); } }
                    try buf.appendSlice(alloc, line);
                }
            } else if (api.kind == ApiKind.RustFunction) {
                if (efn := api.extern_fn) {
                    try formatFnAst(alloc, &buf, efn);
                }
            }
        }
        try buf.appendSlice(alloc, "    }\n");
    }

    // Extern "C++" block
    let has_cxx = false;
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.Include || api.kind == ApiKind.CxxType || api.kind == ApiKind.CxxFunction || api.kind == ApiKind.TypeAlias) {
            has_cxx = true;
            break;
        }
    }
    if (has_cxx) {
        try buf.appendSlice(alloc, "    unsafe extern \"C++\" {\n");
        for (api of bridge.apis.items) {
            if (api.kind == ApiKind.Include) {
                if (inc := api.include_item) {
                    const line = try std.fmt.allocPrint(alloc, "        include!(\"{s}\");\n", .{inc.path});
                    defer { unsafe { alloc.free(line); } }
                    try buf.appendSlice(alloc, line);
                }
            } else if (api.kind == ApiKind.CxxType) {
                if (et := api.extern_type) {
                    const line = try std.fmt.allocPrint(alloc, "        type {s};\n", .{et.name.rust});
                    defer { unsafe { alloc.free(line); } }
                    try buf.appendSlice(alloc, line);
                }
            } else if (api.kind == ApiKind.CxxFunction) {
                if (efn := api.extern_fn) {
                    try formatFnAst(alloc, &buf, efn);
                }
            }
        }
        try buf.appendSlice(alloc, "    }\n");
    }

    try buf.appendSlice(alloc, "}\n");
    return try buf.toOwnedSlice(alloc);
}

fn formatStructAst(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), st: StructItem): !void {
    const hdr = try std.fmt.allocPrint(alloc, "    struct {s} {{\n", .{st.name.rust});
    defer { unsafe { alloc.free(hdr); } }
    try buf.appendSlice(alloc, hdr);
    for (f of st.fields.items) {
        const ty_s = try f.ty.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(ty_s); } }
        const line = try std.fmt.allocPrint(alloc, "        {s}: {s},\n", .{ f.name.rust, ty_s });
        defer { unsafe { alloc.free(line); } }
        try buf.appendSlice(alloc, line);
    }
    try buf.appendSlice(alloc, "    }\n");
}

fn formatEnumAst(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), en: EnumItem): !void {
    const repr_l = try std.fmt.allocPrint(alloc, "    #[repr({s})]\n    enum {s} {{\n", .{ en.repr.rustName(), en.name.rust });
    defer { unsafe { alloc.free(repr_l); } }
    try buf.appendSlice(alloc, repr_l);
    for (v of en.variants.items) {
        const line = try std.fmt.allocPrint(alloc, "        {s} = {d},\n", .{ v.name.rust, v.discriminant });
        defer { unsafe { alloc.free(line); } }
        try buf.appendSlice(alloc, line);
    }
    try buf.appendSlice(alloc, "    }\n");
}

fn formatFnAst(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), efn: ExternFnItem): !void {
    try buf.appendSlice(alloc, "        ");
    if (efn.safety == Safety.Unsafe) try buf.appendSlice(alloc, "unsafe ");
    try buf.appendSlice(alloc, "fn ");
    try buf.appendSlice(alloc, efn.name.rust);
    try buf.append(alloc, '(');
    let need_comma = false;
    if (rec := efn.receiver) {
        try buf.appendSlice(alloc, if (rec.mutable) "&mut self" else "&self");
        need_comma = true;
    }
    for (a of efn.args.items) {
        if (need_comma) try buf.appendSlice(alloc, ", ");
        const ty_s = try a.ty.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(ty_s); } }
        const arg_s = try std.fmt.allocPrint(alloc, "{s}: {s}", .{ a.name.rust, ty_s });
        defer { unsafe { alloc.free(arg_s); } }
        try buf.appendSlice(alloc, arg_s);
        need_comma = true;
    }
    try buf.append(alloc, ')');
    if (r := efn.ret) {
        const r_s = try r.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(r_s); } }
        try buf.appendSlice(alloc, " -> ");
        if (efn.throws) {
            try buf.appendSlice(alloc, "Result<");
            try buf.appendSlice(alloc, r_s);
            try buf.append(alloc, '>');
        } else {
            try buf.appendSlice(alloc, r_s);
        }
    } else if (efn.throws) {
        try buf.appendSlice(alloc, " -> Result<()>");
    }
    try buf.appendSlice(alloc, ";\n");
}
