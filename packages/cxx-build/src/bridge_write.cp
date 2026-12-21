// Complete C++ `.h` header and `.cc` implementation code generator for `#[cxx::bridge]`.
// 1:1 port of dtolnay/cxx bridge/{write,mod}.rs.

const std = @import("std");
import { Atom, IncludeKind, Lang, Namespace } from "./syntax_atom.cp";
import { CfgEvaluator } from "./syntax_cfg.cp";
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
import { typecheckBridge } from "./syntax_check.cp";
import { parseBridgeSource } from "./syntax_parse.cp";
import {
    Content,
    GuardEmitter,
    OutFile,
    closeNamespace,
    openNamespace,
} from "./bridge_out.cp";
import { BuiltinFlags, writeBuiltinsHeader, writeBuiltinsSource } from "./bridge_builtin.cp";
import { InstantiationSet } from "./syntax_layout.cp";
import { writeDerivedStructOperators, writeStructLayoutAsserts, writeTemplateInstantiations } from "./bridge_templates.cp";

pub struct CodegenOpt {
    pub extra_includes: std.ArrayList([]u8);
    pub cxx_impl_annotations: ([]u8)?;
    pub doxygen: bool;
    pub cfg_eval: CfgEvaluator;

    pub static fn default(): CodegenOpt {
        return CodegenOpt{
            .extra_includes = std.ArrayList([]u8).empty,
            .cxx_impl_annotations = null,
            .doxygen = false,
            .cfg_eval = CfgEvaluator.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (inc of _.extra_includes.items) unsafe { alloc.free(inc); }
        _.extra_includes.deinit(alloc);
        if (ann := _.cxx_impl_annotations) {
            unsafe { alloc.free(ann); }
            _.cxx_impl_annotations = null;
        }
        _.cfg_eval.deinit(alloc);
    }

    pub fn addInclude(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        try _.extra_includes.append(alloc, try unsafe { alloc.dupe(u8, path) });
    }

    pub fn setAnnotations(*_, alloc: std.mem.Allocator, ann: []const u8): !void {
        if (old := _.cxx_impl_annotations) unsafe { alloc.free(old); }
        _.cxx_impl_annotations = try unsafe { alloc.dupe(u8, ann) };
    }
}

pub struct GeneratedCode {
    pub header: []u8;
    pub implementation: []u8;
    pub api_count: usize;
    pub struct_count: usize;
    pub enum_count: usize;
    pub cxx_fn_count: usize;
    pub rust_fn_count: usize;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.header); }
        unsafe { alloc.free(_.implementation); }
    }
}

pub fn formatCppTypeAlloc(alloc: std.mem.Allocator, ty: CxxType, types: TypesIndex): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    try writeCppType(alloc, &buf, ty, types);
    return try buf.toOwnedSlice(alloc);
}

fn writeCppType(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), ty: CxxType, types: TypesIndex): !void {
    switch (ty.kind) {
        TypeKind.Void => try buf.appendSlice(alloc, "void"),
        TypeKind.Ident => {
            if (cpp_name := types.lookupCppName(ty.ident)) {
                try buf.appendSlice(alloc, cpp_name);
            } else {
                try buf.appendSlice(alloc, ty.ident);
            }
        },
        TypeKind.Str => try buf.appendSlice(alloc, "::rust::Str"),
        TypeKind.RustBox => {
            try buf.appendSlice(alloc, "::rust::Box<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.RustVec => {
            try buf.appendSlice(alloc, "::rust::Vec<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.UniquePtr => {
            try buf.appendSlice(alloc, "::std::unique_ptr<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.SharedPtr => {
            try buf.appendSlice(alloc, "::std::shared_ptr<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.WeakPtr => {
            try buf.appendSlice(alloc, "::std::weak_ptr<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.CxxVector => {
            try buf.appendSlice(alloc, "::std::vector<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.SliceRef => {
            try buf.appendSlice(alloc, "::rust::Slice<");
            if (!ty.mutable) try buf.appendSlice(alloc, "const ");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.append(alloc, '>');
        },
        TypeKind.Array => {
            try buf.appendSlice(alloc, "::std::array<");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            const s = try std.fmt.allocPrint(alloc, ", {d}>", .{ty.array_len});
            defer { unsafe { alloc.free(s); } }
            try buf.appendSlice(alloc, s);
        },
        TypeKind.Ref => {
            if (!ty.mutable) try buf.appendSlice(alloc, "const ");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.appendSlice(alloc, " &");
        },
        TypeKind.Ptr => {
            if (!ty.mutable) try buf.appendSlice(alloc, "const ");
            if (inn := ty.inner) try writeCppType(alloc, buf, inn.*, types);
            try buf.appendSlice(alloc, " *");
        },
        TypeKind.Fn => {
            try buf.appendSlice(alloc, "::rust::Fn<");
            if (r := ty.fn_ret) {
                try writeCppType(alloc, buf, r.*, types);
            } else {
                try buf.appendSlice(alloc, "void");
            }
            try buf.append(alloc, '(');
            let i: usize = 0;
            while (i < ty.fn_args.items.len) {
                if (i > 0) try buf.appendSlice(alloc, ", ");
                try writeCppType(alloc, buf, ty.fn_args.items[i].*, types);
                i += 1;
            }
            try buf.appendSlice(alloc, ")>");
        },
    }
}

fn configureIncludes(alloc: std.mem.Allocator, out: *OutFile, bridge: BridgeFile, types: TypesIndex, opt: CodegenOpt): !void {
    for (inc of opt.extra_includes.items) {
        try out.includes.addCustom(alloc, inc, IncludeKind.Quoted);
    }
    for (api of bridge.apis.items) {
        if (api.kind == ApiKind.Include) {
            if (inc := api.include_item) {
                if (inc.cfg.eval(opt.cfg_eval)) {
                    try out.includes.addCustom(alloc, inc.path, inc.kind);
                }
            }
        }
    }
    if (types.has_cstdint) out.includes.cstdint = true;
    if (types.has_cstddef) out.includes.cstddef = true;
    if (types.has_cxx_string) out.includes.string = true;
    if (types.has_unique_ptr || types.has_shared_ptr || types.has_weak_ptr) out.includes.memory = true;
    if (types.has_cxx_vector) out.includes.vector = true;
    if (types.has_array || types.has_rust_string || types.has_rust_vec) out.includes.array = true;
    if (types.has_exception) out.includes.exception = true;
}

fn writeForwardDecls(alloc: std.mem.Allocator, out: *OutFile, bridge: BridgeFile, opt: CodegenOpt): !void {
    for (api of bridge.apis.items) {
        switch (api.kind) {
            ApiKind.Struct => {
                if (st := api.struct_item) {
                    if (!st.cfg.eval(opt.cfg_eval)) continue;
                    try out.body.nextSection(alloc);
                    try openNamespace(alloc, &out.body, st.name.namespace);
                    try out.body.write(alloc, "struct ");
                    try out.body.write(alloc, st.name.cxx.text);
                    try out.body.writeLine(alloc, ";");
                    try closeNamespace(alloc, &out.body, st.name.namespace);
                }
            },
            ApiKind.Enum => {
                if (en := api.enum_item) {
                    if (!en.cfg.eval(opt.cfg_eval)) continue;
                    try out.body.nextSection(alloc);
                    try openNamespace(alloc, &out.body, en.name.namespace);
                    try out.body.write(alloc, "enum class ");
                    try out.body.write(alloc, en.name.cxx.text);
                    try out.body.write(alloc, " : ");
                    try out.body.write(alloc, en.repr.cppType());
                    try out.body.writeLine(alloc, ";");
                    try closeNamespace(alloc, &out.body, en.name.namespace);
                }
            },
            ApiKind.RustType => {
                if (et := api.extern_type) {
                    if (!et.cfg.eval(opt.cfg_eval)) continue;
                    try out.body.nextSection(alloc);
                    try openNamespace(alloc, &out.body, et.name.namespace);
                    try out.body.write(alloc, "struct ");
                    try out.body.write(alloc, et.name.cxx.text);
                    try out.body.writeLine(alloc, ";");
                    try closeNamespace(alloc, &out.body, et.name.namespace);
                }
            },
            else => {},
        }
    }
}

fn writeStructDef(alloc: std.mem.Allocator, out: *OutFile, st: StructItem, types: TypesIndex, doxygen: bool): !void {
    try out.body.nextSection(alloc);
    let guard = try GuardEmitter.create(alloc, st.name.cxx.text);
    defer guard.deinit(alloc);
    try guard.open(alloc, &out.body);
    try openNamespace(alloc, &out.body, st.name.namespace);

    if (doxygen && !st.doc.isEmpty()) {
        for (d of st.doc.fragments.items) {
            try out.body.write(alloc, "/// ");
            try out.body.writeLine(alloc, d);
        }
    }

    try out.body.write(alloc, "struct ");
    try out.body.write(alloc, st.name.cxx.text);
    try out.body.writeLine(alloc, " final {");
    for (f of st.fields.items) {
        const cpp_t = try formatCppTypeAlloc(alloc, f.ty, types);
        defer { unsafe { alloc.free(cpp_t); } }
        try out.body.write(alloc, "  ");
        try out.body.write(alloc, cpp_t);
        try out.body.write(alloc, " ");
        try out.body.write(alloc, f.name.cxx.text);
        try out.body.writeLine(alloc, ";");
    }
    try out.body.writeLine(alloc, "  using IsRelocatable = ::std::true_type;");
    try out.body.writeLine(alloc, "};");

    try closeNamespace(alloc, &out.body, st.name.namespace);
    try guard.close(alloc, &out.body);
}

fn writeEnumDef(alloc: std.mem.Allocator, out: *OutFile, en: EnumItem, doxygen: bool): !void {
    try out.body.nextSection(alloc);
    let guard = try GuardEmitter.create(alloc, en.name.cxx.text);
    defer guard.deinit(alloc);
    try guard.open(alloc, &out.body);
    try openNamespace(alloc, &out.body, en.name.namespace);

    if (doxygen && !en.doc.isEmpty()) {
        for (d of en.doc.fragments.items) {
            try out.body.write(alloc, "/// ");
            try out.body.writeLine(alloc, d);
        }
    }

    try out.body.write(alloc, "enum class ");
    try out.body.write(alloc, en.name.cxx.text);
    try out.body.write(alloc, " : ");
    try out.body.write(alloc, en.repr.cppType());
    try out.body.writeLine(alloc, " {");

    for (v of en.variants.items) {
        const line = try std.fmt.allocPrint(alloc, "  {s} = {d},", .{ v.name.cxx.text, v.discriminant });
        defer { unsafe { alloc.free(line); } }
        try out.body.writeLine(alloc, line);
    }
    try out.body.writeLine(alloc, "};");

    try closeNamespace(alloc, &out.body, en.name.namespace);
    try guard.close(alloc, &out.body);
}

fn writeRustOpaqueTypeDef(alloc: std.mem.Allocator, out: *OutFile, et: ExternTypeItem): !void {
    try out.body.nextSection(alloc);
    try openNamespace(alloc, &out.body, et.name.namespace);
    try out.body.write(alloc, "struct ");
    try out.body.write(alloc, et.name.cxx.text);
    try out.body.writeLine(alloc, " final : public ::rust::Opaque {");
    try out.body.writeLine(alloc, "  ~");
    try out.body.write(alloc, et.name.cxx.text);
    try out.body.writeLine(alloc, "() = delete;");
    try out.body.writeLine(alloc, "private:");
    try out.body.writeLine(alloc, "  friend ::rust::layout;");
    try out.body.writeLine(alloc, "  struct layout {");
    try out.body.writeLine(alloc, "    static ::std::size_t size() noexcept;");
    try out.body.writeLine(alloc, "    static ::std::size_t align() noexcept;");
    try out.body.writeLine(alloc, "  };");
    try out.body.writeLine(alloc, "};");
    try closeNamespace(alloc, &out.body, et.name.namespace);
}

fn writeRustFnHeaderDecl(alloc: std.mem.Allocator, out: *OutFile, efn: ExternFnItem, types: TypesIndex): !void {
    try out.body.nextSection(alloc);
    try openNamespace(alloc, &out.body, efn.name.namespace);

    if (efn.must_use) {
        try out.body.write(alloc, "[[nodiscard]] ");
    }
    if (ret := efn.ret) {
        const ret_cpp = try formatCppTypeAlloc(alloc, ret, types);
        defer { unsafe { alloc.free(ret_cpp); } }
        try out.body.write(alloc, ret_cpp);
    } else {
        try out.body.write(alloc, "void");
    }
    try out.body.write(alloc, " ");
    try out.body.write(alloc, efn.name.cxx.text);
    try out.body.write(alloc, "(");

    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try out.body.write(alloc, ", ");
        const arg = efn.args.items[i];
        const arg_cpp = try formatCppTypeAlloc(alloc, arg.ty, types);
        defer { unsafe { alloc.free(arg_cpp); } }
        try out.body.write(alloc, arg_cpp);
        try out.body.write(alloc, " ");
        try out.body.write(alloc, arg.name.cxx.text);
        i += 1;
    }
    try out.body.write(alloc, ")");
    if (!efn.throws) {
        try out.body.write(alloc, " noexcept");
    }
    try out.body.writeLine(alloc, ";");

    try closeNamespace(alloc, &out.body, efn.name.namespace);
}

fn writeCxxFnTrampoline(alloc: std.mem.Allocator, out: *OutFile, efn: ExternFnItem, types: TypesIndex): !void {
    try out.body.nextSection(alloc);
    let sym = try Symbol.forExternFn(alloc, efn);
    defer sym.deinit(alloc);

    try openNamespace(alloc, &out.body, efn.name.namespace);
    try out.body.writeLine(alloc, "extern \"C\" {");

    if (ann := out.cxx_impl_annotations) {
        try out.body.write(alloc, ann);
        try out.body.write(alloc, " ");
    }

    const ret_cpp = if (efn.ret != null) try formatCppTypeAlloc(alloc, efn.ret.?, types) else try unsafe { alloc.dupe(u8, "void") };
    defer { unsafe { alloc.free(ret_cpp); } }

    try out.body.write(alloc, ret_cpp);
    try out.body.write(alloc, " ");
    try out.body.write(alloc, sym.mangled);
    try out.body.write(alloc, "(");

    let need_comma = false;
    if (rec := efn.receiver) {
        if (!rec.mutable) try out.body.write(alloc, "const ");
        if (cpp_n := types.lookupCppName(rec.ty_name)) {
            try out.body.write(alloc, cpp_n);
        } else {
            try out.body.write(alloc, rec.ty_name);
        }
        try out.body.write(alloc, " &self");
        need_comma = true;
    }

    for (arg of efn.args.items) {
        if (need_comma) try out.body.write(alloc, ", ");
        const arg_cpp = try formatCppTypeAlloc(alloc, arg.ty, types);
        defer { unsafe { alloc.free(arg_cpp); } }
        try out.body.write(alloc, arg_cpp);
        try out.body.write(alloc, " ");
        try out.body.write(alloc, arg.name.cxx.text);
        need_comma = true;
    }

    try out.body.writeLine(alloc, ") noexcept {");
    try out.body.write(alloc, "  ");
    if (efn.ret != null) {
        try out.body.write(alloc, "return ");
    }
    if (efn.receiver != null) {
        try out.body.write(alloc, "self.");
    }
    try out.body.write(alloc, efn.name.cxx.text);
    try out.body.write(alloc, "(");
    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try out.body.write(alloc, ", ");
        try out.body.write(alloc, efn.args.items[i].name.cxx.text);
        i += 1;
    }
    try out.body.writeLine(alloc, ");");
    try out.body.writeLine(alloc, "}");
    try out.body.writeLine(alloc, "} // extern \"C\"");
    try closeNamespace(alloc, &out.body, efn.name.namespace);
}

fn writeRustFnWrapperImpl(alloc: std.mem.Allocator, out: *OutFile, efn: ExternFnItem, types: TypesIndex): !void {
    try out.body.nextSection(alloc);
    let sym = try Symbol.forExternFn(alloc, efn);
    defer sym.deinit(alloc);

    const ret_cpp = if (efn.ret != null) try formatCppTypeAlloc(alloc, efn.ret.?, types) else try unsafe { alloc.dupe(u8, "void") };
    defer { unsafe { alloc.free(ret_cpp); } }

    try openNamespace(alloc, &out.body, efn.name.namespace);
    try out.body.writeLine(alloc, "extern \"C\" {");
    try out.body.write(alloc, ret_cpp);
    try out.body.write(alloc, " ");
    try out.body.write(alloc, sym.mangled);
    try out.body.write(alloc, "(");
    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try out.body.write(alloc, ", ");
        const arg = efn.args.items[i];
        const arg_cpp = try formatCppTypeAlloc(alloc, arg.ty, types);
        defer { unsafe { alloc.free(arg_cpp); } }
        try out.body.write(alloc, arg_cpp);
        try out.body.write(alloc, " ");
        try out.body.write(alloc, arg.name.cxx.text);
        i += 1;
    }
    try out.body.writeLine(alloc, ") noexcept;");
    try out.body.writeLine(alloc, "} // extern \"C\"");

    try out.body.write(alloc, ret_cpp);
    try out.body.write(alloc, " ");
    try out.body.write(alloc, efn.name.cxx.text);
    try out.body.write(alloc, "(");
    i = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try out.body.write(alloc, ", ");
        const arg = efn.args.items[i];
        const arg_cpp = try formatCppTypeAlloc(alloc, arg.ty, types);
        defer { unsafe { alloc.free(arg_cpp); } }
        try out.body.write(alloc, arg_cpp);
        try out.body.write(alloc, " ");
        try out.body.write(alloc, arg.name.cxx.text);
        i += 1;
    }
    try out.body.write(alloc, ")");
    if (!efn.throws) try out.body.write(alloc, " noexcept");
    try out.body.writeLine(alloc, " {");
    try out.body.write(alloc, "  ");
    if (efn.ret != null) try out.body.write(alloc, "return ");
    try out.body.write(alloc, sym.mangled);
    try out.body.write(alloc, "(");
    i = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try out.body.write(alloc, ", ");
        try out.body.write(alloc, efn.args.items[i].name.cxx.text);
        i += 1;
    }
    try out.body.writeLine(alloc, ");");
    try out.body.writeLine(alloc, "}");
    try closeNamespace(alloc, &out.body, efn.name.namespace);
}

pub fn generateBridgeCode(alloc: std.mem.Allocator, bridge: BridgeFile, opt: CodegenOpt): !GeneratedCode {
    let types = try TypesIndex.collect(alloc, bridge);
    defer types.deinit(alloc);

    let diag = try typecheckBridge(alloc, bridge, types);
    defer diag.deinit(alloc);
    if (diag.hasErrors()) {
        return error.BridgeTypecheckFailed;
    }

    let hdr = OutFile.init(true);
    defer hdr.deinit(alloc);
    let src = OutFile.init(false);
    defer src.deinit(alloc);

    if (ann := opt.cxx_impl_annotations) {
        try hdr.setAnnotations(alloc, ann);
        try src.setAnnotations(alloc, ann);
    }

    try configureIncludes(alloc, &hdr, bridge, types, opt);
    try configureIncludes(alloc, &src, bridge, types, opt);

    const bflags = BuiltinFlags.fromTypesIndex(types);
    try writeBuiltinsHeader(alloc, &hdr, bflags);
    try writeBuiltinsHeader(alloc, &src, bflags);
    try writeBuiltinsSource(alloc, &src, bflags);

    try writeForwardDecls(alloc, &hdr, bridge, opt);
    try writeForwardDecls(alloc, &src, bridge, opt);

    let struct_count: usize = 0;
    let enum_count: usize = 0;
    let cxx_fn_count: usize = 0;
    let rust_fn_count: usize = 0;

    // Emit structs in topological dependency order
    for (api_i of types.struct_order.items) {
        if (st := bridge.apis.items[api_i].struct_item) {
            if (!st.cfg.eval(opt.cfg_eval)) continue;
            try writeStructDef(alloc, &hdr, st, types, opt.doxygen);
            try writeDerivedStructOperators(alloc, &hdr, st);
            try writeStructDef(alloc, &src, st, types, false);
            try writeStructLayoutAsserts(alloc, &src, st, types);
            struct_count += 1;
        }
    }

    let insts = try InstantiationSet.collect(alloc, bridge, types);
    defer insts.deinit(alloc);
    try writeTemplateInstantiations(alloc, &src, insts);

    // Emit enums, opaque Rust types, and functions
    for (api of bridge.apis.items) {
        switch (api.kind) {
            ApiKind.Enum => {
                if (en := api.enum_item) {
                    if (!en.cfg.eval(opt.cfg_eval)) continue;
                    try writeEnumDef(alloc, &hdr, en, opt.doxygen);
                    try writeEnumDef(alloc, &src, en, false);
                    enum_count += 1;
                }
            },
            ApiKind.RustType => {
                if (et := api.extern_type) {
                    if (!et.cfg.eval(opt.cfg_eval)) continue;
                    try writeRustOpaqueTypeDef(alloc, &hdr, et);
                    try writeRustOpaqueTypeDef(alloc, &src, et);
                }
            },
            ApiKind.RustFunction => {
                if (efn := api.extern_fn) {
                    if (!efn.cfg.eval(opt.cfg_eval)) continue;
                    try writeRustFnHeaderDecl(alloc, &hdr, efn, types);
                    try writeRustFnWrapperImpl(alloc, &src, efn, types);
                    rust_fn_count += 1;
                }
            },
            ApiKind.CxxFunction => {
                if (efn := api.extern_fn) {
                    if (!efn.cfg.eval(opt.cfg_eval)) continue;
                    try writeCxxFnTrampoline(alloc, &src, efn, types);
                    cxx_fn_count += 1;
                }
            },
            else => {},
        }
    }

    return GeneratedCode{
        .header = try hdr.renderAlloc(alloc),
        .implementation = try src.renderAlloc(alloc),
        .api_count = bridge.apis.items.len,
        .struct_count = struct_count,
        .enum_count = enum_count,
        .cxx_fn_count = cxx_fn_count,
        .rust_fn_count = rust_fn_count,
    };
}

pub fn generateFromSource(alloc: std.mem.Allocator, rust_src: []const u8, opt: CodegenOpt): !GeneratedCode {
    let bridge = try parseBridgeSource(alloc, rust_src);
    defer bridge.deinit(alloc);
    return try generateBridgeCode(alloc, bridge, opt);
}
