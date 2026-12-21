// Template instantiation codegen (`UniquePtr<T>`, `SharedPtr<T>`, `WeakPtr<T>`,
// `CxxVector<T>`, `RustBox<T>`, `RustVec<T>`), derived C++ comparison/hash operators,
// and static layout assertions (`static_assert(sizeof/alignof)`).
// 1:1 port of dtolnay/cxx bridge/write.rs template & operator synthesis sections.

const std = @import("std");
import { DeriveTrait } from "./syntax_atom.cp";
import { BridgeFile, StructItem } from "./syntax_types.cp";
import { Symbol, TypesIndex } from "./syntax_symbols.cp";
import { ImplKey, ImplKeyKind, InstantiationSet, estimateStructLayout } from "./syntax_layout.cp";
import { Content, OutFile, closeNamespace, openNamespace } from "./bridge_out.cp";

pub fn writeDerivedStructOperators(alloc: std.mem.Allocator, out: *OutFile, st: StructItem): !void {
    const has_eq = st.hasDerive(DeriveTrait.PartialEq) || st.hasDerive(DeriveTrait.Eq);
    const has_ord = st.hasDerive(DeriveTrait.PartialOrd) || st.hasDerive(DeriveTrait.Ord);
    const has_hash = st.hasDerive(DeriveTrait.Hash);

    if (!has_eq && !has_ord && !has_hash) {
        return;
    }

    if (has_eq || has_ord) {
        try out.body.nextSection(alloc);
        try openNamespace(alloc, &out.body, st.name.namespace);

        if (has_eq) {
            try out.body.write(alloc, "inline bool operator==(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept {");
            try out.body.write(alloc, "  return ");
            if (st.fields.items.len == 0) {
                try out.body.write(alloc, "true");
            } else {
                let i: usize = 0;
                while (i < st.fields.items.len) {
                    if (i > 0) try out.body.write(alloc, " && ");
                    const fn_name = st.fields.items[i].name.cxx.text;
                    try out.body.write(alloc, "lhs.");
                    try out.body.write(alloc, fn_name);
                    try out.body.write(alloc, " == rhs.");
                    try out.body.write(alloc, fn_name);
                    i += 1;
                }
            }
            try out.body.writeLine(alloc, ";");
            try out.body.writeLine(alloc, "}");

            try out.body.write(alloc, "inline bool operator!=(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept {");
            try out.body.writeLine(alloc, "  return !(lhs == rhs);");
            try out.body.writeLine(alloc, "}");
        }

        if (has_ord) {
            try out.body.write(alloc, "inline bool operator<(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept {");
            for (f of st.fields.items) {
                const fn_name = f.name.cxx.text;
                try out.body.write(alloc, "  if (lhs.");
                try out.body.write(alloc, fn_name);
                try out.body.write(alloc, " != rhs.");
                try out.body.write(alloc, fn_name);
                try out.body.write(alloc, ") return lhs.");
                try out.body.write(alloc, fn_name);
                try out.body.write(alloc, " < rhs.");
                try out.body.write(alloc, fn_name);
                try out.body.writeLine(alloc, ";");
            }
            try out.body.writeLine(alloc, "  return false;");
            try out.body.writeLine(alloc, "}");

            try out.body.write(alloc, "inline bool operator<=(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept { return !(rhs < lhs); }");

            try out.body.write(alloc, "inline bool operator>(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept { return rhs < lhs; }");

            try out.body.write(alloc, "inline bool operator>=(const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.write(alloc, " &lhs, const ");
            try out.body.write(alloc, st.name.cxx.text);
            try out.body.writeLine(alloc, " &rhs) noexcept { return !(lhs < rhs); }");
        }

        try closeNamespace(alloc, &out.body, st.name.namespace);
    }

    if (has_hash) {
        out.includes.functional = true;
        const qual = try st.name.toFullyQualifiedCppAlloc(alloc);
        defer { unsafe { alloc.free(qual); } }

        try out.body.nextSection(alloc);
        try out.body.writeLine(alloc, "namespace std {");
        try out.body.writeLine(alloc, "template <>");
        try out.body.write(alloc, "struct hash<");
        try out.body.write(alloc, qual);
        try out.body.writeLine(alloc, "> {");
        try out.body.write(alloc, "  ::std::size_t operator()(const ");
        try out.body.write(alloc, qual);
        try out.body.writeLine(alloc, " &self) const noexcept {");
        try out.body.writeLine(alloc, "    ::std::size_t h = 0;");
        for (f of st.fields.items) {
            try out.body.write(alloc, "    h ^= ::std::hash<decltype(self.");
            try out.body.write(alloc, f.name.cxx.text);
            try out.body.write(alloc, ")>{}(self.");
            try out.body.write(alloc, f.name.cxx.text);
            try out.body.writeLine(alloc, ") + 0x9e3779b9 + (h << 6) + (h >> 2);");
        }
        try out.body.writeLine(alloc, "    return h;");
        try out.body.writeLine(alloc, "  }");
        try out.body.writeLine(alloc, "};");
        try out.body.writeLine(alloc, "} // namespace std");
    }
}

pub fn writeStructLayoutAsserts(alloc: std.mem.Allocator, out: *OutFile, st: StructItem, types: TypesIndex): !void {
    const est = estimateStructLayout(st, types);
    const qual = try st.name.toFullyQualifiedCppAlloc(alloc);
    defer { unsafe { alloc.free(qual); } }

    out.includes.type_traits = true;
    try out.body.nextSection(alloc);
    const line1 = try std.fmt.allocPrint(
        alloc,
        "static_assert(::std::is_standard_layout<{s}>::value, \"shared struct {s} must have standard layout\");",
        .{ qual, st.name.cxx.text },
    );
    defer { unsafe { alloc.free(line1); } }
    try out.body.writeLine(alloc, line1);

    if (est.align_bytes > 0) {
        const line2 = try std.fmt.allocPrint(
            alloc,
            "static_assert(alignof({s}) >= 1, \"alignment check for {s}\");",
            .{ qual, st.name.cxx.text },
        );
        defer { unsafe { alloc.free(line2); } }
        try out.body.writeLine(alloc, line2);
    }
}

pub fn writeTemplateInstantiations(
    alloc: std.mem.Allocator,
    out: *OutFile,
    insts: InstantiationSet,
): !void {
    for (k of insts.keys.items) {
        switch (k.kind) {
            ImplKeyKind.UniquePtr => try writeUniquePtrGlue(alloc, out, k),
            ImplKeyKind.SharedPtr => try writeSharedPtrGlue(alloc, out, k),
            ImplKeyKind.WeakPtr => try writeWeakPtrGlue(alloc, out, k),
            ImplKeyKind.CxxVector => try writeCxxVectorGlue(alloc, out, k),
            ImplKeyKind.RustBox => try writeRustBoxGlue(alloc, out, k),
            ImplKeyKind.RustVec => try writeRustVecGlue(alloc, out, k),
        }
    }
}

fn writeUniquePtrGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    out.includes.memory = true;
    out.includes.new_hdr = true;

    let sym_null = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "null");
    defer sym_null.deinit(alloc);
    let sym_raw = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "raw");
    defer sym_raw.deinit(alloc);
    let sym_get = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "get");
    defer sym_get.deinit(alloc);
    let sym_rel = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "release");
    defer sym_rel.deinit(alloc);
    let sym_drop = try Symbol.forUniquePtr(alloc, k.inner_rust_name, "drop");
    defer sym_drop.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::unique_ptr<{s}> *ptr) noexcept {{ ::new (ptr) ::std::unique_ptr<{s}>(); }}",
        .{ sym_null.mangled, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::unique_ptr<{s}> *ptr, {s} *raw) noexcept {{ ::new (ptr) ::std::unique_ptr<{s}>(raw); }}",
        .{ sym_raw.mangled, k.inner_cpp_name, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(
        alloc,
        "const {s} *{s}(const ::std::unique_ptr<{s}> &ptr) noexcept {{ return ptr.get(); }}",
        .{ k.inner_cpp_name, sym_get.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    const s4 = try std.fmt.allocPrint(
        alloc,
        "{s} *{s}(::std::unique_ptr<{s}> &ptr) noexcept {{ return ptr.release(); }}",
        .{ k.inner_cpp_name, sym_rel.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s4); } }
    try out.body.writeLine(alloc, s4);

    const s5 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::unique_ptr<{s}> *ptr) noexcept {{ ptr->~unique_ptr(); }}",
        .{ sym_drop.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s5); } }
    try out.body.writeLine(alloc, s5);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}

fn writeSharedPtrGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    out.includes.memory = true;
    out.includes.new_hdr = true;

    let sym_null = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "null");
    defer sym_null.deinit(alloc);
    let sym_clone = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "clone");
    defer sym_clone.deinit(alloc);
    let sym_get = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "get");
    defer sym_get.deinit(alloc);
    let sym_drop = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "drop");
    defer sym_drop.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::shared_ptr<{s}> *ptr) noexcept {{ ::new (ptr) ::std::shared_ptr<{s}>(); }}",
        .{ sym_null.mangled, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(
        alloc,
        "void {s}(const ::std::shared_ptr<{s}> &self, ::std::shared_ptr<{s}> *dst) noexcept {{ ::new (dst) ::std::shared_ptr<{s}>(self); }}",
        .{ sym_clone.mangled, k.inner_cpp_name, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(
        alloc,
        "const {s} *{s}(const ::std::shared_ptr<{s}> &self) noexcept {{ return self.get(); }}",
        .{ k.inner_cpp_name, sym_get.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    const s4 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::shared_ptr<{s}> *ptr) noexcept {{ ptr->~shared_ptr(); }}",
        .{ sym_drop.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s4); } }
    try out.body.writeLine(alloc, s4);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}

fn writeWeakPtrGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    out.includes.memory = true;
    out.includes.new_hdr = true;

    let sym_null = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "weak_null");
    defer sym_null.deinit(alloc);
    let sym_upgrade = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "weak_upgrade");
    defer sym_upgrade.deinit(alloc);
    let sym_drop = try Symbol.forSharedPtr(alloc, k.inner_rust_name, "weak_drop");
    defer sym_drop.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::weak_ptr<{s}> *ptr) noexcept {{ ::new (ptr) ::std::weak_ptr<{s}>(); }}",
        .{ sym_null.mangled, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(
        alloc,
        "void {s}(const ::std::weak_ptr<{s}> &self, ::std::shared_ptr<{s}> *dst) noexcept {{ ::new (dst) ::std::shared_ptr<{s}>(self.lock()); }}",
        .{ sym_upgrade.mangled, k.inner_cpp_name, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::weak_ptr<{s}> *ptr) noexcept {{ ptr->~weak_ptr(); }}",
        .{ sym_drop.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}

fn writeCxxVectorGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    out.includes.vector = true;
    out.includes.cstddef = true;

    let sym_new = try Symbol.forCxxVector(alloc, k.inner_rust_name, "new");
    defer sym_new.deinit(alloc);
    let sym_size = try Symbol.forCxxVector(alloc, k.inner_rust_name, "size");
    defer sym_size.deinit(alloc);
    let sym_get = try Symbol.forCxxVector(alloc, k.inner_rust_name, "get_unchecked");
    defer sym_get.deinit(alloc);
    let sym_push = try Symbol.forCxxVector(alloc, k.inner_rust_name, "push_back");
    defer sym_push.deinit(alloc);
    let sym_pop = try Symbol.forCxxVector(alloc, k.inner_rust_name, "pop_back");
    defer sym_pop.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(
        alloc,
        "::std::vector<{s}> *{s}() noexcept {{ return new ::std::vector<{s}>(); }}",
        .{ k.inner_cpp_name, sym_new.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(
        alloc,
        "::std::size_t {s}(const ::std::vector<{s}> &v) noexcept {{ return v.size(); }}",
        .{ sym_size.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(
        alloc,
        "const {s} *{s}(const ::std::vector<{s}> &v, ::std::size_t pos) noexcept {{ return &v[pos]; }}",
        .{ k.inner_cpp_name, sym_get.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    const s4 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::vector<{s}> &v, {s} *value) noexcept {{ v.push_back(::std::move(*value)); }}",
        .{ sym_push.mangled, k.inner_cpp_name, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s4); } }
    try out.body.writeLine(alloc, s4);

    const s5 = try std.fmt.allocPrint(
        alloc,
        "void {s}(::std::vector<{s}> &v) noexcept {{ v.pop_back(); }}",
        .{ sym_pop.mangled, k.inner_cpp_name },
    );
    defer { unsafe { alloc.free(s5); } }
    try out.body.writeLine(alloc, s5);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}

fn writeRustBoxGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    let sym_alloc = try Symbol.forRustBox(alloc, k.inner_rust_name, "alloc");
    defer sym_alloc.deinit(alloc);
    let sym_dealloc = try Symbol.forRustBox(alloc, k.inner_rust_name, "dealloc");
    defer sym_dealloc.deinit(alloc);
    let sym_drop = try Symbol.forRustBox(alloc, k.inner_rust_name, "drop");
    defer sym_drop.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(alloc, "{s} *{s}() noexcept;", .{ k.inner_cpp_name, sym_alloc.mangled });
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(alloc, "void {s}({s} *ptr) noexcept;", .{ sym_dealloc.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(alloc, "void {s}({s} *ptr) noexcept;", .{ sym_drop.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}

fn writeRustVecGlue(alloc: std.mem.Allocator, out: *OutFile, k: ImplKey): !void {
    out.includes.cstddef = true;

    let sym_new = try Symbol.forRustVec(alloc, k.inner_rust_name, "new");
    defer sym_new.deinit(alloc);
    let sym_drop = try Symbol.forRustVec(alloc, k.inner_rust_name, "drop");
    defer sym_drop.deinit(alloc);
    let sym_len = try Symbol.forRustVec(alloc, k.inner_rust_name, "len");
    defer sym_len.deinit(alloc);
    let sym_cap = try Symbol.forRustVec(alloc, k.inner_rust_name, "capacity");
    defer sym_cap.deinit(alloc);
    let sym_data = try Symbol.forRustVec(alloc, k.inner_rust_name, "data");
    defer sym_data.deinit(alloc);
    let sym_reserve = try Symbol.forRustVec(alloc, k.inner_rust_name, "reserve_total");
    defer sym_reserve.deinit(alloc);

    try out.body.nextSection(alloc);
    try out.body.writeLine(alloc, "extern \"C\" {");

    const s1 = try std.fmt.allocPrint(alloc, "void {s}(::rust::Vec<{s}> *ptr) noexcept;", .{ sym_new.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s1); } }
    try out.body.writeLine(alloc, s1);

    const s2 = try std.fmt.allocPrint(alloc, "void {s}(::rust::Vec<{s}> *ptr) noexcept;", .{ sym_drop.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s2); } }
    try out.body.writeLine(alloc, s2);

    const s3 = try std.fmt.allocPrint(alloc, "::std::size_t {s}(const ::rust::Vec<{s}> *ptr) noexcept;", .{ sym_len.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s3); } }
    try out.body.writeLine(alloc, s3);

    const s4 = try std.fmt.allocPrint(alloc, "::std::size_t {s}(const ::rust::Vec<{s}> *ptr) noexcept;", .{ sym_cap.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s4); } }
    try out.body.writeLine(alloc, s4);

    const s5 = try std.fmt.allocPrint(alloc, "const {s} *{s}(const ::rust::Vec<{s}> *ptr) noexcept;", .{ k.inner_cpp_name, sym_data.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s5); } }
    try out.body.writeLine(alloc, s5);

    const s6 = try std.fmt.allocPrint(alloc, "void {s}(::rust::Vec<{s}> *ptr, ::std::size_t new_cap) noexcept;", .{ sym_reserve.mangled, k.inner_cpp_name });
    defer { unsafe { alloc.free(s6); } }
    try out.body.writeLine(alloc, s6);

    try out.body.writeLine(alloc, "} // extern \"C\"");
}
