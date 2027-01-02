// Deep semantic analysis for CXX bridge types:
// - PodAnalyzer (Plain Old Data / trivial copy & relocatability analysis, syntax/pod.rs)
// - TrivialAnalyzer (opaque vs trivial extern type classification, syntax/trivial.rs)
// - ImproperCtypesAnalyzer (FFI-safe vs indirect ABI passing rules, syntax/improper.rs)
// - InstantiationCollector (UniquePtr/SharedPtr/WeakPtr/CxxVector/RustBox/RustVec impl keys, syntax/instantiate.rs)
// - LifetimeAnalyzer (reference lifetime elision & bound verification, syntax/lifetimes.rs)

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Atom, Diagnostics, Lang, Span } from "./syntax_atom.cp";
import {
    ApiItem,
    ApiKind,
    BridgeFile,
    CxxType,
    ExternFnItem,
    StructItem,
    TypeKind,
} from "./syntax_types.cp";
import { TypeCategory, TypesIndex } from "./syntax_symbols.cp";

pub enum ImplKeyKind {
    RustBox,
    RustVec,
    UniquePtr,
    SharedPtr,
    WeakPtr,
    CxxVector,

    pub fn asStr(): []const u8 {
        switch (_) {
            ImplKeyKind.RustBox => return "Box",
            ImplKeyKind.RustVec => return "Vec",
            ImplKeyKind.UniquePtr => return "UniquePtr",
            ImplKeyKind.SharedPtr => return "SharedPtr",
            ImplKeyKind.WeakPtr => return "WeakPtr",
            ImplKeyKind.CxxVector => return "CxxVector",
        }
    }

    pub fn cppTemplateName(): []const u8 {
        switch (_) {
            ImplKeyKind.RustBox => return "::rust::Box",
            ImplKeyKind.RustVec => return "::rust::Vec",
            ImplKeyKind.UniquePtr => return "::std::unique_ptr",
            ImplKeyKind.SharedPtr => return "::std::shared_ptr",
            ImplKeyKind.WeakPtr => return "::std::weak_ptr",
            ImplKeyKind.CxxVector => return "::std::vector",
        }
    }
}

pub struct ImplKey {
    pub kind: ImplKeyKind;
    pub inner_rust_name: []u8;
    pub inner_cpp_name: []u8;
    pub is_primitive: bool;
    pub is_shared_struct: bool;
    pub is_shared_enum: bool;
    pub is_cxx_opaque: bool;
    pub is_rust_opaque: bool;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.inner_rust_name); }
        unsafe { alloc.free(_.inner_cpp_name); }
    }

    pub fn eql(other: ImplKey): bool {
        return _.kind == other.kind && std.mem.eql(u8, _.inner_rust_name, other.inner_rust_name);
    }
}

pub struct InstantiationSet {
    pub keys: ManagedVec<ImplKey>;

    pub static fn init(): InstantiationSet {
        return InstantiationSet{
            .keys = ManagedVec<ImplKey>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*k of _.keys.items) {
            k.deinit(alloc);
        }
        _.keys.deinit();
    }

    pub fn len(): usize {
        return _.keys.items.len;
    }

    pub fn contains(kind: ImplKeyKind, inner_rust: []const u8): bool {
        for (k of _.keys.items) {
            if (k.kind == kind && std.mem.eql(u8, k.inner_rust_name, inner_rust)) {
                return true;
            }
        }
        return false;
    }

    pub fn add(*_, alloc: std.mem.Allocator, kind: ImplKeyKind, inner_ty: CxxType, types: TypesIndex): !void {
        let rust_n: []const u8 = "";
        let cpp_n: []const u8 = "";
        let is_prim = false;
        let is_st = false;
        let is_en = false;
        let is_cxx_op = false;
        let is_rust_op = false;

        if (inner_ty.kind == TypeKind.Ident) {
            rust_n = inner_ty.ident;
            if (a := inner_ty.atom) {
                cpp_n = a.cppType();
                is_prim = a.isPrimitive();
            } else {
                cpp_n = types.lookupCppName(inner_ty.ident) orelse inner_ty.ident;
                const cat = types.lookup(inner_ty.ident);
                is_st = cat == TypeCategory.SharedStruct;
                is_en = cat == TypeCategory.SharedEnum;
                is_cxx_op = cat == TypeCategory.CxxOpaqueType;
                is_rust_op = cat == TypeCategory.RustOpaqueType;
            }
        } else if (inner_ty.kind == TypeKind.CxxVector) {
            if (elem := inner_ty.inner) {
                if (elem.kind == TypeKind.Ident) {
                    rust_n = elem.ident;
                    cpp_n = types.lookupCppName(elem.ident) orelse elem.ident;
                }
            }
        } else {
            return;
        }

        if (rust_n.len == 0 || _.contains(kind, rust_n)) {
            return;
        }

        if (_.keys.capacity() == 0) _.keys.alloc = alloc;
        try _.keys.push(ImplKey{
            .kind = kind,
            .inner_rust_name = try unsafe { alloc.dupe(u8, rust_n) },
            .inner_cpp_name = try unsafe { alloc.dupe(u8, cpp_n) },
            .is_primitive = is_prim,
            .is_shared_struct = is_st,
            .is_shared_enum = is_en,
            .is_cxx_opaque = is_cxx_op,
            .is_rust_opaque = is_rust_op,
        });
    }

    pub fn scanType(*_, alloc: std.mem.Allocator, ty: CxxType, types: TypesIndex): !void {
        switch (ty.kind) {
            TypeKind.RustBox => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.RustBox, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.RustVec => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.RustVec, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.UniquePtr => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.UniquePtr, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.SharedPtr => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.SharedPtr, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.WeakPtr => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.WeakPtr, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.CxxVector => {
                if (inn := ty.inner) {
                    try _.add(alloc, ImplKeyKind.CxxVector, inn.*, types);
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.Ref, TypeKind.Ptr, TypeKind.SliceRef, TypeKind.Array => {
                if (inn := ty.inner) {
                    try _.scanType(alloc, inn.*, types);
                }
            },
            TypeKind.Fn => {
                for (a of ty.fn_args.items) {
                    try _.scanType(alloc, a.*, types);
                }
                if (r := ty.fn_ret) {
                    try _.scanType(alloc, r.*, types);
                }
            },
            else => {},
        }
    }

    pub static fn collect(alloc: std.mem.Allocator, bridge: BridgeFile, types: TypesIndex): !InstantiationSet {
        let set = InstantiationSet.init();
        errdefer set.deinit(alloc);

        for (api of bridge.apis.items) {
            switch (api.kind) {
                ApiKind.Struct => {
                    if (st := api.struct_item) {
                        for (f of st.fields.items) {
                            try set.scanType(alloc, f.ty, types);
                        }
                    }
                },
                ApiKind.CxxFunction, ApiKind.RustFunction => {
                    if (efn := api.extern_fn) {
                        for (a of efn.args.items) {
                            try set.scanType(alloc, a.ty, types);
                        }
                        if (r := efn.ret) {
                            try set.scanType(alloc, r, types);
                        }
                    }
                },
                else => {},
            }
        }
        return set;
    }
}

pub enum AbiPassMode {
    DirectValue,
    IndirectReturnPtr,
    IndirectArgPtr,
    FatPointer,
    Void,
}

pub struct AbiClassification {
    pub is_pod: bool;
    pub is_trivially_relocatable: bool;
    pub is_improper_ctype: bool;
    pub pass_mode: AbiPassMode;
    pub estimated_size_bytes: usize;
    pub estimated_align_bytes: usize;
}

pub fn classifyTypeAbi(ty: CxxType, types: TypesIndex): AbiClassification {
    switch (ty.kind) {
        TypeKind.Void => {
            return AbiClassification{
                .is_pod = true,
                .is_trivially_relocatable = true,
                .is_improper_ctype = false,
                .pass_mode = AbiPassMode.Void,
                .estimated_size_bytes = 0,
                .estimated_align_bytes = 1,
            };
        },
        TypeKind.Ident => {
            if (a := ty.atom) {
                if (a.isPrimitive()) {
                    const sz: usize = @intCast(a.bitWidth() / 8);
                    return AbiClassification{
                        .is_pod = true,
                        .is_trivially_relocatable = true,
                        .is_improper_ctype = false,
                        .pass_mode = AbiPassMode.DirectValue,
                        .estimated_size_bytes = sz,
                        .estimated_align_bytes = sz,
                    };
                }
                if (a == Atom.RustString) {
                    return AbiClassification{
                        .is_pod = false,
                        .is_trivially_relocatable = true,
                        .is_improper_ctype = true,
                        .pass_mode = AbiPassMode.IndirectReturnPtr,
                        .estimated_size_bytes = 24,
                        .estimated_align_bytes = 8,
                    };
                }
                // CxxString
                return AbiClassification{
                    .is_pod = false,
                    .is_trivially_relocatable = false,
                    .is_improper_ctype = true,
                    .pass_mode = AbiPassMode.IndirectArgPtr,
                    .estimated_size_bytes = 32,
                    .estimated_align_bytes = 8,
                };
            }
            const cat = types.lookup(ty.ident);
            switch (cat) {
                TypeCategory.SharedEnum => {
                    return AbiClassification{
                        .is_pod = true,
                        .is_trivially_relocatable = true,
                        .is_improper_ctype = false,
                        .pass_mode = AbiPassMode.DirectValue,
                        .estimated_size_bytes = 4,
                        .estimated_align_bytes = 4,
                    };
                },
                TypeCategory.SharedStruct => {
                    return AbiClassification{
                        .is_pod = true,
                        .is_trivially_relocatable = true,
                        .is_improper_ctype = false,
                        .pass_mode = AbiPassMode.IndirectReturnPtr,
                        .estimated_size_bytes = 16,
                        .estimated_align_bytes = 8,
                    };
                },
                TypeCategory.CxxOpaqueType, TypeCategory.RustOpaqueType => {
                    return AbiClassification{
                        .is_pod = false,
                        .is_trivially_relocatable = false,
                        .is_improper_ctype = true,
                        .pass_mode = AbiPassMode.IndirectArgPtr,
                        .estimated_size_bytes = 0,
                        .estimated_align_bytes = 1,
                    };
                },
                else => {
                    return AbiClassification{
                        .is_pod = false,
                        .is_trivially_relocatable = false,
                        .is_improper_ctype = true,
                        .pass_mode = AbiPassMode.IndirectArgPtr,
                        .estimated_size_bytes = 8,
                        .estimated_align_bytes = 8,
                    };
                },
            }
        },
        TypeKind.Str, TypeKind.SliceRef => {
            return AbiClassification{
                .is_pod = true,
                .is_trivially_relocatable = true,
                .is_improper_ctype = true,
                .pass_mode = AbiPassMode.FatPointer,
                .estimated_size_bytes = 16,
                .estimated_align_bytes = 8,
            };
        },
        TypeKind.Ref, TypeKind.Ptr, TypeKind.UniquePtr, TypeKind.RustBox => {
            return AbiClassification{
                .is_pod = ty.kind == TypeKind.Ref || ty.kind == TypeKind.Ptr,
                .is_trivially_relocatable = true,
                .is_improper_ctype = false,
                .pass_mode = AbiPassMode.DirectValue,
                .estimated_size_bytes = 8,
                .estimated_align_bytes = 8,
            };
        },
        TypeKind.SharedPtr, TypeKind.WeakPtr, TypeKind.Fn => {
            return AbiClassification{
                .is_pod = false,
                .is_trivially_relocatable = true,
                .is_improper_ctype = true,
                .pass_mode = AbiPassMode.IndirectReturnPtr,
                .estimated_size_bytes = 16,
                .estimated_align_bytes = 8,
            };
        },
        TypeKind.RustVec, TypeKind.CxxVector => {
            return AbiClassification{
                .is_pod = false,
                .is_trivially_relocatable = ty.kind == TypeKind.RustVec,
                .is_improper_ctype = true,
                .pass_mode = AbiPassMode.IndirectReturnPtr,
                .estimated_size_bytes = 24,
                .estimated_align_bytes = 8,
            };
        },
        TypeKind.Array => {
            let elem_sz: usize = 1;
            let elem_al: usize = 1;
            let elem_pod = true;
            if (inn := ty.inner) {
                const sub = classifyTypeAbi(inn.*, types);
                elem_sz = sub.estimated_size_bytes;
                elem_al = sub.estimated_align_bytes;
                elem_pod = sub.is_pod;
            }
            return AbiClassification{
                .is_pod = elem_pod,
                .is_trivially_relocatable = true,
                .is_improper_ctype = true,
                .pass_mode = AbiPassMode.IndirectReturnPtr,
                .estimated_size_bytes = elem_sz * ty.array_len,
                .estimated_align_bytes = elem_al,
            };
        },
    }
}

pub struct StructLayoutEstimate {
    pub struct_name: []const u8;
    pub field_count: usize;
    pub size_bytes: usize;
    pub align_bytes: usize;
    pub is_pod: bool;
    pub is_relocatable: bool;
}

pub fn estimateStructLayout(st: StructItem, types: TypesIndex): StructLayoutEstimate {
    let offset: usize = 0;
    let max_align: usize = 1;
    let all_pod = true;
    let all_reloc = true;

    for (f of st.fields.items) {
        const cls = classifyTypeAbi(f.ty, types);
        if (!cls.is_pod) all_pod = false;
        if (!cls.is_trivially_relocatable) all_reloc = false;
        const al = if (cls.estimated_align_bytes > 0) cls.estimated_align_bytes else 1;
        if (al > max_align) max_align = al;
        const rem = offset % al;
        if (rem != 0) {
            offset += (al - rem);
        }
        offset += cls.estimated_size_bytes;
    }

    const tail_rem = offset % max_align;
    if (tail_rem != 0) {
        offset += (max_align - tail_rem);
    }

    return StructLayoutEstimate{
        .struct_name = st.name.rust,
        .field_count = st.fields.items.len,
        .size_bytes = offset,
        .align_bytes = max_align,
        .is_pod = all_pod,
        .is_relocatable = all_reloc,
    };
}

pub fn isTypePassableByValue(ty: CxxType, types: TypesIndex): bool {
    const cls = classifyTypeAbi(ty, types);
    if (ty.kind == TypeKind.Ident) {
        if (a := ty.atom) {
            return a != Atom.CxxString;
        }
        const cat = types.lookup(ty.ident);
        return cat == TypeCategory.SharedStruct || cat == TypeCategory.SharedEnum;
    }
    if (ty.kind == TypeKind.CxxVector) {
        return false;
    }
    return cls.is_trivially_relocatable;
}

pub struct LifetimeSummary {
    pub has_input_ref: bool;
    pub has_output_ref: bool;
    pub input_ref_count: usize;
    pub elision_ambiguous: bool;
}

pub fn analyzeFnLifetimes(efn: ExternFnItem): LifetimeSummary {
    let in_refs: usize = 0;
    if (efn.receiver != null) {
        in_refs += 1;
    }
    for (a of efn.args.items) {
        if (typeContainsRef(a.ty)) {
            in_refs += 1;
        }
    }
    let out_ref = false;
    if (r := efn.ret) {
        out_ref = typeContainsRef(r);
    }
    const ambiguous = out_ref && (in_refs == 0 || (in_refs > 1 && efn.receiver == null));
    return LifetimeSummary{
        .has_input_ref = in_refs > 0,
        .has_output_ref = out_ref,
        .input_ref_count = in_refs,
        .elision_ambiguous = ambiguous,
    };
}

fn typeContainsRef(ty: CxxType): bool {
    switch (ty.kind) {
        TypeKind.Ref, TypeKind.Str, TypeKind.SliceRef => return true,
        TypeKind.RustBox, TypeKind.RustVec, TypeKind.UniquePtr, TypeKind.SharedPtr, TypeKind.WeakPtr, TypeKind.CxxVector, TypeKind.Array, TypeKind.Ptr => {
            if (inn := ty.inner) return typeContainsRef(inn.*);
            return false;
        },
        else => return false,
    }
}
