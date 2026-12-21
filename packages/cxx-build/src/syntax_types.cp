// Complete CXX bridge AST: Type, Api, Include, Struct, Enum, ExternType, ExternFn,
// TypeAlias, Impl, Var, Variant, Discriminant, Receiver, Signature, Lifetimes.
// 1:1 port of dtolnay/cxx syntax/{mod,discriminant,impls,qualified,improper}.rs

const std = @import("std");
import { Atom, DeriveTrait, Doc, ForeignName, IncludeKind, Lang, Namespace, Pair, Safety, Span } from "./syntax_atom.cp";
import { CfgExpr } from "./syntax_cfg.cp";

pub enum TypeKind {
    Ident,
    RustBox,
    RustVec,
    UniquePtr,
    SharedPtr,
    WeakPtr,
    Ref,
    Ptr,
    Str,
    CxxVector,
    Fn,
    Void,
    SliceRef,
    Array,
}

pub struct CxxType {
    pub kind: TypeKind;
    pub ident: []u8;
    pub atom: Atom?;
    pub inner: (*CxxType)?;
    pub mutable: bool;
    pub pinned: bool;
    pub lifetime: ([]u8)?;
    pub array_len: usize;
    pub fn_args: std.ArrayList(*CxxType);
    pub fn_ret: (*CxxType)?;
    pub fn_throws: bool;

    pub static fn makeVoid(): CxxType {
        return CxxType{
            .kind = TypeKind.Void,
            .ident = "",
            .atom = null,
            .inner = null,
            .mutable = false,
            .pinned = false,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeIdent(alloc: std.mem.Allocator, name: []const u8): !CxxType {
        return CxxType{
            .kind = TypeKind.Ident,
            .ident = try unsafe { alloc.dupe(u8, name) },
            .atom = Atom.fromStr(name),
            .inner = null,
            .mutable = false,
            .pinned = false,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeStr(alloc: std.mem.Allocator, lifetime: ([]const u8)?): !CxxType {
        return CxxType{
            .kind = TypeKind.Str,
            .ident = try unsafe { alloc.dupe(u8, "str") },
            .atom = null,
            .inner = null,
            .mutable = false,
            .pinned = false,
            .lifetime = if (lifetime != null) try unsafe { alloc.dupe(u8, lifetime.?) } else null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeWrapper(alloc: std.mem.Allocator, kind: TypeKind, inner_val: CxxType): !CxxType {
        let ptr = try unsafe { alloc.create(CxxType) };
        ptr.* = inner_val;
        return CxxType{
            .kind = kind,
            .ident = "",
            .atom = null,
            .inner = ptr,
            .mutable = false,
            .pinned = false,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeRef(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool, pinned: bool): !CxxType {
        let ptr = try unsafe { alloc.create(CxxType) };
        ptr.* = inner_val;
        return CxxType{
            .kind = TypeKind.Ref,
            .ident = "",
            .atom = null,
            .inner = ptr,
            .mutable = mutable,
            .pinned = pinned,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makePtr(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool): !CxxType {
        let ptr = try unsafe { alloc.create(CxxType) };
        ptr.* = inner_val;
        return CxxType{
            .kind = TypeKind.Ptr,
            .ident = "",
            .atom = null,
            .inner = ptr,
            .mutable = mutable,
            .pinned = false,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeSliceRef(alloc: std.mem.Allocator, inner_val: CxxType, mutable: bool): !CxxType {
        let ptr = try unsafe { alloc.create(CxxType) };
        ptr.* = inner_val;
        return CxxType{
            .kind = TypeKind.SliceRef,
            .ident = "",
            .atom = null,
            .inner = ptr,
            .mutable = mutable,
            .pinned = false,
            .lifetime = null,
            .array_len = 0,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub static fn makeArray(alloc: std.mem.Allocator, inner_val: CxxType, len: usize): !CxxType {
        let ptr = try unsafe { alloc.create(CxxType) };
        ptr.* = inner_val;
        return CxxType{
            .kind = TypeKind.Array,
            .ident = "",
            .atom = null,
            .inner = ptr,
            .mutable = false,
            .pinned = false,
            .lifetime = null,
            .array_len = len,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ident.len > 0) {
            unsafe { alloc.free(_.ident); }
            _.ident = "";
        }
        if (p := _.inner) {
            p.deinit(alloc);
            unsafe { alloc.destroy(p); }
            _.inner = null;
        }
        if (lt := _.lifetime) {
            unsafe { alloc.free(lt); }
            _.lifetime = null;
        }
        for (a of _.fn_args.items) {
            a.deinit(alloc);
            unsafe { alloc.destroy(a); }
        }
        _.fn_args.deinit(alloc);
        if (r := _.fn_ret) {
            r.deinit(alloc);
            unsafe { alloc.destroy(r); }
            _.fn_ret = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !CxxType {
        let out = CxxType{
            .kind = _.kind,
            .ident = if (_.ident.len > 0) try unsafe { alloc.dupe(u8, _.ident) } else "",
            .atom = _.atom,
            .inner = null,
            .mutable = _.mutable,
            .pinned = _.pinned,
            .lifetime = if (_.lifetime != null) try unsafe { alloc.dupe(u8, _.lifetime.?) } else null,
            .array_len = _.array_len,
            .fn_args = std.ArrayList(*CxxType).empty,
            .fn_ret = null,
            .fn_throws = _.fn_throws,
        };
        errdefer out.deinit(alloc);
        if (p := _.inner) {
            let np = try unsafe { alloc.create(CxxType) };
            np.* = try p.clone(alloc);
            out.inner = np;
        }
        for (a of _.fn_args.items) {
            let na = try unsafe { alloc.create(CxxType) };
            na.* = try a.clone(alloc);
            try out.fn_args.append(alloc, na);
        }
        if (r := _.fn_ret) {
            let nr = try unsafe { alloc.create(CxxType) };
            nr.* = try r.clone(alloc);
            out.fn_ret = nr;
        }
        return out;
    }

    pub fn isVoid(): bool {
        return _.kind == TypeKind.Void;
    }

    pub fn isIndirect(): bool {
        switch (_.kind) {
            TypeKind.RustBox, TypeKind.RustVec, TypeKind.UniquePtr, TypeKind.SharedPtr, TypeKind.WeakPtr, TypeKind.Ref, TypeKind.Ptr, TypeKind.Str, TypeKind.SliceRef => return true,
            else => return false,
        }
    }

    pub fn formatRustAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try _.writeRust(alloc, &buf);
        return try buf.toOwnedSlice(alloc);
    }

    fn writeRust(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            TypeKind.Void => try buf.appendSlice(alloc, "()"),
            TypeKind.Ident => try buf.appendSlice(alloc, _.ident),
            TypeKind.Str => try buf.appendSlice(alloc, "&str"),
            TypeKind.RustBox => {
                try buf.appendSlice(alloc, "Box<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.RustVec => {
                try buf.appendSlice(alloc, "Vec<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.UniquePtr => {
                try buf.appendSlice(alloc, "UniquePtr<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.SharedPtr => {
                try buf.appendSlice(alloc, "SharedPtr<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.WeakPtr => {
                try buf.appendSlice(alloc, "WeakPtr<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.CxxVector => {
                try buf.appendSlice(alloc, "CxxVector<");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, '>');
            },
            TypeKind.Ref => {
                if (_.pinned) try buf.appendSlice(alloc, "Pin<");
                try buf.appendSlice(alloc, if (_.mutable) "&mut " else "&");
                if (p := _.inner) try p.writeRust(alloc, buf);
                if (_.pinned) try buf.append(alloc, '>');
            },
            TypeKind.Ptr => {
                try buf.appendSlice(alloc, if (_.mutable) "*mut " else "*const ");
                if (p := _.inner) try p.writeRust(alloc, buf);
            },
            TypeKind.SliceRef => {
                try buf.appendSlice(alloc, if (_.mutable) "&mut [" else "&[");
                if (p := _.inner) try p.writeRust(alloc, buf);
                try buf.append(alloc, ']');
            },
            TypeKind.Array => {
                try buf.append(alloc, '[');
                if (p := _.inner) try p.writeRust(alloc, buf);
                const len_s = try std.fmt.allocPrint(alloc, "; {d}]", .{_.array_len});
                defer { unsafe { alloc.free(len_s); } }
                try buf.appendSlice(alloc, len_s);
            },
            TypeKind.Fn => {
                try buf.appendSlice(alloc, "fn(");
                let i: usize = 0;
                while (i < _.fn_args.items.len) {
                    if (i > 0) try buf.appendSlice(alloc, ", ");
                    try _.fn_args.items[i].writeRust(alloc, buf);
                    i += 1;
                }
                try buf.append(alloc, ')');
                if (r := _.fn_ret) {
                    try buf.appendSlice(alloc, " -> ");
                    try r.writeRust(alloc, buf);
                }
            },
        }
    }
}

pub struct IncludeItem {
    pub path: []u8;
    pub kind: IncludeKind;
    pub cfg: CfgExpr;
    pub span: Span;

    pub static fn create(alloc: std.mem.Allocator, path: []const u8, kind: IncludeKind, span: Span): !IncludeItem {
        return IncludeItem{
            .path = try unsafe { alloc.dupe(u8, path) },
            .kind = kind,
            .cfg = CfgExpr.unconditional(),
            .span = span,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        _.cfg.deinit(alloc);
    }
}

pub struct VarItem {
    pub cfg: CfgExpr;
    pub doc: Doc;
    pub name: Pair;
    pub ty: CxxType;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.name.deinit(alloc);
        _.ty.deinit(alloc);
    }
}

pub struct VariantItem {
    pub cfg: CfgExpr;
    pub doc: Doc;
    pub name: Pair;
    pub discriminant: i128;
    pub explicit_discriminant: bool;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.name.deinit(alloc);
    }
}

pub struct StructItem {
    pub cfg: CfgExpr;
    pub doc: Doc;
    pub derives: std.ArrayList(DeriveTrait);
    pub name: Pair;
    pub fields: std.ArrayList(VarItem);
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.derives.deinit(alloc);
        _.name.deinit(alloc);
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
    }

    pub fn hasDerive(d: DeriveTrait): bool {
        for (item of _.derives.items) {
            if (item == d) return true;
        }
        return false;
    }
}

pub struct EnumItem {
    pub cfg: CfgExpr;
    pub doc: Doc;
    pub derives: std.ArrayList(DeriveTrait);
    pub name: Pair;
    pub variants: std.ArrayList(VariantItem);
    pub repr: Atom;
    pub explicit_repr: bool;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.derives.deinit(alloc);
        _.name.deinit(alloc);
        for (*v of _.variants.items) v.deinit(alloc);
        _.variants.deinit(alloc);
    }
}

pub struct ExternTypeItem {
    pub cfg: CfgExpr;
    pub lang: Lang;
    pub doc: Doc;
    pub name: Pair;
    pub bounds_send: bool;
    pub bounds_sync: bool;
    pub is_trivial: bool;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.name.deinit(alloc);
    }
}

pub struct ReceiverItem {
    pub pinned: bool;
    pub mutable: bool;
    pub ty_name: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ty_name.len > 0) {
            unsafe { alloc.free(_.ty_name); }
            _.ty_name = "";
        }
    }
}

pub struct ExternFnItem {
    pub cfg: CfgExpr;
    pub lang: Lang;
    pub doc: Doc;
    pub name: Pair;
    pub safety: Safety;
    pub is_async: bool;
    pub receiver: ReceiverItem?;
    pub self_type: ([]u8)?;
    pub args: std.ArrayList(VarItem);
    pub ret: CxxType?;
    pub throws: bool;
    pub must_use: bool;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.name.deinit(alloc);
        if (*r := _.receiver) {
            r.deinit(alloc);
            _.receiver = null;
        }
        if (st := _.self_type) {
            unsafe { alloc.free(st); }
            _.self_type = null;
        }
        for (*a of _.args.items) a.deinit(alloc);
        _.args.deinit(alloc);
        if (*rt := _.ret) {
            rt.deinit(alloc);
            _.ret = null;
        }
    }

    pub fn isMethod(): bool {
        return _.receiver != null;
    }

    pub fn isAssociated(): bool {
        return _.receiver != null || _.self_type != null;
    }

    pub fn ownerTypeName(): ([]const u8)? {
        if (r := _.receiver) {
            return r.ty_name;
        }
        if (st := _.self_type) {
            return st;
        }
        return null;
    }
}

pub struct TypeAliasItem {
    pub cfg: CfgExpr;
    pub doc: Doc;
    pub name: Pair;
    pub target_cpp: []u8;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.doc.deinit(alloc);
        _.name.deinit(alloc);
        unsafe { alloc.free(_.target_cpp); }
    }
}

pub struct ImplItem {
    pub cfg: CfgExpr;
    pub ty: CxxType;
    pub negative: bool;
    pub span: Span;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
        _.ty.deinit(alloc);
    }
}

pub enum ApiKind {
    Include,
    Struct,
    Enum,
    CxxType,
    CxxFunction,
    RustType,
    RustFunction,
    TypeAlias,
    Impl,
}

pub struct ApiItem {
    pub kind: ApiKind;
    pub include_item: IncludeItem?;
    pub struct_item: StructItem?;
    pub enum_item: EnumItem?;
    pub extern_type: ExternTypeItem?;
    pub extern_fn: ExternFnItem?;
    pub type_alias: TypeAliasItem?;
    pub impl_item: ImplItem?;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*x := _.include_item) x.deinit(alloc);
        if (*x := _.struct_item) x.deinit(alloc);
        if (*x := _.enum_item) x.deinit(alloc);
        if (*x := _.extern_type) x.deinit(alloc);
        if (*x := _.extern_fn) x.deinit(alloc);
        if (*x := _.type_alias) x.deinit(alloc);
        if (*x := _.impl_item) x.deinit(alloc);
    }
}

pub struct BridgeFile {
    pub module_name: []u8;
    pub namespace: Namespace;
    pub apis: std.ArrayList(ApiItem);

    pub static fn init(alloc: std.mem.Allocator, mod_name: []const u8, ns: Namespace): !BridgeFile {
        return BridgeFile{
            .module_name = try unsafe { alloc.dupe(u8, mod_name) },
            .namespace = ns,
            .apis = std.ArrayList(ApiItem).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.module_name); }
        _.namespace.deinit(alloc);
        for (*a of _.apis.items) a.deinit(alloc);
        _.apis.deinit(alloc);
    }

    pub fn apiCount(): usize {
        return _.apis.items.len;
    }
}

pub struct DiscriminantSet {
    pub repr: Atom;
    pub next_val: i128;
    pub seen: std.ArrayList(i128);

    pub static fn init(repr: Atom): DiscriminantSet {
        return DiscriminantSet{
            .repr = repr,
            .next_val = 0,
            .seen = std.ArrayList(i128).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.seen.deinit(alloc);
    }

    pub fn insert(*_, alloc: std.mem.Allocator, explicit_val: i128?): !i128 {
        const v = explicit_val orelse _.next_val;
        if (v < _.repr.minSignedValue() || v > _.repr.maxSignedValue()) {
            return error.DiscriminantOutOfRange;
        }
        for (existing of _.seen.items) {
            if (existing == v) {
                return error.DuplicateDiscriminant;
            }
        }
        try _.seen.append(alloc, v);
        _.next_val = v + 1;
        return v;
    }
}
