use super::*;
use std::collections::{HashMap, HashSet};

impl Codegen {
    pub fn block_returns_value(body: &[Stmt]) -> bool {
        for s in body {
            match s {
                Stmt::Return(r) => {
                    if r.arg.is_some() {
                        return true;
                    }
                }
                Stmt::If(if_stmt) => {
                    let then_has = if let Stmt::Block(b) = &*if_stmt.cons {
                        Self::block_returns_value(&b.body)
                    } else if let Stmt::Return(r) = &*if_stmt.cons {
                        r.arg.is_some()
                    } else {
                        false
                    };
                    let else_has = if let Some(alt) = &if_stmt.alt {
                        if let Stmt::Block(b) = &**alt {
                            Self::block_returns_value(&b.body)
                        } else if let Stmt::Return(r) = &**alt {
                            r.arg.is_some()
                        } else {
                            false
                        }
                    } else {
                        false
                    };
                    if then_has || else_has {
                        return true;
                    }
                }
                Stmt::Block(b) => {
                    if Self::block_returns_value(&b.body) {
                        return true;
                    }
                }
                _ => {}
            }
        }
        false
    }

    fn stmt_always_exits(stmt: &Stmt) -> bool {
        match stmt {
            Stmt::Return(_) | Stmt::Break | Stmt::Continue => true,
            Stmt::Block(b) | Stmt::UnsafeBlock(b) | Stmt::ArenaBlock(b) => {
                b.body.last().is_some_and(Self::stmt_always_exits)
            }
            _ => false,
        }
    }

    pub(crate) fn generate_stmt(&mut self, stmt: &Stmt) {
        self.current_stmt_idx += 1;
        let stmt_sp = stmt.span();
        if stmt_sp.start != 0 || stmt_sp.end != 0 {
            self.current_stmt_span = Some(stmt_sp);
        }
        self.record_source_location(stmt_sp);
        match stmt {
            Stmt::Var(var) => {
                if let Some(init) = &var.init {
                    let is_null_lit = matches!(init, Expr::Lit(Lit::Null))
                        || matches!(init, Expr::Ident(id) if id.sym == "null");
                    if is_null_lit && !self.is_lib_mode {
                        if let Some(t) = &var.ty {
                            let allows_null = match t {
                                Type::Optional(_) => true,
                                Type::ResultType { ok, .. } => matches!(&**ok, Type::Optional(_)),
                                Type::Ref(id) if id.sym == "JsVal" => true,
                                _ => false,
                            };
                            if !allows_null {
                                panic!(
                                    "CP Compile Error: Cannot assign 'null' to non-optional type"
                                );
                            }
                        } else {
                            panic!(
                                "CP Compile Error: Cannot assign 'null' without an explicit optional '?T' type annotation"
                            );
                        }
                    }
                    let (borrow_sources, is_mut_borrow, is_ref_st) =
                        self.extract_expr_borrow_info(init);
                    let old_box_trait = self.expected_box_trait.clone();
                    let old_array_elem = self.expected_array_elem_type.clone();
                    let old_fixed_array = self.expected_fixed_array;
                    self.expected_fixed_array = false;
                    if let Some(ty) = &var.ty {
                        let resolved_ty = if let Type::Ref(id) = ty {
                            self.type_aliases
                                .get(&id.sym)
                                .map(|ta| &ta.target_ty)
                                .unwrap_or(ty)
                        } else {
                            ty
                        };
                        if let Some(el) = Self::fixed_or_vec_elem_type(resolved_ty) {
                            self.expected_array_elem_type = Some(el);
                            if matches!(resolved_ty, Type::FixedArray(_, _)) {
                                self.expected_fixed_array = true;
                            }
                        } else if let Type::Array(elem) = resolved_ty {
                            self.expected_array_elem_type = Some((**elem).clone());
                        }
                    }
                    match &var.ty {
                        Some(Type::BoxDyn(tr_id)) => {
                            self.expected_box_trait = Some(tr_id.sym.clone());
                        }
                        Some(Type::Optional(inner)) => {
                            if let Type::BoxDyn(tr_id) = &**inner {
                                self.expected_box_trait = Some(tr_id.sym.clone());
                            }
                        }
                        Some(Type::ResultType { ok, err }) => {
                            if let Type::BoxDyn(tr_id) = &**ok {
                                self.expected_box_trait = Some(tr_id.sym.clone());
                            } else if let ErrorType::BoxDyn(tr_id) = err {
                                self.expected_box_trait = Some(tr_id.sym.clone());
                            }
                        }
                        _ => {}
                    }
                    if var.ty.is_none()
                        && (matches!(&var.pat, Pattern::Wildcard)
                            || matches!(&var.pat, Pattern::Ident(ident) if ident.sym == "_"))
                    {
                        if let Expr::Catch {
                            expr: inner,
                            err_ident,
                            body,
                            ..
                        } = init
                        {
                            self.expected_box_trait = old_box_trait;
                            self.expected_array_elem_type = old_array_elem;
                            self.expected_fixed_array = old_fixed_array;
                            self.generate_discard_catch_stmt(inner, err_ident, body);
                            return;
                        }
                    }
                    let expr_code = if let Some(Type::ResultType {
                        ok: var_ok,
                        err: var_err,
                    }) = var.ty.clone()
                    {
                        if self.is_native_error_union_err(&var_err) {
                            if let Expr::ErrWrap(err_inner) = init {
                                self.generate_err_value(err_inner, Some(&var_err))
                            } else if let Some(tuple_lit) =
                                self.generate_expr_with_expected_tuple(init, &var_ok)
                            {
                                tuple_lit
                            } else if let Some(arr_lit) =
                                self.generate_expr_with_expected_fixed_array(init, &var_ok)
                            {
                                arr_lit
                            } else {
                                self.generate_expr(init)
                            }
                        } else if let Expr::ErrWrap(err_inner) = init {
                            let ev = self.generate_err_value(err_inner, Some(&var_err));
                            format!(".{{ .err = {} }}", ev)
                        } else if is_null_lit {
                            ".{ .ok = null }".to_string()
                        } else {
                            let init_ty = self.infer_cp_type(init);
                            let raw_c = if let Some(tuple_lit) =
                                self.generate_expr_with_expected_tuple(init, &var_ok)
                            {
                                tuple_lit
                            } else if let Some(arr_lit) =
                                self.generate_expr_with_expected_fixed_array(init, &var_ok)
                            {
                                arr_lit
                            } else {
                                self.generate_expr(init)
                            };
                            if let Some(Type::ResultType { err: init_err, .. }) = init_ty {
                                self.verify_error_type_compatibility(&init_err, &var_err);
                                raw_c
                            } else {
                                format!(".{{ .ok = {} }}", raw_c)
                            }
                        }
                    } else {
                        let raw_code = if let Some(vty) = var.ty.clone() {
                            if let Some(ptr_code) = self.try_emit_mut_capture_as_ptr(init, &vty) {
                                ptr_code
                            } else if let Some(tuple_lit) =
                                self.generate_expr_with_expected_tuple(init, &vty)
                            {
                                tuple_lit
                            } else if let Some(arr_lit) =
                                self.generate_expr_with_expected_fixed_array(init, &vty)
                            {
                                arr_lit
                            } else if let Some(target_zig_ty) =
                                self.numeric_target_zig_type_for_if_lit(&vty, init)
                            {
                                self.generate_runtime_if_with_numeric_type(init, &target_zig_ty)
                                    .unwrap_or_else(|| self.generate_expr(init))
                            } else {
                                self.generate_expr(init)
                            }
                        } else if matches!(
                            init,
                            Expr::If(i) if i.alt.is_some() && !i.is_comptime
                        ) {
                            match Self::is_untyped_numeric_lit(init) {
                                Some(true) => self
                                    .generate_runtime_if_with_numeric_type(init, "f64")
                                    .unwrap_or_else(|| self.generate_expr(init)),
                                Some(false) => self
                                    .generate_runtime_if_with_numeric_type(init, "i32")
                                    .unwrap_or_else(|| self.generate_expr(init)),
                                None => self.generate_expr(init),
                            }
                        } else {
                            self.generate_expr(init)
                        };
                        self.maybe_box_jsval(init, raw_code, var.ty.as_ref())
                    };
                    self.expected_fixed_array = old_fixed_array;

                    let is_try = expr_code.starts_with("try ");
                    let final_expr = if is_try {
                        expr_code[4..].to_string()
                    } else {
                        expr_code.clone()
                    };
                    if matches!(&var.pat, Pattern::Wildcard)
                        || matches!(&var.pat, Pattern::Ident(ident) if ident.sym == "_")
                    {
                        if let Expr::Ident(id) = init {
                            if id.sym == "_" || id.sym == "this" {
                                if self.is_class_method {
                                    self.write_to_case(&format!("_ = {};", expr_code));
                                } else if id.sym == "this" {
                                    self.write_to_case(&format!("_ = &{};", expr_code));
                                }
                            } else {
                                self.write_to_case(&format!("_ = &{};", expr_code));
                            }
                            return;
                        }
                        let init_val = if is_try {
                            format!("try {}", final_expr)
                        } else {
                            expr_code
                        };
                        self.write_to_case(&format!("_ = {};", init_val));
                        return;
                    }
                    match &var.pat {
                        Pattern::Ident(ident) => {
                            self.moved_vars.remove(&ident.sym);
                            self.record_std_or_testing_alias(&ident.sym, init);
                            if matches!(var.kind, crate::ast::VarDeclKind::Const) {
                                self.const_vars.insert(ident.sym.clone());
                                if let Expr::Builtin(call) = init {
                                    if call.name == "@Vector" && call.args.len() == 2 {
                                        let n_str = self.generate_expr(&call.args[0]);
                                        let el_str = self.generate_expr(&call.args[1]);
                                        self.type_aliases.insert(
                                            ident.sym.clone(),
                                            crate::ast::TypeAliasDecl {
                                                span: var.span,
                                                ident: ident.clone(),
                                                target_ty: Type::Ref(Ident {
                                                    span: var.span,
                                                    sym: format!("@Vector({},{})", n_str, el_str),
                                                }),
                                                is_pub: var.is_pub,
                                            },
                                        );
                                    }
                                } else if let Expr::TypeVal { ty: alias_ty, .. } = init {
                                    self.type_aliases.insert(
                                        ident.sym.clone(),
                                        crate::ast::TypeAliasDecl {
                                            span: var.span,
                                            ident: ident.clone(),
                                            target_ty: (**alias_ty).clone(),
                                            is_pub: var.is_pub,
                                        },
                                    );
                                } else if let Expr::Call(call) = init {
                                    let target_ident = match &*call.callee {
                                        Expr::Ident(cid)
                                            if self.class_defs.contains_key(&cid.sym)
                                                || self.type_aliases.contains_key(&cid.sym)
                                                || self.enum_defs.contains_key(&cid.sym) =>
                                        {
                                            Some(cid.clone())
                                        }
                                        Expr::Member(mem)
                                            if self.class_defs.contains_key(&mem.prop.sym)
                                                || self
                                                    .type_aliases
                                                    .contains_key(&mem.prop.sym)
                                                || self.enum_defs.contains_key(&mem.prop.sym) =>
                                        {
                                            Some(mem.prop.clone())
                                        }
                                        _ => None,
                                    };
                                    if let Some(tid) = target_ident {
                                        self.type_aliases.insert(
                                            ident.sym.clone(),
                                            crate::ast::TypeAliasDecl {
                                                span: var.span,
                                                ident: ident.clone(),
                                                target_ty: Type::Ref(tid),
                                                is_pub: var.is_pub,
                                            },
                                        );
                                    }
                                } else if let Expr::Ident(cid) = init {
                                    if self.class_defs.contains_key(&cid.sym)
                                        || self.type_aliases.contains_key(&cid.sym)
                                        || self.enum_defs.contains_key(&cid.sym)
                                    {
                                        self.type_aliases.insert(
                                            ident.sym.clone(),
                                            crate::ast::TypeAliasDecl {
                                                span: var.span,
                                                ident: ident.clone(),
                                                target_ty: Type::Ref(cid.clone()),
                                                is_pub: var.is_pub,
                                            },
                                        );
                                    }
                                } else if let Expr::Member(mem) = init {
                                    if self.class_defs.contains_key(&mem.prop.sym)
                                        || self.type_aliases.contains_key(&mem.prop.sym)
                                        || self.enum_defs.contains_key(&mem.prop.sym)
                                    {
                                        self.type_aliases.insert(
                                            ident.sym.clone(),
                                            crate::ast::TypeAliasDecl {
                                                span: var.span,
                                                ident: ident.clone(),
                                                target_ty: Type::Ref(mem.prop.clone()),
                                                is_pub: var.is_pub,
                                            },
                                        );
                                    }
                                }
                            } else {
                                self.const_vars.remove(&ident.sym);
                            }
                            let is_type_ns = matches!(&var.ty, Some(Type::Ref(tid)) if tid.sym == "type")
                                || Self::is_type_namespace_expr(init);
                            if is_type_ns {
                                self.type_namespace_vars.insert(ident.sym.clone());
                            } else {
                                self.type_namespace_vars.remove(&ident.sym);
                            }
                            let is_void_map = var
                                .ty
                                .as_ref()
                                .is_some_and(|t| self.is_void_value_zig_map_type(t))
                                || self.is_void_value_zig_map_init(init);
                            if is_void_map {
                                self.void_value_zig_maps.insert(ident.sym.clone());
                            } else {
                                self.void_value_zig_maps.remove(&ident.sym);
                            }
                            self.var_scope_depth
                                .insert(ident.sym.clone(), self.current_scope_depth);
                            if !self.is_state_machine {
                                let zig_ty =
                                    self.infer_zig_type(var.ty.as_ref(), var.init.as_ref());
                                self.locals.insert(ident.sym.clone(), zig_ty);
                            }
                            if let Some(t) = &var.ty {
                                self.var_cp_types.insert(ident.sym.clone(), t.clone());
                            } else if let Some(inferred_ty) = self.infer_cp_type(init) {
                                self.var_cp_types.insert(ident.sym.clone(), inferred_ty);
                            }
                            self.expected_box_trait = old_box_trait;
                            self.expected_array_elem_type = old_array_elem;
                            let mut is_var_borrow = !borrow_sources.is_empty();
                            if let Some(Type::BorrowType { .. }) = &var.ty {
                                is_var_borrow = true;
                            } else if var.kind == VarDeclKind::Let && !borrow_sources.is_empty() {
                                // Owned value copy of a `@[Copy]` struct/enum (e.g. `let next = _;`)
                                // is a physical stack copy, not a read-only borrow alias.
                                let val_ty_opt = var
                                    .ty
                                    .clone()
                                    .or_else(|| self.var_cp_types.get(&ident.sym).cloned());
                                if let Some(mut vt) = val_ty_opt {
                                    while let Type::BorrowType { inner, .. } = vt {
                                        vt = *inner;
                                    }
                                    let is_copy_struct = match &vt {
                                        Type::Ref(id) => {
                                            self.enum_defs.contains_key(&id.sym)
                                                || self.class_defs.get(&id.sym).map_or(false, |c| {
                                                    !c.is_ref
                                                        && c.meta.iter().any(|m| {
                                                            m.name.sym == "Copy"
                                                                || m.name.sym == "derive"
                                                                    && m.args.iter().any(|a| {
                                                                        matches!(
                                                                            a,
                                                                            MetaArg::Positional(
                                                                                Expr::Ident(id2)
                                                                            ) if id2.sym == "Copy"
                                                                        )
                                                                    })
                                                        })
                                                })
                                        }
                                        _ => false,
                                    };
                                    if is_copy_struct {
                                        is_var_borrow = false;
                                    }
                                }
                            }
                            let effective_is_mut_borrow = match var.ty.as_ref() {
                                Some(Type::BorrowType { is_mut: false, .. }) => false,
                                Some(Type::Optional(inner))
                                    if matches!(
                                        &**inner,
                                        Type::BorrowType { is_mut: false, .. }
                                    ) =>
                                {
                                    false
                                }
                                None if var.kind == VarDeclKind::Const
                                    && matches!(init, Expr::Slice(_)) =>
                                {
                                    false
                                }
                                _ => is_mut_borrow,
                            };
                            let resolved_val_ty = var
                                .ty
                                .clone()
                                .or_else(|| self.var_cp_types.get(&ident.sym).cloned());
                            let is_raw_or_borrow_ty = resolved_val_ty
                                .as_ref()
                                .map_or(false, Self::is_raw_ptr_or_borrow_type);
                            let is_explicit_move = matches!(init, Expr::Move(_));
                            let is_field_or_elem_read = matches!(
                                init,
                                Expr::Member(_) | Expr::Index { .. } | Expr::Deref(_)
                            );
                            let is_plain_ident_read = matches!(init, Expr::Ident(_));
                            if !self.fast_borrow_path {
                                if is_var_borrow && !borrow_sources.is_empty() {
                                    self.var_borrow_sources.insert(
                                        ident.sym.clone(),
                                        (borrow_sources.clone(), effective_is_mut_borrow),
                                    );
                                } else if borrow_sources.is_empty() {
                                    // Track static/non-local borrow returned from a borrow-returning call
                                    // (e.g. `const s = first(&["a", "b"])`) so passing `s` to another
                                    // borrow-returning helper does not misattribute it to local stack `s`.
                                    let is_borrow_returning_call = match init {
                                        Expr::Call(call) => {
                                            if let Expr::Ident(fid) = &*call.callee {
                                                self.fn_sigs.get(&fid.sym).map_or(false, |sig| {
                                                    match sig.return_type.as_ref() {
                                                        Some(
                                                            ret_ty @ Type::BorrowType {
                                                                is_mut: false,
                                                                ..
                                                            },
                                                        ) => !self.is_ffi_opaque_or_raw_ptr_borrow(
                                                            ret_ty,
                                                        ),
                                                        _ => false,
                                                    }
                                                })
                                            } else {
                                                false
                                            }
                                        }
                                        _ => false,
                                    };
                                    if is_borrow_returning_call {
                                        self.var_borrow_sources.insert(
                                            ident.sym.clone(),
                                            (vec![], effective_is_mut_borrow),
                                        );
                                    }
                                }
                                if let Expr::Array(elems) = init {
                                    let has_ref_elems = match resolved_val_ty.as_ref() {
                                        Some(Type::FixedArray(elem_ty, _))
                                        | Some(Type::Array(elem_ty)) => {
                                            Self::type_ref_depth(elem_ty) >= 1
                                        }
                                        Some(Type::BorrowType { inner, .. }) => match &**inner {
                                            Type::FixedArray(elem_ty, _) | Type::Array(elem_ty) => {
                                                Self::type_ref_depth(elem_ty) >= 1
                                            }
                                            _ => false,
                                        },
                                        _ => false,
                                    };
                                    if has_ref_elems {
                                        let elem_srcs =
                                            self.extract_array_elem_borrow_sources(elems);
                                        self.var_elem_borrow_sources
                                            .insert(ident.sym.clone(), elem_srcs);
                                    } else {
                                        self.var_elem_borrow_sources.remove(&ident.sym);
                                    }
                                } else {
                                    self.var_elem_borrow_sources.remove(&ident.sym);
                                }
                                if is_explicit_move {
                                    is_var_borrow = false;
                                } else if is_field_or_elem_read {
                                    is_var_borrow = true;
                                    if !is_raw_or_borrow_ty
                                        && !self.is_copy_type(resolved_val_ty.as_ref())
                                    {
                                        let (root_opt, field_opt) = self.extract_member_path(init);
                                        if let Some(root) = root_opt {
                                            self.check_borrow_conflict_field(
                                                &root,
                                                field_opt.as_deref(),
                                                false,
                                            );
                                            if !self.var_borrow_sources.contains_key(&ident.sym) {
                                                let resolved = self.resolve_borrow_source_field(
                                                    &root,
                                                    field_opt.as_deref(),
                                                );
                                                self.var_borrow_sources
                                                    .insert(ident.sym.clone(), (resolved, false));
                                            }
                                        }
                                    }
                                } else if is_plain_ident_read {
                                    if let Expr::Ident(id) = init {
                                        if !is_raw_or_borrow_ty
                                            && !self.is_copy_type(resolved_val_ty.as_ref())
                                        {
                                            is_var_borrow = true;
                                            self.check_borrow_conflict(&id.sym, false);
                                            if !self.var_borrow_sources.contains_key(&ident.sym) {
                                                let src = if let Some((orig, _)) =
                                                    self.var_borrow_sources.get(&id.sym)
                                                {
                                                    orig.clone()
                                                } else {
                                                    vec![(id.sym.clone(), None)]
                                                };
                                                self.var_borrow_sources
                                                    .insert(ident.sym.clone(), (src, false));
                                            }
                                        }
                                    }
                                }
                            }
                            if is_ref_st {
                                self.var_is_ref_struct.insert(ident.sym.clone());
                            } else if let Some(Type::Ref(cid)) = &var.ty {
                                if self.ref_classes.contains(&cid.sym) {
                                    self.var_is_ref_struct.insert(ident.sym.clone());
                                }
                            }

                            if expr_code == "undefined" && !self.is_lib_mode {
                                let is_buffer_or_composite = matches!(
                                    &var.ty,
                                    Some(Type::FixedArray(..))
                                        | Some(Type::Array(..))
                                        | Some(Type::Ref(..))
                                        | Some(Type::Tuple(..))
                                );
                                if !is_buffer_or_composite {
                                    self.uninitialized_vars.insert(ident.sym.clone());
                                }
                            }
                            let needs_drop = if is_var_borrow
                                || is_raw_or_borrow_ty
                                || is_field_or_elem_read
                                || is_plain_ident_read
                            {
                                false
                            } else if let Some(t) = &resolved_val_ty {
                                self.type_has_release(Some(t))
                            } else {
                                false
                            };
                            let needs_err_drop = if is_var_borrow
                                || is_raw_or_borrow_ty
                                || is_field_or_elem_read
                                || is_plain_ident_read
                                || !self.current_fn_returns_error_union()
                            {
                                false
                            } else if let Some(t) = &resolved_val_ty {
                                self.type_has_err_release(Some(t))
                            } else {
                                false
                            };
                            let needs_any_drop = needs_drop || needs_err_drop;
                            let is_value_struct_drop = needs_any_drop
                                && resolved_val_ty
                                    .as_ref()
                                    .map_or(false, |t| !self.is_zig_heap_ptr_type(t));
                            let is_const = var.kind == crate::ast::VarDeclKind::Const
                                || matches!(init, Expr::Builtin(b) if b.name == "@typeOf" || b.name == "@typeInfo" || b.name == "@TypeOf" || b.name == "@TypeInfo")
                                || matches!(init, Expr::Call(c) if matches!(&*c.callee, Expr::Ident(id) if id.sym == "@typeOf" || id.sym == "@TypeOf" || id.sym == "@typeInfo" || id.sym == "@TypeInfo"));
                            let emit_zig_const = is_const
                                && !(is_value_struct_drop && !is_type_ns && !var.is_comptime);
                            let lhs = if self.is_state_machine {
                                format!("ctx.{}", Self::escape_zig_ident(&ident.sym))
                            } else {
                                let keyword = if var.is_threadlocal {
                                    "threadlocal var"
                                } else if emit_zig_const {
                                    if var.is_comptime {
                                        "comptime const"
                                    } else {
                                        "const"
                                    }
                                } else {
                                    if var.is_comptime {
                                        "comptime var"
                                    } else {
                                        "var"
                                    }
                                };
                                let ty_annot = if expr_code == "undefined" {
                                    if let Some(t) = &var.ty {
                                        format!(": {}", self.map_type(t))
                                    } else {
                                        String::new()
                                    }
                                } else if let Some(t) = &var.ty {
                                    let is_trait_ty = if let Type::Ref(id) = t {
                                        self.trait_defs.contains_key(&id.sym)
                                    } else {
                                        false
                                    };
                                    if let Type::BorrowType { inner, is_mut, .. } = t {
                                        if *is_mut {
                                            if let Type::Array(elem) = &**inner {
                                                format!(": []{}", self.map_type(elem))
                                            } else if let Type::String = &**inner {
                                                ": []u8".to_string()
                                            } else {
                                                format!(": {}", self.map_type(t))
                                            }
                                        } else {
                                            if let Type::Array(elem) = &**inner {
                                                format!(": []const {}", self.map_type(elem))
                                            } else if let Type::String = &**inner {
                                                ": []const u8".to_string()
                                            } else {
                                                format!(": {}", self.map_type(t))
                                            }
                                        }
                                    } else if is_trait_ty {
                                        String::new()
                                    } else if matches!(t, Type::CStr) {
                                        match var.kind {
                                            crate::ast::VarDeclKind::Const => {
                                                ": [*:0]const u8".to_string()
                                            }
                                            _ => ": [*:0]u8".to_string(),
                                        }
                                    } else {
                                        format!(": {}", self.map_type(t))
                                    }
                                } else if matches!(init, Expr::Lit(Lit::Int(_))) {
                                    ": i32".to_string()
                                } else if matches!(init, Expr::Lit(Lit::Float(_))) {
                                    ": f32".to_string()
                                } else if matches!(init, Expr::Lit(Lit::Str(_))) {
                                    ": []const u8".to_string()
                                } else if matches!(init, Expr::Array(_)) {
                                    if var.kind == crate::ast::VarDeclKind::Const
                                        && final_expr.starts_with("cp_array_lit(")
                                    {
                                        if let Some(Type::Array(elem)) = self.infer_cp_type(init) {
                                            format!(": []const {}", self.map_type(&elem))
                                        } else {
                                            String::new()
                                        }
                                    } else if let Some(inferred_ty) = self.infer_cp_type(init) {
                                        format!(": {}", self.map_type(&inferred_ty))
                                    } else {
                                        String::new()
                                    }
                                } else if matches!(init, Expr::Object(_)) {
                                    if let Some(inferred_ty) = self.infer_cp_type(init) {
                                        format!(": {}", self.map_type(&inferred_ty))
                                    } else {
                                        String::new()
                                    }
                                } else if matches!(init, Expr::While { .. }) {
                                    match self.infer_cp_type(init) {
                                        Some(Type::I32) => ": i32".to_string(),
                                        Some(Type::F32) => ": f32".to_string(),
                                        _ => String::new(),
                                    }
                                } else {
                                    String::new()
                                };
                                let zig_var_name = self.bind_local_zig_name(&ident.sym);
                                format!("{} {}{}", keyword, zig_var_name, ty_annot)
                            };
                            let init_val = if matches!(var.ty, Some(Type::CStr))
                                && var.kind != crate::ast::VarDeclKind::Const
                                && (final_expr.starts_with('"')
                                    || matches!(init, Expr::Lit(Lit::Str(_))))
                            {
                                format!("@constCast({})", final_expr)
                            } else if matches!(
                                var.ty,
                                Some(Type::ManyRawPtr(_)) | Some(Type::CPtr(_))
                            ) && matches!(init, Expr::Borrow(_, _))
                            {
                                format!("@ptrCast({})", final_expr)
                            } else if (matches!(
                                &var.ty,
                                Some(Type::Array(_)) | Some(Type::SentinelSlice(_, _))
                            ) || matches!(
                                &var.ty,
                                Some(Type::BorrowType { inner, .. })
                                    if matches!(&**inner, Type::Array(_))
                            )) && !matches!(&var.ty, Some(Type::FixedArray(_, _)))
                                && matches!(init, Expr::Array(_))
                                && final_expr.starts_with(".{")
                            {
                                format!("&{}", final_expr)
                            } else {
                                final_expr.clone()
                            };
                            self.write_to_case(&format!(
                                "{} = {};",
                                lhs,
                                if is_try {
                                    format!("try {}", init_val)
                                } else {
                                    init_val
                                }
                            ));
                            if !self.is_state_machine && !is_var_borrow {
                                if let Some(src_sym) = Self::extract_raii_move_source(init) {
                                    let src_is_borrow =
                                        self.var_borrow_sources.contains_key(src_sym)
                                            || self.mut_borrow_loop_vars.contains(src_sym)
                                            || (self.current_fn_params.contains(src_sym)
                                                && !self.move_fn_params.contains(src_sym));
                                    if src_sym != ident.sym
                                        && !src_is_borrow
                                        && self.drop_flag_vars.contains(src_sym)
                                    {
                                        self.write_to_case(&format!("__{}_moved = true;", src_sym));
                                    }
                                }
                            }
                            if !self.is_state_machine && !is_var_borrow && needs_any_drop {
                                let zig_var_name = self.resolve_local_zig_name(&ident.sym);
                                self.drop_flag_vars.insert(ident.sym.clone());
                                if !emit_zig_const {
                                    self.write_to_case(&format!("_ = &{};", zig_var_name));
                                }
                                self.write_to_case(&format!(
                                    "var __{}_moved = false; _ = &__{}_moved;",
                                    ident.sym, ident.sym
                                ));
                                if needs_drop {
                                    let drop_body = Self::build_drop_call_snippet(&zig_var_name);
                                    self.write_to_case(&format!(
                                        "defer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                                        ident.sym, drop_body
                                    ));
                                }
                                if needs_err_drop {
                                    let err_drop_body =
                                        Self::build_err_drop_call_snippet(&zig_var_name);
                                    if needs_drop {
                                        self.write_to_case(&format!(
                                            "errdefer if (!__{0}_moved) {{ {1} }};",
                                            ident.sym, err_drop_body
                                        ));
                                    } else {
                                        self.write_to_case(&format!(
                                            "errdefer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                                            ident.sym, err_drop_body
                                        ));
                                    }
                                }
                            } else if !self.is_state_machine {
                                let zig_var_name = self.resolve_local_zig_name(&ident.sym);
                                if !emit_zig_const {
                                    self.write_to_case(&format!("_ = &{};", zig_var_name));
                                } else if self.std_aliases.contains(&ident.sym)
                                    || self.testing_aliases.contains(&ident.sym)
                                {
                                    self.write_to_case(&format!("_ = {};", zig_var_name));
                                } else if !is_type_ns && !var.is_comptime {
                                    let is_used = if self.fast_borrow_path {
                                        self.fast_used_idents.contains(&ident.sym)
                                    } else {
                                        self.last_use_map.contains_key(&ident.sym)
                                    };
                                    if !is_used {
                                        self.write_to_case(&format!("_ = &{};", zig_var_name));
                                    }
                                }
                            }
                            if let Expr::Move(mv_inner) = init {
                                if let Expr::Ident(id) = &**mv_inner {
                                    if self.var_is_ref_struct.contains(&id.sym) {
                                        if let Some((srcs, _)) =
                                            self.var_borrow_sources.get(&id.sym)
                                        {
                                            for (s, _) in srcs {
                                                let s_depth = self
                                                    .var_scope_depth
                                                    .get(s)
                                                    .copied()
                                                    .unwrap_or(1);
                                                if s_depth > self.current_scope_depth {
                                                    panic!("CP Compile Error: Stack-bound ref struct '{}' cannot escape scope of borrowed value '{}'", id.sym, s);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        Pattern::Tuple(elements) => {
                            let tmp_id = self.tmp_counter;
                            self.tmp_counter += 1;
                            self.write_to_case(&format!(
                                "const _tmp_v{} = {};",
                                tmp_id,
                                if is_try {
                                    format!("try {}", final_expr)
                                } else {
                                    final_expr.clone()
                                }
                            ));
                            let mut init_ty = self.infer_cp_type(init);
                            while let Some(Type::BorrowType { inner, .. }) = init_ty {
                                init_ty = Some(*inner);
                            }
                            let rest_pos =
                                elements.iter().position(|p| matches!(p, Pattern::Rest(_)));
                            let is_const = var.kind == crate::ast::VarDeclKind::Const;
                            let keyword = match var.kind {
                                crate::ast::VarDeclKind::Const => "const",
                                _ => "var",
                            };
                            for (idx, el) in elements.iter().enumerate() {
                                match el {
                                    Pattern::Ident(ident) => {
                                        self.var_scope_depth
                                            .insert(ident.sym.clone(), self.current_scope_depth);
                                        if !self.is_state_machine {
                                            self.locals
                                                .entry(ident.sym.clone())
                                                .or_insert_with(|| "anytype".to_string());
                                        }
                                        if let Some(Type::Array(elem_ty)) = &init_ty {
                                            self.var_cp_types
                                                .insert(ident.sym.clone(), (**elem_ty).clone());
                                        } else if let Some(Type::Tuple(tys)) = &init_ty {
                                            let ty_idx = if let Some(r_idx) = rest_pos {
                                                if idx < r_idx {
                                                    Some(idx)
                                                } else {
                                                    let offset = elements.len() - idx;
                                                    tys.len().checked_sub(offset)
                                                }
                                            } else {
                                                Some(idx)
                                            };
                                            if let Some(ti) = ty_idx {
                                                if let Some(t) = tys.get(ti) {
                                                    self.var_cp_types
                                                        .insert(ident.sym.clone(), t.clone());
                                                }
                                            }
                                        } else if let Some(Type::Object(fields)) = &init_ty {
                                            let ty_idx = if let Some(r_idx) = rest_pos {
                                                if idx < r_idx {
                                                    Some(idx)
                                                } else {
                                                    let offset = elements.len() - idx;
                                                    fields.len().checked_sub(offset)
                                                }
                                            } else {
                                                Some(idx)
                                            };
                                            if let Some(ti) = ty_idx {
                                                if let Some(f) = fields.get(ti) {
                                                    self.var_cp_types
                                                        .insert(ident.sym.clone(), f.ty.clone());
                                                }
                                            }
                                        }
                                        let lhs = if self.is_state_machine {
                                            format!("ctx.{}", Self::escape_zig_ident(&ident.sym))
                                        } else {
                                            let zig_name = self.bind_local_zig_name(&ident.sym);
                                            format!("{} {}", keyword, zig_name)
                                        };
                                        if let Some(r_idx) = rest_pos {
                                            if idx > r_idx {
                                                let offset_from_end = elements.len() - idx;
                                                self.write_to_case(&format!(
                                                    "{} = cp_unpack_tail(_tmp_v{}, {});",
                                                    lhs, tmp_id, offset_from_end
                                                ));
                                            } else {
                                                self.write_to_case(&format!(
                                                    "{} = cp_unpack_elem(_tmp_v{}, {});",
                                                    lhs, tmp_id, idx
                                                ));
                                            }
                                        } else {
                                            self.write_to_case(&format!(
                                                "{} = cp_unpack_elem(_tmp_v{}, {});",
                                                lhs, tmp_id, idx
                                            ));
                                        }
                                        if !self.is_state_machine {
                                            self.write_to_case(&format!(
                                                "_ = &{};",
                                                self.resolve_local_zig_name(&ident.sym)
                                            ));
                                        }
                                    }
                                    Pattern::Rest(inner) => {
                                        if let Pattern::Ident(ident) = &**inner {
                                            self.var_scope_depth.insert(
                                                ident.sym.clone(),
                                                self.current_scope_depth,
                                            );
                                            if !self.is_state_machine {
                                                self.locals
                                                    .entry(ident.sym.clone())
                                                    .or_insert_with(|| "anytype".to_string());
                                            }
                                            let make_rest_ty = |elem: Type| {
                                                if is_const {
                                                    Type::BorrowType {
                                                        inner: Box::new(Type::Array(Box::new(
                                                            elem,
                                                        ))),
                                                        is_mut: false,
                                                        lifetimes: vec![],
                                                    }
                                                } else {
                                                    Type::Array(Box::new(elem))
                                                }
                                            };
                                            if let Some(Type::Array(elem_ty)) = &init_ty {
                                                self.var_cp_types.insert(
                                                    ident.sym.clone(),
                                                    make_rest_ty((**elem_ty).clone()),
                                                );
                                            } else if let Some(Type::Tuple(tys)) = &init_ty {
                                                let elem_ty = tys
                                                    .get(idx)
                                                    .cloned()
                                                    .or_else(|| tys.first().cloned())
                                                    .unwrap_or(Type::I32);
                                                self.var_cp_types.insert(
                                                    ident.sym.clone(),
                                                    make_rest_ty(elem_ty),
                                                );
                                            } else if let Some(Type::Object(fields)) = &init_ty {
                                                let elem_ty = fields
                                                    .get(idx)
                                                    .map(|f| f.ty.clone())
                                                    .or_else(|| {
                                                        fields.first().map(|f| f.ty.clone())
                                                    })
                                                    .unwrap_or(Type::I32);
                                                self.var_cp_types.insert(
                                                    ident.sym.clone(),
                                                    make_rest_ty(elem_ty),
                                                );
                                            }
                                            let suffix_len = elements.len() - 1 - idx;
                                            let lhs = if self.is_state_machine {
                                                format!(
                                                    "ctx.{}",
                                                    Self::escape_zig_ident(&ident.sym)
                                                )
                                            } else {
                                                let zig_name = self.bind_local_zig_name(&ident.sym);
                                                format!("{} {}", keyword, zig_name)
                                            };
                                            self.write_to_case(&format!(
                                                "{} = cp_unpack_slice(_tmp_v{}, {}, {});",
                                                lhs, tmp_id, idx, suffix_len
                                            ));
                                            if !self.is_state_machine {
                                                self.write_to_case(&format!(
                                                    "_ = &{};",
                                                    self.resolve_local_zig_name(&ident.sym)
                                                ));
                                            }
                                        }
                                    }
                                    _ => {}
                                }
                            }
                        }
                        Pattern::Object(props) => {
                            let (whole_mode, base_expr) = match init {
                                Expr::Move(inner) => (DestructureMode::Move, &**inner),
                                Expr::Borrow(inner, true) => (DestructureMode::MutBorrow, &**inner),
                                Expr::Borrow(inner, false) => (DestructureMode::ReadOnly, &**inner),
                                other => (DestructureMode::ReadOnly, other),
                            };
                            let any_mut_prop =
                                props.iter().any(|p| p.mode == DestructureMode::MutBorrow);
                            let any_mut_mode =
                                whole_mode == DestructureMode::MutBorrow || any_mut_prop;

                            let mut init_ty = self.infer_cp_type(base_expr);
                            while let Some(Type::BorrowType { inner, .. }) = init_ty {
                                init_ty = Some(*inner);
                            }

                            let base_already_ptr = if let Some(bt) = self.infer_cp_type(base_expr) {
                                matches!(
                                    bt,
                                    Type::BorrowType { .. }
                                        | Type::RawPtr { .. }
                                        | Type::CPtr(_)
                                        | Type::ManyRawPtr(_)
                                ) || self.is_zig_heap_ptr_type(&bt)
                            } else if let Expr::Ident(id) = base_expr {
                                id.sym == "_"
                                    || id.sym == "this"
                                    || self
                                        .locals
                                        .get(&id.sym)
                                        .map_or(false, |t| t.starts_with('*'))
                            } else {
                                false
                            };

                            let tmp_id = self.tmp_counter;
                            self.tmp_counter += 1;
                            let tmp_init_code = if is_try {
                                format!("try {}", final_expr)
                            } else if any_mut_prop
                                && whole_mode != DestructureMode::MutBorrow
                                && !base_already_ptr
                            {
                                format!("(&{})", final_expr)
                            } else {
                                final_expr.clone()
                            };
                            self.write_to_case(&format!(
                                "const _tmp_obj{} = {};",
                                tmp_id, tmp_init_code
                            ));

                            let (root_opt, base_field_opt) = self.extract_member_path(base_expr);
                            if any_mut_mode {
                                if let Some(ref root) = root_opt {
                                    if root == "this" || root == "_" {
                                        if self.current_receiver_mode == ReceiverMode::ReadOnly {
                                            panic!(
                                                "CP Compile Error: Cannot mutably destructure from read-only receiver '{}' (use '*_' as receiver)",
                                                root
                                            );
                                        }
                                    } else if self.const_vars.contains(root) {
                                        panic!(
                                            "CP Compile Error: Cannot mutably destructure from 'const' variable '{}' (declare with 'let')",
                                            root
                                        );
                                    } else if let Some((_, is_m)) =
                                        self.var_borrow_sources.get(root)
                                    {
                                        if !*is_m {
                                            panic!(
                                                "CP Compile Error: Cannot mutably destructure from read-only borrow '{}'",
                                                root
                                            );
                                        }
                                    } else if self.current_fn_params.contains(root)
                                        && !self.mutable_fn_params.contains(root)
                                        && !self.move_fn_params.contains(root)
                                    {
                                        panic!(
                                            "CP Compile Error: Cannot mutably destructure from read-only parameter '{}' (mark parameter as '*{}')",
                                            root, root
                                        );
                                    }
                                }
                            }

                            let non_rest_keys: HashSet<String> = props
                                .iter()
                                .filter(|p| !p.is_rest)
                                .map(|p| p.key.sym.clone())
                                .collect();

                            let lookup_field_ty = |init_ty: &Option<Type>,
                                                   class_defs: &HashMap<String, Class>,
                                                   key: &str|
                             -> Option<Type> {
                                match init_ty {
                                    Some(Type::Object(fields)) => fields
                                        .iter()
                                        .find(|f| f.ident.sym == key)
                                        .map(|f| f.ty.clone()),
                                    Some(Type::Ref(cname)) => {
                                        class_defs.get(&cname.sym).and_then(|cls| {
                                            cls.fields
                                                .iter()
                                                .find(|f| f.ident.sym == key)
                                                .map(|f| f.ty.clone())
                                        })
                                    }
                                    _ => None,
                                }
                            };

                            for prop in props {
                                if prop.is_rest {
                                    if prop.key.sym == "*"
                                        || matches!(prop.val, Some(Pattern::Wildcard))
                                    {
                                        continue;
                                    }
                                    let bound_name = prop.key.sym.clone();
                                    self.var_scope_depth
                                        .insert(bound_name.clone(), self.current_scope_depth);
                                    if !self.is_state_machine {
                                        self.locals
                                            .entry(bound_name.clone())
                                            .or_insert_with(|| "anytype".to_string());
                                    }
                                    let remaining_fields = if let Some(Type::Object(fields)) =
                                        &init_ty
                                    {
                                        fields
                                            .iter()
                                            .filter(|f| !non_rest_keys.contains(&f.ident.sym))
                                            .cloned()
                                            .collect::<Vec<_>>()
                                    } else if let Some(Type::Ref(cname)) = &init_ty {
                                        if let Some(cls) = self.class_defs.get(&cname.sym) {
                                            cls.fields
                                                .iter()
                                                .filter(|f| !non_rest_keys.contains(&f.ident.sym))
                                                .cloned()
                                                .collect::<Vec<_>>()
                                        } else {
                                            vec![]
                                        }
                                    } else {
                                        vec![]
                                    };
                                    let rest_obj_ty = Type::Object(remaining_fields.clone());
                                    self.var_cp_types.insert(bound_name.clone(), rest_obj_ty);

                                    let rhs = if remaining_fields.is_empty() {
                                        ".{}".to_string()
                                    } else {
                                        let inits: Vec<String> = remaining_fields
                                            .iter()
                                            .map(|f| {
                                                format!(
                                                    ".{} = _tmp_obj{}.{}",
                                                    f.ident.sym, tmp_id, f.ident.sym
                                                )
                                            })
                                            .collect();
                                        format!(".{{ {} }}", inits.join(", "))
                                    };

                                    let lhs = if self.is_state_machine {
                                        format!("ctx.{}", Self::escape_zig_ident(&bound_name))
                                    } else {
                                        let keyword = match var.kind {
                                            crate::ast::VarDeclKind::Const => "const",
                                            _ => "var",
                                        };
                                        let zig_name = self.bind_local_zig_name(&bound_name);
                                        format!("{} {}", keyword, zig_name)
                                    };
                                    self.write_to_case(&format!("{} = {};", lhs, rhs));
                                    if !self.is_state_machine {
                                        self.write_to_case(&format!(
                                            "_ = &{};",
                                            self.resolve_local_zig_name(&bound_name)
                                        ));
                                    }
                                    continue;
                                }

                                if matches!(prop.val, Some(Pattern::Wildcard)) {
                                    continue;
                                }
                                let bound_name = if let Some(sub_pat) = &prop.val {
                                    if let Pattern::Ident(id) = sub_pat {
                                        id.sym.clone()
                                    } else {
                                        prop.key.sym.clone()
                                    }
                                } else {
                                    prop.key.sym.clone()
                                };
                                let eff_mode = if prop.mode != DestructureMode::ReadOnly {
                                    prop.mode
                                } else {
                                    whole_mode
                                };
                                let field_ty =
                                    lookup_field_ty(&init_ty, &self.class_defs, &prop.key.sym);
                                let full_field = match &base_field_opt {
                                    Some(bf) => format!("{}.{}", bf, prop.key.sym),
                                    None => prop.key.sym.clone(),
                                };
                                self.var_scope_depth
                                    .insert(bound_name.clone(), self.current_scope_depth);
                                if !self.is_state_machine {
                                    self.locals
                                        .entry(bound_name.clone())
                                        .or_insert_with(|| "anytype".to_string());
                                }
                                if matches!(var.kind, crate::ast::VarDeclKind::Const) {
                                    self.const_vars.insert(bound_name.clone());
                                } else {
                                    self.const_vars.remove(&bound_name);
                                }

                                match eff_mode {
                                    DestructureMode::MutBorrow => {
                                        if let Some(ref root) = root_opt {
                                            self.check_borrow_conflict_field(
                                                root,
                                                Some(&full_field),
                                                true,
                                            );
                                            let resolved = self.resolve_borrow_source_field(
                                                root,
                                                Some(&full_field),
                                            );
                                            self.var_borrow_sources
                                                .insert(bound_name.clone(), (resolved, true));
                                        }
                                        let field_already_heap_ptr = field_ty
                                            .as_ref()
                                            .map_or(false, |t| self.is_zig_heap_ptr_type(t));
                                        if let Some(ref ft) = field_ty {
                                            self.var_cp_types.insert(
                                                bound_name.clone(),
                                                Type::BorrowType {
                                                    inner: Box::new(ft.clone()),
                                                    is_mut: true,
                                                    lifetimes: vec![],
                                                },
                                            );
                                        }
                                        let lhs = if self.is_state_machine {
                                            format!("ctx.{}", Self::escape_zig_ident(&bound_name))
                                        } else {
                                            let keyword = match var.kind {
                                                crate::ast::VarDeclKind::Const => "const",
                                                _ => "var",
                                            };
                                            let zig_name = self.bind_local_zig_name(&bound_name);
                                            format!("{} {}", keyword, zig_name)
                                        };
                                        let rhs = if field_already_heap_ptr {
                                            format!("_tmp_obj{}.{}", tmp_id, prop.key.sym)
                                        } else {
                                            format!("&_tmp_obj{}.{}", tmp_id, prop.key.sym)
                                        };
                                        self.write_to_case(&format!("{} = {};", lhs, rhs));
                                        if !self.is_state_machine {
                                            self.write_to_case(&format!(
                                                "_ = &{};",
                                                self.resolve_local_zig_name(&bound_name)
                                            ));
                                        }
                                    }
                                    DestructureMode::Move => {
                                        if let Some(ref root) = root_opt {
                                            self.check_borrow_conflict_field(
                                                root,
                                                Some(&full_field),
                                                true,
                                            );
                                        }
                                        if let Some(ref ft) = field_ty {
                                            self.var_cp_types
                                                .insert(bound_name.clone(), ft.clone());
                                        }
                                        let prop_needs_drop =
                                            self.type_has_release(field_ty.as_ref());
                                        let prop_needs_err_drop = self
                                            .current_fn_returns_error_union()
                                            && self.type_has_err_release(field_ty.as_ref());
                                        let prop_needs_any_drop =
                                            prop_needs_drop || prop_needs_err_drop;
                                        let prop_val_struct_drop = prop_needs_any_drop
                                            && field_ty
                                                .as_ref()
                                                .map_or(false, |t| !self.is_zig_heap_ptr_type(t));
                                        let lhs = if self.is_state_machine {
                                            format!("ctx.{}", Self::escape_zig_ident(&bound_name))
                                        } else {
                                            let keyword = if matches!(
                                                var.kind,
                                                crate::ast::VarDeclKind::Const
                                            ) && !prop_val_struct_drop
                                            {
                                                "const"
                                            } else {
                                                "var"
                                            };
                                            let zig_name = self.bind_local_zig_name(&bound_name);
                                            format!("{} {}", keyword, zig_name)
                                        };
                                        self.write_to_case(&format!(
                                            "{} = _tmp_obj{}.{};",
                                            lhs, tmp_id, prop.key.sym
                                        ));
                                        if !self.is_state_machine && prop_needs_any_drop {
                                            let zig_name = self.resolve_local_zig_name(&bound_name);
                                            self.drop_flag_vars.insert(bound_name.clone());
                                            self.write_to_case(&format!("_ = &{};", zig_name));
                                            self.write_to_case(&format!(
                                                "var __{}_moved = false; _ = &__{}_moved;",
                                                bound_name, bound_name
                                            ));
                                            if prop_needs_drop {
                                                let drop_body =
                                                    Self::build_drop_call_snippet(&zig_name);
                                                self.write_to_case(&format!(
                                                    "defer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                                                    bound_name, drop_body
                                                ));
                                            }
                                            if prop_needs_err_drop {
                                                let err_drop_body =
                                                    Self::build_err_drop_call_snippet(&zig_name);
                                                if prop_needs_drop {
                                                    self.write_to_case(&format!(
                                                        "errdefer if (!__{0}_moved) {{ {1} }};",
                                                        bound_name, err_drop_body
                                                    ));
                                                } else {
                                                    self.write_to_case(&format!(
                                                        "errdefer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                                                        bound_name, err_drop_body
                                                    ));
                                                }
                                            }
                                        } else if !self.is_state_machine {
                                            self.write_to_case(&format!(
                                                "_ = &{};",
                                                self.resolve_local_zig_name(&bound_name)
                                            ));
                                        }
                                    }
                                    DestructureMode::ReadOnly => {
                                        if let Some(ref root) = root_opt {
                                            self.check_borrow_conflict_field(
                                                root,
                                                Some(&full_field),
                                                false,
                                            );
                                            if !self.is_copy_type(field_ty.as_ref()) {
                                                let resolved = self.resolve_borrow_source_field(
                                                    root,
                                                    Some(&full_field),
                                                );
                                                self.var_borrow_sources
                                                    .insert(bound_name.clone(), (resolved, false));
                                            }
                                        }
                                        if let Some(ref ft) = field_ty {
                                            self.var_cp_types
                                                .insert(bound_name.clone(), ft.clone());
                                        }
                                        let lhs = if self.is_state_machine {
                                            format!("ctx.{}", Self::escape_zig_ident(&bound_name))
                                        } else {
                                            let keyword = match var.kind {
                                                crate::ast::VarDeclKind::Const => "const",
                                                _ => "var",
                                            };
                                            let zig_name = self.bind_local_zig_name(&bound_name);
                                            format!("{} {}", keyword, zig_name)
                                        };
                                        self.write_to_case(&format!(
                                            "{} = _tmp_obj{}.{};",
                                            lhs, tmp_id, prop.key.sym
                                        ));
                                        if !self.is_state_machine {
                                            self.write_to_case(&format!(
                                                "_ = &{};",
                                                self.resolve_local_zig_name(&bound_name)
                                            ));
                                        }
                                    }
                                }
                            }
                        }
                        Pattern::Wildcard => {
                            self.write_to_case(&format!(
                                "_ = {};",
                                if is_try {
                                    format!("try {}", final_expr)
                                } else {
                                    final_expr.clone()
                                }
                            ));
                        }
                        _ => {}
                    }
                }
            }
            Stmt::Expr(expr) => match expr {
                Expr::Bin(bin) if bin.op == BinaryOp::Assign => {
                    if let Expr::Member(mem) = &*bin.left {
                        self.check_assignment_mutation_allowed(
                            &mem.obj,
                            &format!("field assignment '.{} ='", mem.prop.sym),
                        );
                    } else if let Expr::Deref(inner) = &*bin.left {
                        self.check_assignment_mutation_allowed(
                            inner,
                            "dereference assignment '.* ='",
                        );
                    } else if let Expr::Index { obj, .. } = &*bin.left {
                        self.check_assignment_mutation_allowed(obj, "index assignment '[] ='");
                    } else if let Expr::Ident(lhs_id) = &*bin.left {
                        if lhs_id.sym != "_" {
                            if self.const_vars.contains(&lhs_id.sym) {
                                panic!(
                                    "CP Compile Error: Cannot assign to 'const' variable '{}' (declare with 'let' to allow mutation)",
                                    lhs_id.sym
                                );
                            }
                            if self.current_fn_params.contains(&lhs_id.sym)
                                && !self.mutable_fn_params.contains(&lhs_id.sym)
                            {
                                panic!(
                                    "CP Compile Error: Cannot mutate read-only parameter '{}'",
                                    lhs_id.sym
                                );
                            }
                            if self.loop_borrowed_containers.contains(&lhs_id.sym) {
                                panic!(
                                    "CP Compile Error: Cannot reassign container '{}' while iterating over it",
                                    lhs_id.sym
                                );
                            }
                            if self.is_class_field(&lhs_id.sym) {
                                if self.current_receiver_mode == ReceiverMode::ReadOnly {
                                    panic!(
                                        "CP Compile Error: Cannot mutate field '{}' in a read-only method (add '*_' as first parameter)",
                                        lhs_id.sym
                                    );
                                }
                                self.check_borrow_conflict_field_excluding_with_strictness(
                                    "this", None, "", true, false,
                                );
                                self.check_borrow_conflict_field_excluding_with_strictness(
                                    "_", None, "", true, false,
                                );
                            } else {
                                self.check_borrow_conflict_field_excluding_with_strictness(
                                    &lhs_id.sym,
                                    None,
                                    "",
                                    true,
                                    false,
                                );
                            }
                        }
                    }

                    let is_null_rhs = matches!(&*bin.right, Expr::Lit(Lit::Null))
                        || matches!(&*bin.right, Expr::Ident(id) if id.sym == "null");
                    if is_null_rhs {
                        if let Expr::Ident(lhs_id) = &*bin.left {
                            self.narrowed_null_vars.remove(&lhs_id.sym);
                            if let Some(t) = self.var_cp_types.get(&lhs_id.sym) {
                                let allows_null = matches!(t, Type::Optional(_))
                                    || matches!(t, Type::Ref(id) if id.sym == "JsVal");
                                if !allows_null {
                                    panic!(
                                        "CP Compile Error: Cannot assign 'null' to non-optional variable '{}'",
                                        lhs_id.sym
                                    );
                                }
                            }
                        }
                    }

                    let (borrow_sources, is_mut_borrow, is_ref_st) =
                        self.extract_expr_borrow_info(&bin.right);
                    let mut expected_box = None;
                    if let Expr::Ident(lhs_id) = &*bin.left {
                        if let Some(Type::BoxDyn(tr_id)) = self.var_cp_types.get(&lhs_id.sym) {
                            expected_box = Some(tr_id.sym.clone());
                        }
                        self.uninitialized_vars.remove(&lhs_id.sym);
                    } else if let Expr::Index { obj, .. } = &*bin.left {
                        if let Expr::Ident(lhs_id) = &**obj {
                            self.uninitialized_vars.remove(&lhs_id.sym);
                        }
                    }
                    if let Expr::Ident(lhs_id) = &*bin.left {
                        let lhs_depth = self.var_scope_depth.get(&lhs_id.sym).copied().unwrap_or(1);
                        for (src, _) in &borrow_sources {
                            let src_depth = self.var_scope_depth.get(src).copied().unwrap_or(1);
                            if src_depth > lhs_depth {
                                if is_ref_st || self.var_is_ref_struct.contains(&lhs_id.sym) {
                                    panic!(
                                        "CP Compile Error: Stack-bound ref struct cannot escape to outer variable '{}' because borrowed value '{}' does not live long enough",
                                        lhs_id.sym, src
                                    );
                                } else {
                                    panic!(
                                        "CP Compile Error: Borrowed value '{}' does not live long enough to be assigned to outer variable '{}'",
                                        src, lhs_id.sym
                                    );
                                }
                            }
                        }
                    }
                    let old_box = self.expected_box_trait.clone();
                    if expected_box.is_some() {
                        self.expected_box_trait = expected_box;
                    }
                    let lhs_target_ty = if let Expr::Ident(lhs_id) = &*bin.left {
                        self.var_cp_types
                            .get(&lhs_id.sym)
                            .cloned()
                            .or_else(|| self.infer_cp_type(&bin.left))
                    } else {
                        self.infer_cp_type(&bin.left)
                    };
                    let r_raw = if let Some(ref target_ty) = lhs_target_ty {
                        if let Some(ptr_code) =
                            self.try_emit_mut_capture_as_ptr(&bin.right, target_ty)
                        {
                            ptr_code
                        } else if let Some(code) =
                            self.generate_expr_with_expected_fixed_array(&bin.right, target_ty)
                        {
                            code
                        } else if let Some(code) =
                            self.generate_expr_with_expected_tuple(&bin.right, target_ty)
                        {
                            code
                        } else {
                            self.generate_expr(&bin.right)
                        }
                    } else {
                        self.generate_expr(&bin.right)
                    };
                    let r = self.maybe_box_jsval(&bin.right, r_raw, lhs_target_ty.as_ref());
                    self.expected_box_trait = old_box;
                    if let Expr::Ident(lhs_id) = &*bin.left {
                        if lhs_id.sym != "_" {
                            self.moved_vars.remove(&lhs_id.sym);
                        }
                        if !borrow_sources.is_empty() {
                            self.var_borrow_sources
                                .insert(lhs_id.sym.clone(), (borrow_sources, is_mut_borrow));
                        }
                        if is_ref_st {
                            self.var_is_ref_struct.insert(lhs_id.sym.clone());
                        }
                    }
                    if let Expr::Index { obj, index } = &*bin.left {
                        let obj_ty = self.infer_cp_type(obj);
                        let is_map_or_dict =
                            matches!(obj_ty, Some(Type::Map(_, _)) | Some(Type::Dict(_, _)));
                        let obj_code = self.generate_lvalue_expr(obj);
                        let idx_code = self.generate_rvalue_expr(index);
                        if is_map_or_dict {
                            self.write_to_case(&format!(
                                "_ = cp_index_assign(&{}, {}, {});",
                                obj_code, idx_code, r
                            ));
                        } else {
                            self.write_to_case(&format!(
                                "{}[cp_cast_int(usize, {})] = {};",
                                obj_code, idx_code, r
                            ));
                        }
                    } else {
                        let lhs_drop_flag_sym = if !self.is_state_machine {
                            if let Expr::Ident(lhs_id) = &*bin.left {
                                if lhs_id.sym != "_" && self.drop_flag_vars.contains(&lhs_id.sym) {
                                    Some(lhs_id.sym.clone())
                                } else {
                                    None
                                }
                            } else {
                                None
                            }
                        } else {
                            None
                        };
                        let l = if let Expr::Ident(lhs_id) = &*bin.left {
                            if lhs_id.sym == "_" {
                                "_".to_string()
                            } else {
                                let was = self.narrowed_null_vars.remove(&lhs_id.sym);
                                let code = self.generate_lvalue_expr(&bin.left);
                                if was && !is_null_rhs {
                                    self.narrowed_null_vars.insert(lhs_id.sym.clone());
                                }
                                code
                            }
                        } else {
                            self.generate_lvalue_expr(&bin.left)
                        };
                        let emit_drop_flag_assign = |cg: &mut Codegen, sym: &str| {
                            let is_self_assign = matches!(&*bin.right, Expr::Ident(rid) if rid.sym == sym)
                                || matches!(&*bin.right, Expr::Move(inner) if matches!(&**inner, Expr::Ident(rid) if rid.sym == sym));
                            let is_undef_rhs =
                                matches!(&*bin.right, Expr::Ident(rid) if rid.sym == "undefined");
                            if is_self_assign {
                                cg.write_to_case(&format!("{} = {};", l, r));
                                if matches!(&*bin.right, Expr::Move(_)) {
                                    cg.write_to_case(&format!("__{}_moved = false;", sym));
                                }
                            } else if is_undef_rhs {
                                let drop_body = Self::build_drop_call_snippet(&l);
                                cg.write_to_case(&format!(
                                    "if (!__{0}_moved) {{ __{0}_moved = true; {1} }} {2} = undefined;",
                                    sym, drop_body, l
                                ));
                            } else {
                                let rebind_id = cg.tmp_counter;
                                cg.tmp_counter += 1;
                                let drop_body = Self::build_drop_call_snippet(&l);
                                cg.write_to_case(&format!(
                                    "{{ const __cp_rebind_{0}: @TypeOf({1}) = {2}; if (!__{3}_moved) {{ __{3}_moved = true; {4} }} {1} = __cp_rebind_{0}; __{3}_moved = false; }}",
                                    rebind_id, l, r, sym, drop_body
                                ));
                            }
                        };
                        if let Expr::NullCoalesce {
                            left: ref nc_l,
                            right: ref nc_r,
                        } = &*bin.right
                        {
                            let is_null_coalesce_assign = !matches!(
                                &**nc_r,
                                Expr::Return(_, _)
                                    | Expr::Break(_, _)
                                    | Expr::LabeledBreak(_, _, _)
                                    | Expr::Continue(_)
                                    | Expr::LabeledContinue(_, _)
                                    | Expr::LabeledBlock { .. }
                            ) && self.generate_lvalue_expr(nc_l) == l;
                            if is_null_coalesce_assign {
                                let r_code = self.generate_expr(nc_r);
                                if let Some(ref sym) = lhs_drop_flag_sym {
                                    self.write_to_case(&format!(
                                        "if ({} == null) {{ {} = {}; __{}_moved = false; }}",
                                        l, l, r_code, sym
                                    ));
                                } else {
                                    self.write_to_case(&format!(
                                        "if ({} == null) {{ {} = {}; }}",
                                        l, l, r_code
                                    ));
                                }
                            } else if let Some(ref sym) = lhs_drop_flag_sym {
                                emit_drop_flag_assign(self, sym);
                            } else {
                                self.write_to_case(&format!("{} = {};", l, r));
                            }
                        } else if l == "_"
                            && matches!(
                                &*bin.right,
                                Expr::Ident(id)
                                    if self.drop_flag_vars.contains(&id.sym)
                                        || self.locals.contains_key(&id.sym)
                            )
                        {
                            self.write_to_case(&format!("_ = &{};", r));
                        } else if let Some(ref sym) = lhs_drop_flag_sym {
                            emit_drop_flag_assign(self, sym);
                        } else {
                            self.write_to_case(&format!("{} = {};", l, r));
                        }
                    }

                    if !matches!(&*bin.left, Expr::Ident(lid) if lid.sym == "_") {
                        if let Some(src_sym) = Self::extract_raii_move_source(&bin.right) {
                            let src_sym = src_sym.to_string();
                            let is_same_as_lhs =
                                matches!(&*bin.left, Expr::Ident(lid) if lid.sym == src_sym);
                            let is_id_borrow = self.var_borrow_sources.contains_key(&src_sym)
                                || self.mut_borrow_loop_vars.contains(&src_sym)
                                || (self.current_fn_params.contains(&src_sym)
                                    && !self.move_fn_params.contains(&src_sym));
                            if !is_same_as_lhs
                                && !is_id_borrow
                                && self.locals.contains_key(&src_sym)
                            {
                                let ty_str = &self.locals[&src_sym];
                                let is_owned_type = (ty_str.starts_with('*')
                                    && ty_str != "*anyopaque")
                                    || self.trait_defs.contains_key(ty_str.as_str());
                                if is_owned_type && matches!(&*bin.right, Expr::Ident(_)) {
                                    self.check_active_borrows_before_move(&src_sym);
                                    self.moved_vars.insert(src_sym.clone());
                                    if !self.is_state_machine
                                        && self.drop_flag_vars.contains(&src_sym)
                                    {
                                        self.write_to_case(&format!("__{}_moved = true;", src_sym));
                                    }
                                } else if !self.is_state_machine
                                    && self.drop_flag_vars.contains(&src_sym)
                                {
                                    self.write_to_case(&format!("__{}_moved = true;", src_sym));
                                }
                            }
                        }
                    }
                }
                Expr::Match(m) => {
                    let sw_code = self.generate_switch(m, false);
                    self.write_to_case(&sw_code);
                }
                Expr::Zig(zig) => {
                    let lowered = self.generate_zig_or_struct(&zig.code);
                    self.write_to_case(&format!("{}\n", lowered))
                }
                Expr::Bin(bin)
                    if bin.op == BinaryOp::LogicalOr
                        && matches!(
                            &*bin.right,
                            Expr::Continue(_) | Expr::Break(_, _) | Expr::Return(_, _)
                        ) =>
                {
                    let l = self.generate_expr(&bin.left);
                    match &*bin.right {
                        Expr::Continue(_) => {
                            self.write_to_case(&format!("if (!({})) continue;", l));
                        }
                        Expr::Break(_, val) => {
                            if let Some(v) = val {
                                let v_code = self.generate_expr(v);
                                self.write_to_case(&format!("if (!({})) break {};", l, v_code));
                            } else {
                                self.write_to_case(&format!("if (!({})) break;", l));
                            }
                        }
                        Expr::Return(_, ret_expr) => {
                            let ret_stmt = self.build_ret_stmt_for_fallback(ret_expr.as_deref());
                            self.write_to_case(&format!("if (!({})) {{ {} }}", l, ret_stmt));
                        }
                        _ => unreachable!(),
                    }
                }
                Expr::LabeledBreak(_, label, val) => {
                    if let Some(v) = val {
                        let vc = self.generate_expr(v);
                        self.write_to_case(&format!("break :{} {};", label.sym, vc));
                    } else {
                        self.write_to_case(&format!("break :{};", label.sym));
                    }
                }
                Expr::LabeledContinue(_, label) => {
                    self.write_to_case(&format!("continue :{};", label.sym));
                }
                Expr::Break(_, val) => {
                    let cur_blk = self.current_block_label.clone();
                    if let Some(v) = val {
                        let vc = self.generate_expr(v);
                        if let Some(blk) = &cur_blk {
                            self.write_to_case(&format!("break :{} {};", blk, vc));
                        } else {
                            self.write_to_case(&format!("break {};", vc));
                        }
                    } else {
                        if let Some(blk) = &cur_blk {
                            self.write_to_case(&format!("break :{};", blk));
                        } else {
                            self.write_to_case("break;");
                        }
                    }
                }
                Expr::Catch {
                    expr: inner,
                    err_ident,
                    body,
                    ..
                } => {
                    self.generate_discard_catch_stmt(inner, err_ident, body);
                }
                _ => {
                    let e = self.generate_expr(expr);
                    if e.starts_with("@branchHint") {
                        self.write_to_case(&format!("{};", e));
                    } else {
                        self.write_to_case(&format!("_ = {};", e));
                    }
                }
            },
            Stmt::Block(b) | Stmt::UnsafeBlock(b) => {
                let saved_scope = if !self.is_state_machine {
                    Some((
                        self.locals.clone(),
                        self.var_cp_types.clone(),
                        self.var_scope_depth.clone(),
                        self.const_vars.clone(),
                        self.block_locals.clone(),
                        self.local_renames.clone(),
                    ))
                } else {
                    None
                };
                self.current_scope_depth += 1;
                if !self.is_state_machine {
                    self.write_to_case("{");
                    self.indent();
                }
                for s in &b.body {
                    self.generate_stmt(s);
                }
                if !self.is_state_machine {
                    self.dedent();
                    self.write_to_case("}");
                }
                self.current_scope_depth -= 1;
                if let Some((l, v, d, c, bl, lr)) = saved_scope {
                    self.moved_vars
                        .retain(|k| k == "this" || k == "_" || l.contains_key(k));
                    self.locals = l;
                    self.var_cp_types = v;
                    self.var_scope_depth = d;
                    self.const_vars = c;
                    self.block_locals = bl;
                    self.local_renames = lr;
                }
            }
            Stmt::ArenaBlock(b) => {
                let saved_scope = if !self.is_state_machine {
                    Some((
                        self.locals.clone(),
                        self.var_cp_types.clone(),
                        self.var_scope_depth.clone(),
                        self.const_vars.clone(),
                        self.block_locals.clone(),
                        self.local_renames.clone(),
                    ))
                } else {
                    None
                };
                self.current_scope_depth += 1;
                let arena_id = self.tmp_counter;
                self.tmp_counter += 1;
                let arena_var = format!("__arena_{}", arena_id);
                let alloc_var = format!("__arena_alloc_{}", arena_id);
                self.write_to_case("{");
                self.indent();
                self.write_to_case(&format!(
                    "var {} = std.heap.ArenaAllocator.init(std.heap.page_allocator);",
                    arena_var
                ));
                self.write_to_case(&format!("defer {}.deinit();", arena_var));
                self.write_to_case(&format!(
                    "const {} = {}.allocator(); _ = &{};",
                    alloc_var, arena_var, alloc_var
                ));
                self.arena_allocator_stack.push(alloc_var);
                for s in &b.body {
                    self.generate_stmt(s);
                }
                self.arena_allocator_stack.pop();
                self.dedent();
                self.write_to_case("}");
                self.current_scope_depth -= 1;
                if let Some((l, v, d, c, bl, lr)) = saved_scope {
                    self.moved_vars
                        .retain(|k| k == "this" || k == "_" || l.contains_key(k));
                    self.locals = l;
                    self.var_cp_types = v;
                    self.var_scope_depth = d;
                    self.const_vars = c;
                    self.block_locals = bl;
                    self.local_renames = lr;
                }
            }
            Stmt::ComptimeBlock(b) => {
                let saved = self.current_case_content.clone();
                let saved_sm = self.is_state_machine;
                let saved_comptime = self.is_comptime;
                self.is_state_machine = false;
                self.is_comptime = true;
                self.current_case_content.clear();
                for s in &b.body {
                    self.generate_stmt(s);
                }
                let body_str = self.current_case_content.clone();
                self.current_case_content = saved;
                self.is_state_machine = saved_sm;
                self.is_comptime = saved_comptime;
                self.write_to_case(&format!("comptime {{\n{}\n}}", body_str));
            }
            Stmt::Defer(defer_stmt) => {
                // `defer` executes at scope exit, never inline at declaration point:
                // snapshot/restore borrow & move state so cleanup calls do not poison
                // subsequent happy-path uses of the variable.
                let saved_moved = self.moved_vars.clone();
                let saved_borrows = self.var_borrow_sources.clone();
                let saved_uninit = self.uninitialized_vars.clone();
                self.write_to_case("defer {");
                self.generate_stmt(defer_stmt);
                self.write_to_case("}");
                self.moved_vars = saved_moved;
                self.var_borrow_sources = saved_borrows;
                self.uninitialized_vars = saved_uninit;
            }
            Stmt::ErrDefer(errdefer_stmt) => {
                // `errdefer` executes only on error return, never inline on the happy path:
                // snapshot/restore borrow & move state so error-path cleanup (e.g. destroy/deinit)
                // never marks variables moved on the normal continuation path.
                let saved_moved = self.moved_vars.clone();
                let saved_borrows = self.var_borrow_sources.clone();
                let saved_uninit = self.uninitialized_vars.clone();
                self.write_to_case("errdefer {");
                self.generate_stmt(errdefer_stmt);
                self.write_to_case("}");
                self.moved_vars = saved_moved;
                self.var_borrow_sources = saved_borrows;
                self.uninitialized_vars = saved_uninit;
            }
            Stmt::If(i) => {
                let not_null_vars = Self::extract_not_null_vars(&i.test);
                let is_null_vars = Self::extract_is_null_vars(&i.test);
                if i.is_comptime {
                    let test = self.generate_expr(&i.test);
                    let old_moved = self.moved_vars.clone();
                    let old_borrows = self.var_borrow_sources.clone();
                    let outer_locals: HashSet<String> = self.locals.keys().cloned().collect();
                    self.write_to_case(&format!("if (comptime {}) {{", test));
                    self.indent();
                    let old_narrowed = self.narrowed_null_vars.clone();
                    self.narrowed_null_vars.extend(not_null_vars);
                    if let Stmt::Block(b) = &*i.cons {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&i.cons);
                    }
                    let moved_cons = self.moved_vars.clone();
                    self.moved_vars = old_moved.clone();
                    self.var_borrow_sources = old_borrows.clone();
                    self.narrowed_null_vars = old_narrowed.clone();
                    self.dedent();
                    let mut post_moved = old_moved;
                    if !Self::stmt_always_exits(&i.cons) {
                        for v in moved_cons {
                            if v == "this" || v == "_" || outer_locals.contains(&v) {
                                post_moved.insert(v);
                            }
                        }
                    }
                    if let Some(alt) = &i.alt {
                        self.write_to_case("} else {");
                        self.indent();
                        self.narrowed_null_vars.extend(is_null_vars);
                        if let Stmt::Block(b) = &**alt {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(alt);
                        }
                        if !Self::stmt_always_exits(alt) {
                            for v in self.moved_vars.iter() {
                                if v == "this" || v == "_" || outer_locals.contains(v) {
                                    post_moved.insert(v.clone());
                                }
                            }
                        }
                        self.narrowed_null_vars = old_narrowed;
                        self.dedent();
                    }
                    self.moved_vars = post_moved;
                    self.var_borrow_sources = old_borrows;
                    self.write_to_case("}");
                    return;
                }
                let test = if i.is_ptr_capture {
                    self.generate_lvalue_expr(&i.test)
                } else {
                    self.generate_expr(&i.test)
                };
                let old_uninit = self.uninitialized_vars.clone();
                let old_narrowed = self.narrowed_null_vars.clone();
                let old_moved = self.moved_vars.clone();
                let old_borrows = self.var_borrow_sources.clone();
                let outer_locals: HashSet<String> = self.locals.keys().cloned().collect();
                if test == "true" && i.capture.is_none() {
                    self.narrowed_null_vars.extend(not_null_vars);
                    self.generate_stmt(&i.cons);
                    self.narrowed_null_vars = old_narrowed;
                } else if test == "false" && i.capture.is_none() {
                    if let Some(alt) = &i.alt {
                        self.narrowed_null_vars.extend(is_null_vars);
                        self.generate_stmt(alt);
                        self.narrowed_null_vars = old_narrowed;
                    }
                } else {
                    let saved_drop_flags_if = self.drop_flag_vars.clone();
                    let (
                        saved_cap_local,
                        saved_cap_cp,
                        was_mut_loop,
                        saved_cap_rename,
                        saved_cap_borrow,
                        cap_raii_info,
                    ) = if let Some(cap) = &i.capture {
                        let raw_test_cp_ty = self.infer_cp_type(&i.test);
                        let test_cp_ty = raw_test_cp_ty.clone().map(|t| match t {
                            Type::BorrowType { inner, .. } => *inner,
                            other => other,
                        });
                        let unwrapped_ty = match &test_cp_ty {
                            Some(Type::Optional(inner)) => (**inner).clone(),
                            Some(Type::ErrorUnion(inner)) => (**inner).clone(),
                            Some(Type::ResultType { ok, .. }) => (**ok).clone(),
                            Some(other) => other.clone(),
                            None => Type::Any,
                        };
                        let (cap_needs_drop, cap_needs_err_drop) = self.capture_needs_raii_drop(
                            &i.test,
                            &cap.sym,
                            i.is_ptr_capture,
                            raw_test_cp_ty.as_ref(),
                            &unwrapped_ty,
                        );
                        let cap_needs_any_drop = cap_needs_drop || cap_needs_err_drop;
                        let prev_rename = self.local_renames.get(&cap.sym).cloned();
                        let cap_zig = if cap.sym == "_" {
                            "_".to_string()
                        } else {
                            self.bind_local_zig_name(&cap.sym)
                        };
                        self.var_scope_depth
                            .insert(cap.sym.clone(), self.current_scope_depth + 1);
                        self.block_locals.insert(cap.sym.clone());
                        let was_mut = if i.is_ptr_capture {
                            !self.mut_borrow_loop_vars.insert(cap.sym.clone())
                        } else {
                            false
                        };
                        let cap_raii = if cap_needs_any_drop {
                            let cap_tmp_id = self.lambda_counter;
                            self.lambda_counter += 1;
                            let cap_tmp = format!("__cp_cap_{}", cap_tmp_id);
                            self.write_to_case(&format!("if ({}) |{}| {{", test, cap_tmp));
                            Some((
                                cap.sym.clone(),
                                cap_zig,
                                Some(cap_tmp),
                                cap_needs_drop,
                                cap_needs_err_drop,
                            ))
                        } else {
                            let ptr_prefix = if i.is_ptr_capture { "*" } else { "" };
                            self.write_to_case(&format!(
                                "if ({}) |{}{}| {{",
                                test, ptr_prefix, cap_zig
                            ));
                            None
                        };
                        let zig_ty = if i.is_ptr_capture {
                            self.map_type(&Type::BorrowType {
                                is_mut: true,
                                inner: Box::new(unwrapped_ty.clone()),
                                lifetimes: vec![],
                            })
                        } else {
                            self.map_type(&unwrapped_ty)
                        };
                        let is_member_test = matches!(&i.test, Expr::Member(_));
                        let mut root_test_expr = &i.test;
                        while let Expr::Member(m) = root_test_expr {
                            root_test_expr = &m.obj;
                        }
                        let prev_borrow = if cap_needs_any_drop {
                            self.var_borrow_sources.remove(&cap.sym)
                        } else if let Expr::Ident(test_id) = root_test_expr {
                            if self.current_fn_params.contains(&test_id.sym) {
                                let cap_is_mut = i.is_ptr_capture
                                    || !matches!(
                                        unwrapped_ty,
                                        Type::BorrowType { is_mut: false, .. }
                                    );
                                let srcs = if is_member_test {
                                    vec![]
                                } else {
                                    vec![(test_id.sym.clone(), None)]
                                };
                                self.var_borrow_sources
                                    .insert(cap.sym.clone(), (srcs, cap_is_mut))
                            } else if !is_member_test {
                                if let Some((orig_srcs, orig_mut)) =
                                    self.var_borrow_sources.get(&test_id.sym).cloned()
                                {
                                    self.var_borrow_sources.insert(
                                        cap.sym.clone(),
                                        (orig_srcs, i.is_ptr_capture || orig_mut),
                                    )
                                } else {
                                    self.var_borrow_sources.get(&cap.sym).cloned()
                                }
                            } else {
                                self.var_borrow_sources.get(&cap.sym).cloned()
                            }
                        } else {
                            self.var_borrow_sources.get(&cap.sym).cloned()
                        };
                        let prev_cp = self.var_cp_types.insert(cap.sym.clone(), unwrapped_ty);
                        let prev_l = self.locals.insert(cap.sym.clone(), zig_ty);
                        (prev_l, prev_cp, was_mut, prev_rename, prev_borrow, cap_raii)
                    } else {
                        self.write_to_case(&format!("if ({}) {{", test));
                        (None, None, false, None, None, None)
                    };
                    self.indent();
                    if let Some((cap_sym, cap_zig, cap_tmp, needs_drop, needs_err_drop)) =
                        &cap_raii_info
                    {
                        self.emit_capture_raii_deinit(
                            cap_sym,
                            cap_zig,
                            cap_tmp.as_deref(),
                            *needs_drop,
                            *needs_err_drop,
                        );
                    } else if let Some(cap) = &i.capture {
                        let already_discarded = if let Stmt::Block(b) = &*i.cons {
                            b.body.iter().any(|st| {
                                matches!(
                                    st,
                                    Stmt::Expr(Expr::Bin(bin))
                                        if bin.op == BinaryOp::Assign
                                            && matches!(&*bin.left, Expr::Ident(l) if l.sym == "_")
                                            && matches!(&*bin.right, Expr::Ident(r) if r.sym == cap.sym)
                                )
                            })
                        } else {
                            false
                        };
                        if cap.sym != "_" && !already_discarded {
                            self.write_to_case(&format!(
                                "_ = &{};",
                                self.resolve_local_zig_name(&cap.sym)
                            ));
                        }
                    }
                    let saved_cons_scope = if !self.is_state_machine {
                        Some((
                            self.locals.clone(),
                            self.var_cp_types.clone(),
                            self.var_scope_depth.clone(),
                            self.const_vars.clone(),
                            self.block_locals.clone(),
                            self.local_renames.clone(),
                        ))
                    } else {
                        None
                    };
                    self.current_scope_depth += 1;
                    self.narrowed_null_vars.extend(not_null_vars);
                    let mut saved_cons_last_uses: Vec<(String, Option<usize>)> = Vec::new();
                    if !self.fast_borrow_path {
                        let scoped_cons_last_uses = self.compute_scoped_var_last_uses_in_branch(
                            &i.cons,
                            i.capture.as_ref().map(|c| c.sym.as_str()),
                            self.current_stmt_idx,
                        );
                        saved_cons_last_uses.reserve(scoped_cons_last_uses.len());
                        for (var_name, scoped_lu) in scoped_cons_last_uses {
                            let prev_lu = self.last_use_map.insert(var_name.clone(), scoped_lu);
                            saved_cons_last_uses.push((var_name, prev_lu));
                        }
                    }
                    if let Stmt::Block(b) = &*i.cons {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&i.cons);
                    }
                    for (var_name, prev_lu) in saved_cons_last_uses {
                        if let Some(lu) = prev_lu {
                            self.last_use_map.insert(var_name, lu);
                        } else {
                            self.last_use_map.remove(&var_name);
                        }
                    }
                    if let Some((l, v, d, c, bl, lr)) = saved_cons_scope {
                        self.locals = l;
                        self.var_cp_types = v;
                        self.var_scope_depth = d;
                        self.const_vars = c;
                        self.block_locals = bl;
                        self.local_renames = lr;
                    }
                    if let Some(cap) = &i.capture {
                        self.block_locals.remove(&cap.sym);
                        if i.is_ptr_capture && !was_mut_loop {
                            self.mut_borrow_loop_vars.remove(&cap.sym);
                        }
                        if let Some(prev) = saved_cap_local {
                            self.locals.insert(cap.sym.clone(), prev);
                        } else {
                            self.locals.remove(&cap.sym);
                        }
                        if let Some(prev_cp) = saved_cap_cp {
                            self.var_cp_types.insert(cap.sym.clone(), prev_cp);
                        } else {
                            self.var_cp_types.remove(&cap.sym);
                        }
                        if let Some(prev_r) = saved_cap_rename {
                            self.local_renames.insert(cap.sym.clone(), prev_r);
                        } else {
                            self.local_renames.remove(&cap.sym);
                        }
                        if let Some(prev_b) = saved_cap_borrow {
                            self.var_borrow_sources.insert(cap.sym.clone(), prev_b);
                        } else {
                            self.var_borrow_sources.remove(&cap.sym);
                        }
                    }
                    self.drop_flag_vars = saved_drop_flags_if.clone();
                    self.narrowed_null_vars = old_narrowed.clone();
                    self.current_scope_depth -= 1;
                    self.dedent();
                    let uninit_cons = self.uninitialized_vars.clone();
                    self.uninitialized_vars = old_uninit.clone();
                    let moved_cons = self.moved_vars.clone();
                    self.moved_vars = old_moved.clone();
                    self.var_borrow_sources = old_borrows.clone();
                    let mut post_moved = old_moved;
                    if !Self::stmt_always_exits(&i.cons) {
                        for v in moved_cons {
                            if v == "this" || v == "_" || outer_locals.contains(&v) {
                                post_moved.insert(v);
                            }
                        }
                    }

                    if let Some(alt) = &i.alt {
                        self.write_to_case("} else {");
                        self.indent();
                        let saved_alt_scope = if !self.is_state_machine {
                            Some((
                                self.locals.clone(),
                                self.var_cp_types.clone(),
                                self.var_scope_depth.clone(),
                                self.const_vars.clone(),
                                self.block_locals.clone(),
                                self.local_renames.clone(),
                            ))
                        } else {
                            None
                        };
                        self.current_scope_depth += 1;
                        self.narrowed_null_vars.extend(is_null_vars);
                        if let Stmt::Block(b) = &**alt {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(alt);
                        }
                        if let Some((l, v, d, c, bl, lr)) = saved_alt_scope {
                            self.locals = l;
                            self.var_cp_types = v;
                            self.var_scope_depth = d;
                            self.const_vars = c;
                            self.block_locals = bl;
                            self.local_renames = lr;
                        }
                        self.drop_flag_vars = saved_drop_flags_if;
                        self.narrowed_null_vars = old_narrowed;
                        self.current_scope_depth -= 1;
                        self.dedent();
                        if !Self::stmt_always_exits(alt) {
                            for v in self.moved_vars.iter() {
                                if v == "this" || v == "_" || outer_locals.contains(v) {
                                    post_moved.insert(v.clone());
                                }
                            }
                        }
                        let uninit_alt = self.uninitialized_vars.clone();
                        // Union of uninitialized variables
                        self.uninitialized_vars = uninit_cons;
                        self.uninitialized_vars.extend(uninit_alt);
                        self.write_to_case("}");
                    } else {
                        self.write_to_case("}");
                        // If there is no else, the var could remain uninitialized
                        let uninit_cons = self.uninitialized_vars.clone();
                        self.uninitialized_vars = old_uninit;
                        self.uninitialized_vars.extend(uninit_cons);
                    }
                    self.moved_vars = post_moved;
                    self.var_borrow_sources = old_borrows;
                }
            }
            Stmt::While(w) => {
                let not_null_vars = Self::extract_not_null_vars(&w.test);
                let test = if w.is_ptr_capture {
                    self.generate_lvalue_expr(&w.test)
                } else {
                    self.generate_expr(&w.test)
                };
                let cont_suffix = if let Some(c) = &w.continue_expr {
                    format!(" : ({})", self.generate_expr(c))
                } else {
                    String::new()
                };
                let old_uninit = self.uninitialized_vars.clone();
                let old_narrowed = self.narrowed_null_vars.clone();
                let lbl_prefix = if let Some(lbl) = &w.label {
                    format!("{}: ", lbl.sym)
                } else {
                    String::new()
                };
                let saved_drop_flags_while = self.drop_flag_vars.clone();
                let (saved_cap_local, saved_cap_cp, was_mut_loop, saved_cap_rename, cap_raii_info) =
                    if let Some(cap) = &w.capture {
                        let raw_test_cp_ty = self.infer_cp_type(&w.test);
                        let test_cp_ty = raw_test_cp_ty.clone().map(|t| match t {
                            Type::BorrowType { inner, .. } => *inner,
                            other => other,
                        });
                        let unwrapped_ty = match &test_cp_ty {
                            Some(Type::Optional(inner)) => (**inner).clone(),
                            Some(Type::ErrorUnion(inner)) => (**inner).clone(),
                            Some(Type::ResultType { ok, .. }) => (**ok).clone(),
                            Some(other) => other.clone(),
                            None => Type::Any,
                        };
                        let (cap_needs_drop, cap_needs_err_drop) = self.capture_needs_raii_drop(
                            &w.test,
                            &cap.sym,
                            w.is_ptr_capture,
                            raw_test_cp_ty.as_ref(),
                            &unwrapped_ty,
                        );
                        let cap_needs_any_drop = cap_needs_drop || cap_needs_err_drop;
                        let prev_rename = self.local_renames.get(&cap.sym).cloned();
                        let cap_zig = if cap.sym == "_" {
                            "_".to_string()
                        } else {
                            self.bind_local_zig_name(&cap.sym)
                        };
                        self.var_scope_depth
                            .insert(cap.sym.clone(), self.current_scope_depth + 1);
                        self.block_locals.insert(cap.sym.clone());
                        let was_mut = if w.is_ptr_capture {
                            !self.mut_borrow_loop_vars.insert(cap.sym.clone())
                        } else {
                            false
                        };
                        let inline_prefix = if w.is_inline { "inline " } else { "" };
                        let cap_raii = if cap_needs_any_drop && w.continue_expr.is_none() {
                            let cap_tmp_id = self.lambda_counter;
                            self.lambda_counter += 1;
                            let cap_tmp = format!("__cp_cap_{}", cap_tmp_id);
                            self.write_to_case(&format!(
                                "{}{}while ({}) |{}|{} {{",
                                lbl_prefix, inline_prefix, test, cap_tmp, cont_suffix
                            ));
                            Some((
                                cap.sym.clone(),
                                cap_zig,
                                Some(cap_tmp),
                                cap_needs_drop,
                                cap_needs_err_drop,
                            ))
                        } else if cap_needs_any_drop {
                            self.write_to_case(&format!(
                                "{}{}while ({}) |{}|{} {{",
                                lbl_prefix, inline_prefix, test, cap_zig, cont_suffix
                            ));
                            Some((
                                cap.sym.clone(),
                                cap_zig,
                                None,
                                cap_needs_drop,
                                cap_needs_err_drop,
                            ))
                        } else {
                            let ptr_prefix = if w.is_ptr_capture { "*" } else { "" };
                            self.write_to_case(&format!(
                                "{}{}while ({}) |{}{}|{} {{",
                                lbl_prefix, inline_prefix, test, ptr_prefix, cap_zig, cont_suffix
                            ));
                            None
                        };
                        let zig_ty = if w.is_ptr_capture {
                            self.map_type(&Type::BorrowType {
                                is_mut: true,
                                inner: Box::new(unwrapped_ty.clone()),
                                lifetimes: vec![],
                            })
                        } else {
                            self.map_type(&unwrapped_ty)
                        };
                        let prev_cp = self.var_cp_types.insert(cap.sym.clone(), unwrapped_ty);
                        let prev_l = self.locals.insert(cap.sym.clone(), zig_ty);
                        (prev_l, prev_cp, was_mut, prev_rename, cap_raii)
                    } else {
                        let inline_prefix = if w.is_inline { "inline " } else { "" };
                        self.write_to_case(&format!(
                            "{}{}while ({}){} {{",
                            lbl_prefix, inline_prefix, test, cont_suffix
                        ));
                        (None, None, false, None, None)
                    };
                self.indent();
                if let Some((cap_sym, cap_zig, cap_tmp, needs_drop, needs_err_drop)) =
                    &cap_raii_info
                {
                    if cap_tmp.is_none() {
                        let cap_used = if self.fast_borrow_path {
                            self.fast_used_idents.contains(cap_sym)
                        } else {
                            self.last_use_map.contains_key(cap_sym)
                        };
                        if cap_sym != "_" && !cap_used {
                            self.write_to_case(&format!("_ = &{};", cap_zig));
                        }
                    }
                    self.emit_capture_raii_deinit(
                        cap_sym,
                        cap_zig,
                        cap_tmp.as_deref(),
                        *needs_drop,
                        *needs_err_drop,
                    );
                } else if let Some(cap) = &w.capture {
                    let cap_used = if self.fast_borrow_path {
                        self.fast_used_idents.contains(&cap.sym)
                    } else {
                        self.last_use_map.contains_key(&cap.sym)
                    };
                    if cap.sym != "_" && !cap_used {
                        self.write_to_case(&format!(
                            "_ = &{};",
                            self.resolve_local_zig_name(&cap.sym)
                        ));
                    }
                }
                let saved_while_scope = if !self.is_state_machine {
                    Some((
                        self.locals.clone(),
                        self.var_cp_types.clone(),
                        self.var_scope_depth.clone(),
                        self.const_vars.clone(),
                        self.block_locals.clone(),
                        self.local_renames.clone(),
                    ))
                } else {
                    None
                };
                self.current_scope_depth += 1;
                self.narrowed_null_vars.extend(not_null_vars);
                if let Stmt::Block(b) = &*w.body {
                    for s in &b.body {
                        self.generate_stmt(s);
                    }
                } else {
                    self.generate_stmt(&w.body);
                }
                if let Some((l, v, d, c, bl, lr)) = saved_while_scope {
                    self.locals = l;
                    self.var_cp_types = v;
                    self.var_scope_depth = d;
                    self.const_vars = c;
                    self.block_locals = bl;
                    self.local_renames = lr;
                }
                if let Some(cap) = &w.capture {
                    self.block_locals.remove(&cap.sym);
                    if w.is_ptr_capture && !was_mut_loop {
                        self.mut_borrow_loop_vars.remove(&cap.sym);
                    }
                    if let Some(prev) = saved_cap_local {
                        self.locals.insert(cap.sym.clone(), prev);
                    } else {
                        self.locals.remove(&cap.sym);
                    }
                    if let Some(prev_cp) = saved_cap_cp {
                        self.var_cp_types.insert(cap.sym.clone(), prev_cp);
                    } else {
                        self.var_cp_types.remove(&cap.sym);
                    }
                    if let Some(prev_r) = saved_cap_rename {
                        self.local_renames.insert(cap.sym.clone(), prev_r);
                    } else {
                        self.local_renames.remove(&cap.sym);
                    }
                }
                self.drop_flag_vars = saved_drop_flags_while;
                self.narrowed_null_vars = old_narrowed;
                self.current_scope_depth -= 1;
                self.dedent();
                self.write_to_case("}");
                // The loop might not execute, so variables could remain uninitialized
                let uninit_body = self.uninitialized_vars.clone();
                self.uninitialized_vars = old_uninit;
                self.uninitialized_vars.extend(uninit_body);
            }
            Stmt::For(f) => {
                let lbl_prefix = if let Some(lbl) = &f.label {
                    format!("{}: ", lbl.sym)
                } else {
                    String::new()
                };
                if let Some(raw) = &f.raw_header {
                    let pat_str = match &f.pat {
                        Pattern::Ident(id) => {
                            if f.mode == IterMode::MutBorrow {
                                format!("*{}", id.sym)
                            } else {
                                id.sym.clone()
                            }
                        }
                        Pattern::Tuple(pats) => {
                            let s: Vec<String> = pats
                                .iter()
                                .enumerate()
                                .map(|(idx, p)| match p {
                                    Pattern::Ident(id) => {
                                        if idx == 0 && f.mode == IterMode::MutBorrow {
                                            format!("*{}", id.sym)
                                        } else {
                                            id.sym.clone()
                                        }
                                    }
                                    _ => "item".to_string(),
                                })
                                .collect();
                            s.join(", ")
                        }
                        _ => "item".to_string(),
                    };
                    let inline_prefix = if f.is_comptime { "inline " } else { "" };
                    self.write_to_case(&format!(
                        "{}{}for ({}) |{}| {{",
                        lbl_prefix, inline_prefix, raw, pat_str
                    ));
                    self.indent();
                    if let Pattern::Tuple(pats) = &f.pat {
                        for p in pats {
                            if let Pattern::Ident(id) = p {
                                if id.sym != "_" {
                                    self.write_to_case(&format!("_ = &{};", id.sym));
                                }
                            }
                        }
                    } else if let Pattern::Ident(id) = &f.pat {
                        for part in id.sym.split(',') {
                            let clean_id = part.trim().trim_start_matches('*');
                            if !clean_id.is_empty() && clean_id != "_" {
                                self.write_to_case(&format!("_ = &{};", clean_id));
                            }
                        }
                    }
                    if let Stmt::Block(b) = &*f.body {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&f.body);
                    }
                    self.dedent();
                    self.write_to_case("}");
                    return;
                }
                if f.is_comptime {
                    if let Expr::Range {
                        start,
                        end,
                        inclusive,
                        ..
                    } = &f.expr
                    {
                        let start_code = self.generate_expr(start);
                        let end_code = self.generate_expr(end);
                        let bound_id = match &f.pat {
                            Pattern::Ident(id) => id.sym.clone(),
                            Pattern::Wildcard => "_".to_string(),
                            _ => "i".to_string(),
                        };
                        let range_end = if *inclusive {
                            format!("({} + 1)", end_code)
                        } else {
                            end_code
                        };
                        self.write_to_case(&format!(
                            "{}inline for ({}..{}) |{}| {{",
                            lbl_prefix, start_code, range_end, bound_id
                        ));
                        self.indent();
                        if let Stmt::Block(b) = &*f.body {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(&f.body);
                        }
                        self.dedent();
                        self.write_to_case("}");
                        return;
                    } else {
                        let coll_code = self.generate_expr(&f.expr);
                        let bound_id = match &f.pat {
                            Pattern::Ident(id) => id.sym.clone(),
                            Pattern::Wildcard => "_".to_string(),
                            _ => "item".to_string(),
                        };
                        self.write_to_case(&format!(
                            "{}inline for ({}) |{}| {{",
                            lbl_prefix, coll_code, bound_id
                        ));
                        self.indent();
                        if let Stmt::Block(b) = &*f.body {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(&f.body);
                        }
                        self.dedent();
                        self.write_to_case("}");
                        return;
                    }
                }
                let tmp_id = self.tmp_counter;
                self.tmp_counter += 1;
                let old_uninit = self.uninitialized_vars.clone();

                if let Expr::Range {
                    start,
                    end,
                    inclusive,
                    ..
                } = &f.expr
                {
                    let start_code = self.generate_expr(start);
                    let end_code = self.generate_expr(end);
                    let op = if *inclusive { "<=" } else { "<" };

                    let old_range_locals = self.locals.clone();
                    let old_range_block_locals = self.block_locals.clone();
                    let old_range_cp_types = self.var_cp_types.clone();
                    let old_range_scope_depth = self.var_scope_depth.clone();
                    let old_range_const_vars = self.const_vars.clone();
                    let old_range_renames = self.local_renames.clone();
                    let loop_cp_ty = self.infer_range_loop_type(start, end);
                    let loop_zig_ty = self.map_type(&loop_cp_ty);
                    match &f.pat {
                        Pattern::Wildcard => {
                            let zig_id = format!("__cp_unused_idx_{}", tmp_id);
                            self.write_to_case("{");
                            self.indent();
                            self.write_to_case(&format!(
                                "var {}: {} = {};",
                                zig_id, loop_zig_ty, start_code
                            ));
                            self.write_to_case(&format!("_ = &{};", zig_id));
                            self.write_to_case(&format!("const __end_{} = {};", tmp_id, end_code));
                            self.write_to_case(&format!(
                                "{}while ({} {} __end_{}) : ({} += 1) {{",
                                lbl_prefix, zig_id, op, tmp_id, zig_id
                            ));
                        }
                        Pattern::Ident(id) if id.sym == "_" => {
                            let zig_id = format!("__cp_unused_idx_{}", tmp_id);
                            self.write_to_case("{");
                            self.indent();
                            self.write_to_case(&format!(
                                "var {}: {} = {};",
                                zig_id, loop_zig_ty, start_code
                            ));
                            self.write_to_case(&format!("_ = &{};", zig_id));
                            self.write_to_case(&format!("const __end_{} = {};", tmp_id, end_code));
                            self.write_to_case(&format!(
                                "{}while ({} {} __end_{}) : ({} += 1) {{",
                                lbl_prefix, zig_id, op, tmp_id, zig_id
                            ));
                        }
                        Pattern::Ident(id) => {
                            let zig_id = self.bind_local_zig_name(&id.sym);
                            self.var_scope_depth
                                .insert(id.sym.clone(), self.current_scope_depth);
                            self.locals.insert(id.sym.clone(), loop_zig_ty.clone());
                            self.block_locals.insert(id.sym.clone());
                            self.var_cp_types.insert(id.sym.clone(), loop_cp_ty);
                            self.write_to_case("{");
                            self.indent();
                            self.write_to_case(&format!(
                                "var {}: {} = {};",
                                zig_id, loop_zig_ty, start_code
                            ));
                            self.write_to_case(&format!("_ = &{};", zig_id));
                            self.write_to_case(&format!("const __end_{} = {};", tmp_id, end_code));
                            self.write_to_case(&format!(
                                "{}while ({} {} __end_{}) : ({} += 1) {{",
                                lbl_prefix, zig_id, op, tmp_id, zig_id
                            ));
                        }
                        _ => {
                            panic!("CP Compile Error: Range loop only supports identifier pattern");
                        }
                    }

                    self.indent();
                    self.current_scope_depth += 1;
                    if let Stmt::Block(b) = &*f.body {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&f.body);
                    }
                    self.locals = old_range_locals;
                    self.block_locals = old_range_block_locals;
                    self.local_renames = old_range_renames;
                    if !self.is_state_machine {
                        self.var_cp_types = old_range_cp_types;
                        self.var_scope_depth = old_range_scope_depth;
                        self.const_vars = old_range_const_vars;
                    }
                    self.current_scope_depth -= 1;
                    self.dedent();
                    self.write_to_case("}");
                    self.dedent();
                    self.write_to_case("}");
                    let uninit_body = self.uninitialized_vars.clone();
                    self.uninitialized_vars = old_uninit;
                    self.uninitialized_vars.extend(uninit_body);
                    return;
                }

                match f.mode {
                    IterMode::MutBorrow => {
                        self.check_mutation_allowed(&f.expr, "mutable 'for *' iteration");
                    }
                    IterMode::Borrow => {
                        self.check_read_allowed(&f.expr);
                    }
                    IterMode::Move => {
                        if let Expr::Ident(coll_id) = &f.expr {
                            self.check_active_borrows_before_move(&coll_id.sym);
                        }
                    }
                }
                let expr_code = self.generate_expr(&f.expr);
                let old_mut_loop_vars = self.mut_borrow_loop_vars.clone();
                let old_loop_locals = self.locals.clone();
                let old_loop_block_locals = self.block_locals.clone();
                let old_loop_cp_types = self.var_cp_types.clone();
                let old_loop_scope_depth = self.var_scope_depth.clone();
                let old_loop_const_vars = self.const_vars.clone();
                let old_loop_renames = self.local_renames.clone();
                let old_loop_borrowed_containers = self.loop_borrowed_containers.clone();
                if f.mode != IterMode::Move {
                    if let Expr::Ident(coll_id) = &f.expr {
                        self.loop_borrowed_containers.insert(coll_id.sym.clone());
                        if let Some((srcs, _)) = self.var_borrow_sources.get(&coll_id.sym) {
                            for (s, _) in srcs.clone() {
                                self.loop_borrowed_containers.insert(s);
                            }
                        }
                    }
                }

                // Iterator Stream Path (if target type implements a `next()` method)
                let expr_ty = self.infer_cp_type(&f.expr);
                let clean_type_name = expr_ty.as_ref().and_then(|t| match t {
                    Type::Ref(id) => Some(id.sym.clone()),
                    Type::BorrowType { inner, .. } => match &**inner {
                        Type::Ref(id) => Some(id.sym.clone()),
                        _ => None,
                    },
                    _ => None,
                });
                let is_builtin_container_stream = matches!(
                    clean_type_name.as_deref(),
                    Some("VecDeque" | "BinaryHeap" | "BTreeMap" | "BTreeSet")
                );
                let has_next_method = clean_type_name
                    .as_ref()
                    .and_then(|c_name| self.lookup_method(c_name, "next"));

                if has_next_method.is_some() || is_builtin_container_stream {
                    let ret_ty_opt = has_next_method.and_then(|(_, r, _)| r);
                    let iter_var = if matches!(f.expr, Expr::Ident(_)) {
                        expr_code.clone()
                    } else {
                        let tmp_name = format!("__iter_{}", tmp_id);
                        self.write_to_case(&format!("var {} = {};", tmp_name, expr_code));
                        tmp_name
                    };
                    let item_ty = match ret_ty_opt {
                        Some(Type::Optional(inner)) => *inner,
                        Some(other) => other,
                        None => Type::Any,
                    };

                    if matches!(&f.pat, Pattern::Wildcard)
                        || matches!(&f.pat, Pattern::Ident(id) if id.sym == "_")
                    {
                        self.write_to_case(&format!(
                            "{}while ({}.next()) |_| {{",
                            lbl_prefix, iter_var
                        ));
                        self.indent();
                        self.current_scope_depth += 1;
                        if let Stmt::Block(b) = &*f.body {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(&f.body);
                        }
                        self.locals = old_loop_locals;
                        self.block_locals = old_loop_block_locals;
                        self.local_renames = old_loop_renames;
                        if !self.is_state_machine {
                            self.var_cp_types = old_loop_cp_types;
                            self.var_scope_depth = old_loop_scope_depth;
                            self.const_vars = old_loop_const_vars;
                        }
                        self.mut_borrow_loop_vars = old_mut_loop_vars;
                        self.loop_borrowed_containers = old_loop_borrowed_containers;
                        self.current_scope_depth -= 1;
                        self.dedent();
                        self.write_to_case("}");
                        let uninit_body = self.uninitialized_vars.clone();
                        self.uninitialized_vars = old_uninit;
                        self.uninitialized_vars.extend(uninit_body);
                        return;
                    } else if let Pattern::Ident(id) = &f.pat {
                        self.var_scope_depth
                            .insert(id.sym.clone(), self.current_scope_depth);
                        self.locals.insert(id.sym.clone(), "anytype".to_string());
                        self.block_locals.insert(id.sym.clone());
                        self.var_cp_types.insert(id.sym.clone(), item_ty);
                        let esc_id = self.bind_local_zig_name(&id.sym);
                        self.write_to_case(&format!(
                            "{}while ({}.next()) |{}| {{",
                            lbl_prefix, iter_var, esc_id
                        ));
                        self.indent();
                        self.current_scope_depth += 1;
                        self.write_to_case(&format!("_ = &{};", esc_id));
                        if let Stmt::Block(b) = &*f.body {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(&f.body);
                        }
                        self.locals = old_loop_locals;
                        self.block_locals = old_loop_block_locals;
                        self.local_renames = old_loop_renames;
                        if !self.is_state_machine {
                            self.var_cp_types = old_loop_cp_types;
                            self.var_scope_depth = old_loop_scope_depth;
                            self.const_vars = old_loop_const_vars;
                        }
                        self.mut_borrow_loop_vars = old_mut_loop_vars;
                        self.loop_borrowed_containers = old_loop_borrowed_containers;
                        self.current_scope_depth -= 1;
                        self.dedent();
                        self.write_to_case("}");
                        let uninit_body = self.uninitialized_vars.clone();
                        self.uninitialized_vars = old_uninit;
                        self.uninitialized_vars.extend(uninit_body);
                        return;
                    } else {
                        let item_var = format!("__item_{}", tmp_id);
                        self.write_to_case(&format!(
                            "{}while ({}.next()) |{}| {{",
                            lbl_prefix, iter_var, item_var
                        ));
                        self.indent();
                        self.current_scope_depth += 1;
                        match &f.pat {
                            Pattern::Tuple(elems) => {
                                let rest_pos =
                                    elems.iter().position(|p| matches!(p, Pattern::Rest(_)));
                                for (idx, p) in elems.iter().enumerate() {
                                    if let Pattern::Ident(id) = p {
                                        if id.sym == "_" {
                                            continue;
                                        }
                                        self.var_scope_depth
                                            .insert(id.sym.clone(), self.current_scope_depth);
                                        self.locals.insert(id.sym.clone(), "anytype".to_string());
                                        self.block_locals.insert(id.sym.clone());
                                        let val_expr = if let Some(r_idx) = rest_pos {
                                            if idx > r_idx {
                                                let offset_from_end = elems.len() - idx;
                                                format!(
                                                    "cp_unpack_elem_from_end({}, {})",
                                                    item_var, offset_from_end
                                                )
                                            } else if idx < r_idx {
                                                format!("cp_unpack_elem({}, {})", item_var, idx)
                                            } else {
                                                let left_count = r_idx;
                                                let right_count = elems.len() - 1 - r_idx;
                                                format!(
                                                    "cp_unpack_rest({}, {}, {})",
                                                    item_var, left_count, right_count
                                                )
                                            }
                                        } else {
                                            format!("cp_unpack_elem({}, {})", item_var, idx)
                                        };
                                        let zig_id = self.bind_local_zig_name(&id.sym);
                                        self.write_to_case(&format!(
                                            "const {} = {};",
                                            zig_id, val_expr
                                        ));
                                        self.write_to_case(&format!("_ = &{};", zig_id));
                                    }
                                }
                            }
                            _ => {}
                        }
                        if let Stmt::Block(b) = &*f.body {
                            for s in &b.body {
                                self.generate_stmt(s);
                            }
                        } else {
                            self.generate_stmt(&f.body);
                        }
                        self.locals = old_loop_locals;
                        self.block_locals = old_loop_block_locals;
                        self.local_renames = old_loop_renames;
                        if !self.is_state_machine {
                            self.var_cp_types = old_loop_cp_types;
                            self.var_scope_depth = old_loop_scope_depth;
                            self.const_vars = old_loop_const_vars;
                        }
                        self.mut_borrow_loop_vars = old_mut_loop_vars;
                        self.loop_borrowed_containers = old_loop_borrowed_containers;
                        self.current_scope_depth -= 1;
                        self.dedent();
                        self.write_to_case("}");
                        let uninit_body = self.uninitialized_vars.clone();
                        self.uninitialized_vars = old_uninit;
                        self.uninitialized_vars.extend(uninit_body);
                        return;
                    }
                }

                let is_native_slice = f.is_comptime
                    || expr_code.ends_with(".items")
                    || expr_code.ends_with(".values()");
                let (for_target, ptr_star) = match f.mode {
                    IterMode::MutBorrow => {
                        if is_native_slice {
                            (expr_code.clone(), "*")
                        } else {
                            (format!("cp_mut_slice(&{})", expr_code), "*")
                        }
                    }
                    IterMode::Borrow => {
                        if is_native_slice {
                            (expr_code.clone(), "")
                        } else {
                            (format!("cp_iter_slice({})", expr_code), "")
                        }
                    }
                    IterMode::Move => {
                        if let Expr::Ident(coll_id) = &f.expr {
                            self.moved_vars.insert(coll_id.sym.clone());
                            if !self.is_state_machine && self.drop_flag_vars.contains(&coll_id.sym)
                            {
                                self.write_to_case(&format!("__{}_moved = true;", coll_id.sym));
                            }
                        }
                        if is_native_slice {
                            (expr_code.clone(), "")
                        } else {
                            (format!("cp_iter_slice({})", expr_code), "")
                        }
                    }
                };

                let inline_prefix = if f.is_comptime { "inline " } else { "" };

                if matches!(&f.pat, Pattern::Wildcard)
                    || matches!(&f.pat, Pattern::Ident(id) if id.sym == "_")
                {
                    self.write_to_case(&format!(
                        "{}{}for ({}) |_| {{",
                        lbl_prefix, inline_prefix, for_target
                    ));
                    self.indent();
                    self.current_scope_depth += 1;
                } else if let Pattern::Ident(id) = &f.pat {
                    self.var_scope_depth
                        .insert(id.sym.clone(), self.current_scope_depth);
                    self.locals.insert(id.sym.clone(), "anytype".to_string());
                    self.block_locals.insert(id.sym.clone());
                    if f.mode == IterMode::MutBorrow {
                        self.mut_borrow_loop_vars.insert(id.sym.clone());
                    }
                    if let Some(ty) = self.infer_cp_type(&f.expr) {
                        let base_ty = match ty {
                            Type::BorrowType { inner, .. } => *inner,
                            other => other,
                        };
                        if let Type::Array(inner) = base_ty {
                            self.var_cp_types.insert(id.sym.clone(), *inner);
                        }
                    }
                    let esc_id = self.bind_local_zig_name(&id.sym);
                    self.write_to_case(&format!(
                        "{}{}for ({}) |{}{}| {{",
                        lbl_prefix, inline_prefix, for_target, ptr_star, esc_id
                    ));
                    self.indent();
                    self.current_scope_depth += 1;
                    self.write_to_case(&format!("_ = &{};", esc_id));
                    if f.mode == IterMode::Move {
                        self.drop_flag_vars.insert(id.sym.clone());
                        self.write_to_case(&format!(
                            "var __{0}_moved = false; _ = &__{0}_moved;",
                            id.sym
                        ));
                        let drop_body = Self::build_drop_call_snippet(&esc_id);
                        self.write_to_case(&format!(
                            "defer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                            id.sym, drop_body
                        ));
                    }
                } else {
                    let item_var = format!("__item_{}", tmp_id);
                    self.write_to_case(&format!(
                        "{}{}for ({}) |{}{}| {{",
                        lbl_prefix, inline_prefix, for_target, ptr_star, item_var
                    ));
                    self.indent();
                    self.current_scope_depth += 1;

                    match &f.pat {
                        Pattern::Tuple(elems) => {
                            let rest_pos = elems.iter().position(|p| matches!(p, Pattern::Rest(_)));
                            for (idx, p) in elems.iter().enumerate() {
                                match p {
                                    Pattern::Ident(id) => {
                                        if id.sym == "_" {
                                            continue;
                                        }
                                        self.var_scope_depth
                                            .insert(id.sym.clone(), self.current_scope_depth);
                                        self.locals.insert(id.sym.clone(), "anytype".to_string());
                                        self.block_locals.insert(id.sym.clone());
                                        if f.mode == IterMode::MutBorrow {
                                            self.mut_borrow_loop_vars.insert(id.sym.clone());
                                        }
                                        let val_expr = if let Some(r_idx) = rest_pos {
                                            if idx > r_idx {
                                                let offset_from_end = elems.len() - idx;
                                                format!(
                                                    "cp_unpack_tail({}, {})",
                                                    item_var, offset_from_end
                                                )
                                            } else {
                                                format!("(if (comptime (@typeInfo(@TypeOf({0})) == .pointer and @hasField(@typeInfo(@TypeOf({0})).pointer.child, \"key\")) or (!(@typeInfo(@TypeOf({0})) == .pointer) and @hasField(@TypeOf({0}), \"key\"))) (if ({1} == 0) {0}.key else {0}.value) else cp_unpack_elem({0}, {1}))", item_var, idx)
                                            }
                                        } else {
                                            format!("(if (comptime (@typeInfo(@TypeOf({0})) == .pointer and @hasField(@typeInfo(@TypeOf({0})).pointer.child, \"key\")) or (!(@typeInfo(@TypeOf({0})) == .pointer) and @hasField(@TypeOf({0}), \"key\"))) (if ({1} == 0) {0}.key else {0}.value) else cp_unpack_elem({0}, {1}))", item_var, idx)
                                        };
                                        let zig_id = self.bind_local_zig_name(&id.sym);
                                        self.write_to_case(&format!(
                                            "const {} = {}; _ = &{};",
                                            zig_id, val_expr, zig_id
                                        ));
                                    }
                                    Pattern::Rest(inner) => {
                                        if let Pattern::Ident(id) = &**inner {
                                            self.var_scope_depth
                                                .insert(id.sym.clone(), self.current_scope_depth);
                                            let suffix_len = elems.len() - 1 - idx;
                                            let val_expr = format!(
                                                "cp_unpack_slice({}, {}, {})",
                                                item_var, idx, suffix_len
                                            );
                                            let zig_id = self.bind_local_zig_name(&id.sym);
                                            self.write_to_case(&format!(
                                                "const {} = {}; _ = &{};",
                                                zig_id, val_expr, zig_id
                                            ));
                                        }
                                    }
                                    _ => {}
                                }
                            }
                        }
                        Pattern::Object(props) => {
                            let non_rest_keys: HashSet<String> = props
                                .iter()
                                .filter(|p| !p.is_rest)
                                .map(|p| p.key.sym.clone())
                                .collect();

                            for prop in props {
                                if prop.is_rest {
                                    if prop.key.sym == "*"
                                        || matches!(prop.val, Some(Pattern::Wildcard))
                                    {
                                        continue;
                                    }
                                    let bound_name = prop.key.sym.clone();
                                    self.var_scope_depth
                                        .insert(bound_name.clone(), self.current_scope_depth);
                                    if !self.is_state_machine {
                                        self.locals
                                            .entry(bound_name.clone())
                                            .or_insert_with(|| "anytype".to_string());
                                    }
                                    let coll_ty = self.infer_cp_type(&f.expr);
                                    let remaining_fields = match coll_ty {
                                        Some(Type::Array(inner)) => match *inner {
                                            Type::Object(fields) => fields
                                                .iter()
                                                .filter(|f| !non_rest_keys.contains(&f.ident.sym))
                                                .cloned()
                                                .collect::<Vec<_>>(),
                                            _ => vec![],
                                        },
                                        _ => vec![],
                                    };
                                    let rhs = if remaining_fields.is_empty() {
                                        ".{}".to_string()
                                    } else {
                                        let inits: Vec<String> = remaining_fields
                                            .iter()
                                            .map(|f| {
                                                format!(
                                                    ".{} = {}.{}",
                                                    f.ident.sym, item_var, f.ident.sym
                                                )
                                            })
                                            .collect();
                                        format!(".{{ {} }}", inits.join(", "))
                                    };
                                    let zig_bound = self.bind_local_zig_name(&bound_name);
                                    self.write_to_case(&format!(
                                        "const {} = {}; _ = &{};",
                                        zig_bound, rhs, zig_bound
                                    ));
                                    continue;
                                }

                                if matches!(prop.val, Some(Pattern::Wildcard)) {
                                    continue;
                                }
                                let bound_name = if let Some(Pattern::Ident(id)) = &prop.val {
                                    id.sym.clone()
                                } else {
                                    prop.key.sym.clone()
                                };
                                self.var_scope_depth
                                    .insert(bound_name.clone(), self.current_scope_depth);
                                self.locals
                                    .insert(bound_name.clone(), "anytype".to_string());
                                self.block_locals.insert(bound_name.clone());
                                if f.mode == IterMode::MutBorrow {
                                    self.mut_borrow_loop_vars.insert(bound_name.clone());
                                }
                                let zig_bound = self.bind_local_zig_name(&bound_name);
                                self.write_to_case(&format!(
                                    "const {} = {}.{}; _ = &{};",
                                    zig_bound, item_var, prop.key.sym, zig_bound
                                ));
                            }
                        }
                        _ => {}
                    }
                }

                if let Stmt::Block(b) = &*f.body {
                    for s in &b.body {
                        self.generate_stmt(s);
                    }
                } else {
                    self.generate_stmt(&f.body);
                }

                self.locals = old_loop_locals;
                self.block_locals = old_loop_block_locals;
                self.local_renames = old_loop_renames;
                if !self.is_state_machine {
                    self.var_cp_types = old_loop_cp_types;
                    self.var_scope_depth = old_loop_scope_depth;
                    self.const_vars = old_loop_const_vars;
                }
                self.mut_borrow_loop_vars = old_mut_loop_vars;
                self.loop_borrowed_containers = old_loop_borrowed_containers;
                self.current_scope_depth -= 1;
                self.dedent();
                self.write_to_case("}");
                let uninit_body = self.uninitialized_vars.clone();
                self.uninitialized_vars = old_uninit;
                self.uninitialized_vars.extend(uninit_body);
            }
            Stmt::Return(ret) => {
                if let Some(blk_lbl) = self.inline_closure_blk.clone() {
                    if let Some(arg) = &ret.arg {
                        let e = self.generate_expr(arg);
                        self.write_to_case(&format!("break :{} {};", blk_lbl, e));
                    } else {
                        self.write_to_case(&format!("break :{} {{}};", blk_lbl));
                    }
                    return;
                }
                if let Some(arg) = &ret.arg {
                    let is_null_ret = matches!(arg, Expr::Lit(Lit::Null))
                        || matches!(arg, Expr::Ident(id) if id.sym == "null");
                    if is_null_ret {
                        let allows_null = match &self.current_fn_ret_ty {
                            Some(Type::Optional(_)) => true,
                            Some(Type::ResultType { ok, .. }) => matches!(&**ok, Type::Optional(_)),
                            Some(Type::ErrorUnion(inner)) => matches!(&**inner, Type::Optional(_)),
                            Some(Type::Ref(id))
                                if id.sym == "JsVal"
                                    || id.sym.contains('?')
                                    || id.sym.starts_with("switch") =>
                            {
                                true
                            }
                            None => true,
                            _ => false,
                        };
                        if !allows_null {
                            let slice_opt_hint = match &self.current_fn_ret_ty {
                                Some(crate::ast::Type::Array(inner))
                                    if matches!(inner.as_ref(), crate::ast::Type::Optional(_)) =>
                                {
                                    "\n  = help: in CP, '[]T?' parses as a slice of optional elements; wrap the slice in parentheses for an optional slice: '([]T)?'"
                                }
                                _ => "\n  = help: append '?' to the return type to make it optional (e.g., ': T?' or ': ([]u8)?')",
                            };
                            panic!(
                                "CP Compile Error: Cannot return 'null' from function '{}' whose return type is not optional 'T?' (actual ret ty: {:?}){}",
                                self.current_fn_zig_name, self.current_fn_ret_ty, slice_opt_hint
                            );
                        }
                    }

                    // Check for dangling local reference return or ref struct escape!
                    let (borrow_sources, _, is_ref_st) = self.extract_expr_borrow_info(arg);
                    for (src, _) in &borrow_sources {
                        if self.local_trampolines.contains(src)
                            || self.globals.contains(src)
                            || self.global_var_types.contains_key(src)
                            || self.is_static_class_field(src)
                            || (!self.locals.contains_key(src)
                                && (self.class_defs.contains_key(src)
                                    || self.enum_defs.contains_key(src)
                                    || self.type_aliases.contains_key(src)
                                    || self.fn_sigs.contains_key(src)
                                    || Self::is_builtin_type_name(src)))
                        {
                            continue;
                        }
                        let ret_err_span = {
                            let sp = arg.span();
                            if sp.start != 0 || sp.end != 0 {
                                sp
                            } else {
                                ret.span
                            }
                        };
                        let ret_span_prefix = if ret_err_span.start != 0 || ret_err_span.end != 0 {
                            format!(" [@span:{}..{}]: ", ret_err_span.start, ret_err_span.end)
                        } else {
                            ": ".to_string()
                        };
                        if !self.current_fn_params.contains(src) {
                            if is_ref_st {
                                panic!(
                                    "CP Compile Error{}Cannot return stack-bound ref struct borrowing local variable '{}'",
                                    ret_span_prefix, src
                                );
                            } else {
                                panic!(
                                    "CP Compile Error{}Cannot return reference to local variable '{}'",
                                    ret_span_prefix, src
                                );
                            }
                        }
                        if let Some(Type::BorrowType { lifetimes, .. }) = &self.current_fn_ret_ty {
                            if !lifetimes.is_empty() {
                                let matches_lt = if src == "this" || src == "_" {
                                    lifetimes.iter().any(|l| l == "this" || l == "_")
                                } else {
                                    lifetimes.contains(src)
                                };
                                if !matches_lt {
                                    panic!(
                                        "CP Compile Error{}Returned reference borrows from '{}', which does not match lifetime annotation '&{}'",
                                        ret_span_prefix,
                                        src,
                                        lifetimes.join(" | ")
                                    );
                                }
                            }
                        }
                    }
                    if is_ref_st && borrow_sources.is_empty() {
                        let ret_err_span = {
                            let sp = arg.span();
                            if sp.start != 0 || sp.end != 0 {
                                sp
                            } else {
                                ret.span
                            }
                        };
                        let ret_span_prefix = if ret_err_span.start != 0 || ret_err_span.end != 0 {
                            format!(" [@span:{}..{}]: ", ret_err_span.start, ret_err_span.end)
                        } else {
                            ": ".to_string()
                        };
                        panic!(
                            "CP Compile Error{}Stack-bound ref struct cannot escape function via return",
                            ret_span_prefix
                        );
                    }
                    // If returning an owned local variable or move receiver/param, mark it as moved so defer doesn't release it before caller uses it!
                    let ret_ident_opt = match arg {
                        Expr::Ident(ret_id) => Some(ret_id),
                        Expr::ErrWrap(inner) => {
                            if let Expr::Ident(ret_id) = &**inner {
                                Some(ret_id)
                            } else {
                                None
                            }
                        }
                        _ => None,
                    };
                    if let Some(ret_id) = ret_ident_opt {
                        if (ret_id.sym == "this" || ret_id.sym == "_")
                            && self.current_receiver_mode == ReceiverMode::Move
                        {
                            self.check_active_borrows_before_move("this");
                            self.check_active_borrows_before_move("_");
                            if !self.is_state_machine {
                                self.write_to_case("__self_moved = true;");
                            }
                        } else if self.move_fn_params.contains(&ret_id.sym) {
                            self.check_active_borrows_before_move(&ret_id.sym);
                            if !self.is_state_machine {
                                self.write_to_case(&format!("__{}_moved = true;", ret_id.sym));
                            }
                        } else {
                            let is_borrow = self.var_borrow_sources.contains_key(&ret_id.sym);
                            if !is_borrow && !self.current_fn_params.contains(&ret_id.sym) {
                                self.check_active_borrows_before_move(&ret_id.sym);
                                if !self.is_state_machine && self.locals.contains_key(&ret_id.sym) {
                                    if self.drop_flag_vars.contains(&ret_id.sym) {
                                        self.write_to_case(&format!(
                                            "__{}_moved = true;",
                                            ret_id.sym
                                        ));
                                    }
                                }
                            }
                        }
                    }

                    if matches!(self.current_fn_ret_ty, Some(Type::ErrorUnion(_))) {
                        if let Expr::ErrWrap(_) = arg {
                            panic!("CP Compile Error: Function return type is 'T!' (AnyErr), which only allows static error tags (e.g. err.xxx or FileErr.xxx). When returning dynamic Err(code, msg), explicitly declare return type as 'T ! Err' (or 'T ! err').");
                        }
                    }

                    if let Some(Type::ResultType {
                        ok: fn_ok,
                        err: fn_err,
                    }) = self.current_fn_ret_ty.clone()
                    {
                        let err_str = self.map_error_type(&fn_err);
                        let is_native_err_union = self.is_native_error_union_err(&fn_err);
                        if is_native_err_union {
                            if let Expr::ErrWrap(err_inner) = arg {
                                if err_str == "anyerror" {
                                    panic!("CP Compile Error: Function return type is 'T!' (AnyErr), which only allows static error tags (e.g. err.xxx or FileErr.xxx). When returning dynamic Err(code, msg), explicitly declare return type as 'T ! Err' (or 'T ! err').");
                                }
                                let err_val = self.generate_err_value(err_inner, Some(&fn_err));
                                self.write_to_case(&format!("return {};", err_val));
                                return;
                            }
                            if let Expr::Member(mem) = arg {
                                if let Expr::Ident(obj_id) = &*mem.obj {
                                    if self.is_error_set_name(&obj_id.sym) {
                                        self.write_to_case(&format!(
                                            "return error.{};",
                                            mem.prop.sym
                                        ));
                                        return;
                                    }
                                }
                            }
                            if let Expr::EnumInit(ei) = arg {
                                if ei.enum_name.sym.is_empty()
                                    && !ei.variant_name.sym.is_empty()
                                    && ei.fields.is_none()
                                    && ei.tuple_args.is_none()
                                    && self.should_lower_bare_dot_return_as_error(
                                        &ei.variant_name.sym,
                                        &fn_ok,
                                        &fn_err,
                                    )
                                {
                                    self.write_to_case(&format!(
                                        "return error.{};",
                                        ei.variant_name.sym
                                    ));
                                    return;
                                }
                            }
                        } else {
                            if let Expr::ErrWrap(err_inner) = arg {
                                let err_val = self.generate_err_value(err_inner, Some(&fn_err));
                                self.write_to_case(&format!("return .{{ .err = {} }};", err_val));
                                return;
                            } else if let Expr::Member(mem) = arg {
                                if let Expr::Ident(obj_id) = &*mem.obj {
                                    if self.is_error_set_name(&obj_id.sym) {
                                        let target_err = self.map_error_type(&fn_err);
                                        self.write_to_case(&format!(
                                            "return .{{ .err = cp_convert_err({}, error.{}) }};",
                                            target_err, mem.prop.sym
                                        ));
                                        return;
                                    }
                                }
                            } else if let Expr::EnumInit(ei) = arg {
                                if ei.enum_name.sym.is_empty()
                                    && !ei.variant_name.sym.is_empty()
                                    && ei.fields.is_none()
                                    && ei.tuple_args.is_none()
                                    && self.should_lower_bare_dot_return_as_error(
                                        &ei.variant_name.sym,
                                        &fn_ok,
                                        &fn_err,
                                    )
                                {
                                    let target_err = self.map_error_type(&fn_err);
                                    self.write_to_case(&format!(
                                        "return .{{ .err = cp_convert_err({}, error.{}) }};",
                                        target_err, ei.variant_name.sym
                                    ));
                                    return;
                                } else {
                                    let e = self.generate_expr(arg);
                                    self.write_to_case(&format!("return .{{ .ok = {} }};", e));
                                    return;
                                }
                            } else if is_null_ret {
                                self.write_to_case("return .{ .ok = null };");
                                return;
                            } else {
                                let old_box = self.expected_box_trait.clone();
                                if let Type::BoxDyn(tr_id) = &*fn_ok {
                                    self.expected_box_trait = Some(tr_id.sym.clone());
                                } else if let Type::Optional(opt_in) = &*fn_ok {
                                    if let Type::BoxDyn(tr_id) = &**opt_in {
                                        self.expected_box_trait = Some(tr_id.sym.clone());
                                    }
                                }
                                let e = if let Some(self_val) =
                                    self.try_emit_self_value_return(arg, &fn_ok)
                                {
                                    self_val
                                } else if let Some(ptr_code) =
                                    self.try_emit_mut_capture_as_ptr(arg, &fn_ok)
                                {
                                    ptr_code
                                } else if let Some(tuple_lit) =
                                    self.generate_expr_with_expected_tuple(arg, &fn_ok)
                                {
                                    tuple_lit
                                } else if let Some(arr_lit) =
                                    self.generate_expr_with_expected_fixed_array(arg, &fn_ok)
                                {
                                    arr_lit
                                } else {
                                    self.generate_expr(arg)
                                };
                                self.expected_box_trait = old_box;
                                self.write_to_case(&format!("return .{{ .ok = {} }};", e));
                                return;
                            }
                        }
                    }

                    let old_box = self.expected_box_trait.clone();
                    if let Some(Type::BoxDyn(tr_id)) = &self.current_fn_ret_ty {
                        self.expected_box_trait = Some(tr_id.sym.clone());
                    } else if let Some(Type::Optional(opt_in)) = &self.current_fn_ret_ty {
                        if let Type::BoxDyn(tr_id) = &**opt_in {
                            self.expected_box_trait = Some(tr_id.sym.clone());
                        }
                    }
                    let ret_target = match &self.current_fn_ret_ty {
                        Some(Type::ErrorUnion(inner)) => Some((**inner).clone()),
                        Some(Type::ResultType { ok, .. }) => Some((**ok).clone()),
                        other => other.clone(),
                    };
                    let e_raw = if let Some(ref ret_ty) = self.current_fn_ret_ty.clone() {
                        if let Some(self_val) = self.try_emit_self_value_return(arg, ret_ty) {
                            self_val
                        } else if let Some(ptr_code) = ret_target
                            .as_ref()
                            .and_then(|rt| self.try_emit_mut_capture_as_ptr(arg, rt))
                        {
                            ptr_code
                        } else if let Some(tuple_lit) =
                            self.generate_expr_with_expected_tuple(arg, ret_ty)
                        {
                            tuple_lit
                        } else if let Some(arr_lit) =
                            self.generate_expr_with_expected_fixed_array(arg, ret_ty)
                        {
                            arr_lit
                        } else {
                            self.generate_expr(arg)
                        }
                    } else {
                        self.generate_expr(arg)
                    };
                    let e = self.maybe_box_jsval(arg, e_raw, ret_target.as_ref());
                    self.expected_box_trait = old_box;

                    if self.current_fn_is_async {
                        if self.is_beam_mode {
                            self.write_to_case(&format!("return {};", e));
                        } else {
                            self.write_to_case(&format!("{{ const __cp_ret = {}; if (ctx._parent) |__cp_p| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_p)); base.await_result = cp_message_from(__cp_ret); if (ctx._parent_fn) |__cp_pfn| {{ schedule(__cp_pfn, __cp_p); }} }} _ = &__cp_ret; return; }}", e));
                        }
                    } else {
                        let ret_val = if e.starts_with("lambda_") {
                            format!("@ptrCast(@constCast(&{}))", e)
                        } else {
                            e
                        };
                        if !self.current_fn_contracts_ret.is_empty() {
                            self.locals.insert("ret".to_string(), "anytype".to_string());
                            for m in &self.current_fn_contracts_ret.clone() {
                                if let Some(crate::ast::MetaArg::Positional(expr)) = m.args.first()
                                {
                                    let cond_code = self.generate_expr(expr);
                                    self.write_to_case(&format!("{{ const ret = {}; @import(\"std\").debug.assert({}); }}\n", ret_val, cond_code));
                                }
                            }
                            self.locals.remove("ret");
                        }
                        let semi = if ret_val.trim_end().ends_with(';') {
                            ""
                        } else {
                            ";"
                        };
                        self.write_to_case(&format!("return {}{}", ret_val, semi));
                    }
                } else {
                    if let Some(Type::ResultType { ok, err }) = &self.current_fn_ret_ty {
                        let is_native_err_union = self.is_native_error_union_err(err);
                        if !is_native_err_union && **ok == Type::Void {
                            self.write_to_case("return .{ .ok = {} };");
                            return;
                        }
                    }
                    if self.is_main {
                        self.write_to_case("return;");
                    } else if self.is_beam_mode && self.is_state_machine {
                        self.write_to_case(r#"return beam.Beam.makeAtom(ctx.self.env.?, "ok");"#);
                    } else if self.current_fn_is_async {
                        self.write_to_case(
                            "if (ctx._parent_fn) |pfn| { schedule(pfn, ctx._parent.?); } return;",
                        );
                    } else {
                        self.write_to_case("return;");
                    }
                }
            }
            Stmt::Break => {
                self.write_to_case("break;");
            }
            Stmt::Continue => {
                self.write_to_case("continue;");
            }
            Stmt::Match(m) => {
                let sw_code = self.generate_switch(m, false);
                self.write_to_case(&sw_code);
            }
            Stmt::TryCatch(tc) => {
                let TryCatchStmt {
                    try_block,
                    err_ident,
                    catch_body,
                    ..
                } = tc.as_ref();
                if let Some(cb) = catch_body {
                    let mut err_tys = Vec::new();
                    for s in &try_block.body {
                        self.collect_stmt_error_types(s, &mut err_tys);
                    }
                    let try_err_ty = err_tys
                        .into_iter()
                        .next()
                        .unwrap_or(ErrorType::DefaultError);
                    let err_zig_ty = self.map_error_type(&try_err_ty);
                    let tc_id = self.tmp_counter;
                    self.tmp_counter += 1;
                    let blk_label = format!("__try_blk_{}", tc_id);
                    let err_var = format!("__try_err_{}", tc_id);
                    let flag_var = format!("__try_failed_{}", tc_id);

                    self.write_to_case(&format!(
                        "var {}: {} = undefined; _ = &{};",
                        err_var, err_zig_ty, err_var
                    ));
                    self.write_to_case(&format!(
                        "var {}: bool = false; _ = &{};",
                        flag_var, flag_var
                    ));
                    self.write_to_case(&format!("{}: {{", blk_label));
                    self.indent();
                    let old_in_try = self.in_try_region;
                    let old_target = self.try_catch_target.clone();
                    self.in_try_region = true;
                    self.try_catch_target = Some((
                        blk_label.clone(),
                        err_var.clone(),
                        flag_var.clone(),
                        try_err_ty.clone(),
                    ));
                    let saved_try_scope = if !self.is_state_machine {
                        Some((
                            self.locals.clone(),
                            self.var_cp_types.clone(),
                            self.var_scope_depth.clone(),
                            self.const_vars.clone(),
                            self.block_locals.clone(),
                            self.local_renames.clone(),
                        ))
                    } else {
                        None
                    };
                    for s in &try_block.body {
                        self.generate_stmt(s);
                    }
                    if let Some((l, v, d, c, bl, lr)) = saved_try_scope {
                        self.locals = l;
                        self.var_cp_types = v;
                        self.var_scope_depth = d;
                        self.const_vars = c;
                        self.block_locals = bl;
                        self.local_renames = lr;
                    }
                    self.in_try_region = old_in_try;
                    self.try_catch_target = old_target;
                    self.dedent();
                    self.write_to_case("}");

                    self.write_to_case(&format!("if ({}) {{", flag_var));
                    self.indent();
                    let old_vars = self.var_cp_types.clone();
                    let saved_catch_scope = if !self.is_state_machine {
                        Some((
                            self.locals.clone(),
                            self.var_scope_depth.clone(),
                            self.const_vars.clone(),
                            self.block_locals.clone(),
                            self.local_renames.clone(),
                        ))
                    } else {
                        None
                    };
                    if let Some(eid) = err_ident {
                        let zig_eid = self.bind_local_zig_name(&eid.sym);
                        self.write_to_case(&format!(
                            "const {0} = {1}; _ = &{0};",
                            zig_eid, err_var
                        ));
                        self.var_cp_types
                            .insert(eid.sym.clone(), self.error_type_to_cp_type(&try_err_ty));
                        if !self.is_state_machine {
                            self.locals.insert(eid.sym.clone(), "anyerror".to_string());
                            self.var_scope_depth
                                .insert(eid.sym.clone(), self.current_scope_depth + 1);
                        }
                    }
                    if let Stmt::Block(b) = &**cb {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(cb);
                    }
                    self.var_cp_types = old_vars;
                    if let Some((l, d, c, bl, lr)) = saved_catch_scope {
                        self.locals = l;
                        self.var_scope_depth = d;
                        self.const_vars = c;
                        self.block_locals = bl;
                        self.local_renames = lr;
                    }
                    self.dedent();
                    self.write_to_case("}");
                } else {
                    let old_in_try = self.in_try_region;
                    let saved_try_scope = if !self.is_state_machine {
                        Some((
                            self.locals.clone(),
                            self.var_cp_types.clone(),
                            self.var_scope_depth.clone(),
                            self.const_vars.clone(),
                            self.block_locals.clone(),
                            self.local_renames.clone(),
                        ))
                    } else {
                        None
                    };
                    self.in_try_region = true;
                    for s in &try_block.body {
                        self.generate_stmt(s);
                    }
                    if let Some((l, v, d, c, bl, lr)) = saved_try_scope {
                        self.locals = l;
                        self.var_cp_types = v;
                        self.var_scope_depth = d;
                        self.const_vars = c;
                        self.block_locals = bl;
                        self.local_renames = lr;
                    }
                    self.in_try_region = old_in_try;
                }
            }
            Stmt::Func(f) => {
                let trampoline_name = f.ident.sym.clone();
                self.local_trampolines.insert(trampoline_name.clone());
                let struct_name = format!("__cp_trampoline_{}", trampoline_name);
                self.write_to_case(&format!("const {} = struct {{", struct_name));
                self.indent();

                let old_shadow_renames = self.param_shadow_renames.clone();
                let old_local_renames = self.local_renames.clone();
                let mut params_str = String::new();
                for p in &f.params {
                    let mapped_ty = match &p.ty {
                        Type::Ref(id) if self.trait_defs.contains_key(&id.sym) => {
                            "anytype".to_string()
                        }
                        Type::CStr => {
                            if p.is_mut {
                                "[*:0]u8".to_string()
                            } else {
                                "[*:0]const u8".to_string()
                            }
                        }
                        _ => self.map_type(&p.ty),
                    };
                    let shadows_outer = self.current_fn_params.contains(&p.ident.sym)
                        || self.locals.contains_key(&p.ident.sym)
                        || self.globals.contains(&p.ident.sym)
                        || self.fn_sigs.contains_key(&p.ident.sym)
                        || self.class_defs.contains_key(&p.ident.sym)
                        || self.enum_defs.contains_key(&p.ident.sym)
                        || self.trait_defs.contains_key(&p.ident.sym)
                        || matches!(
                            p.ident.sym.as_str(),
                            "std" | "test" | "expect_eq" | "main" | "joinAll"
                        );
                    let emit_param_name = if shadows_outer {
                        let renamed = format!("_ip_{}", p.ident.sym);
                        self.param_shadow_renames
                            .insert(p.ident.sym.clone(), renamed.clone());
                        renamed
                    } else {
                        self.bind_local_zig_name(&p.ident.sym)
                    };
                    self.locals.insert(p.ident.sym.clone(), mapped_ty.clone());
                    if !params_str.is_empty() {
                        params_str.push_str(", ");
                    }
                    let comptime_prefix = if p.is_comptime { "comptime " } else { "" };
                    let noalias_prefix = if p.is_noalias { "noalias " } else { "" };
                    params_str.push_str(&format!(
                        "{}{}{}: {}",
                        comptime_prefix, noalias_prefix, emit_param_name, mapped_ty
                    ));
                }

                let is_inline = f.meta.iter().any(|m| m.name.sym == "inline");
                let inline_kw = if is_inline { "inline " } else { "" };
                let is_c = f
                    .meta
                    .iter()
                    .any(|m| m.name.sym == "c" || m.name.sym == "extern");
                let callconv_clause = if is_c {
                    "callconv(.c) ".to_string()
                } else if let Some(m) = f.meta.iter().find(|m| m.name.sym == "callconv") {
                    let conv = match m.args.first() {
                        Some(MetaArg::Positional(Expr::Lit(Lit::Str(s)))) => {
                            if s.starts_with('.') {
                                s.clone()
                            } else {
                                format!(".{}", s)
                            }
                        }
                        Some(MetaArg::Positional(Expr::Ident(id))) => {
                            if id.sym.starts_with('.') || id.sym.contains('.') {
                                id.sym.clone()
                            } else {
                                format!(".{}", id.sym)
                            }
                        }
                        Some(MetaArg::Positional(Expr::EnumInit(ei))) => {
                            if ei.enum_name.sym.is_empty() {
                                format!(".{}", ei.variant_name.sym)
                            } else {
                                format!("{}.{}", ei.enum_name.sym, ei.variant_name.sym)
                            }
                        }
                        Some(MetaArg::Positional(Expr::Member(mem))) => {
                            format!("{}.{}", self.generate_expr(&mem.obj), mem.prop.sym)
                        }
                        _ => ".c".to_string(),
                    };
                    format!("callconv({}) ", conv)
                } else {
                    String::new()
                };

                let zig_ret_ty = f
                    .return_type
                    .as_ref()
                    .map(|t| self.map_type(t))
                    .unwrap_or_else(|| "void".to_string());

                self.write_to_case(&format!(
                    "pub {}fn {}({}) {}{} {{",
                    inline_kw, f.ident.sym, params_str, callconv_clause, zig_ret_ty
                ));
                self.indent();

                for p in &f.params {
                    let is_used = Self::block_contains_ident(&f.body, &p.ident.sym);
                    if !p.is_comptime && !is_used {
                        let zig_p = self
                            .param_shadow_renames
                            .get(&p.ident.sym)
                            .cloned()
                            .unwrap_or_else(|| self.resolve_local_zig_name(&p.ident.sym));
                        self.write_to_case(&format!("_ = {};", zig_p));
                    }
                }

                let saved_sm = self.is_state_machine;
                let saved_async = self.current_fn_is_async;
                self.is_state_machine = false;
                self.current_fn_is_async = false;
                for s in &f.body.body {
                    self.generate_stmt(s);
                }
                self.param_shadow_renames = old_shadow_renames;
                self.local_renames = old_local_renames;
                self.is_state_machine = saved_sm;
                self.current_fn_is_async = saved_async;

                self.dedent();
                self.write_to_case("}");
                self.dedent();
                self.write_to_case(&format!("}};\n_ = @TypeOf({});", struct_name));
            }
            Stmt::Fuzz(f) => {
                self.generate_fuzz_decl(f);
            }
            _ => {}
        }
    }

    pub(crate) fn is_builtin_type_name(name: &str) -> bool {
        if matches!(
            name,
            "bool"
                | "void"
                | "noreturn"
                | "type"
                | "anyerror"
                | "anyopaque"
                | "anytype"
                | "comptime_int"
                | "comptime_float"
                | "usize"
                | "isize"
                | "f16"
                | "f32"
                | "f64"
                | "f80"
                | "f128"
                | "c_char"
                | "c_short"
                | "c_ushort"
                | "c_int"
                | "c_uint"
                | "c_long"
                | "c_ulong"
                | "c_longlong"
                | "c_ulonglong"
                | "c_longdouble"
                | "string"
                | "number"
        ) {
            return true;
        }
        if let Some(rest) = name.strip_prefix('u').or_else(|| name.strip_prefix('i')) {
            if !rest.is_empty() && rest.bytes().all(|b| b.is_ascii_digit()) {
                return true;
            }
        }
        false
    }

    pub(crate) fn is_type_namespace_expr(expr: &Expr) -> bool {
        match expr {
            Expr::Zig(z) => {
                let t = z.code.trim_start();
                t.starts_with("struct")
                    || t.starts_with("union")
                    || t.starts_with("enum")
                    || t.starts_with("packed ")
                    || t.starts_with("extern ")
                    || t.starts_with("opaque ")
            }
            Expr::If(i) => {
                Self::is_type_namespace_expr(&i.cons)
                    || i.alt
                        .as_ref()
                        .map_or(false, |a| Self::is_type_namespace_expr(a))
            }
            Expr::ComptimeExpr(e) => Self::is_type_namespace_expr(e),
            Expr::Comptime(b) => b.body.last().map_or(
                false,
                |s| matches!(s, Stmt::Expr(e) if Self::is_type_namespace_expr(e)),
            ),
            _ => false,
        }
    }

    pub(crate) fn should_lower_bare_dot_return_as_error(
        &self,
        variant: &str,
        fn_ok: &Type,
        fn_err: &ErrorType,
    ) -> bool {
        let mut has_known_closed_err_set = false;
        if let ErrorType::Named(id) = fn_err {
            if let Some(err_variants) = self.error_sets.get(&id.sym) {
                if err_variants.iter().any(|v| v.sym == variant) {
                    return true;
                }
                has_known_closed_err_set = true;
            }
        } else if let ErrorType::Union(idents) = fn_err {
            let mut all_known = !idents.is_empty();
            for id in idents {
                if let Some(err_variants) = self.error_sets.get(&id.sym) {
                    if err_variants.iter().any(|v| v.sym == variant) {
                        return true;
                    }
                } else {
                    all_known = false;
                }
            }
            has_known_closed_err_set = all_known;
        }
        if has_known_closed_err_set {
            return false;
        }

        let mut ok_ty = fn_ok;
        while let Type::Optional(inner) = ok_ty {
            ok_ty = inner;
        }
        let mut alias_guard = 0;
        while let Type::Ref(id) = ok_ty {
            if alias_guard >= 8 {
                break;
            }
            if let Some(ta) = self.type_aliases.get(&id.sym) {
                ok_ty = &ta.target_ty;
                while let Type::Optional(inner) = ok_ty {
                    ok_ty = inner;
                }
                alias_guard += 1;
            } else {
                break;
            }
        }

        if let Type::Ref(ok_id) = ok_ty {
            let base = ok_id.sym.split('<').next().unwrap_or(&ok_id.sym);
            let leaf = base.rsplit('.').next().unwrap_or(base);
            if let Some(en) = self
                .enum_defs
                .get(base)
                .or_else(|| self.enum_defs.get(leaf))
            {
                if en.variants.iter().any(|v| v.ident.sym == variant) {
                    return false;
                }
            } else if let Some(cls) = self
                .class_defs
                .get(base)
                .or_else(|| self.class_defs.get(leaf))
            {
                if cls.fields.iter().any(|f| f.ident.sym == variant) {
                    return false;
                }
            } else {
                return false;
            }
        }

        true
    }

    pub(crate) fn unwrap_target_tuple(&self, ty: &Type) -> Option<Vec<Type>> {
        match ty {
            Type::Tuple(elems) => Some(elems.clone()),
            Type::Optional(inner) | Type::ErrorUnion(inner) => self.unwrap_target_tuple(inner),
            Type::ResultType { ok, .. } => self.unwrap_target_tuple(ok),
            Type::Ref(id) => self
                .type_aliases
                .get(&id.sym)
                .and_then(|ta| self.unwrap_target_tuple(&ta.target_ty)),
            _ => None,
        }
    }

    pub(crate) fn generate_expr_with_expected_tuple(
        &mut self,
        expr: &Expr,
        target_ty: &Type,
    ) -> Option<String> {
        let elem_tys = self.unwrap_target_tuple(target_ty)?;
        if let Expr::Array(elems) = expr {
            if elems.len() == elem_tys.len() {
                let mut parts = Vec::with_capacity(elems.len());
                for (el, el_ty) in elems.iter().zip(elem_tys.iter()) {
                    if let Some(nested) = self.generate_expr_with_expected_tuple(el, el_ty) {
                        parts.push(nested);
                    } else if let Some(nested) =
                        self.generate_expr_with_expected_fixed_array(el, el_ty)
                    {
                        parts.push(nested);
                    } else {
                        let old_array_elem = self.expected_array_elem_type.clone();
                        let old_fixed_array = self.expected_fixed_array;
                        if let Some(fixed_el) = Self::fixed_or_vec_elem_type(el_ty) {
                            self.expected_array_elem_type = Some(fixed_el);
                            self.expected_fixed_array = matches!(el_ty, Type::FixedArray(_, _));
                        } else if let Type::Array(arr_el) = el_ty {
                            self.expected_array_elem_type = Some((**arr_el).clone());
                            self.expected_fixed_array = false;
                        } else {
                            self.expected_array_elem_type = None;
                            self.expected_fixed_array = false;
                        }
                        let code = self.generate_expr(el);
                        self.expected_array_elem_type = old_array_elem;
                        self.expected_fixed_array = old_fixed_array;
                        parts.push(code);
                    }
                }
                return Some(format!(".{{ {} }}", parts.join(", ")));
            }
        }
        None
    }

    pub(crate) fn unwrap_target_fixed_array(&self, ty: &Type) -> Option<(Type, ArraySize)> {
        match ty {
            Type::FixedArray(elem, size) => Some(((**elem).clone(), size.clone())),
            Type::Optional(inner) | Type::ErrorUnion(inner) => {
                self.unwrap_target_fixed_array(inner)
            }
            Type::ResultType { ok, .. } => self.unwrap_target_fixed_array(ok),
            Type::Ref(id) => self
                .type_aliases
                .get(&id.sym)
                .and_then(|ta| self.unwrap_target_fixed_array(&ta.target_ty)),
            _ => None,
        }
    }

    pub(crate) fn generate_expr_with_expected_fixed_array(
        &mut self,
        expr: &Expr,
        target_ty: &Type,
    ) -> Option<String> {
        let (elem_ty, size) = self.unwrap_target_fixed_array(target_ty)?;
        match expr {
            Expr::Array(elems) => {
                if let Some(expected_len) = size.as_usize() {
                    if elems.len() != expected_len {
                        return None;
                    }
                }
                let elem_zig = self.map_type(&elem_ty);
                if elems.is_empty() {
                    return Some(format!("[{}]{}{{}}", size, elem_zig));
                }
                let mut parts = Vec::with_capacity(elems.len());
                for el in elems {
                    if let Some(nested) = self.generate_expr_with_expected_fixed_array(el, &elem_ty)
                    {
                        parts.push(nested);
                    } else if let Some(nested) =
                        self.generate_expr_with_expected_tuple(el, &elem_ty)
                    {
                        parts.push(nested);
                    } else {
                        let old_array_elem = self.expected_array_elem_type.clone();
                        let old_fixed_array = self.expected_fixed_array;
                        if let Some(fixed_el) = Self::fixed_or_vec_elem_type(&elem_ty) {
                            self.expected_array_elem_type = Some(fixed_el);
                            self.expected_fixed_array = matches!(&elem_ty, Type::FixedArray(_, _));
                        } else if let Type::Array(arr_el) = &elem_ty {
                            self.expected_array_elem_type = Some((**arr_el).clone());
                            self.expected_fixed_array = false;
                        } else {
                            self.expected_array_elem_type = None;
                            self.expected_fixed_array = false;
                        }
                        let code = self.generate_expr(el);
                        self.expected_array_elem_type = old_array_elem;
                        self.expected_fixed_array = old_fixed_array;
                        parts.push(code);
                    }
                }
                Some(format!("[{}]{}{{ {} }}", size, elem_zig, parts.join(", ")))
            }
            Expr::ArrayRepeat(val, count) => {
                let elem_zig = self.map_type(&elem_ty);
                let old_expected = self.expected_array_elem_type.clone();
                let old_fixed = self.expected_fixed_array;
                if let Some(fixed_el) = Self::fixed_or_vec_elem_type(&elem_ty) {
                    self.expected_array_elem_type = Some(fixed_el);
                    self.expected_fixed_array = matches!(&elem_ty, Type::FixedArray(_, _));
                } else if let Type::Array(arr_el) = &elem_ty {
                    self.expected_array_elem_type = Some((**arr_el).clone());
                    self.expected_fixed_array = false;
                } else {
                    self.expected_array_elem_type = None;
                    self.expected_fixed_array = false;
                }
                let val_code = if let Some(nested) =
                    self.generate_expr_with_expected_fixed_array(val, &elem_ty)
                {
                    nested
                } else if let Some(nested) = self.generate_expr_with_expected_tuple(val, &elem_ty) {
                    nested
                } else {
                    self.generate_expr(val)
                };
                self.expected_array_elem_type = None;
                self.expected_fixed_array = false;
                let count_code = self.generate_expr(count);
                self.expected_array_elem_type = old_expected;
                self.expected_fixed_array = old_fixed;
                Some(format!(
                    "@as([{}]{}, @splat(@as({}, {})))",
                    count_code, elem_zig, elem_zig, val_code
                ))
            }
            _ => None,
        }
    }

    pub(crate) fn generate_expr_with_expected_field_type(
        &mut self,
        expr: &Expr,
        field_ty: &Type,
    ) -> String {
        if (matches!(field_ty, Type::Void) || matches!(field_ty, Type::Ref(id) if id.sym == "void"))
            && matches!(expr, Expr::Object(fields) if fields.is_empty())
        {
            return "{}".to_string();
        }
        if let Some(ptr_code) = self.try_emit_mut_capture_as_ptr(expr, field_ty) {
            return ptr_code;
        }
        if let Some(fixed) = self.generate_expr_with_expected_fixed_array(expr, field_ty) {
            return fixed;
        }
        if let Some(tup) = self.generate_expr_with_expected_tuple(expr, field_ty) {
            return tup;
        }
        let old_array_elem = self.expected_array_elem_type.clone();
        let old_fixed_array = self.expected_fixed_array;
        self.expected_fixed_array = false;
        if let Some((elem_ty, _)) = self.unwrap_target_fixed_array(field_ty) {
            self.expected_array_elem_type = Some(elem_ty);
            self.expected_fixed_array = true;
        } else if let Type::Array(elem) = field_ty {
            self.expected_array_elem_type = Some((**elem).clone());
        }
        let code = self.generate_expr(expr);
        self.expected_array_elem_type = old_array_elem;
        self.expected_fixed_array = old_fixed_array;
        code
    }

    pub(crate) fn subst_type_simple(
        ty: &mut Type,
        subst_map: &std::collections::HashMap<String, String>,
    ) {
        match ty {
            Type::Ref(id) => {
                if let Some(sub) = subst_map.get(&id.sym) {
                    id.sym = sub.clone();
                }
            }
            Type::FixedArray(elem, size) => {
                Self::subst_type_simple(elem, subst_map);
                if let ArraySize::Ident(id) = size {
                    if let Some(sub) = subst_map.get(&id.sym) {
                        if let Ok(n) = sub.trim().parse::<usize>() {
                            *size = ArraySize::Literal(n);
                        } else {
                            id.sym = sub.clone();
                        }
                    }
                }
            }
            Type::Array(elem) | Type::Optional(elem) | Type::ErrorUnion(elem) => {
                Self::subst_type_simple(elem, subst_map);
            }
            Type::Tuple(elems) => {
                for el in elems {
                    Self::subst_type_simple(el, subst_map);
                }
            }
            Type::ResultType { ok, .. } => {
                Self::subst_type_simple(ok, subst_map);
            }
            _ => {}
        }
    }

    fn is_plain_int_literal(expr: &Expr) -> bool {
        match expr {
            Expr::Lit(Lit::Int(_)) => true,
            Expr::Neg(inner) => Self::is_plain_int_literal(inner),
            _ => false,
        }
    }

    fn unwrap_range_int_type(&self, ty: &Type) -> Option<Type> {
        match ty {
            Type::USize
            | Type::ISize
            | Type::U64
            | Type::I64
            | Type::U32
            | Type::I32
            | Type::U16
            | Type::I16
            | Type::U8
            | Type::I8
            | Type::U128
            | Type::I128 => Some(ty.clone()),
            Type::BorrowType { inner, .. } => self.unwrap_range_int_type(inner),
            Type::Ref(id) => self
                .type_aliases
                .get(&id.sym)
                .and_then(|ta| self.unwrap_range_int_type(&ta.target_ty)),
            _ => None,
        }
    }

    pub(crate) fn infer_range_loop_type(&self, start: &Expr, end: &Expr) -> Type {
        let end_ty = if Self::is_plain_int_literal(end) {
            None
        } else {
            self.infer_cp_type(end)
                .and_then(|t| self.unwrap_range_int_type(&t))
        };
        if let Some(t) = end_ty {
            return t;
        }
        let start_ty = if Self::is_plain_int_literal(start) {
            None
        } else {
            self.infer_cp_type(start)
                .and_then(|t| self.unwrap_range_int_type(&t))
        };
        start_ty.unwrap_or(Type::I32)
    }

    pub(crate) fn try_emit_self_value_return(&self, arg: &Expr, ret_ty: &Type) -> Option<String> {
        let is_self_ident = matches!(
            arg,
            Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self"
        );
        if !is_self_ident {
            return None;
        }
        if self.current_receiver_mode == ReceiverMode::Static {
            return None;
        }
        let c_name = self.current_class_name.as_ref()?;
        if self.ref_classes.contains(c_name) {
            return None;
        }
        let is_value_type = self.value_classes.contains(c_name)
            || self.enum_defs.contains_key(c_name)
            || c_name == "@This()";
        if !is_value_type {
            return None;
        }
        let self_zig_ty = self.locals.get("self")?;
        if !self_zig_ty.starts_with('*') {
            return None;
        }
        let mut core_ty = ret_ty;
        loop {
            match core_ty {
                Type::Optional(inner) | Type::ErrorUnion(inner) => core_ty = inner,
                Type::ResultType { ok, .. } => core_ty = ok,
                _ => break,
            }
        }
        let is_self_value_ty = match core_ty {
            Type::Ref(id) => {
                let base = id.sym.split('<').next().unwrap_or(&id.sym);
                id.sym == "Self"
                    || id.sym == "@This()"
                    || id.sym == *c_name
                    || base == c_name.as_str()
            }
            _ => false,
        };
        if !is_self_value_ty {
            return None;
        }
        if self.map_type(core_ty).starts_with('*') {
            return None;
        }
        if self.is_state_machine {
            Some("ctx.self.*".to_string())
        } else {
            Some("self.*".to_string())
        }
    }

    fn capture_needs_raii_drop(
        &self,
        test_expr: &Expr,
        cap_sym: &str,
        is_ptr_capture: bool,
        raw_test_cp_ty: Option<&Type>,
        unwrapped_ty: &Type,
    ) -> (bool, bool) {
        if self.is_state_machine || is_ptr_capture || cap_sym == "_" {
            return (false, false);
        }
        let is_raw_or_borrow = raw_test_cp_ty.map_or(false, Self::is_raw_ptr_or_borrow_type)
            || Self::is_raw_ptr_or_borrow_type(unwrapped_ty);
        if is_raw_or_borrow {
            return (false, false);
        }
        let is_explicit_move = matches!(test_expr, Expr::Move(_));
        let is_field_or_elem_read = matches!(
            test_expr,
            Expr::Member(_) | Expr::Index { .. } | Expr::Deref(_)
        );
        let is_plain_ident_read = matches!(test_expr, Expr::Ident(_));
        if !is_explicit_move && (is_field_or_elem_read || is_plain_ident_read) {
            return (false, false);
        }
        let needs_drop = self.type_has_release(Some(unwrapped_ty));
        let needs_err_drop =
            self.current_fn_returns_error_union() && self.type_has_err_release(Some(unwrapped_ty));
        (needs_drop, needs_err_drop)
    }

    fn emit_capture_raii_deinit(
        &mut self,
        cap_sym: &str,
        cap_zig: &str,
        cap_tmp: Option<&str>,
        needs_drop: bool,
        needs_err_drop: bool,
    ) {
        if let Some(tmp) = cap_tmp {
            self.write_to_case(&format!("var {} = {};", cap_zig, tmp));
            self.write_to_case(&format!("_ = &{};", cap_zig));
        }
        self.drop_flag_vars.insert(cap_sym.to_string());
        self.write_to_case(&format!(
            "var __{0}_moved = false; _ = &__{0}_moved;",
            cap_sym
        ));
        if needs_drop {
            let drop_body = Self::build_drop_call_snippet(cap_zig);
            self.write_to_case(&format!(
                "defer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                cap_sym, drop_body
            ));
        }
        if needs_err_drop {
            let err_drop_body = Self::build_err_drop_call_snippet(cap_zig);
            if needs_drop {
                self.write_to_case(&format!(
                    "errdefer if (!__{0}_moved) {{ {1} }};",
                    cap_sym, err_drop_body
                ));
            } else {
                self.write_to_case(&format!(
                    "errdefer if (!__{0}_moved) {{ __{0}_moved = true; {1} }};",
                    cap_sym, err_drop_body
                ));
            }
        }
    }
}
