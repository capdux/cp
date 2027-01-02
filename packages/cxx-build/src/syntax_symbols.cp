// Symbol mangling, identifier resolution, dependency graph, and topological sorting
// 1:1 port of dtolnay/cxx syntax/{symbol,mangle,types,toposort,resolve}.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Atom, Namespace, Pair } from "./syntax_atom.cp";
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

pub const CXXBRIDGE_PREFIX: []const u8 = "cxxbridge1$";

pub struct Symbol {
    pub mangled: []u8;

    pub static fn fromSegments(alloc: std.mem.Allocator, segments: []const []const u8): !Symbol {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(CXXBRIDGE_PREFIX);
        let i: usize = 0;
        while (i < segments.len) {
            if (i > 0) {
                try buf.appendByte('$');
            }
            try appendMangledSegment(alloc, &buf, segments[i]);
            i += 1;
        }
        return Symbol{
            .mangled = try buf.toOwnedSlice(),
        };
    }

    pub static fn forExternFn(alloc: std.mem.Allocator, efn: ExternFnItem): !Symbol {
        let segs = ManagedVec<[]const u8>.init(alloc);

        for (ns_seg of efn.name.namespace.segments.items) {
            try segs.push(ns_seg);
        }
        if (owner := efn.ownerTypeName()) {
            try segs.push(owner);
        }
        try segs.push(efn.name.rust);
        return try Symbol.fromSegments(alloc, segs.items);
    }

    pub static fn forUniquePtr(alloc: std.mem.Allocator, type_name: []const u8, op: []const u8): !Symbol {
        const segs: [3][]const u8 = [ "unique_ptr", type_name, op ];
        return try Symbol.fromSegments(alloc, &segs);
    }

    pub static fn forSharedPtr(alloc: std.mem.Allocator, type_name: []const u8, op: []const u8): !Symbol {
        const segs: [3][]const u8 = [ "shared_ptr", type_name, op ];
        return try Symbol.fromSegments(alloc, &segs);
    }

    pub static fn forCxxVector(alloc: std.mem.Allocator, elem_name: []const u8, op: []const u8): !Symbol {
        const segs: [3][]const u8 = [ "cxx_vector", elem_name, op ];
        return try Symbol.fromSegments(alloc, &segs);
    }

    pub static fn forRustVec(alloc: std.mem.Allocator, elem_name: []const u8, op: []const u8): !Symbol {
        const segs: [3][]const u8 = [ "rust_vec", elem_name, op ];
        return try Symbol.fromSegments(alloc, &segs);
    }

    pub static fn forRustBox(alloc: std.mem.Allocator, elem_name: []const u8, op: []const u8): !Symbol {
        const segs: [3][]const u8 = [ "box", elem_name, op ];
        return try Symbol.fromSegments(alloc, &segs);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.mangled.len > 0) {
            unsafe { alloc.free(_.mangled); }
            _.mangled = "";
        }
    }
}

fn appendMangledSegment(alloc: std.mem.Allocator, buf: *OwnedBytes, seg: []const u8): !void {
    for (c of seg) {
        const safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (safe) {
            try buf.appendByte(c);
        } else {
            const hex = try std.fmt.allocPrint(alloc, "${x:0>2}", .{c});
            defer { unsafe { alloc.free(hex); } }
            try buf.appendSlice(hex);
        }
    }
}

pub enum TypeCategory {
    AtomType,
    SharedStruct,
    SharedEnum,
    CxxOpaqueType,
    RustOpaqueType,
    TypeAlias,
    Unknown,
}

pub struct TypeEntry {
    pub rust_name: []u8;
    pub cxx_qualified: []u8;
    pub category: TypeCategory;
    pub api_index: usize;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rust_name); }
        unsafe { alloc.free(_.cxx_qualified); }
    }
}

pub struct TypesIndex {
    pub entries: ManagedVec<TypeEntry>;
    pub struct_order: ManagedVec<usize>;
    pub has_cxx_string: bool;
    pub has_rust_string: bool;
    pub has_rust_str: bool;
    pub has_rust_slice: bool;
    pub has_rust_vec: bool;
    pub has_rust_box: bool;
    pub has_rust_fn: bool;
    pub has_unique_ptr: bool;
    pub has_shared_ptr: bool;
    pub has_weak_ptr: bool;
    pub has_cxx_vector: bool;
    pub has_array: bool;
    pub has_exception: bool;
    pub has_cstdint: bool;
    pub has_cstddef: bool;

    pub static fn init(): TypesIndex {
        return TypesIndex{
            .entries = ManagedVec<TypeEntry>.init(std.heap.page_allocator),
            .struct_order = ManagedVec<usize>.init(std.heap.page_allocator),
            .has_cxx_string = false,
            .has_rust_string = false,
            .has_rust_str = false,
            .has_rust_slice = false,
            .has_rust_vec = false,
            .has_rust_box = false,
            .has_rust_fn = false,
            .has_unique_ptr = false,
            .has_shared_ptr = false,
            .has_weak_ptr = false,
            .has_cxx_vector = false,
            .has_array = false,
            .has_exception = false,
            .has_cstdint = false,
            .has_cstddef = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.deinit(alloc);
        }
        _.entries.deinit();
        _.struct_order.deinit();
    }

    pub fn lookup(rust_name: []const u8): TypeCategory {
        if (Atom.fromStr(rust_name) != null) {
            return TypeCategory.AtomType;
        }
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.rust_name, rust_name)) {
                return e.category;
            }
        }
        return TypeCategory.Unknown;
    }

    pub fn lookupCppName(rust_name: []const u8): ([]const u8)? {
        if (a := Atom.fromStr(rust_name)) {
            return a.cppType();
        }
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.rust_name, rust_name)) {
                return e.cxx_qualified;
            }
        }
        return null;
    }

    pub fn scanType(*_, ty: CxxType) {
        switch (ty.kind) {
            TypeKind.Ident => {
                if (a := ty.atom) {
                    if (a == Atom.CxxString) _.has_cxx_string = true;
                    if (a == Atom.RustString) _.has_rust_string = true;
                    if (a.needsCstdint()) _.has_cstdint = true;
                    if (a.needsCstddef()) _.has_cstddef = true;
                }
            },
            TypeKind.Str => {
                _.has_rust_str = true;
                _.has_cstddef = true;
            },
            TypeKind.SliceRef => {
                _.has_rust_slice = true;
                _.has_cstddef = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.RustVec => {
                _.has_rust_vec = true;
                _.has_cstddef = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.RustBox => {
                _.has_rust_box = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.UniquePtr => {
                _.has_unique_ptr = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.SharedPtr => {
                _.has_shared_ptr = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.WeakPtr => {
                _.has_weak_ptr = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.CxxVector => {
                _.has_cxx_vector = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.Array => {
                _.has_array = true;
                _.has_cstddef = true;
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.Ref, TypeKind.Ptr => {
                if (inn := ty.inner) _.scanType(inn.*);
            },
            TypeKind.Fn => {
                _.has_rust_fn = true;
                for (a of ty.fn_args.items) _.scanType(a.*);
                if (r := ty.fn_ret) _.scanType(r.*);
            },
            TypeKind.Void => {},
        }
    }

    pub static fn collect(alloc: std.mem.Allocator, bridge: BridgeFile): !TypesIndex {
        let idx = TypesIndex.init();
        idx.entries.alloc = alloc;
        idx.struct_order.alloc = alloc;
        errdefer idx.deinit(alloc);

        let i: usize = 0;
        while (i < bridge.apis.items.len) {
            const api = bridge.apis.items[i];
            switch (api.kind) {
                ApiKind.Struct => {
                    if (st := api.struct_item) {
                        try idx.entries.push(TypeEntry{
                            .rust_name = try unsafe { alloc.dupe(u8, st.name.rust) },
                            .cxx_qualified = try st.name.toFullyQualifiedCppAlloc(alloc),
                            .category = TypeCategory.SharedStruct,
                            .api_index = i,
                        });
                        for (f of st.fields.items) {
                            idx.scanType(f.ty);
                        }
                    }
                },
                ApiKind.Enum => {
                    if (en := api.enum_item) {
                        try idx.entries.push(TypeEntry{
                            .rust_name = try unsafe { alloc.dupe(u8, en.name.rust) },
                            .cxx_qualified = try en.name.toFullyQualifiedCppAlloc(alloc),
                            .category = TypeCategory.SharedEnum,
                            .api_index = i,
                        });
                        if (en.repr.needsCstdint()) idx.has_cstdint = true;
                    }
                },
                ApiKind.CxxType => {
                    if (et := api.extern_type) {
                        try idx.entries.push(TypeEntry{
                            .rust_name = try unsafe { alloc.dupe(u8, et.name.rust) },
                            .cxx_qualified = try et.name.toFullyQualifiedCppAlloc(alloc),
                            .category = TypeCategory.CxxOpaqueType,
                            .api_index = i,
                        });
                    }
                },
                ApiKind.RustType => {
                    if (et := api.extern_type) {
                        try idx.entries.push(TypeEntry{
                            .rust_name = try unsafe { alloc.dupe(u8, et.name.rust) },
                            .cxx_qualified = try et.name.toFullyQualifiedCppAlloc(alloc),
                            .category = TypeCategory.RustOpaqueType,
                            .api_index = i,
                        });
                    }
                },
                ApiKind.TypeAlias => {
                    if (ta := api.type_alias) {
                        try idx.entries.push(TypeEntry{
                            .rust_name = try unsafe { alloc.dupe(u8, ta.name.rust) },
                            .cxx_qualified = try ta.name.toFullyQualifiedCppAlloc(alloc),
                            .category = TypeCategory.TypeAlias,
                            .api_index = i,
                        });
                    }
                },
                ApiKind.CxxFunction, ApiKind.RustFunction => {
                    if (efn := api.extern_fn) {
                        if (efn.throws) idx.has_exception = true;
                        for (a of efn.args.items) {
                            idx.scanType(a.ty);
                        }
                        if (r := efn.ret) {
                            idx.scanType(r);
                        }
                    }
                },
                else => {},
            }
            i += 1;
        }

        try idx.toposortStructs(alloc, bridge);
        return idx;
    }

    fn toposortStructs(*_, alloc: std.mem.Allocator, bridge: BridgeFile): !void {
        // Collect all struct api indices
        let struct_apis = ManagedVec<usize>.init(alloc);

        let i: usize = 0;
        while (i < bridge.apis.items.len) {
            if (bridge.apis.items[i].kind == ApiKind.Struct) {
                try struct_apis.push(i);
            }
            i += 1;
        }

        // State: 0 = unvisited, 1 = visiting, 2 = visited
        let state = try unsafe { alloc.alloc(u8, struct_apis.items.len) };
        defer { unsafe { alloc.free(state); } }
        @memset(state, 0);

        let si: usize = 0;
        while (si < struct_apis.items.len) {
            if (state[si] == 0) {
                try _.dfsStruct(alloc, bridge, struct_apis.items, state, si);
            }
            si += 1;
        }
    }

    fn dfsStruct(
        *_,
        alloc: std.mem.Allocator,
        bridge: BridgeFile,
        struct_apis: []const usize,
        state: []u8,
        idx: usize,
    ): !void {
        state[idx] = 1;
        const api_i = struct_apis[idx];
        if (st := bridge.apis.items[api_i].struct_item) {
            for (f of st.fields.items) {
                if (f.ty.kind == TypeKind.Ident) {
                    let j: usize = 0;
                    while (j < struct_apis.len) {
                        if (other := bridge.apis.items[struct_apis[j]].struct_item) {
                            if (std.mem.eql(u8, other.name.rust, f.ty.ident)) {
                                if (state[j] == 1) {
                                    return error.CyclicStructDefinition;
                                }
                                if (state[j] == 0) {
                                    try _.dfsStruct(alloc, bridge, struct_apis, state, j);
                                }
                            }
                        }
                        j += 1;
                    }
                }
            }
        }
        state[idx] = 2;
        if (_.struct_order.buf.len == 0) _.struct_order.alloc = alloc;
        try _.struct_order.push(api_i);
    }
}
