// Qualified C++ path parser, deterministic ordered maps/sets, AST visitor metrics,
// and source-highlighted diagnostic renderer.
// 1:1 port of dtolnay/cxx syntax/{qualified,map,set,visit,report}.rs and bridge/error.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Diagnostic, Diagnostics, Namespace, Span } from "./syntax_atom.cp";
import {
    ApiItem,
    ApiKind,
    BridgeFile,
    CxxType,
    TypeKind,
} from "./syntax_types.cp";

pub struct QualifiedName {
    pub leading_colon: bool;
    pub segments: ManagedVec<[]u8>;

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !QualifiedName {
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        let qn = QualifiedName{
            .leading_colon = std.mem.startsWith(u8, trimmed, "::"),
            .segments = ManagedVec<[]u8>.init(alloc),
        };
        errdefer qn.deinit(alloc);

        let start: usize = if (qn.leading_colon) 2 else 0;
        let i = start;
        while (i <= trimmed.len) {
            if (i == trimmed.len || (i + 1 < trimmed.len && trimmed[i] == ':' && trimmed[i + 1] == ':')) {
                const seg = std.mem.trim(u8, trimmed[start..i], " \t");
                if (seg.len > 0) {
                    try qn.segments.push(try unsafe { alloc.dupe(u8, seg) });
                }
                i += 2;
                start = i;
            } else {
                i += 1;
            }
        }
        return qn;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.segments.items) unsafe { alloc.free(s); }
        _.segments.deinit();
    }

    pub fn len(): usize {
        return _.segments.items.len;
    }

    pub fn lastSegment(): ([]const u8)? {
        if (_.segments.items.len == 0) return null;
        return _.segments.items[_.segments.items.len - 1];
    }

    pub fn formatCppAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        if (_.leading_colon) {
            try buf.appendSlice("::");
        }
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (i > 0) try buf.appendSlice("::");
            try buf.appendSlice(_.segments.items[i]);
            i += 1;
        }
        return try buf.toOwnedSlice();
    }
}

pub struct OrderedStringSet {
    pub items: ManagedVec<[]u8>;

    pub static fn init(): OrderedStringSet {
        return OrderedStringSet{
            .items = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.items.items) unsafe { alloc.free(s); }
        _.items.deinit();
    }

    pub fn contains(val: []const u8): bool {
        for (s of _.items.items) {
            if (std.mem.eql(u8, s, val)) return true;
        }
        return false;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, val: []const u8): !bool {
        if (_.contains(val)) return false;
        if (_.items.capacity() == 0) _.items.alloc = alloc;
        try _.items.push(try unsafe { alloc.dupe(u8, val) });
        return true;
    }

    pub fn len(): usize {
        return _.items.items.len;
    }
}

pub struct OrderedKV {
    pub key: []u8;
    pub val: []u8;
}

pub struct OrderedStringMap {
    pub entries: ManagedVec<OrderedKV>;

    pub static fn init(): OrderedStringMap {
        return OrderedStringMap{
            .entries = ManagedVec<OrderedKV>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.val); }
        }
        _.entries.deinit();
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.val;
        }
        return null;
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { alloc.free(_.entries.items[i].val); }
                _.entries.items[i].val = try unsafe { alloc.dupe(u8, val) };
                return;
            }
            i += 1;
        }
        if (_.entries.capacity() == 0) _.entries.alloc = alloc;
        try _.entries.push(OrderedKV{
            .key = try unsafe { alloc.dupe(u8, key) },
            .val = try unsafe { alloc.dupe(u8, val) },
        });
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

pub struct BridgeMetrics {
    pub include_count: usize;
    pub struct_count: usize;
    pub enum_count: usize;
    pub cxx_type_count: usize;
    pub rust_type_count: usize;
    pub cxx_fn_count: usize;
    pub rust_fn_count: usize;
    pub type_alias_count: usize;
    pub impl_count: usize;
    pub throwing_fn_count: usize;
    pub method_count: usize;
    pub total_type_nodes: usize;

    pub static fn compute(bridge: BridgeFile): BridgeMetrics {
        let m = BridgeMetrics{
            .include_count = 0,
            .struct_count = 0,
            .enum_count = 0,
            .cxx_type_count = 0,
            .rust_type_count = 0,
            .cxx_fn_count = 0,
            .rust_fn_count = 0,
            .type_alias_count = 0,
            .impl_count = 0,
            .throwing_fn_count = 0,
            .method_count = 0,
            .total_type_nodes = 0,
        };

        for (api of bridge.apis.items) {
            switch (api.kind) {
                ApiKind.Include => m.include_count += 1,
                ApiKind.Struct => {
                    m.struct_count += 1;
                    if (st := api.struct_item) {
                        for (f of st.fields.items) {
                            m.total_type_nodes += countTypeNodes(f.ty);
                        }
                    }
                },
                ApiKind.Enum => m.enum_count += 1,
                ApiKind.CxxType => m.cxx_type_count += 1,
                ApiKind.RustType => m.rust_type_count += 1,
                ApiKind.TypeAlias => m.type_alias_count += 1,
                ApiKind.Impl => m.impl_count += 1,
                ApiKind.CxxFunction => {
                    m.cxx_fn_count += 1;
                    if (efn := api.extern_fn) {
                        if (efn.throws) m.throwing_fn_count += 1;
                        if (efn.isMethod()) m.method_count += 1;
                        for (a of efn.args.items) m.total_type_nodes += countTypeNodes(a.ty);
                        if (r := efn.ret) m.total_type_nodes += countTypeNodes(r);
                    }
                },
                ApiKind.RustFunction => {
                    m.rust_fn_count += 1;
                    if (efn := api.extern_fn) {
                        if (efn.throws) m.throwing_fn_count += 1;
                        if (efn.isMethod()) m.method_count += 1;
                        for (a of efn.args.items) m.total_type_nodes += countTypeNodes(a.ty);
                        if (r := efn.ret) m.total_type_nodes += countTypeNodes(r);
                    }
                },
            }
        }
        return m;
    }
}

fn countTypeNodes(ty: CxxType): usize {
    let n: usize = 1;
    if (inn := ty.inner) {
        n += countTypeNodes(inn.*);
    }
    for (a of ty.fn_args.items) {
        n += countTypeNodes(a.*);
    }
    if (r := ty.fn_ret) {
        n += countTypeNodes(r.*);
    }
    return n;
}

/// Renders rustc-style source snippets with line numbers and caret underlines
/// (mirrors dtolnay/cxx `bridge/error.rs`).
pub fn renderDiagnosticWithSourceAlloc(
    alloc: std.mem.Allocator,
    filename: []const u8,
    source: []const u8,
    diag: Diagnostic,
): ![]u8 {
    let buf = OwnedBytes.init(alloc);

    const hdr = try std.fmt.allocPrint(
        alloc,
        "error[cxxbridge]: {s}\n  --> {s}:{d}:{d}\n",
        .{ diag.message, filename, diag.span.line, diag.span.col },
    );
    defer { unsafe { alloc.free(hdr); } }
    try buf.appendSlice(hdr);

    if (diag.span.line > 0) {
        let cur_line: usize = 1;
        let it = std.mem.splitScalar(u8, source, '\n');
        while (line_text := it.next()) {
            if (cur_line == diag.span.line) {
                const body = try std.fmt.allocPrint(alloc, "   |\n{d: >3} | {s}\n   | ", .{ cur_line, line_text });
                defer { unsafe { alloc.free(body); } }
                try buf.appendSlice(body);
                let pad: usize = 1;
                while (pad < diag.span.col) {
                    try buf.appendByte(' ');
                    pad += 1;
                }
                try buf.appendSlice("^\n");
                break;
            }
            cur_line += 1;
        }
    }

    return try buf.toOwnedSlice();
}

pub fn renderAllDiagnosticsAlloc(
    alloc: std.mem.Allocator,
    filename: []const u8,
    source: []const u8,
    diags: Diagnostics,
): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    for (d of diags.errors.items) {
        const rendered = try renderDiagnosticWithSourceAlloc(alloc, filename, source, d);
        defer { unsafe { alloc.free(rendered); } }
        try buf.appendSlice(rendered);
    }
    return try buf.toOwnedSlice();
}
