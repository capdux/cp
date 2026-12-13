// Indirect ABI return/argument lowering and exception-bridging `trycatch` trampoline generator.
// Handles `Result<T>` error propagation (`::rust::repr::PtrLen`), indirect return slots
// (`void *return$`), placement-new construction, and exception-safe `deleter_if` guards.
// 1:1 port of dtolnay/cxx `bridge/write.rs` indirect return & throwing trampoline codegen.

const std = @import("std");
import { Lang } from "./syntax_atom.cp";
import { CxxType, ExternFnItem, TypeKind } from "./syntax_types.cp";
import { Symbol, TypesIndex } from "./syntax_symbols.cp";
import { AbiPassMode, classifyTypeAbi } from "./syntax_layout.cp";
import { formatCppTypeAlloc } from "./bridge_write.cp";

pub struct LoweredSignature {
    pub mangled_symbol: []u8;
    pub uses_indirect_return: bool;
    pub returns_ptr_len_error: bool;
    pub param_count: usize;
    pub cpp_return_type: []u8;
    pub c_return_type: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.mangled_symbol);
        alloc.free(_.cpp_return_type);
        alloc.free(_.c_return_type);
    }
}

pub fn lowerFunctionSignature(
    alloc: std.mem.Allocator,
    efn: ExternFnItem,
    types: TypesIndex,
): !LoweredSignature {
    let sym = try Symbol.forExternFn(alloc, efn);
    errdefer sym.deinit(alloc);

    let cpp_ret: []u8 = undefined;
    let indirect_ret = false;
    if (r := efn.ret) {
        cpp_ret = try formatCppTypeAlloc(alloc, r, types);
        const cls = classifyTypeAbi(r, types);
        indirect_ret = (cls.pass_mode == AbiPassMode.IndirectReturnPtr || efn.throws);
    } else {
        cpp_ret = try alloc.dupe(u8, "void");
        indirect_ret = false;
    }
    errdefer alloc.free(cpp_ret);

    let c_ret: []u8 = undefined;
    if (efn.throws) {
        c_ret = try alloc.dupe(u8, "::rust::repr::PtrLen");
    } else if (indirect_ret) {
        c_ret = try alloc.dupe(u8, "void");
    } else {
        c_ret = try alloc.dupe(u8, cpp_ret);
    }
    errdefer alloc.free(c_ret);

    let pcount = efn.args.items.len;
    if (efn.receiver != null) pcount += 1;
    if (indirect_ret) pcount += 1;

    return LoweredSignature{
        .mangled_symbol = sym.mangled,
        .uses_indirect_return = indirect_ret,
        .returns_ptr_len_error = efn.throws,
        .param_count = pcount,
        .cpp_return_type = cpp_ret,
        .c_return_type = c_ret,
    };
}

pub fn emitIndirectTrampolineAlloc(
    alloc: std.mem.Allocator,
    efn: ExternFnItem,
    types: TypesIndex,
    annotation: ([]const u8)?,
): ![]u8 {
    let lowered = try lowerFunctionSignature(alloc, efn, types);
    defer lowered.deinit(alloc);

    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, "extern \"C\" {\n");
    if (ann := annotation) {
        try buf.appendSlice(alloc, ann);
        try buf.append(alloc, ' ');
    }
    try buf.appendSlice(alloc, lowered.c_return_type);
    try buf.append(alloc, ' ');
    try buf.appendSlice(alloc, lowered.mangled_symbol);
    try buf.append(alloc, '(');

    let need_comma = false;
    if (rec := efn.receiver) {
        if (!rec.mutable) try buf.appendSlice(alloc, "const ");
        const rec_cpp = types.lookupCppName(rec.ty_name) orelse rec.ty_name;
        try buf.appendSlice(alloc, rec_cpp);
        try buf.appendSlice(alloc, " &self");
        need_comma = true;
    }

    for (arg of efn.args.items) {
        if (need_comma) try buf.appendSlice(alloc, ", ");
        const cls = classifyTypeAbi(arg.ty, types);
        const arg_cpp = try formatCppTypeAlloc(alloc, arg.ty, types);
        defer alloc.free(arg_cpp);
        if (cls.pass_mode == AbiPassMode.IndirectReturnPtr || cls.pass_mode == AbiPassMode.IndirectArgPtr) {
            try buf.appendSlice(alloc, arg_cpp);
            try buf.appendSlice(alloc, " *");
            try buf.appendSlice(alloc, arg.name.cxx.text);
        } else {
            try buf.appendSlice(alloc, arg_cpp);
            try buf.append(alloc, ' ');
            try buf.appendSlice(alloc, arg.name.cxx.text);
        }
        need_comma = true;
    }

    if (lowered.uses_indirect_return) {
        if (need_comma) try buf.appendSlice(alloc, ", ");
        try buf.appendSlice(alloc, lowered.cpp_return_type);
        try buf.appendSlice(alloc, " *return$");
    }

    try buf.appendSlice(alloc, ") noexcept {\n");

    if (efn.throws) {
        try buf.appendSlice(alloc, "  ::rust::repr::PtrLen error$ = {nullptr, 0};\n");
        try buf.appendSlice(alloc, "  ::rust::behavior::trycatch([&] {\n");
        try appendCallBody(alloc, &buf, efn, lowered, types, "    ");
        try buf.appendSlice(alloc, "  }, [&](const char *what) {\n");
        try buf.appendSlice(alloc, "    error$.len = ::std::strlen(what);\n");
        try buf.appendSlice(alloc, "    error$.ptr = const_cast<char *>(cxxbridge1$error(what, error$.len));\n");
        try buf.appendSlice(alloc, "  });\n");
        try buf.appendSlice(alloc, "  return error$;\n");
    } else {
        try appendCallBody(alloc, &buf, efn, lowered, types, "  ");
    }

    try buf.appendSlice(alloc, "}\n} // extern \"C\"\n");
    return try buf.toOwnedSlice(alloc);
}

fn appendCallBody(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    efn: ExternFnItem,
    lowered: LoweredSignature,
    types: TypesIndex,
    indent: []const u8,
): !void {
    try buf.appendSlice(alloc, indent);
    if (lowered.uses_indirect_return) {
        try buf.appendSlice(alloc, "::new (return$) ");
        try buf.appendSlice(alloc, lowered.cpp_return_type);
        try buf.append(alloc, '(');
    } else if (efn.ret != null && !efn.throws) {
        try buf.appendSlice(alloc, "return ");
    }

    if (efn.receiver != null) {
        try buf.appendSlice(alloc, "self.");
    }
    try buf.appendSlice(alloc, efn.name.cxx.text);
    try buf.append(alloc, '(');

    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        const arg = efn.args.items[i];
        const cls = classifyTypeAbi(arg.ty, types);
        if (cls.pass_mode == AbiPassMode.IndirectReturnPtr || cls.pass_mode == AbiPassMode.IndirectArgPtr) {
            try buf.appendSlice(alloc, "::std::move(*");
            try buf.appendSlice(alloc, arg.name.cxx.text);
            try buf.append(alloc, ')');
        } else {
            try buf.appendSlice(alloc, arg.name.cxx.text);
        }
        i += 1;
    }

    if (lowered.uses_indirect_return) {
        try buf.appendSlice(alloc, "));\n");
    } else {
        try buf.appendSlice(alloc, ");\n");
    }
}

pub fn emitThrowWrapperHeaderAlloc(
    alloc: std.mem.Allocator,
    efn: ExternFnItem,
    types: TypesIndex,
): ![]u8 {
    let lowered = try lowerFunctionSignature(alloc, efn, types);
    defer lowered.deinit(alloc);

    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, lowered.cpp_return_type);
    try buf.append(alloc, ' ');
    try buf.appendSlice(alloc, efn.name.cxx.text);
    try buf.append(alloc, '(');

    let i: usize = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        const arg_cpp = try formatCppTypeAlloc(alloc, efn.args.items[i].ty, types);
        defer alloc.free(arg_cpp);
        try buf.appendSlice(alloc, arg_cpp);
        try buf.append(alloc, ' ');
        try buf.appendSlice(alloc, efn.args.items[i].name.cxx.text);
        i += 1;
    }
    try buf.appendSlice(alloc, ") {\n");

    if (efn.ret != null) {
        try buf.appendSlice(alloc, "  union { ");
        try buf.appendSlice(alloc, lowered.cpp_return_type);
        try buf.appendSlice(alloc, " value; } return$;\n");
    }
    try buf.appendSlice(alloc, "  ::rust::repr::PtrLen error$ = ");
    try buf.appendSlice(alloc, lowered.mangled_symbol);
    try buf.append(alloc, '(');
    i = 0;
    while (i < efn.args.items.len) {
        if (i > 0) try buf.appendSlice(alloc, ", ");
        try buf.appendSlice(alloc, efn.args.items[i].name.cxx.text);
        i += 1;
    }
    if (efn.ret != null) {
        if (efn.args.items.len > 0) try buf.appendSlice(alloc, ", ");
        try buf.appendSlice(alloc, "&return$.value");
    }
    try buf.appendSlice(alloc, ");\n");
    try buf.appendSlice(alloc, "  if (error$.ptr) {\n");
    try buf.appendSlice(alloc, "    throw ::std::runtime_error(::std::string(static_cast<const char *>(error$.ptr), error$.len));\n");
    try buf.appendSlice(alloc, "  }\n");
    if (efn.ret != null) {
        try buf.appendSlice(alloc, "  return ::std::move(return$.value);\n");
    }
    try buf.appendSlice(alloc, "}\n");

    return try buf.toOwnedSlice(alloc);
}
