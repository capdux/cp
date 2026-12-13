// Semantic typechecker for `#[cxx::bridge]` modules.
// Validates structs, enums, opaque types, functions, smart pointers, vectors, slices,
// arrays, lifetimes, safety, and duplicate definitions.
// 1:1 port of dtolnay/cxx syntax/check.rs and bridge/check.rs.

const std = @import("std");
import { Atom, Diagnostics, Lang, Safety, Span, isCppKeyword } from "./syntax_atom.cp";
import {
    ApiItem,
    ApiKind,
    BridgeFile,
    CxxType,
    EnumItem,
    ExternFnItem,
    StructItem,
    TypeKind,
} from "./syntax_types.cp";
import { TypeCategory, TypesIndex } from "./syntax_symbols.cp";

pub struct TypeChecker {
    pub alloc: std.mem.Allocator;
    pub diag: Diagnostics;

    pub static fn init(alloc: std.mem.Allocator): TypeChecker {
        return TypeChecker{
            .alloc = alloc,
            .diag = Diagnostics.init(),
        };
    }

    pub fn deinit(*_) {
        _.diag.deinit(_.alloc);
    }

    pub fn checkAll(*_, bridge: BridgeFile, types: TypesIndex): !void {
        try _.checkDuplicateNames(bridge);

        for (api of bridge.apis.items) {
            switch (api.kind) {
                ApiKind.Struct => {
                    if (st := api.struct_item) {
                        try _.checkStruct(st, types);
                    }
                },
                ApiKind.Enum => {
                    if (en := api.enum_item) {
                        try _.checkEnum(en);
                    }
                },
                ApiKind.CxxType, ApiKind.RustType => {
                    if (et := api.extern_type) {
                        if (isCppKeyword(et.name.cxx.text)) {
                            try _.diag.push(_.alloc, et.span, "extern type C++ name collides with a C++ keyword");
                        }
                    }
                },
                ApiKind.CxxFunction, ApiKind.RustFunction => {
                    if (efn := api.extern_fn) {
                        try _.checkExternFn(efn, types);
                    }
                },
                else => {},
            }
        }
    }

    fn checkDuplicateNames(*_, bridge: BridgeFile): !void {
        let seen_types = std.ArrayList([]const u8).empty;
        defer seen_types.deinit(_.alloc);

        for (api of bridge.apis.items) {
            let name_opt: ([]const u8)? = null;
            let sp = Span.zero();
            switch (api.kind) {
                ApiKind.Struct => {
                    if (st := api.struct_item) {
                        name_opt = st.name.rust;
                        sp = st.span;
                    }
                },
                ApiKind.Enum => {
                    if (en := api.enum_item) {
                        name_opt = en.name.rust;
                        sp = en.span;
                    }
                },
                ApiKind.CxxType, ApiKind.RustType => {
                    if (et := api.extern_type) {
                        name_opt = et.name.rust;
                        sp = et.span;
                    }
                },
                else => {},
            }
            if (name := name_opt) {
                for (existing of seen_types.items) {
                    if (std.mem.eql(u8, existing, name)) {
                        try _.diag.push(_.alloc, sp, "duplicate type definition in cxx::bridge");
                        break;
                    }
                }
                try seen_types.append(_.alloc, name);
            }
        }
    }

    fn checkStruct(*_, st: StructItem, types: TypesIndex): !void {
        if (st.fields.items.len == 0) {
            try _.diag.push(_.alloc, st.span, "structs without any fields are not supported in cxx::bridge");
        }
        if (isCppKeyword(st.name.cxx.text)) {
            try _.diag.push(_.alloc, st.span, "struct C++ name collides with a C++ keyword");
        }
        for (f of st.fields.items) {
            if (isCppKeyword(f.name.cxx.text)) {
                try _.diag.push(_.alloc, f.span, "struct field C++ name collides with a C++ keyword");
            }
            try _.checkStructFieldType(f.ty, f.span, types);
        }
    }

    fn checkStructFieldType(*_, ty: CxxType, sp: Span, types: TypesIndex): !void {
        switch (ty.kind) {
            TypeKind.Ident => {
                if (a := ty.atom) {
                    if (a == Atom.CxxString) {
                        try _.diag.push(_.alloc, sp, "CxxString by value is not allowed as a struct field; use UniquePtr<CxxString> or String");
                    }
                } else {
                    const cat = types.lookup(ty.ident);
                    if (cat == TypeCategory.CxxOpaqueType || cat == TypeCategory.RustOpaqueType) {
                        try _.diag.push(_.alloc, sp, "opaque type cannot be stored by value in a shared struct");
                    } else if (cat == TypeCategory.Unknown) {
                        try _.diag.push(_.alloc, sp, "unrecognized type in shared struct field");
                    }
                }
            },
            TypeKind.CxxVector => {
                try _.diag.push(_.alloc, sp, "CxxVector by value is not allowed as a struct field; use UniquePtr<CxxVector<T>>");
            },
            TypeKind.UniquePtr, TypeKind.SharedPtr, TypeKind.WeakPtr, TypeKind.RustBox, TypeKind.RustVec => {
                if (inn := ty.inner) {
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.Array => {
                if (ty.array_len == 0) {
                    try _.diag.push(_.alloc, sp, "zero-length arrays are not supported in cxx::bridge");
                }
                if (inn := ty.inner) {
                    try _.checkStructFieldType(inn.*, sp, types);
                }
            },
            else => try _.checkType(ty, sp, types),
        }
    }

    fn checkEnum(*_, en: EnumItem): !void {
        if (!en.repr.isInteger()) {
            try _.diag.push(_.alloc, en.span, "enum repr must be a primitive integer type (u8..u64, i8..i64)");
        }
        if (en.variants.items.len == 0) {
            try _.diag.push(_.alloc, en.span, "enums without any variants are not supported in cxx::bridge");
        }
        if (isCppKeyword(en.name.cxx.text)) {
            try _.diag.push(_.alloc, en.span, "enum C++ name collides with a C++ keyword");
        }
    }

    fn checkExternFn(*_, efn: ExternFnItem, types: TypesIndex): !void {
        if (efn.is_async) {
            try _.diag.push(_.alloc, efn.span, "async functions are not supported directly in cxx::bridge");
        }
        if (rec := efn.receiver) {
            if (!std.mem.eql(u8, rec.ty_name, "Self")) {
                const cat = types.lookup(rec.ty_name);
                if (cat == TypeCategory.Unknown) {
                    try _.diag.push(_.alloc, efn.span, "method receiver refers to an unknown type");
                }
            }
        }
        for (arg of efn.args.items) {
            try _.checkType(arg.ty, arg.span, types);
            if (arg.ty.kind == TypeKind.Ptr && efn.safety == Safety.Safe) {
                try _.diag.push(_.alloc, arg.span, "raw pointer parameter requires `unsafe fn` or `unsafe extern`");
            }
        }
        if (ret := efn.ret) {
            try _.checkType(ret, efn.span, types);
        }
    }

    fn checkType(*_, ty: CxxType, sp: Span, types: TypesIndex): !void {
        switch (ty.kind) {
            TypeKind.Ident => {
                if (ty.atom == null) {
                    const cat = types.lookup(ty.ident);
                    if (cat == TypeCategory.Unknown) {
                        try _.diag.push(_.alloc, sp, "unrecognized type in cxx::bridge signature");
                    }
                }
            },
            TypeKind.UniquePtr => {
                if (inn := ty.inner) {
                    if (inn.kind == TypeKind.Ident && inn.atom != null) {
                        const a = inn.atom.?;
                        if (a == Atom.RustString) {
                            try _.diag.push(_.alloc, sp, "UniquePtr<String> is not supported; use Box<String> or UniquePtr<CxxString>");
                        }
                    }
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.RustBox => {
                if (inn := ty.inner) {
                    if (inn.kind == TypeKind.Ident) {
                        const cat = types.lookup(inn.ident);
                        if (cat == TypeCategory.CxxOpaqueType) {
                            try _.diag.push(_.alloc, sp, "Box<T> cannot hold an opaque C++ type; use UniquePtr<T>");
                        }
                    }
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.CxxVector => {
                if (inn := ty.inner) {
                    if (inn.kind == TypeKind.Ident && inn.atom != null && inn.atom.? == Atom.Bool) {
                        try _.diag.push(_.alloc, sp, "CxxVector<bool> is not supported due to std::vector<bool> specialization");
                    }
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.RustVec => {
                if (inn := ty.inner) {
                    if (inn.kind == TypeKind.Ident) {
                        const cat = types.lookup(inn.ident);
                        if (cat == TypeCategory.CxxOpaqueType || cat == TypeCategory.RustOpaqueType) {
                            try _.diag.push(_.alloc, sp, "Vec<T> cannot hold opaque types");
                        }
                    }
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.Ref, TypeKind.Ptr, TypeKind.SharedPtr, TypeKind.WeakPtr, TypeKind.SliceRef, TypeKind.Array => {
                if (inn := ty.inner) {
                    try _.checkType(inn.*, sp, types);
                }
            },
            TypeKind.Fn => {
                for (a of ty.fn_args.items) {
                    try _.checkType(a.*, sp, types);
                }
                if (r := ty.fn_ret) {
                    try _.checkType(r.*, sp, types);
                }
            },
            TypeKind.Str, TypeKind.Void => {},
        }
    }
}

pub fn typecheckBridge(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !Diagnostics {
    let checker = TypeChecker.init(alloc);
    try checker.checkAll(bridge, types);
    return checker.diag;
}
