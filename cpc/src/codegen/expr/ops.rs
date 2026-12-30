use super::super::*;
use crate::Span;

impl Codegen {
    pub(crate) fn is_self_ptr_receiver(&self) -> bool {
        self.locals
            .get("self")
            .map(|ty| {
                let t = ty.trim();
                t.starts_with('*') && !t.starts_with("[*")
            })
            .unwrap_or(false)
    }

    pub(crate) fn is_self_receiver_ident(expr: &Expr) -> bool {
        matches!(expr, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
    }

    fn is_errset_name(&self, name: &str) -> bool {
        name.starts_with("error{")
            || name.starts_with("error {")
            || name == "OOM"
            || name == "anyerror"
            || name == "Error"
            || self.error_sets.contains_key(name)
            || (name
                .chars()
                .next()
                .map_or(false, |c| c.is_ascii_uppercase())
                && name.ends_with("Error"))
    }

    fn is_bool_local_ident(&self, sym: &str) -> bool {
        matches!(self.locals.get(sym).map(|s| s.as_str()), Some("bool"))
            || matches!(self.var_cp_types.get(sym), Some(Type::Bool))
    }

    fn is_pure_type_path(expr: &Expr) -> bool {
        match expr {
            Expr::Ident(_) => true,
            Expr::Member(m) => Self::is_pure_type_path(&m.obj),
            _ => false,
        }
    }

    fn is_definitely_errset_leaf(&self, expr: &Expr) -> bool {
        match expr {
            Expr::Zig(z) => {
                let t = z.code.trim_start();
                t.starts_with("error{") || t.starts_with("error {")
            }
            Expr::TypeVal { ty, .. } => {
                matches!(ty.as_ref(), Type::Ref(id) if self.is_errset_name(&id.sym))
            }
            Expr::Ident(id) => !self.is_bool_local_ident(&id.sym) && self.is_errset_name(&id.sym),
            Expr::Member(m) => Self::is_pure_type_path(&m.obj) && self.is_errset_name(&m.prop.sym),
            Expr::ComptimeExpr(inner) => self.is_definitely_errset_leaf(inner),
            _ => false,
        }
    }

    fn is_possible_errset_leaf(&self, expr: &Expr) -> bool {
        if self.is_definitely_errset_leaf(expr) {
            return true;
        }
        match expr {
            Expr::Ident(id) => {
                !self.is_bool_local_ident(&id.sym)
                    && (self.type_aliases.contains_key(&id.sym)
                        || id
                            .sym
                            .chars()
                            .next()
                            .map_or(false, |c| c.is_ascii_uppercase()))
            }
            Expr::Member(m) => {
                Self::is_pure_type_path(&m.obj)
                    && m.prop
                        .sym
                        .chars()
                        .next()
                        .map_or(false, |c| c.is_ascii_uppercase())
            }
            Expr::TypeVal { .. } => true,
            Expr::ComptimeExpr(inner) => self.is_possible_errset_leaf(inner),
            _ => false,
        }
    }

    fn is_errset_merge_operands(&self, left: &Expr, right: &Expr) -> bool {
        // Iterative O(1) fast-fail on non-errset leaves to avoid O(2^N) blowup on long `||` chains.
        let mut stack: Vec<&Expr> = vec![right, left];
        let mut has_def = false;
        while let Some(cur) = stack.pop() {
            match cur {
                Expr::Bin(b) if b.op == BinaryOp::LogicalOr => {
                    stack.push(&b.left);
                    stack.push(&b.right);
                }
                Expr::ComptimeExpr(inner) => stack.push(inner),
                other => {
                    if !self.is_possible_errset_leaf(other) {
                        return false;
                    }
                    if !has_def && self.is_definitely_errset_leaf(other) {
                        has_def = true;
                    }
                }
            }
        }
        has_def
    }

    pub(crate) fn generate_expr_ops(&mut self, expr: &Expr) -> String {
        match expr {
            Expr::Ident(i) => {
                if self.moved_vars.contains(&i.sym)
                    || ((i.sym == "this" || i.sym == "_")
                        && (self.moved_vars.contains("this") || self.moved_vars.contains("_")))
                {
                    self.panic_compile_error_at(i.span, format!("Use of moved value '{}'", i.sym));
                }
                if !self.is_lib_mode && self.uninitialized_vars.contains(&i.sym) {
                    panic!(
                        "CP Compile Error: Variable '{}' read before initialization",
                        i.sym
                    );
                }
                if i.sym == "@is_beam" || i.sym == "@is_nest" {
                    return if self.is_beam_mode {
                        "true".to_string()
                    } else {
                        "false".to_string()
                    };
                }
                if i.sym == "@build_profile" {
                    return format!(
                        "@as([]const u8, \"{}\")",
                        Self::escape_zig_string(&self.build_profile)
                    );
                }
                if i.sym == "@self" {
                    return if self.is_state_machine {
                        "ctx._self".to_string()
                    } else {
                        format!(
                            "PID{{ .node_id = {}, .local_id = 1 }}",
                            self.rt_sym("current_node_id")
                        )
                    };
                }
                if i.sym == "@sender" {
                    return if self.is_state_machine {
                        "ctx.received_sender.?".to_string()
                    } else {
                        "PID{ .node_id = 0, .local_id = 0 }".to_string()
                    };
                }
                if self.in_type_expr_ctx && Self::is_zig_primitive_ident(&i.sym) {
                    return i.sym.clone();
                }
                if let Some(renamed) = self.param_shadow_renames.get(&i.sym) {
                    return renamed.clone();
                }
                if i.sym == "c" && !self.c_includes.is_empty() && !self.locals.contains_key("c") {
                    "__c_stdlib".to_string()
                } else if i.sym == "this"
                    && self.locals.contains_key("this")
                    && !self.locals.contains_key("self")
                {
                    "this".to_string()
                } else if i.sym == "this" || i.sym == "_" {
                    if self.is_state_machine {
                        "ctx.self".to_string()
                    } else {
                        "self".to_string()
                    }
                } else if i.sym == "Infinity" && !self.locals.contains_key(&i.sym) {
                    "std.math.inf(f64)".to_string()
                } else if i.sym == "NaN" && !self.locals.contains_key(&i.sym) {
                    "std.math.nan(f64)".to_string()
                } else if i.sym == "undefined" && !self.locals.contains_key(&i.sym) {
                    "null".to_string()
                } else if self.globals.contains(&i.sym) {
                    Self::escape_zig_ident(&i.sym)
                } else if i.sym == "true"
                    || i.sym == "false"
                    || i.sym == "null"
                    || i.sym.starts_with('@')
                    || i.sym.starts_with('[')
                    || i.sym.starts_with("__pipe_")
                    || i.sym.ends_with("_Context")
                {
                    i.sym.clone()
                } else if self.is_comptime {
                    self.local_renames
                        .get(&i.sym)
                        .cloned()
                        .unwrap_or_else(|| i.sym.clone())
                } else if self.locals.contains_key(&i.sym) {
                    let base = if self.is_state_machine
                        && !self.inline_closure_params.contains(&i.sym)
                        && !self.block_locals.contains(&i.sym)
                    {
                        format!("ctx.{}", Self::escape_zig_ident(&i.sym))
                    } else {
                        self.resolve_local_zig_name(&i.sym)
                    };
                    if self.mut_borrow_loop_vars.contains(&i.sym) {
                        format!("({}.*)", base)
                    } else if self.narrowed_null_vars.contains(&i.sym) {
                        format!("({}.?)", base)
                    } else {
                        base
                    }
                } else if self.mut_borrow_loop_vars.contains(&i.sym) {
                    format!("({}.*)", self.resolve_local_zig_name(&i.sym))
                } else if self.is_class_method && self.is_class_field(&i.sym) {
                    if self.moved_vars.contains("this") || self.moved_vars.contains("_") {
                        self.panic_compile_error_at(
                            i.span,
                            format!("Use of moved value '_' when accessing field '{}'", i.sym),
                        );
                    }
                    let base = if self.is_state_machine {
                        format!("ctx.self.{}", i.sym)
                    } else {
                        format!("self.{}", i.sym)
                    };
                    if self.narrowed_null_vars.contains(&i.sym) {
                        format!("({}.?)", base)
                    } else {
                        base
                    }
                } else if self.local_trampolines.contains(&i.sym) {
                    format!("__cp_trampoline_{}.{}", i.sym, i.sym)
                } else if self.narrowed_null_vars.contains(&i.sym) {
                    format!("({}.?)", self.resolve_local_zig_name(&i.sym))
                } else if let Some(renamed) = self.local_renames.get(&i.sym) {
                    renamed.clone()
                } else {
                    i.sym.clone()
                }
            }
            Expr::Borrow(inner, is_mut) => {
                if !*is_mut && matches!(&**inner, Expr::Array(elems) if elems.is_empty()) {
                    return "&.{}".to_string();
                }
                if let Expr::Ident(i) = &**inner {
                    if self.type_param_names.contains(&i.sym) {
                        return if *is_mut {
                            format!("*{}", i.sym)
                        } else {
                            format!("*const {}", i.sym)
                        };
                    }
                    let is_local_or_param = self.locals.contains_key(&i.sym)
                        || self.var_cp_types.contains_key(&i.sym)
                        || (self.current_fn_params.contains(&i.sym)
                            && !self.type_param_names.contains(&i.sym));
                    let is_explicit_type = self.class_defs.contains_key(&i.sym)
                        || self.enum_defs.contains_key(&i.sym)
                        || self.trait_defs.contains_key(&i.sym)
                        || self.type_aliases.contains_key(&i.sym)
                        || self.type_namespace_vars.contains(&i.sym);
                    let is_known_type = is_explicit_type
                        || (self.value_classes.contains(&i.sym)
                            && !Self::is_all_caps_const_ident(&i.sym)
                            && i.sym
                                .chars()
                                .next()
                                .map_or(false, |c| c.is_ascii_uppercase()));
                    let is_known_value_binding =
                        is_local_or_param || (self.globals.contains(&i.sym) && !is_known_type);
                    if (!is_known_value_binding && is_known_type)
                        || ((self.in_type_expr_ctx || self.in_container_const)
                            && !is_known_value_binding
                            && (Self::is_zig_primitive_ident(&i.sym)
                                || i.sym == "string"
                                || (i
                                    .sym
                                    .chars()
                                    .next()
                                    .map_or(false, |c| c.is_ascii_uppercase())
                                    && !Self::is_all_caps_const_ident(&i.sym))))
                    {
                        return if *is_mut {
                            format!("*{}", i.sym)
                        } else {
                            format!("*const {}", i.sym)
                        };
                    }
                    if self.local_trampolines.contains(&i.sym) {
                        return format!("&__cp_trampoline_{}.{}", i.sym, i.sym);
                    }
                    self.uninitialized_vars.remove(&i.sym);
                    if i.sym == "this" || i.sym == "_" || self.is_class_field(&i.sym) {
                        if *is_mut && self.current_receiver_mode == ReceiverMode::ReadOnly {
                            panic!(
                                "CP Compile Error: Cannot take mutable borrow '*' of '{}' in a read-only method (add '*_' as first parameter)",
                                i.sym
                            );
                        }
                        self.check_borrow_conflict("this", *is_mut);
                        self.check_borrow_conflict("_", *is_mut);
                    } else {
                        if *is_mut {
                            if let Some((_, is_m)) = self.var_borrow_sources.get(&i.sym) {
                                if !*is_m {
                                    panic!(
                                        "CP Compile Error: Cannot take mutable borrow '*{}' from read-only borrow",
                                        i.sym
                                    );
                                }
                            } else if self.current_fn_params.contains(&i.sym)
                                && !self.mutable_fn_params.contains(&i.sym)
                            {
                                panic!(
                                    "CP Compile Error: Cannot take mutable borrow '*{}' from read-only parameter (declare as '{}: *T')",
                                    i.sym, i.sym
                                );
                            }
                        }
                        self.check_borrow_conflict(&i.sym, *is_mut);
                    }
                }
                let inner_code = self.generate_lvalue_expr(inner);
                let is_type_name = match &**inner {
                    Expr::Ident(id) => {
                        let is_local_or_param = self.locals.contains_key(&id.sym)
                            || self.var_cp_types.contains_key(&id.sym)
                            || (self.current_fn_params.contains(&id.sym)
                                && !self.type_param_names.contains(&id.sym));
                        let is_explicit_type = self.type_param_names.contains(&id.sym)
                            || self.class_defs.contains_key(&id.sym)
                            || self.enum_defs.contains_key(&id.sym)
                            || self.type_aliases.contains_key(&id.sym)
                            || self.trait_defs.contains_key(&id.sym)
                            || self.type_namespace_vars.contains(&id.sym);
                        let is_known_type = is_explicit_type
                            || (self.value_classes.contains(&id.sym)
                                && !Self::is_all_caps_const_ident(&id.sym)
                                && id
                                    .sym
                                    .chars()
                                    .next()
                                    .map_or(false, |c| c.is_ascii_uppercase()));
                        let is_val =
                            is_local_or_param || (self.globals.contains(&id.sym) && !is_known_type);
                        !is_val
                            && (is_known_type
                                || ((self.in_type_expr_ctx || self.in_container_const)
                                    && (Self::is_zig_primitive_ident(&id.sym)
                                        || id.sym == "string"
                                        || (id
                                            .sym
                                            .chars()
                                            .next()
                                            .map_or(false, |c| c.is_ascii_uppercase())
                                            && !Self::is_all_caps_const_ident(&id.sym)))))
                    }
                    Expr::Member(mem) => {
                        (self.in_type_expr_ctx || self.in_container_const || *is_mut)
                            && mem
                                .prop
                                .sym
                                .chars()
                                .next()
                                .map_or(false, |c| c.is_ascii_uppercase())
                            && !Self::is_all_caps_const_ident(&mem.prop.sym)
                    }
                    Expr::Borrow(_, _) | Expr::Call(_)
                        if self.in_type_expr_ctx || self.in_container_const =>
                    {
                        true
                    }
                    Expr::TypeVal { .. } => true,
                    _ => false,
                };
                if is_type_name {
                    return if *is_mut {
                        format!("*{}", inner_code)
                    } else {
                        format!("*const {}", inner_code)
                    };
                }
                let already_ptr = if let Some(ty) = self.infer_cp_type(inner) {
                    self.is_implicit_zig_heap_ptr_type(&ty)
                } else if matches!(&**inner, Expr::Member(_) | Expr::Index { .. }) {
                    false
                } else if let Expr::Ident(id) = &**inner {
                    if let Some(ty) = self.var_cp_types.get(&id.sym) {
                        let clean_ty = if self.narrowed_null_vars.contains(&id.sym) {
                            Self::unwrap_optional_type(ty)
                        } else {
                            ty.clone()
                        };
                        self.is_implicit_zig_heap_ptr_type(&clean_ty)
                    } else if let Some(zig_ty) = self.locals.get(&id.sym) {
                        let clean_zig_ty = if self.narrowed_null_vars.contains(&id.sym) {
                            zig_ty.trim_start_matches('?')
                        } else {
                            zig_ty.as_str()
                        };
                        if let Some(pointee) = clean_zig_ty
                            .strip_prefix("*const ")
                            .or_else(|| clean_zig_ty.strip_prefix('*'))
                        {
                            !pointee.starts_with('*')
                                && pointee != "anyopaque"
                                && self.is_implicit_zig_heap_ptr_type(&Type::Ref(Ident {
                                    span: Span { start: 0, end: 0 },
                                    sym: pointee.to_string(),
                                }))
                        } else {
                            false
                        }
                    } else {
                        false
                    }
                } else {
                    false
                };
                if already_ptr {
                    inner_code
                } else {
                    format!("(&{})", inner_code)
                }
            }
            Expr::Move(expr) => match &**expr {
                Expr::Ident(i) => {
                    if i.sym == "this" || i.sym == "_" {
                        if self.current_receiver_mode != ReceiverMode::Move {
                            panic!(
                                "CP Compile Error: Cannot move '{}' in a non-move method (add 'move _' as first parameter)",
                                i.sym
                            );
                        }
                        self.check_active_borrows_before_move("this");
                        self.check_active_borrows_before_move("_");
                        let gen = self.generate_expr(expr);
                        self.moved_vars.insert("this".to_string());
                        self.moved_vars.insert("_".to_string());
                        if !self.is_state_machine {
                            format!("(blk: {{ __self_moved = true; break :blk {}; }})", gen)
                        } else {
                            gen
                        }
                    } else {
                        if self.var_borrow_sources.contains_key(&i.sym)
                            || (self.current_fn_params.contains(&i.sym)
                                && !self.move_fn_params.contains(&i.sym))
                        {
                            panic!(
                                "CP Compile Error: Cannot move borrowed reference or read-only parameter '{}'",
                                i.sym
                            );
                        }
                        self.check_active_borrows_before_move(&i.sym);
                        let gen = self.generate_expr(expr);
                        self.moved_vars.insert(i.sym.clone());
                        if !self.is_state_machine && self.drop_flag_vars.contains(&i.sym) {
                            format!("(blk: {{ __{}_moved = true; break :blk {}; }})", i.sym, gen)
                        } else {
                            gen
                        }
                    }
                }
                Expr::Member(_) => {
                    let (root_opt, field_opt) = self.extract_member_path(expr);
                    if let Some(root) = root_opt {
                        if root == "this" || root == "_" {
                            if self.current_receiver_mode == ReceiverMode::ReadOnly {
                                panic!(
                                    "CP Compile Error: Cannot move field '{}.{}' from read-only receiver (use '*_' or 'move _')",
                                    root,
                                    field_opt.as_deref().unwrap_or("")
                                );
                            }
                            self.check_borrow_conflict_field("this", field_opt.as_deref(), true);
                            self.check_borrow_conflict_field("_", field_opt.as_deref(), true);
                        } else {
                            if let Some((_, is_m)) = self.var_borrow_sources.get(&root) {
                                if !*is_m {
                                    panic!(
                                        "CP Compile Error: Cannot move field '{}.{}' out of read-only borrow '{}'",
                                        root,
                                        field_opt.as_deref().unwrap_or(""),
                                        root
                                    );
                                }
                            } else if self.current_fn_params.contains(&root)
                                && !self.mutable_fn_params.contains(&root)
                                && !self.move_fn_params.contains(&root)
                            {
                                panic!(
                                    "CP Compile Error: Cannot move field '{}.{}' out of read-only parameter '{}'",
                                    root,
                                    field_opt.as_deref().unwrap_or(""),
                                    root
                                );
                            }
                            self.check_borrow_conflict_field(&root, field_opt.as_deref(), true);
                        }
                    }
                    self.generate_expr(expr)
                }
                _ => self.generate_expr(expr),
            },
            Expr::Bin(bin) => {
                if bin.op == BinaryOp::Pipe {
                    return self.generate_pipeline(&bin.left, &bin.right);
                }
                if bin.op == BinaryOp::Assign {
                    if let Expr::Ident(id) = &*bin.left {
                        self.uninitialized_vars.remove(&id.sym);
                        if matches!(&*bin.right, Expr::Lit(Lit::Null))
                            || matches!(&*bin.right, Expr::Ident(rid) if rid.sym == "null")
                        {
                            self.narrowed_null_vars.remove(&id.sym);
                        }
                    } else if let Expr::Index { obj, .. } = &*bin.left {
                        if let Expr::Ident(id) = &**obj {
                            self.uninitialized_vars.remove(&id.sym);
                        }
                    }
                }
                let l_ty = self.infer_cp_type(&bin.left);
                let r_ty = self.infer_cp_type(&bin.right);
                let is_numeric_bin_op = matches!(
                    bin.op,
                    BinaryOp::Add
                        | BinaryOp::Sub
                        | BinaryOp::Mul
                        | BinaryOp::Div
                        | BinaryOp::Mod
                        | BinaryOp::WrappingAdd
                        | BinaryOp::WrappingSub
                        | BinaryOp::WrappingMul
                        | BinaryOp::SaturatingAdd
                        | BinaryOp::SaturatingSub
                        | BinaryOp::SaturatingMul
                        | BinaryOp::BitAnd
                        | BinaryOp::BitOr
                        | BinaryOp::BitXor
                        | BinaryOp::Eq
                        | BinaryOp::NotEq
                        | BinaryOp::Lt
                        | BinaryOp::Gt
                        | BinaryOp::LtEq
                        | BinaryOp::GtEq
                );
                let is_null_cmp = matches!(&*bin.left, Expr::Lit(Lit::Null))
                    || matches!(&*bin.right, Expr::Lit(Lit::Null))
                    || matches!(&*bin.left, Expr::Ident(id) if id.sym == "null")
                    || matches!(&*bin.right, Expr::Ident(id) if id.sym == "null");
                let l = if bin.op == BinaryOp::Assign {
                    if let Expr::Ident(id) = &*bin.left {
                        let was = self.narrowed_null_vars.remove(&id.sym);
                        let code = self.generate_lvalue_expr(&bin.left);
                        if was {
                            self.narrowed_null_vars.insert(id.sym.clone());
                        }
                        code
                    } else {
                        self.generate_lvalue_expr(&bin.left)
                    }
                } else if is_null_cmp {
                    let l_id = if let Expr::Ident(id) = &*bin.left {
                        Some(id.sym.clone())
                    } else {
                        None
                    };
                    let was_l = l_id
                        .as_ref()
                        .map_or(false, |s| self.narrowed_null_vars.remove(s));
                    let code = self.generate_expr(&bin.left);
                    if was_l {
                        self.narrowed_null_vars.insert(l_id.unwrap());
                    }
                    code
                } else if is_numeric_bin_op
                    && Self::is_untyped_numeric_lit(&bin.right).is_none()
                    && r_ty.as_ref().is_some_and(|t| {
                        self.numeric_target_zig_type_for_if_lit(t, &bin.left)
                            .is_some()
                    })
                {
                    let target_zig_ty = self
                        .numeric_target_zig_type_for_if_lit(r_ty.as_ref().unwrap(), &bin.left)
                        .unwrap();
                    self.generate_runtime_if_with_numeric_type(&bin.left, &target_zig_ty)
                        .unwrap_or_else(|| self.generate_expr(&bin.left))
                } else {
                    self.generate_expr(&bin.left)
                };
                let r = if is_null_cmp {
                    let r_id = if let Expr::Ident(id) = &*bin.right {
                        Some(id.sym.clone())
                    } else {
                        None
                    };
                    let was_r = r_id
                        .as_ref()
                        .map_or(false, |s| self.narrowed_null_vars.remove(s));
                    let code = self.generate_expr(&bin.right);
                    if was_r {
                        self.narrowed_null_vars.insert(r_id.unwrap());
                    }
                    code
                } else if bin.op == BinaryOp::LogicalAnd {
                    let not_null_vars = Self::extract_not_null_vars(&bin.left);
                    let old_narrowed = self.narrowed_null_vars.clone();
                    self.narrowed_null_vars.extend(not_null_vars);
                    let code = self.generate_expr(&bin.right);
                    self.narrowed_null_vars = old_narrowed;
                    code
                } else if bin.op == BinaryOp::Assign {
                    if let Some(ref target_ty) = l_ty {
                        if let Some(code) =
                            self.generate_expr_with_expected_fixed_array(&bin.right, target_ty)
                        {
                            code
                        } else if let Some(code) =
                            self.generate_expr_with_expected_tuple(&bin.right, target_ty)
                        {
                            code
                        } else if let Some(target_zig_ty) =
                            self.numeric_target_zig_type_for_if_lit(target_ty, &bin.right)
                        {
                            self.generate_runtime_if_with_numeric_type(&bin.right, &target_zig_ty)
                                .unwrap_or_else(|| self.generate_expr(&bin.right))
                        } else {
                            self.generate_expr(&bin.right)
                        }
                    } else {
                        self.generate_expr(&bin.right)
                    }
                } else if matches!(bin.op, BinaryOp::Shl | BinaryOp::Shr) {
                    let mut shift_rhs: &Expr = &*bin.right;
                    loop {
                        match shift_rhs {
                            Expr::Builtin(b) if b.name == "@intCast" && b.args.len() == 1 => {
                                shift_rhs = &b.args[0];
                            }
                            Expr::Call(c)
                                if matches!(&*c.callee, Expr::Ident(id) if id.sym == "@intCast")
                                    && c.args.len() == 1 =>
                            {
                                shift_rhs = &c.args[0];
                            }
                            _ => break,
                        }
                    }
                    self.generate_expr(shift_rhs)
                } else if is_numeric_bin_op
                    && Self::is_untyped_numeric_lit(&bin.left).is_none()
                    && l_ty.as_ref().is_some_and(|t| {
                        self.numeric_target_zig_type_for_if_lit(t, &bin.right)
                            .is_some()
                    })
                {
                    let target_zig_ty = self
                        .numeric_target_zig_type_for_if_lit(l_ty.as_ref().unwrap(), &bin.right)
                        .unwrap();
                    self.generate_runtime_if_with_numeric_type(&bin.right, &target_zig_ty)
                        .unwrap_or_else(|| self.generate_expr(&bin.right))
                } else {
                    self.generate_expr(&bin.right)
                };
                let are_both_numeric = match (&l_ty, &r_ty) {
                    (Some(t1), Some(t2)) => Self::is_numeric_type(t1) && Self::is_numeric_type(t2),
                    (Some(t1), None) => {
                        Self::is_numeric_type(t1)
                            && matches!(
                                &*bin.right,
                                Expr::Lit(Lit::Int(_))
                                    | Expr::Lit(Lit::Float(_))
                                    | Expr::Index { .. }
                            )
                    }
                    (None, Some(t2)) => {
                        Self::is_numeric_type(t2)
                            && matches!(
                                &*bin.left,
                                Expr::Lit(Lit::Int(_))
                                    | Expr::Lit(Lit::Float(_))
                                    | Expr::Index { .. }
                            )
                    }
                    _ => {
                        matches!(
                            &*bin.left,
                            Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                        ) || matches!(
                            &*bin.right,
                            Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                        ) || (matches!(&*bin.left, Expr::Index { .. })
                            && matches!(&*bin.right, Expr::Index { .. }))
                    }
                };
                let is_null_cmp = matches!(&*bin.left, Expr::Lit(Lit::Null))
                    || matches!(&*bin.right, Expr::Lit(Lit::Null))
                    || matches!(&*bin.left, Expr::Ident(id) if id.sym == "null")
                    || matches!(&*bin.right, Expr::Ident(id) if id.sym == "null");
                let is_enum_cmp = matches!(&*bin.left, Expr::EnumInit(_))
                    || matches!(&*bin.right, Expr::EnumInit(_))
                    || match (&l_ty, &r_ty) {
                        (Some(Type::Ref(id)), _) if self.enum_defs.contains_key(&id.sym) => true,
                        (_, Some(Type::Ref(id))) if self.enum_defs.contains_key(&id.sym) => true,
                        _ => false,
                    };
                let is_bool_cmp = match (&l_ty, &r_ty) {
                    (Some(Type::Bool), _) | (_, Some(Type::Bool)) => true,
                    _ => {
                        matches!(&*bin.left, Expr::Lit(Lit::Bool(_)))
                            || matches!(&*bin.right, Expr::Lit(Lit::Bool(_)))
                    }
                };
                let is_vec_cmp = l_ty.as_ref().is_some_and(|t| self.is_vector_type(t))
                    || r_ty.as_ref().is_some_and(|t| self.is_vector_type(t))
                    || self.is_vector_expr(&bin.left)
                    || self.is_vector_expr(&bin.right)
                    || l.contains("@Vector(")
                    || r.contains("@Vector(")
                    || l.starts_with("@splat(")
                    || r.starts_with("@splat(");
                let (l, r) = if matches!(bin.op, BinaryOp::Eq | BinaryOp::NotEq)
                    && is_enum_cmp
                    && self.is_self_ptr_receiver()
                {
                    let l_eff = if Self::is_self_receiver_ident(&bin.left) {
                        format!("{}.*", l)
                    } else {
                        l
                    };
                    let r_eff = if Self::is_self_receiver_ident(&bin.right) {
                        format!("{}.*", r)
                    } else {
                        r
                    };
                    (l_eff, r_eff)
                } else {
                    (l, r)
                };
                let is_str_cmp = !is_null_cmp
                    && !matches!(&l_ty, Some(Type::Optional(_)))
                    && !matches!(&r_ty, Some(Type::Optional(_)))
                    && (matches!(&*bin.left, Expr::Lit(Lit::Str(_)) | Expr::Template(_))
                        || matches!(&*bin.right, Expr::Lit(Lit::Str(_)) | Expr::Template(_))
                        || matches!(&l_ty, Some(Type::String))
                        || matches!(&r_ty, Some(Type::String)));
                let is_primitive_scalar = |expr: &Expr, ty: &Option<Type>| -> bool {
                    if let Some(t) = ty {
                        if Self::is_numeric_type(t) || matches!(t, Type::Bool) {
                            return true;
                        }
                    }
                    matches!(
                        expr,
                        Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_)) | Expr::Lit(Lit::Bool(_))
                    ) || matches!(
                        expr,
                        Expr::Member(m) if m.prop.sym == "len" || m.prop.sym == "length"
                    )
                };
                let both_primitive_scalar =
                    is_primitive_scalar(&bin.left, &l_ty) && is_primitive_scalar(&bin.right, &r_ty);
                let is_type_expr = |expr: &Expr| -> bool {
                    match expr {
                        Expr::Ident(id) => {
                            Self::is_zig_primitive_ident(&id.sym)
                                && !self.locals.contains_key(&id.sym)
                                && !self.local_renames.contains_key(&id.sym)
                        }
                        Expr::Builtin(b) => matches!(
                            b.name.as_str(),
                            "@TypeOf" | "@typeOf" | "@FieldType" | "@fieldType"
                        ),
                        Expr::Call(c) => matches!(
                            &*c.callee,
                            Expr::Ident(id)
                                if matches!(
                                    id.sym.as_str(),
                                    "@TypeOf" | "@typeOf" | "@FieldType" | "@fieldType"
                                )
                        ),
                        _ => false,
                    }
                };
                let is_type_cmp = is_type_expr(&bin.left) || is_type_expr(&bin.right);
                match bin.op {
                    BinaryOp::Eq => {
                        let has_num = are_both_numeric
                            || matches!(
                                &*bin.left,
                                Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                            )
                            || matches!(
                                &*bin.right,
                                Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                            );
                        if is_str_cmp {
                            format!("std.mem.eql(u8, {}, {})", l, r)
                        } else if self.is_lib_mode
                            || both_primitive_scalar
                            || has_num
                            || is_null_cmp
                            || is_enum_cmp
                            || is_bool_cmp
                            || is_vec_cmp
                            || is_type_cmp
                        {
                            format!("({} == {})", l, r)
                        } else {
                            format!("cp_eq({}, {})", l, r)
                        }
                    }
                    BinaryOp::NotEq => {
                        let has_num = are_both_numeric
                            || matches!(
                                &*bin.left,
                                Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                            )
                            || matches!(
                                &*bin.right,
                                Expr::Lit(Lit::Int(_)) | Expr::Lit(Lit::Float(_))
                            );
                        if is_str_cmp {
                            format!("!std.mem.eql(u8, {}, {})", l, r)
                        } else if self.is_lib_mode
                            || both_primitive_scalar
                            || has_num
                            || is_null_cmp
                            || is_enum_cmp
                            || is_bool_cmp
                            || is_vec_cmp
                            || is_type_cmp
                        {
                            format!("({} != {})", l, r)
                        } else {
                            format!("cp_neq({}, {})", l, r)
                        }
                    }
                    BinaryOp::Add => {
                        let is_str_concat = matches!(l_ty, Some(Type::String))
                            || matches!(r_ty, Some(Type::String))
                            || matches!(&*bin.left, Expr::Lit(Lit::Str(_)))
                            || matches!(&*bin.right, Expr::Lit(Lit::Str(_)));
                        if self.is_lib_mode || !is_str_concat || are_both_numeric {
                            format!("({} + {})", l, r)
                        } else {
                            format!("cp_add({}, {})", l, r)
                        }
                    }
                    BinaryOp::Lt => {
                        let is_str_cmp = matches!(l_ty, Some(Type::String))
                            && matches!(r_ty, Some(Type::String));
                        if self.is_lib_mode || !is_str_cmp || are_both_numeric {
                            format!("({} < {})", l, r)
                        } else {
                            format!("cp_lt({}, {})", l, r)
                        }
                    }
                    BinaryOp::Gt => {
                        let is_str_cmp = matches!(l_ty, Some(Type::String))
                            && matches!(r_ty, Some(Type::String));
                        if self.is_lib_mode || !is_str_cmp || are_both_numeric {
                            format!("({} > {})", l, r)
                        } else {
                            format!("cp_gt({}, {})", l, r)
                        }
                    }
                    BinaryOp::LtEq => {
                        let is_str_cmp = matches!(l_ty, Some(Type::String))
                            && matches!(r_ty, Some(Type::String));
                        if self.is_lib_mode || !is_str_cmp || are_both_numeric {
                            format!("({} <= {})", l, r)
                        } else {
                            format!("cp_lte({}, {})", l, r)
                        }
                    }
                    BinaryOp::GtEq => {
                        let is_str_cmp = matches!(l_ty, Some(Type::String))
                            && matches!(r_ty, Some(Type::String));
                        if self.is_lib_mode || !is_str_cmp || are_both_numeric {
                            format!("({} >= {})", l, r)
                        } else {
                            format!("cp_gte({}, {})", l, r)
                        }
                    }
                    BinaryOp::Mod => {
                        if matches!(
                            l_ty,
                            Some(
                                Type::U8
                                    | Type::U16
                                    | Type::U32
                                    | Type::U64
                                    | Type::U128
                                    | Type::USize
                            )
                        ) {
                            format!("({} % {})", l, r)
                        } else if matches!(
                            l_ty,
                            Some(
                                Type::I8
                                    | Type::I16
                                    | Type::I32
                                    | Type::I64
                                    | Type::I128
                                    | Type::ISize
                                    | Type::F32
                                    | Type::F64
                            )
                        ) {
                            format!("@rem({}, {})", l, r)
                        } else {
                            let mid = self.tmp_counter;
                            self.tmp_counter += 1;
                            format!(
                                "(blk_mod_{id}: {{ const __ml_{id} = {l}; const __mr_{id} = {r}; const __mT_{id} = @TypeOf(__ml_{id}); break :blk_mod_{id} if (comptime (@typeInfo(__mT_{id}) == .int and @typeInfo(__mT_{id}).int.signedness == .signed) or @typeInfo(__mT_{id}) == .float) @rem(__ml_{id}, __mr_{id}) else (__ml_{id} % __mr_{id}); }})",
                                id = mid,
                                l = l,
                                r = r
                            )
                        }
                    }
                    BinaryOp::BitAnd => format!("({} & {})", l, r),
                    BinaryOp::BitOr => format!("({} | {})", l, r),
                    BinaryOp::BitXor => format!("({} ^ {})", l, r),
                    BinaryOp::Shl => format!("cp_shl({}, {})", l, r),
                    BinaryOp::Shr => format!("cp_shr({}, {})", l, r),
                    BinaryOp::LogicalAnd => format!("({} and {})", l, r),
                    BinaryOp::LogicalOr => match &*bin.right {
                        Expr::Continue(_) => {
                            let id = self.lambda_counter;
                            self.lambda_counter += 1;
                            format!(
                                "(blk_{id}: {{ if (!({})) continue; break :blk_{id} true; }})",
                                l
                            )
                        }
                        Expr::Break(_, val) => {
                            let id = self.lambda_counter;
                            self.lambda_counter += 1;
                            if let Some(v) = val {
                                let v_code = self.generate_expr(v);
                                format!(
                                    "(blk_{id}: {{ if (!({})) break {}; break :blk_{id} true; }})",
                                    l, v_code
                                )
                            } else {
                                format!(
                                    "(blk_{id}: {{ if (!({})) break; break :blk_{id} true; }})",
                                    l
                                )
                            }
                        }
                        Expr::Return(_, ret_expr) => {
                            let id = self.lambda_counter;
                            self.lambda_counter += 1;
                            let ret_stmt = self.build_ret_stmt_for_fallback(ret_expr.as_deref());
                            format!(
                                "(blk_{id}: {{ if (!({})) {{ {} }}; break :blk_{id} true; }})",
                                l, ret_stmt
                            )
                        }
                        _ => {
                            if self.is_errset_merge_operands(&bin.left, &bin.right) {
                                format!("({} || {})", l, r)
                            } else {
                                format!("({} or {})", l, r)
                            }
                        }
                    },
                    BinaryOp::Assign => {
                        if let Expr::Ident(id) = &*bin.left {
                            if id.sym == "_" {
                                format!("_ = {}", r)
                            } else {
                                format!("{} = {}", l, r)
                            }
                        } else {
                            format!("{} = {}", l, r)
                        }
                    }
                    BinaryOp::Repeat => {
                        format!(
                            "(comptime blk: {{ const _src = {0}; const _n: usize = {1}; const _info = @typeInfo(@TypeOf(_src)); if (_info == .pointer and _info.pointer.size == .one and @typeInfo(_info.pointer.child) == .array) {{ const _arr = _src.*; const _ai = @typeInfo(_info.pointer.child).array; const _tot = _ai.len * _n; if (_ai.sentinel_ptr) |_sp| {{ const _s = @as(*const _ai.child, @ptrCast(@alignCast(_sp))).*; var _out: [_tot : _s]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _arr[0.._ai.len]); }} _out[_tot] = _s; const _res = _out; break :blk &_res; }} else {{ var _out: [_tot]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _arr[0.._ai.len]); }} const _res = _out; break :blk &_res; }} }} else if (_info == .pointer and _info.pointer.size == .slice) {{ const _E = _info.pointer.child; const _tot = _src.len * _n; var _out: [_tot]_E = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _src.len .. (_i + 1) * _src.len], _src); }} const _res = _out; break :blk &_res; }} else {{ const _ai = _info.array; const _tot = _ai.len * _n; var _out: [_tot]_ai.child = undefined; for (0.._n) |_i| {{ @memcpy(_out[_i * _ai.len .. (_i + 1) * _ai.len], _src[0.._ai.len]); }} break :blk _out; }} }})",
                            l, r
                        )
                    }
                    _ => {
                        let op = match bin.op {
                            BinaryOp::Sub => "-",
                            BinaryOp::Mul => "*",
                            BinaryOp::Div => "/",
                            BinaryOp::WrappingAdd => "+%",
                            BinaryOp::WrappingSub => "-%",
                            BinaryOp::WrappingMul => "*%",
                            BinaryOp::SaturatingAdd => "+|",
                            BinaryOp::SaturatingSub => "-|",
                            BinaryOp::SaturatingMul => "*|",
                            BinaryOp::SaturatingShl => "<<|",
                            BinaryOp::Concat => "++",
                            _ => "",
                        };
                        format!("({} {} {})", l, op, r)
                    }
                }
            }
            Expr::Cast {
                expr,
                target_ty,
                span,
            } => {
                if let Expr::Ident(id) = &**expr {
                    self.uninitialized_vars.remove(&id.sym);
                }
                let resolved_ty = if let Type::RawPtr { inner, .. } = target_ty.as_ref() {
                    if **inner == Type::Any {
                        self.infer_cp_type(&Expr::Cast {
                            span: *span,
                            expr: expr.clone(),
                            target_ty: target_ty.clone(),
                        })
                        .unwrap_or_else(|| (**target_ty).clone())
                    } else {
                        (**target_ty).clone()
                    }
                } else {
                    (**target_ty).clone()
                };
                let target_zig_ty = self.map_type(&resolved_ty);
                fn unwrap_aligned(mut ty: &Type) -> &Type {
                    while let Type::Aligned { inner, .. } = ty {
                        ty = inner;
                    }
                    ty
                }
                fn is_int_ty(ty: &Type) -> bool {
                    match ty {
                        Type::U8
                        | Type::I8
                        | Type::U16
                        | Type::I16
                        | Type::I32
                        | Type::U32
                        | Type::I64
                        | Type::U64
                        | Type::U128
                        | Type::I128
                        | Type::ISize
                        | Type::USize => true,
                        Type::Ref(id) => {
                            matches!(
                                id.sym.as_str(),
                                "c_int"
                                    | "c_uint"
                                    | "c_short"
                                    | "c_ushort"
                                    | "c_long"
                                    | "c_ulong"
                                    | "c_char"
                                    | "c_uchar"
                            ) || ((id.sym.starts_with('u') || id.sym.starts_with('i'))
                                && id.sym.len() > 1
                                && id.sym[1..].chars().all(|c| c.is_ascii_digit()))
                        }
                        _ => false,
                    }
                }
                let resolved_ty_base = self.resolve_type_alias_deep(&resolved_ty).clone();
                let is_target_int = is_int_ty(&resolved_ty_base);
                match &**expr {
                    Expr::Borrow(inner, _) => {
                        let inner_code = self.generate_expr(inner);
                        let is_class_ref = if let Expr::Ident(id) = &**inner {
                            if let Some(ty) = self.var_cp_types.get(&id.sym) {
                                self.is_zig_heap_ptr_type(ty)
                            } else {
                                false
                            }
                        } else {
                            false
                        };
                        let target_is_slice = {
                            let t = target_zig_ty.trim();
                            t.starts_with("[]") || t.starts_with("[:")
                        };
                        if is_target_int {
                            let ptr_expr = if is_class_ref {
                                inner_code
                            } else {
                                format!("&({})", inner_code)
                            };
                            if target_zig_ty == "usize" {
                                format!("@intFromPtr({})", ptr_expr)
                            } else {
                                format!("cp_cast_int({}, @intFromPtr({}))", target_zig_ty, ptr_expr)
                            }
                        } else if target_is_slice {
                            format!("@as({}, &({}))", target_zig_ty, inner_code)
                        } else if is_class_ref
                            && matches!(resolved_ty, Type::RawPtr { depth: 1, .. })
                        {
                            format!(
                                "@as({}, @ptrCast(@alignCast({})))",
                                target_zig_ty, inner_code
                            )
                        } else {
                            format!(
                                "@as({}, @ptrCast(@alignCast(&({}))))",
                                target_zig_ty, inner_code
                            )
                        }
                    }
                    _ => {
                        let inner_code = self.generate_expr(expr);
                        let src_ty = self.infer_cp_type(expr);
                        let src_ty_base = src_ty
                            .as_ref()
                            .map(|t| self.resolve_type_alias_deep(t).clone());
                        let is_src_float = matches!(src_ty_base, Some(Type::F32 | Type::F64))
                            || matches!(
                                src_ty_base,
                                Some(Type::Ref(ref id))
                                    if matches!(
                                        id.sym.as_str(),
                                        "f16" | "f32" | "f64" | "f80" | "f128"
                                    )
                            );
                        let is_src_int = src_ty_base.as_ref().map_or(false, is_int_ty);
                        let is_src_ptr = matches!(
                            src_ty_base,
                            Some(
                                Type::RawPtr { .. }
                                    | Type::ManyRawPtr(_)
                                    | Type::CPtr(_)
                                    | Type::SentinelPtr(_, _)
                                    | Type::CStr
                            )
                        ) || matches!(
                            src_ty_base,
                            Some(Type::BorrowType { ref inner, .. })
                                if !matches!(
                                    unwrap_aligned(inner),
                                    Type::Array(_) | Type::String | Type::SentinelSlice(_, _)
                                )
                        );
                        let is_target_float = matches!(resolved_ty_base, Type::F32 | Type::F64)
                            || matches!(
                                resolved_ty_base,
                                Type::Ref(ref id)
                                    if matches!(
                                        id.sym.as_str(),
                                        "f16" | "f32" | "f64" | "f80" | "f128"
                                    )
                            );
                        let is_target_slice = matches!(
                            resolved_ty_base,
                            Type::Array(_) | Type::SentinelSlice(_, _) | Type::String
                        ) || matches!(
                            resolved_ty_base,
                            Type::BorrowType { ref inner, .. }
                                if matches!(
                                    unwrap_aligned(inner),
                                    Type::Array(_) | Type::SentinelSlice(_, _) | Type::String
                                )
                        ) || {
                            let t = target_zig_ty.trim();
                            t.starts_with("[]") || t.starts_with("[:")
                        };
                        let is_target_ptr = !is_target_slice
                            && matches!(
                                resolved_ty_base,
                                Type::RawPtr { .. }
                                    | Type::ManyRawPtr(_)
                                    | Type::CPtr(_)
                                    | Type::SentinelPtr(_, _)
                                    | Type::CStr
                                    | Type::BorrowType { .. }
                            );
                        let is_src_enum = if let Some(Type::Ref(ref id)) = src_ty_base {
                            self.enum_defs.contains_key(&id.sym)
                        } else {
                            false
                        };
                        let is_target_enum = if let Type::Ref(ref id) = resolved_ty_base {
                            self.enum_defs.contains_key(&id.sym)
                        } else {
                            false
                        };
                        let is_target_fn =
                            matches!(resolved_ty_base, Type::Fn(_, _) | Type::CFn(_, _));

                        if is_target_int {
                            if is_src_float {
                                format!("@as({}, @intFromFloat({}))", target_zig_ty, inner_code)
                            } else if is_src_ptr {
                                if target_zig_ty == "usize" {
                                    format!("@intFromPtr({})", inner_code)
                                } else {
                                    format!(
                                        "cp_cast_int({}, @intFromPtr({}))",
                                        target_zig_ty, inner_code
                                    )
                                }
                            } else if is_src_enum {
                                format!(
                                    "cp_cast_int({}, @intFromEnum({}))",
                                    target_zig_ty, inner_code
                                )
                            } else if inner_code.starts_with("@intCast(")
                                || inner_code.starts_with("@truncate(")
                                || inner_code.starts_with("@bitCast(")
                                || inner_code.starts_with("@enumFromInt(")
                                || inner_code.starts_with("@ptrFromInt(")
                                || inner_code.starts_with("@ptrCast(")
                                || inner_code.starts_with("@floatCast(")
                                || inner_code.starts_with("@intFromFloat(")
                            {
                                format!("@as({}, {})", target_zig_ty, inner_code)
                            } else if self.is_comptime {
                                format!(
                                    "(if (@typeInfo(@TypeOf({0})) == .@\"enum\") cp_cast_int({1}, @intFromEnum({0})) else if (@typeInfo(@TypeOf({0})) == .pointer and @typeInfo(@TypeOf({0})).pointer.size != .slice) cp_cast_int({1}, @intFromPtr({0})) else cp_cast_int({1}, {0}))",
                                    inner_code, target_zig_ty
                                )
                            } else {
                                format!(
                                    "(if (comptime @typeInfo(@TypeOf({0})) == .@\"enum\") cp_cast_int({1}, @intFromEnum({0})) else if (comptime @typeInfo(@TypeOf({0})) == .pointer and @typeInfo(@TypeOf({0})).pointer.size != .slice) cp_cast_int({1}, @intFromPtr({0})) else cp_cast_int({1}, {0}))",
                                    inner_code, target_zig_ty
                                )
                            }
                        } else if is_target_float {
                            if inner_code.starts_with("@bitCast(")
                                || inner_code.starts_with("@floatFromInt(")
                            {
                                format!("@as({}, {})", target_zig_ty, inner_code)
                            } else {
                                format!("cp_cast_float({}, {})", target_zig_ty, inner_code)
                            }
                        } else if is_target_ptr {
                            let is_zig_fixed_array = |ty: &str| {
                                let t = ty.trim();
                                t.starts_with('[')
                                    && !t.starts_with("[*")
                                    && !t.starts_with("[]")
                                    && !t.starts_with("[:")
                            };
                            let is_zig_slice = |ty: &str| {
                                let t = ty.trim();
                                t.starts_with("[]") || t.starts_with("[:")
                            };
                            if is_src_int {
                                format!(
                                    "@as({}, @ptrFromInt(@as(usize, @truncate({}))))",
                                    target_zig_ty, inner_code
                                )
                            } else if is_src_ptr {
                                if inner_code.starts_with("@ptrCast(") {
                                    format!("@as({}, @alignCast({}))", target_zig_ty, inner_code)
                                } else {
                                    format!(
                                        "@as({}, @ptrCast(@alignCast({})))",
                                        target_zig_ty, inner_code
                                    )
                                }
                            } else if matches!(src_ty_base, Some(Type::FixedArray(_, _)))
                                || matches!(src_ty_base, Some(Type::Ref(ref id)) if is_zig_fixed_array(&id.sym))
                                || (src_ty_base.is_none()
                                    && (is_zig_fixed_array(&self.infer_zig_type(None, Some(expr)))
                                        || self
                                            .locals
                                            .get(&inner_code)
                                            .map_or(false, |l| is_zig_fixed_array(l))))
                            {
                                format!("@as({}, @ptrCast(&({})))", target_zig_ty, inner_code)
                            } else if matches!(
                                src_ty_base,
                                Some(Type::String)
                                    | Some(Type::Array(_))
                                    | Some(Type::SentinelSlice(_, _))
                            ) || (src_ty_base.is_none()
                                && (is_zig_slice(&self.infer_zig_type(None, Some(expr)))
                                    || self
                                        .locals
                                        .get(&inner_code)
                                        .map_or(false, |l| is_zig_slice(l))))
                            {
                                format!(
                                    "@as({}, @ptrCast(@alignCast({}.ptr)))",
                                    target_zig_ty, inner_code
                                )
                            } else if inner_code.starts_with("@ptrCast(") {
                                format!("@as({}, @alignCast({}))", target_zig_ty, inner_code)
                            } else {
                                format!(
                                    "@as({}, @ptrCast(@alignCast({})))",
                                    target_zig_ty, inner_code
                                )
                            }
                        } else if is_target_enum {
                            let is_src_union = matches!(
                                src_ty,
                                Some(Type::Ref(ref id))
                                    if self
                                        .class_defs
                                        .get(&id.sym)
                                        .map_or(false, |c| c.is_union)
                            );
                            if inner_code.starts_with("@enumFromInt(")
                                || is_src_union
                                || is_src_enum
                            {
                                format!("@as({}, {})", target_zig_ty, inner_code)
                            } else if is_src_int {
                                format!("@as({}, @enumFromInt({}))", target_zig_ty, inner_code)
                            } else if self.is_comptime {
                                format!(
                                    "(if (@typeInfo(@TypeOf({1})) == .int or @typeInfo(@TypeOf({1})) == .comptime_int) @as({0}, @enumFromInt({1})) else @as({0}, {1}))",
                                    target_zig_ty, inner_code
                                )
                            } else {
                                format!(
                                    "(if (comptime @typeInfo(@TypeOf({1})) == .int or @typeInfo(@TypeOf({1})) == .comptime_int) @as({0}, @enumFromInt({1})) else @as({0}, {1}))",
                                    target_zig_ty, inner_code
                                )
                            }
                        } else if is_target_fn {
                            format!("@as({}, @ptrCast({}))", target_zig_ty, inner_code)
                        } else if matches!(resolved_ty_base, Type::Any) {
                            format!(
                                "@as({}, @ptrCast(@alignCast({})))",
                                target_zig_ty, inner_code
                            )
                        } else if matches!(resolved_ty_base, Type::Ref(_))
                            && !self.is_vector_type(&resolved_ty_base)
                            && !matches!(resolved_ty_base, Type::Ref(ref id) if self.class_defs.contains_key(&id.sym) || self.trait_defs.contains_key(&id.sym))
                        {
                            if inner_code.starts_with("@enumFromInt(")
                                || inner_code.starts_with("@truncate(")
                                || inner_code.starts_with("@intCast(")
                                || inner_code.starts_with("@bitCast(")
                                || inner_code.starts_with("@ptrCast(")
                                || inner_code.starts_with("@ptrFromInt(")
                                || inner_code.starts_with("@splat(")
                            {
                                format!("@as({}, {})", target_zig_ty, inner_code)
                            } else if self.is_comptime {
                                format!(
                                    "(if (@typeInfo({0}) == .@\"enum\" and (@typeInfo(@TypeOf({1})) == .int or @typeInfo(@TypeOf({1})) == .comptime_int)) @as({0}, @enumFromInt({1})) else if (@typeInfo({0}) == .int) (if (@typeInfo(@TypeOf({1})) == .@\"enum\") cp_cast_int({0}, @intFromEnum({1})) else if (@typeInfo(@TypeOf({1})) == .pointer and @typeInfo(@TypeOf({1})).pointer.size != .slice) cp_cast_int({0}, @intFromPtr({1})) else cp_cast_int({0}, {1})) else if (@typeInfo({0}) == .float) cp_cast_float({0}, {1}) else @as({0}, {1}))",
                                    target_zig_ty, inner_code
                                )
                            } else {
                                format!(
                                    "(if (comptime @typeInfo({0}) == .@\"enum\" and (@typeInfo(@TypeOf({1})) == .int or @typeInfo(@TypeOf({1})) == .comptime_int)) @as({0}, @enumFromInt({1})) else if (comptime @typeInfo({0}) == .int) (if (comptime @typeInfo(@TypeOf({1})) == .@\"enum\") cp_cast_int({0}, @intFromEnum({1})) else if (comptime @typeInfo(@TypeOf({1})) == .pointer and @typeInfo(@TypeOf({1})).pointer.size != .slice) cp_cast_int({0}, @intFromPtr({1})) else cp_cast_int({0}, {1})) else if (comptime @typeInfo({0}) == .float) cp_cast_float({0}, {1}) else @as({0}, {1}))",
                                    target_zig_ty, inner_code
                                )
                            }
                        } else if resolved_ty_base == Type::Bool {
                            if self.is_comptime {
                                format!(
                                    "(if (@typeInfo(@TypeOf({0})) == .bool) {0} else ({0} != 0))",
                                    inner_code
                                )
                            } else {
                                format!("(if (comptime @typeInfo(@TypeOf({0})) == .bool) {0} else ({0} != 0))", inner_code)
                            }
                        } else {
                            format!("@as({}, {})", target_zig_ty, inner_code)
                        }
                    }
                }
            }
            Expr::BitNot(inner) => {
                let inner_code = self.generate_expr(inner);
                format!("(~{})", inner_code)
            }
            Expr::Neg(inner) => {
                let inner_code = self.generate_expr(inner);
                if inner_code.starts_with('-') {
                    format!("(-({}))", inner_code)
                } else {
                    format!("(-{})", inner_code)
                }
            }
            Expr::Deref(inner) => {
                let inner_code = self.generate_expr(inner);
                if matches!(&**inner, Expr::Ident(_) | Expr::Member(_) | Expr::Deref(_)) {
                    format!("{}.*", inner_code)
                } else {
                    format!("({}).*", inner_code)
                }
            }
            Expr::Unwrap(inner) => {
                if let Expr::Ident(id) = &**inner {
                    if self.narrowed_null_vars.contains(&id.sym) {
                        let was = self.narrowed_null_vars.remove(&id.sym);
                        let inner_code = self.generate_expr(inner);
                        if was {
                            self.narrowed_null_vars.insert(id.sym.clone());
                        }
                        return if matches!(
                            &**inner,
                            Expr::Ident(_) | Expr::Member(_) | Expr::Deref(_)
                        ) {
                            format!("{}.?", inner_code)
                        } else {
                            format!("({}).?", inner_code)
                        };
                    }
                }
                let inner_code = self.generate_expr(inner);
                if matches!(&**inner, Expr::Ident(_) | Expr::Member(_) | Expr::Deref(_)) {
                    format!("{}.?", inner_code)
                } else {
                    format!("({}).?", inner_code)
                }
            }
            _ => unreachable!(),
        }
    }

    pub(crate) fn expr_to_zig_pure(&self, expr: &Expr) -> String {
        match expr {
            Expr::Ident(id) => id.sym.clone(),
            Expr::Lit(lit) => match lit {
                crate::ast::Lit::Int(n) => n.to_string(),
                crate::ast::Lit::Float(f) => f.to_string(),
                crate::ast::Lit::Str(s) => format!("\"{}\"", s),
                crate::ast::Lit::Bool(b) => b.to_string(),
                crate::ast::Lit::Null => "null".to_string(),
                crate::ast::Lit::Undefined => "undefined".to_string(),
            },
            Expr::Member(mem) => {
                if self.is_testing_allocator_member(mem) {
                    return "(if (@import(\"builtin\").is_test) std.testing.allocator else std.heap.page_allocator)".to_string();
                }
                format!("{}.{}", self.expr_to_zig_pure(&mem.obj), mem.prop.sym)
            }
            Expr::Bin(bin) => {
                let op_str = match bin.op {
                    BinaryOp::Eq => "==",
                    BinaryOp::NotEq => "!=",
                    BinaryOp::Lt => "<",
                    BinaryOp::LtEq => "<=",
                    BinaryOp::Gt => ">",
                    BinaryOp::GtEq => ">=",
                    BinaryOp::LogicalAnd => "and",
                    BinaryOp::LogicalOr => "or",
                    _ => "==",
                };
                format!(
                    "({} {} {})",
                    self.expr_to_zig_pure(&bin.left),
                    op_str,
                    self.expr_to_zig_pure(&bin.right)
                )
            }
            Expr::Neg(inner) => {
                let s = self.expr_to_zig_pure(inner);
                if s.starts_with('-') {
                    format!("(-({}))", s)
                } else {
                    format!("(-{})", s)
                }
            }
            Expr::Unwrap(inner) => {
                format!("{}.?", self.expr_to_zig_pure(inner))
            }
            _ => "true".to_string(),
        }
    }
}
