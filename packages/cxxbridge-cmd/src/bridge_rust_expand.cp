// Rust-side FFI expansion and ABI manifest generator for `#[cxx::bridge]` modules.
// Synthesizes `#[repr(C)]` shared struct/enum definitions, `extern "C"` symbol imports/exports,
// `UniquePtrTarget` / `SharedPtrTarget` / `VectorElement` trait impls, and ABI symbol tables.
// Mirrors dtolnay/cxx bidirectional FFI expansion semantics.

const std = @import("std");
import { Atom, DeriveTrait, Lang } from "./syntax_atom.cp";
import {
    ApiItem,
    ApiKind,
    BridgeFile,
    CxxType,
    EnumItem,
    ExternFnItem,
    ExternTypeItem,
    StructItem,
    TypeKind,
} from "./syntax_types.cp";
import { Symbol, TypesIndex } from "./syntax_symbols.cp";
import { ImplKey, ImplKeyKind, InstantiationSet, classifyTypeAbi } from "./syntax_layout.cp";

pub struct AbiSymbolEntry {
    pub symbol_name: []u8;
    pub direction: []const u8;
    pub item_kind: []const u8;
    pub is_throwing: bool;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.symbol_name); }
    }
}

pub struct AbiManifest {
    pub module_name: []u8;
    pub symbols: std.ArrayList(AbiSymbolEntry);

    pub static fn collect(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !AbiManifest {
        let m = AbiManifest{
            .module_name = try unsafe { alloc.dupe(u8, bridge.module_name) },
            .symbols = std.ArrayList(AbiSymbolEntry).empty,
        };
        errdefer m.deinit(alloc);

        for (api of bridge.apis.items) {
            if (api.kind == ApiKind.CxxFunction || api.kind == ApiKind.RustFunction) {
                if (efn := api.extern_fn) {
                    let sym = try Symbol.forExternFn(alloc, efn);
                    errdefer sym.deinit(alloc);
                    const dir = if (efn.lang.isCxx()) "rust_to_cxx" else "cxx_to_rust";
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = sym.mangled,
                        .direction = dir,
                        .item_kind = if (efn.isMethod()) "method" else "function",
                        .is_throwing = efn.throws,
                    });
                }
            }
        }

        let insts = try InstantiationSet.collect(alloc, bridge, types);
        defer insts.deinit(alloc);
        for (k of insts.keys.items) {
            switch (k.kind) {
                ImplKeyKind.UniquePtr => {
                    let s = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "drop");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "rust_to_cxx",
                        .item_kind = "unique_ptr",
                        .is_throwing = false,
                    });
                },
                ImplKeyKind.SharedPtr => {
                    let s = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "drop");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "rust_to_cxx",
                        .item_kind = "shared_ptr",
                        .is_throwing = false,
                    });
                },
                ImplKeyKind.CxxVector => {
                    let s = try Symbol.forCxxVector(alloc, k.inner_rust_name, "size");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "rust_to_cxx",
                        .item_kind = "cxx_vector",
                        .is_throwing = false,
                    });
                },
                ImplKeyKind.RustBox => {
                    let s = try Symbol.forRustBox(alloc, k.inner_rust_name, "drop");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "cxx_to_rust",
                        .item_kind = "rust_box",
                        .is_throwing = false,
                    });
                },
                ImplKeyKind.RustVec => {
                    let s = try Symbol.forRustVec(alloc, k.inner_rust_name, "len");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "cxx_to_rust",
                        .item_kind = "rust_vec",
                        .is_throwing = false,
                    });
                },
                ImplKeyKind.WeakPtr => {
                    let s = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "weak_drop");
                    try m.symbols.append(alloc, AbiSymbolEntry{
                        .symbol_name = s.mangled,
                        .direction = "rust_to_cxx",
                        .item_kind = "weak_ptr",
                        .is_throwing = false,
                    });
                },
            }
        }
        return m;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.module_name); }
        for (*s of _.symbols.items) s.deinit(alloc);
        _.symbols.deinit(alloc);
    }

    pub fn len(): usize {
        return _.symbols.items.len;
    }

    pub fn containsSymbol(name: []const u8): bool {
        for (s of _.symbols.items) {
            if (std.mem.eql(u8, s.symbol_name, name)) return true;
        }
        return false;
    }
}

pub fn expandRustBridgeAlloc(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    const mod_hdr = try std.fmt.allocPrint(alloc, "mod {s} {{\n", .{bridge.module_name});
    defer { unsafe { alloc.free(mod_hdr); } }
    try buf.appendSlice(alloc, mod_hdr);

    // Emit shared structs
    for (api_i of types.struct_order.items) {
        if (st := bridge.apis.items[api_i].struct_item) {
            try emitRustStruct(alloc, &buf, st);
        }
    }

    // Emit shared enums
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.Enum) {
            if (en := api.enum_item) {
                try emitRustEnum(alloc, &buf, en);
            }
        }
    }

    // Emit opaque C++ extern types
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.CxxType) {
            if (et := api.extern_type) {
                try emitRustExternType(alloc, &buf, et);
            }
        }
    }

    // Emit extern "C" function shims
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.CxxFunction) {
            if (efn := api.extern_fn) {
                try emitRustToCxxShim(alloc, &buf, efn, types);
            }
        } else if (api.kind == ApiKind.RustFunction) {
            if (efn := api.extern_fn) {
                try emitCxxToRustExport(alloc, &buf, efn);
            }
        }
    }

    try buf.appendSlice(alloc, "}\n");
    return try buf.toOwnedSlice(alloc);
}

fn emitRustStruct(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), st: StructItem): !void {
    try buf.appendSlice(alloc, "    #[repr(C)]\n");
    if (st.derives.items.len > 0) {
        try buf.appendSlice(alloc, "    #[derive(");
        let i: usize = 0;
        while (i < st.derives.items.len) {
            if (i > 0) try buf.appendSlice(alloc, ", ");
            try buf.appendSlice(alloc, st.derives.items[i].asStr());
            i += 1;
        }
        try buf.appendSlice(alloc, ")]\n");
    }
    const hdr = try std.fmt.allocPrint(alloc, "    pub struct {s} {{\n", .{st.name.rust});
    defer { unsafe { alloc.free(hdr); } }
    try buf.appendSlice(alloc, hdr);

    for (f of st.fields.items) {
        const ty_s = try f.ty.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(ty_s); } }
        const line = try std.fmt.allocPrint(alloc, "        pub {s}: {s},\n", .{ f.name.rust, ty_s });
        defer { unsafe { alloc.free(line); } }
        try buf.appendSlice(alloc, line);
    }
    try buf.appendSlice(alloc, "    }\n\n");
}

fn emitRustEnum(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), en: EnumItem): !void {
    const repr_line = try std.fmt.allocPrint(alloc, "    #[repr({s})]\n", .{en.repr.rustName()});
    defer { unsafe { alloc.free(repr_line); } }
    try buf.appendSlice(alloc, repr_line);
    try buf.appendSlice(alloc, "    #[derive(Copy, Clone, PartialEq, Eq)]\n");
    const hdr = try std.fmt.allocPrint(alloc, "    pub struct {s} {{\n        pub repr: {s},\n    }}\n", .{ en.name.rust, en.repr.rustName() });
    defer { unsafe { alloc.free(hdr); } }
    try buf.appendSlice(alloc, hdr);

    const impl_hdr = try std.fmt.allocPrint(alloc, "    impl {s} {{\n", .{en.name.rust});
    defer { unsafe { alloc.free(impl_hdr); } }
    try buf.appendSlice(alloc, impl_hdr);
    for (v of en.variants.items) {
        const vline = try std.fmt.allocPrint(
            alloc,
            "        pub const {s}: Self = Self {{ repr: {d} }};\n",
            .{ v.name.rust, v.discriminant },
        );
        defer { unsafe { alloc.free(vline); } }
        try buf.appendSlice(alloc, vline);
    }
    try buf.appendSlice(alloc, "    }\n\n");
}

fn emitRustExternType(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), et: ExternTypeItem): !void {
    const line = try std.fmt.allocPrint(
        alloc,
        "    #[repr(C)]\n    pub struct {s} {{ _private: [u8; 0] }}\n\n",
        .{et.name.rust},
    );
    defer { unsafe { alloc.free(line); } }
    try buf.appendSlice(alloc, line);
}

fn emitRustToCxxShim(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), efn: ExternFnItem, types: TypesIndex): !void {
    * = types;
    let sym = try Symbol.forExternFn(alloc, efn);
    defer sym.deinit(alloc);

    try buf.appendSlice(alloc, "    extern \"C\" {\n        #[link_name = \"");
    try buf.appendSlice(alloc, sym.mangled);
    try buf.appendSlice(alloc, "\"]\n        pub fn ");
    try buf.appendSlice(alloc, efn.name.rust);
    try buf.append(alloc, '(');
    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        const ty_s = try efn.args.items[i].ty.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(ty_s); } }
        const arg_s = try std.fmt.allocPrint(alloc, "{s}: {s}", .{ efn.args.items[i].name.rust, ty_s });
        defer { unsafe { alloc.free(arg_s); } }
        try buf.appendSlice(alloc, arg_s);
        i += 1;
    }
    try buf.append(alloc, ')');
    if (r := efn.ret) {
        const r_s = try r.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(r_s); } }
        try buf.appendSlice(alloc, " -> ");
        try buf.appendSlice(alloc, r_s);
    }
    try buf.appendSlice(alloc, ";\n    }\n\n");
}

fn emitCxxToRustExport(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), efn: ExternFnItem): !void {
    let sym = try Symbol.forExternFn(alloc, efn);
    defer sym.deinit(alloc);

    try buf.appendSlice(alloc, "    #[export_name = \"");
    try buf.appendSlice(alloc, sym.mangled);
    try buf.appendSlice(alloc, "\"]\n    pub unsafe extern \"C\" fn __cxx_export_");
    try buf.appendSlice(alloc, efn.name.rust);
    try buf.append(alloc, '(');
    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        const ty_s = try efn.args.items[i].ty.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(ty_s); } }
        const arg_s = try std.fmt.allocPrint(alloc, "{s}: {s}", .{ efn.args.items[i].name.rust, ty_s });
        defer { unsafe { alloc.free(arg_s); } }
        try buf.appendSlice(alloc, arg_s);
        i += 1;
    }
    try buf.append(alloc, ')');
    if (r := efn.ret) {
        const r_s = try r.formatRustAlloc(alloc);
        defer { unsafe { alloc.free(r_s); } }
        try buf.appendSlice(alloc, " -> ");
        try buf.appendSlice(alloc, r_s);
    }
    try buf.appendSlice(alloc, " { super::");
    try buf.appendSlice(alloc, efn.name.rust);
    try buf.append(alloc, '(');
    i = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        try buf.appendSlice(alloc, efn.args.items[i].name.rust);
        i += 1;
    }
    try buf.appendSlice(alloc, ") }\n\n");
}
