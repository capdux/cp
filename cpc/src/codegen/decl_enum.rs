use super::Codegen;
use crate::ast::*;
use std::fmt::Write;

impl Codegen {
    pub(crate) fn type_mentions_self(ty: &Type) -> bool {
        match ty {
            Type::Ref(id) => id.sym == "Self",
            Type::Optional(inner)
            | Type::ErrorUnion(inner)
            | Type::Array(inner)
            | Type::FixedArray(inner, _)
            | Type::Set(inner)
            | Type::BorrowType { inner, .. }
            | Type::RawPtr { inner, .. }
            | Type::Shared(inner) => Self::type_mentions_self(inner),
            Type::Map(k, v) | Type::Dict(k, v) => {
                Self::type_mentions_self(k) || Self::type_mentions_self(v)
            }
            Type::ResultType { ok, .. } => Self::type_mentions_self(ok),
            Type::Tuple(elems) => elems.iter().any(Self::type_mentions_self),
            Type::Fn(params, ret) => {
                params.iter().any(Self::type_mentions_self) || Self::type_mentions_self(ret)
            }
            _ => false,
        }
    }

    pub(crate) fn is_trait_method_object_safe(m: &MethodSig) -> bool {
        if m.is_static || !m.generic_params.is_empty() {
            return false;
        }
        if let Some(rt) = &m.return_type {
            if Self::type_mentions_self(rt) {
                return false;
            }
        }
        for p in &m.params {
            if p.ident.sym == "this" || p.ident.sym == "_" {
                continue;
            }
            if Self::type_mentions_self(&p.ty) {
                return false;
            }
        }
        true
    }

    pub(crate) fn generate_trait(&mut self, t: &TraitDecl) {
        if !t.generic_params.is_empty() {
            let gp_str = t
                .generic_params
                .iter()
                .map(|gp| match gp {
                    GenericParam::Const { ident, ty } => {
                        format!("comptime {}: {}", ident.sym, self.map_type(ty))
                    }
                    GenericParam::Type { ident, .. } => {
                        format!("comptime {}: type", ident.sym)
                    }
                })
                .collect::<Vec<_>>()
                .join(", ");
            writeln!(
                self.output,
                "pub fn {}({}) type {{",
                t.ident.sym, gp_str
            )
            .unwrap();
            self.indent();
            for gp in &t.generic_params {
                let name = match gp {
                    GenericParam::Const { ident, .. } | GenericParam::Type { ident, .. } => {
                        &ident.sym
                    }
                };
                self.writeln(&format!("_ = {};", name));
            }
            self.writeln("return struct {};");
            self.dedent();
            self.writeln("}\n");
            return;
        }
        writeln!(
            self.output,
            "pub const {} = struct {{ ptr: *anyopaque, vtable: *const @This().VTable, pub const VTable = struct {{",
            t.ident.sym
        )
        .unwrap();
        self.indent();
        self.writeln("__type_id: u64,");
        self.writeln("__drop: *const fn(ptr: *anyopaque) void,");
        for m in &t.methods {
            if !Self::is_trait_method_object_safe(m) {
                continue;
            }
            let mut p_str = String::from("ptr: *anyopaque");
            for p in &m.params {
                if p.ident.sym == "this" || p.ident.sym == "_" {
                    continue;
                }
                p_str.push_str(", ");
                p_str.push_str(&self.map_type(&p.ty));
            }
            let ret = m
                .return_type
                .as_ref()
                .map(|t| self.map_type(t))
                .unwrap_or("void".to_string());
            let ret_fn_ptr = if ret.starts_with('!') {
                format!("anyerror{}", ret)
            } else {
                ret
            };
            self.writeln(&format!(
                "{}: *const fn({}) {},",
                m.ident.sym, p_str, ret_fn_ptr
            ));
        }
        self.dedent();
        self.writeln("};");
        self.indent();
        for m in &t.methods {
            if !Self::is_trait_method_object_safe(m) {
                continue;
            }
            let mut fn_params = format!("self: {}", t.ident.sym);
            let mut call_args = String::from("self.ptr");
            for p in &m.params {
                if p.ident.sym == "this" || p.ident.sym == "_" {
                    continue;
                }
                fn_params.push_str(&format!(", {}: {}", p.ident.sym, self.map_type(&p.ty)));
                call_args.push_str(&format!(", {}", p.ident.sym));
            }
            let ret = m
                .return_type
                .as_ref()
                .map(|t| self.map_type(t))
                .unwrap_or("void".to_string());
            self.writeln(&format!(
                "pub fn {}({}) {} {{ return self.vtable.{}({}); }}",
                m.ident.sym, fn_params, ret, m.ident.sym, call_args
            ));
        }
        self.writeln(&format!(
            "pub fn downcast(__cp_self: {}, comptime __CpTarget: type) ?*__CpTarget {{ if (__cp_self.vtable.__type_id == __CpTarget.__TYPE_ID) return @ptrCast(@alignCast(__cp_self.ptr)); return null; }}",
            t.ident.sym
        ));
        self.writeln(&format!(
            "pub fn __cp_deinit(self: {}) void {{ self.vtable.__drop(self.ptr); }}",
            t.ident.sym
        ));
        self.writeln(&format!(
            "pub fn release(self: {}) void {{ self.vtable.__drop(self.ptr); }}",
            t.ident.sym
        ));
        self.dedent();
        self.writeln("};\n");
    }

    pub(crate) fn mangle_type_for_impl_ns(ty: &Type) -> String {
        match ty {
            Type::I8 => "i8".to_string(),
            Type::I16 => "i16".to_string(),
            Type::I32 => "i32".to_string(),
            Type::I64 => "i64".to_string(),
            Type::I128 => "i128".to_string(),
            Type::ISize => "isize".to_string(),
            Type::U8 => "u8".to_string(),
            Type::U16 => "u16".to_string(),
            Type::U32 => "u32".to_string(),
            Type::U64 => "u64".to_string(),
            Type::U128 => "u128".to_string(),
            Type::USize => "usize".to_string(),
            Type::F32 => "f32".to_string(),
            Type::F64 => "f64".to_string(),
            Type::Bool => "bool".to_string(),
            Type::String => "string".to_string(),
            Type::Void => "void".to_string(),
            Type::Ref(id) => id.sym.replace('.', "_"),
            Type::Optional(inner) => format!("opt_{}", Self::mangle_type_for_impl_ns(inner)),
            Type::Array(inner) => format!("slice_{}", Self::mangle_type_for_impl_ns(inner)),
            Type::FixedArray(inner, _) => format!("arr_{}", Self::mangle_type_for_impl_ns(inner)),
            Type::BorrowType { inner, .. } | Type::RawPtr { inner, .. } => {
                format!("ptr_{}", Self::mangle_type_for_impl_ns(inner))
            }
            Type::Tuple(elems) => format!(
                "tup_{}",
                elems
                    .iter()
                    .map(Self::mangle_type_for_impl_ns)
                    .collect::<Vec<_>>()
                    .join("_")
            ),
            _ => "T".to_string(),
        }
    }

    pub(crate) fn generate_impl(&mut self, imp: &ImplDecl) {
        // Non-generic same-file impls are merged directly into class_defs in mod.rs.
        // Generic trait impls (`impl From<i32> for MyVal`) ALWAYS emit a uniquely-mangled
        // namespace struct so multiple instantiations (`From<i32>`, `From<f32>`) never collide.
        if imp.trait_type_args.is_empty() && self.class_defs.contains_key(&imp.target_name.sym) {
            return;
        }
        let ns_name = if imp.trait_type_args.is_empty() {
            format!(
                "__cp_impl_{}_for_{}",
                imp.trait_name.sym, imp.target_name.sym
            )
        } else {
            let args_mangled = imp
                .trait_type_args
                .iter()
                .map(Self::mangle_type_for_impl_ns)
                .collect::<Vec<_>>()
                .join("_");
            format!(
                "__cp_impl_{}_{}_for_{}",
                imp.trait_name.sym, args_mangled, imp.target_name.sym
            )
        };
        self.writeln(&format!("pub const {} = struct {{", ns_name));
        self.indent();
        let tr_decl = self.trait_defs.get(&imp.trait_name.sym).cloned();
        for m in &imp.methods {
            let mut m_emit = m.clone();
            m_emit.is_pub = true;
            let tr_is_static = tr_decl
                .as_ref()
                .and_then(|td| td.methods.iter().find(|tm| tm.ident.sym == m.ident.sym))
                .map(|tm| tm.is_static)
                .unwrap_or(false);
            let has_explicit_receiver = m.params.iter().any(|p| {
                p.ident.sym == "_" || p.ident.sym == "this" || p.ident.sym == "self"
            });
            let body_uses_receiver = Self::block_contains_ident(&m.body, "_")
                || Self::block_contains_ident(&m.body, "this")
                || Self::block_contains_ident(&m.body, "self");
            if tr_is_static || (!has_explicit_receiver && !body_uses_receiver) {
                m_emit.is_static = true;
            }
            self.generate_function_logic(&m_emit, Some(&imp.target_name.sym));
        }
        self.dedent();
        self.writeln("};\n");
    }

    pub(crate) fn generate_enum(&mut self, e: &EnumDecl) {
        self.generate_enum_inner(e, false);
    }

    pub(crate) fn generate_enum_inner(&mut self, e: &EnumDecl, is_anon: bool) {
        let has_payloads = e
            .variants
            .iter()
            .any(|v| v.fields.is_some() || v.tuple_type.is_some() || v.from_err.is_some());
        if !has_payloads {
            let tag_str = if let Some(tag) = &e.tag_type {
                format!("({})", self.map_type(tag))
            } else if e.variants.iter().any(|v| v.value.is_some()) {
                "(u32)".to_string()
            } else {
                "".to_string()
            };
            if is_anon {
                self.writeln(&format!("enum{} {{", tag_str));
            } else {
                self.writeln(&format!("pub const {} = enum{} {{", e.ident.sym, tag_str));
            }
            self.indent();
            for v in &e.variants {
                let mut line = v.ident.sym.clone();
                if let Some(val) = &v.value {
                    line.push_str(" = ");
                    line.push_str(&self.generate_expr(val));
                }
                line.push(',');
                self.writeln(&line);
            }
            let has_variant = |vname: &str| {
                let escaped = format!("@\"{}\"", vname);
                e.variants
                    .iter()
                    .any(|v| v.ident.sym == vname || v.ident.sym == escaped)
            };
            let has_get = e.methods.iter().any(|m| m.ident.sym == "get")
                || e.extra_zig.iter().any(|z| z.contains("fn get("))
                || has_variant("get");
            let has_from_string = e.methods.iter().any(|m| m.ident.sym == "fromString")
                || e.extra_zig.iter().any(|z| z.contains("fn fromString("))
                || has_variant("fromString");
            let has_has = e.methods.iter().any(|m| m.ident.sym == "has")
                || e.extra_zig.iter().any(|z| z.contains("fn has("))
                || has_variant("has");
            let has_from_name = e.methods.iter().any(|m| m.ident.sym == "fromName")
                || e.extra_zig.iter().any(|z| z.contains("fn fromName("))
                || has_variant("fromName");
            let has_name = e.methods.iter().any(|m| m.ident.sym == "name")
                || e.extra_zig.iter().any(|z| z.contains("fn name("))
                || has_variant("name");
            let has_from_string_fn = (e.methods.iter().any(|m| m.ident.sym == "fromString")
                || e.extra_zig.iter().any(|z| z.contains("fn fromString(")))
                && !has_variant("fromString");
            if !is_anon {
                if !has_get {
                    if has_from_string_fn {
                        self.writeln("pub fn get(__cp_s: []const u8) ?@This() { return @This().fromString(__cp_s); }");
                    } else {
                        self.writeln("pub fn get(__cp_s: []const u8) ?@This() { return std.meta.stringToEnum(@This(), __cp_s); }");
                    }
                }
                if !has_has {
                    self.writeln("pub fn has(__cp_s: []const u8) bool { return std.meta.stringToEnum(@This(), __cp_s) != null; }");
                }
                if !has_from_name {
                    if has_from_string_fn {
                        self.writeln("pub fn fromName(__cp_s: []const u8) ?@This() { return @This().fromString(__cp_s); }");
                    } else {
                        self.writeln("pub fn fromName(__cp_s: []const u8) ?@This() { return std.meta.stringToEnum(@This(), __cp_s); }");
                    }
                }
                if !has_name {
                    self.writeln(
                        "pub fn name(__cp_self: @This()) []const u8 { return @tagName(__cp_self); }",
                    );
                }
            }
            if !e.methods.is_empty() {
                let owner_name = if is_anon {
                    "@This()".to_string()
                } else {
                    e.ident.sym.clone()
                };
                for m in &e.methods {
                    self.generate_function_decorated(m, Some(&owner_name));
                }
            }
            for code in &e.extra_zig {
                self.writeln("");
                let lowered = self.lower_extra_zig_member(code);
                for line in lowered.lines() {
                    self.writeln(line);
                }
            }
            for tb in &e.test_blocks {
                self.writeln("");
                self.generate_container_test(tb);
            }
            self.dedent();
            if is_anon {
                self.writeln("}");
            } else {
                self.writeln("};\n");
            }
            return;
        }
        let enum_type = if e.variants.iter().any(|v| v.value.is_some()) {
            "enum(u32)"
        } else {
            "enum"
        };
        self.writeln(&format!(
            "pub const {} = union({}) {{",
            e.ident.sym, enum_type
        ));
        self.indent();
        for v in &e.variants {
            let mut line = v.ident.sym.clone();
            if let Some(val) = &v.value {
                line.push_str(" = ");
                line.push_str(&self.generate_expr(val));
            }
            if let Some(tuple_ty) = &v.tuple_type {
                line.push_str(&format!(": {},", self.map_type(tuple_ty)));
                self.writeln(&line);
            } else if let Some(fields) = &v.fields {
                line.push_str(": struct {");
                self.writeln(&line);
                self.indent();
                for f in fields {
                    self.writeln(&format!("{}: {},", f.ident.sym, self.map_type(&f.ty)));
                }
                self.dedent();
                self.writeln("},");
            } else {
                line.push(',');
                self.writeln(&line);
            }
        }
        let from_variants: Vec<&EnumVariant> =
            e.variants.iter().filter(|v| v.from_err.is_some()).collect();
        if !from_variants.is_empty() {
            self.writeln(&format!("pub fn __from(v: anytype) {} {{", e.ident.sym));
            self.indent();
            self.writeln("const V = @TypeOf(v);");
            for (idx, fv) in from_variants.iter().enumerate() {
                if let Some(src_err) = &fv.from_err {
                    let prefix = if idx == 0 { "if" } else { "else if" };
                    self.writeln(&format!(
                        "{} (comptime V == {}) {{ return {}{{ .{} = v }}; }}",
                        prefix, src_err.sym, e.ident.sym, fv.ident.sym
                    ));
                }
            }
            self.writeln("else { @compileError(\"Unsupported error conversion\"); }");
            self.dedent();
            self.writeln("}");
        }
        if !e.methods.iter().any(|m| m.ident.sym == "has")
            && !e.extra_zig.iter().any(|z| z.contains("fn has("))
            && !e
                .variants
                .iter()
                .any(|v| v.ident.sym == "has" || v.ident.sym == "@\"has\"")
        {
            self.writeln("pub fn has(s: []const u8) bool { if (comptime @typeInfo(@This()).@\"union\".tag_type) |TagType| { return std.meta.stringToEnum(TagType, s) != null; } return false; }");
        }
        if !e.methods.iter().any(|m| m.ident.sym == "name")
            && !e.extra_zig.iter().any(|z| z.contains("fn name("))
            && !e
                .variants
                .iter()
                .any(|v| v.ident.sym == "name" || v.ident.sym == "@\"name\"")
        {
            self.writeln("pub fn name(self: @This()) []const u8 { return @tagName(self); }");
        }
        if !e.methods.is_empty() {
            for m in &e.methods {
                self.generate_function_decorated(m, Some(&e.ident.sym));
            }
        }
        for code in &e.extra_zig {
            self.writeln("");
            let lowered = self.lower_extra_zig_member(code);
            for line in lowered.lines() {
                self.writeln(line);
            }
        }
        for tb in &e.test_blocks {
            self.writeln("");
            self.generate_container_test(tb);
        }
        self.dedent();
        self.writeln("};\n");
    }

    pub(crate) fn generate_interface(&mut self, iface: &Interface) {
        writeln!(
            self.output,
            "const {} = struct {{ ptr: *anyopaque, vtable: *const @This().VTable, const VTable = struct {{",
            iface.ident.sym
        )
        .unwrap();
        self.indent();
        for m in &iface.methods {
            let mut p_str = String::from("ptr: *anyopaque");
            for p in &m.params {
                p_str.push_str(", ");
                p_str.push_str(&self.map_type(&p.ty));
            }
            let ret = m
                .return_type
                .as_ref()
                .map(|t| self.map_type(t))
                .unwrap_or("void".to_string());
            let ret_fn_ptr = if ret.starts_with('!') {
                format!("anyerror{}", ret)
            } else {
                ret
            };
            self.writeln(&format!(
                "{}: *const fn({}) {},",
                m.ident.sym, p_str, ret_fn_ptr
            ));
        }
        self.dedent();
        self.writeln("}; };\n");
    }
}
