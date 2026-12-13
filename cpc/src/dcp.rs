use crate::ast::*;
use crate::parser::Parser;
use std::collections::HashSet;
use std::path::{Path, PathBuf};

pub struct DcpEmitter {
    output: String,
    visited: HashSet<PathBuf>,
}

impl DcpEmitter {
    pub fn new() -> Self {
        Self {
            output: String::new(),
            visited: HashSet::new(),
        }
    }

    pub fn emit_module(&mut self, module: &Module) -> String {
        self.emit_module_with_base(module, None)
    }

    pub fn emit_module_with_base(&mut self, module: &Module, base_dir: Option<&Path>) -> String {
        self.output.push_str("// Type definitions for CP\n\n");
        self.emit_module_items(module, base_dir, None);
        self.output.clone()
    }

    fn emit_module_items(
        &mut self,
        module: &Module,
        base_dir: Option<&Path>,
        filter: Option<&HashSet<String>>,
    ) {
        for item in &module.body {
            match item {
                ModuleItem::Decl(decl) => {
                    if let Some(allowed) = filter {
                        if let Some(name) = decl_name(decl) {
                            if !allowed.contains(name) {
                                continue;
                            }
                        } else {
                            continue;
                        }
                    }
                    self.emit_decl(decl);
                }
                ModuleItem::Import(imp) => {
                    if filter.is_none() {
                        self.emit_import(imp);
                    }
                }
                ModuleItem::Export(exp) => {
                    self.emit_export(exp, base_dir, filter);
                }
                _ => {}
            }
        }
    }

    fn emit_export(
        &mut self,
        exp: &ExportStmt,
        base_dir: Option<&Path>,
        parent_filter: Option<&HashSet<String>>,
    ) {
        if let Some(ref src) = exp.source {
            if (src.starts_with("./") || src.starts_with("../")) && base_dir.is_some() {
                let dir = base_dir.unwrap();
                let mut candidate = dir.join(src);
                if !candidate.exists() && candidate.extension().is_none() {
                    candidate.set_extension("cp");
                }
                if let Ok(canon) = std::fs::canonicalize(&candidate) {
                    if !self.visited.contains(&canon) {
                        self.visited.insert(canon.clone());
                        if let Ok(code) = std::fs::read_to_string(&canon) {
                            let mut parser = Parser::new(&code);
                            if let Ok(child_mod) = parser.parse_module() {
                                let child_filter: Option<HashSet<String>> = if exp.specifiers.is_empty() {
                                    parent_filter.cloned()
                                } else {
                                    let mut set = HashSet::new();
                                    for sp in &exp.specifiers {
                                        if let Some(pf) = parent_filter {
                                            if !pf.contains(&sp.exported.sym) {
                                                continue;
                                            }
                                        }
                                        set.insert(sp.local.sym.clone());
                                    }
                                    Some(set)
                                };
                                self.emit_module_items(
                                    &child_mod,
                                    canon.parent(),
                                    child_filter.as_ref(),
                                );
                                return;
                            }
                        }
                    } else {
                        return;
                    }
                }
            }
        }

        // Fallback: preserve re-export syntax verbatim
        if exp.specifiers.is_empty() {
            if let Some(ref src) = exp.source {
                self.output.push_str(&format!("export * from \"{}\";\n", src));
            }
        } else {
            self.output.push_str("export { ");
            for (i, sp) in exp.specifiers.iter().enumerate() {
                if sp.local.sym != sp.exported.sym {
                    self.output
                        .push_str(&format!("{} as {}", sp.local.sym, sp.exported.sym));
                } else {
                    self.output.push_str(&sp.exported.sym);
                }
                if i + 1 < exp.specifiers.len() {
                    self.output.push_str(", ");
                }
            }
            if let Some(ref src) = exp.source {
                self.output.push_str(&format!(" }} from \"{}\";\n", src));
            } else {
                self.output.push_str(" };\n");
            }
        }
    }

    fn emit_import(&mut self, imp: &ImportStmt) {
        self.output.push_str("import { ");
        for (i, spec) in imp.specifiers.iter().enumerate() {
            if spec.imported.sym != spec.local.sym {
                self.output
                    .push_str(&format!("{} as {}", spec.imported.sym, spec.local.sym));
            } else {
                self.output.push_str(&spec.local.sym);
            }
            if i < imp.specifiers.len() - 1 {
                self.output.push_str(", ");
            }
        }
        self.output
            .push_str(&format!(" }} from \"{}\";\n", imp.source));
    }

    fn emit_decl(&mut self, decl: &Decl) {
        match decl {
            Decl::Func(f) => {
                if f.ident.sym != "main" {
                    self.output.push_str("export ");
                    self.emit_function(f);
                }
            }
            Decl::Class(c) => {
                let kw = if c.is_union { "union" } else { "class" };
                self.output
                    .push_str(&format!("export {} {} ", kw, c.ident.sym));
                if !c.implements.is_empty() {
                    self.output.push_str("implements ");
                    for (i, imp) in c.implements.iter().enumerate() {
                        self.output.push_str(&imp.sym);
                        if i < c.implements.len() - 1 {
                            self.output.push_str(", ");
                        }
                    }
                    self.output.push(' ');
                }
                self.output.push_str("{\n");
                for field in &c.fields {
                    self.output.push_str(&format!(
                        "    {}: {},\n",
                        field.ident.sym,
                        self.format_type(&field.ty)
                    ));
                }
                for method in &c.methods {
                    self.output.push_str("    ");
                    self.emit_function(method);
                }
                self.output.push_str("}\n\n");
            }
            Decl::Trait(t) => {
                self.output
                    .push_str(&format!("export trait {} {{\n", t.ident.sym));
                for method in &t.methods {
                    self.output
                        .push_str(&format!("    fn {}(", method.ident.sym));
                    self.emit_params(&method.params);
                    self.output.push_str(")");
                    if let Some(ret) = &method.return_type {
                        self.output
                            .push_str(&format!(": {}", self.format_type(ret)));
                    }
                    self.output.push_str(";\n");
                }
                self.output.push_str("}\n\n");
            }
            Decl::Interface(i) => {
                self.output
                    .push_str(&format!("export interface {} {{\n", i.ident.sym));
                for method in &i.methods {
                    self.output
                        .push_str(&format!("    fn {}(", method.ident.sym));
                    self.emit_params(&method.params);
                    self.output.push_str(")");
                    if let Some(ret) = &method.return_type {
                        self.output
                            .push_str(&format!(": {}", self.format_type(ret)));
                    }
                    self.output.push_str(";\n");
                }
                self.output.push_str("}\n\n");
            }
            Decl::Enum(e) => {
                self.output
                    .push_str(&format!("export enum {} {{\n", e.ident.sym));
                for (i, variant) in e.variants.iter().enumerate() {
                    self.output.push_str(&format!("    {}", variant.ident.sym));
                    if let Some(val) = &variant.value {
                        // In .d.cp we should probably just print the raw text, but formatting expr is hard without codegen.
                        // For MVP, just assume literal numbers.
                        // We will add = 0, = 1 etc if it's a literal int.
                        if let Expr::Lit(crate::ast::Lit::Int(n)) = val {
                            self.output.push_str(&format!(" = {}", n));
                        }
                    }
                    if let Some(fields) = &variant.fields {
                        self.output.push_str(" { ");
                        for (j, field) in fields.iter().enumerate() {
                            self.output.push_str(&format!(
                                "{}: {}",
                                field.ident.sym,
                                self.format_type(&field.ty)
                            ));
                            if j < fields.len() - 1 {
                                self.output.push_str(", ");
                            }
                        }
                        self.output.push_str(" }");
                    }
                    if i < e.variants.len() - 1 {
                        self.output.push_str(",\n");
                    } else {
                        self.output.push('\n');
                    }
                }
                self.output.push_str("}\n\n");
            }
            Decl::ErrorSet(e) => {
                self.output
                    .push_str(&format!("export error {} {{ ", e.ident.sym));
                for (i, variant) in e.variants.iter().enumerate() {
                    self.output.push_str(&variant.sym);
                    if i < e.variants.len() - 1 {
                        self.output.push_str(", ");
                    }
                }
                self.output.push_str(" }\n\n");
            }
            Decl::Meta(m) => {
                self.output
                    .push_str(&format!("export meta {}(", m.ident.sym));
                for (i, p) in m.params.iter().enumerate() {
                    self.output
                        .push_str(&format!("{}: {}", p.ident.sym, self.format_type(&p.ty)));
                    if i < m.params.len() - 1 {
                        self.output.push_str(", ");
                    }
                }
                self.output.push_str(");\n\n");
            }
            Decl::Dec(d) => {
                self.output
                    .push_str(&format!("export dec {}(", d.ident.sym));
                for (i, p) in d.params.iter().enumerate() {
                    self.output
                        .push_str(&format!("{}: {}", p.ident.sym, self.format_type(&p.ty)));
                    if i < d.params.len() - 1 {
                        self.output.push_str(", ");
                    }
                }
                self.output.push_str(");\n\n");
            }
            Decl::Macro(m) => {
                self.output
                    .push_str(&format!("export macro {}(", m.ident.sym));
                for (i, p) in m.params.iter().enumerate() {
                    self.output
                        .push_str(&format!("{}: {}", p.ident.sym, self.format_type(&p.ty)));
                    if i < m.params.len() - 1 {
                        self.output.push_str(", ");
                    }
                }
                self.output.push_str(");\n\n");
            }
            _ => {}
        }
    }

    fn emit_function(&mut self, f: &Function) {
        if f.is_async {
            self.output.push_str("async ");
        }
        self.output.push_str(&format!("fn {}(", f.ident.sym));
        self.emit_params(&f.params);
        self.output.push_str(")");
        if let Some(ret) = &f.return_type {
            self.output
                .push_str(&format!(": {}", self.format_type(ret)));
        }
        self.output.push_str(";\n");
    }

    fn emit_params(&mut self, params: &[Param]) {
        for (i, p) in params.iter().enumerate() {
            if p.is_comptime {
                self.output.push_str("comptime ");
            }
            if p.is_noalias {
                self.output.push_str("noalias ");
            }
            self.output
                .push_str(&format!("{}: {}", p.ident.sym, self.format_type(&p.ty)));
            if i < params.len() - 1 {
                self.output.push_str(", ");
            }
        }
    }

    fn format_type(&self, ty: &Type) -> String {
        match ty {
            Type::U8 => "u8".to_string(),
            Type::I8 => "i8".to_string(),
            Type::U16 => "u16".to_string(),
            Type::I16 => "i16".to_string(),
            Type::I32 => "i32".to_string(),
            Type::U32 => "u32".to_string(),
            Type::I64 => "i64".to_string(),
            Type::U64 => "u64".to_string(),
            Type::I128 => "i128".to_string(),
            Type::U128 => "u128".to_string(),
            Type::ISize => "isize".to_string(),
            Type::USize => "usize".to_string(),
            Type::F32 => "f32".to_string(),
            Type::F64 => "f64".to_string(),
            Type::Bool => "bool".to_string(),
            Type::String => "string".to_string(),
            Type::Void => "void".to_string(),
            Type::Any => "auto".to_string(),
            Type::Auto => "auto".to_string(),
            Type::Aligned { qual, inner } => format!("{}{}", qual, self.format_type(inner)),
            Type::PID => "PID".to_string(),
            Type::Unknown => "unknown".to_string(),
            Type::Array(inner) => format!("[]{}", self.format_type(inner)),
            Type::FixedArray(inner, size) => format!("[{}]{}", size, self.format_type(inner)),
            Type::Map(k, v) => format!("Map<{}, {}>", self.format_type(k), self.format_type(v)),
            Type::Dict(k, v) => format!("Dict<{}, {}>", self.format_type(k), self.format_type(v)),
            Type::Set(t) => format!("Set<{}>", self.format_type(t)),
            Type::Tuple(elements) => {
                let mut s = String::from("[");
                for (i, el) in elements.iter().enumerate() {
                    s.push_str(&self.format_type(el));
                    if i < elements.len() - 1 {
                        s.push_str(", ");
                    }
                }
                s.push(']');
                s
            }
            Type::Object(fields) => {
                let mut s = String::from("{ ");
                for (i, field) in fields.iter().enumerate() {
                    s.push_str(&format!(
                        "{}: {}",
                        field.ident.sym,
                        self.format_type(&field.ty)
                    ));
                    if i < fields.len() - 1 {
                        s.push_str(", ");
                    }
                }
                s.push_str(" }");
                s
            }
            Type::Ref(ident) => ident.sym.clone(),
            Type::Fn(params, ret) => {
                let mut s = String::from("(");
                for (i, p) in params.iter().enumerate() {
                    s.push_str(&self.format_type(p));
                    if i < params.len() - 1 {
                        s.push_str(", ");
                    }
                }
                s.push_str(&format!(") => {}", self.format_type(ret)));
                s
            }
            Type::ErrorUnion(inner) => format!("!{}", self.format_type(inner)),
            Type::Optional(inner) => match inner.as_ref() {
                Type::Array(_) | Type::BorrowType { .. } | Type::Fn(_, _) => {
                    format!("({})?", self.format_type(inner))
                }
                _ => format!("{}?", self.format_type(inner)),
            },
            Type::BorrowType {
                inner,
                is_mut,
                lifetimes,
            } => {
                let lt = if lifetimes.is_empty() {
                    String::new()
                } else if lifetimes.len() == 1 {
                    format!("{} ", lifetimes[0])
                } else {
                    format!("({}) ", lifetimes.join(" | "))
                };
                let m = if *is_mut { "mut " } else { "" };
                format!("&{}{}{}", lt, m, self.format_type(inner))
            }
            Type::Shared(inner) => format!("Shared<{}>", self.format_type(inner)),
            Type::ResultType { ok, err } => {
                let err_str = match err {
                    crate::ast::ErrorType::Named(id) => id.sym.clone(),
                    crate::ast::ErrorType::Union(ids) => ids
                        .iter()
                        .map(|i| i.sym.clone())
                        .collect::<Vec<_>>()
                        .join(" | "),
                    crate::ast::ErrorType::AnonSet(ids) => format!(
                        "{{ {} }}",
                        ids.iter()
                            .map(|i| i.sym.clone())
                            .collect::<Vec<_>>()
                            .join(", ")
                    ),
                    crate::ast::ErrorType::BoxDyn(id) => format!("Box<dyn {}>", id.sym),
                    crate::ast::ErrorType::DefaultError => "Err".to_string(),
                    crate::ast::ErrorType::AnyErr => "AnyErr".to_string(),
                };
                format!("{} ! {}", self.format_type(ok), err_str)
            }
            Type::BoxDyn(id) => format!("Box<dyn {}>", id.sym),
            Type::BareDyn(id) => format!("dyn {}", id.sym),
            Type::RawPtr { inner, depth } => {
                format!("{}{}{}", "*".repeat(*depth), self.format_type(inner), "!")
            }
            Type::ManyRawPtr(inner) => format!("[*]{}!", self.format_type(inner)),
            Type::CPtr(inner) => format!("[*c]{}!", self.format_type(inner)),
            Type::SentinelPtr(inner, val) => format!("[*:{val}]{}!", self.format_type(inner)),
            Type::SentinelSlice(inner, val) => format!("[:{val}]{}", self.format_type(inner)),
            Type::CStr => "cstr".to_string(),
            Type::CFn(params, ret) => {
                let p_str: Vec<String> = params.iter().map(|p| self.format_type(p)).collect();
                format!("@c fn({}): {}", p_str.join(", "), self.format_type(ret))
            }
            Type::Conditional(_cond, cons, alt) => {
                format!(
                    "@if (...) {} else {}",
                    self.format_type(cons),
                    self.format_type(alt)
                )
            }
        }
    }
}

fn decl_name(decl: &Decl) -> Option<&str> {
    match decl {
        Decl::Func(f) => Some(f.ident.sym.as_str()),
        Decl::Class(c) => Some(c.ident.sym.as_str()),
        Decl::Trait(t) => Some(t.ident.sym.as_str()),
        Decl::Interface(i) => Some(i.ident.sym.as_str()),
        Decl::Enum(e) => Some(e.ident.sym.as_str()),
        Decl::ErrorSet(e) => Some(e.ident.sym.as_str()),
        Decl::TypeAlias(ta) => Some(ta.ident.sym.as_str()),
        _ => None,
    }
}
