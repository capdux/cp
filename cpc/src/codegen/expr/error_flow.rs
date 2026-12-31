use super::super::*;

impl Codegen {
    pub(crate) fn is_sentinel_str_type(ty: &Type) -> bool {
        match ty {
            Type::CStr | Type::SentinelPtr(_, _) | Type::SentinelSlice(_, _) => true,
            Type::Ref(id) => id.sym == "cstring",
            Type::Optional(inner) | Type::ErrorUnion(inner) | Type::BorrowType { inner, .. } => {
                Self::is_sentinel_str_type(inner)
            }
            Type::ResultType { ok, .. } => Self::is_sentinel_str_type(ok),
            _ => false,
        }
    }

    pub(crate) fn is_type_expr(&self, expr: &Expr) -> bool {
        match expr {
            Expr::TypeVal { .. } => true,
            Expr::Zig(z) => {
                let s = z.code.trim_start();
                s.starts_with('*')
                    || s.starts_with('[')
                    || s.starts_with('?')
                    || s.starts_with("fn ")
                    || s.starts_with("fn(")
                    || s.starts_with("struct")
                    || s.starts_with("union")
                    || s.starts_with("enum")
                    || s.starts_with("packed ")
                    || s.starts_with("extern ")
                    || s == "anyopaque"
            }
            Expr::Ident(id) => {
                if self.type_param_names.contains(&id.sym) {
                    return true;
                }
                let is_prim_type = matches!(
                    id.sym.as_str(),
                    "i8" | "u8"
                        | "i16"
                        | "u16"
                        | "i32"
                        | "u32"
                        | "i64"
                        | "u64"
                        | "i128"
                        | "u128"
                        | "isize"
                        | "usize"
                        | "f16"
                        | "f32"
                        | "f64"
                        | "f80"
                        | "f128"
                        | "bool"
                        | "void"
                        | "string"
                        | "anyopaque"
                        | "type"
                        | "anyerror"
                        | "noreturn"
                ) || id.sym.starts_with("c_")
                    || ((id.sym.starts_with('u') || id.sym.starts_with('i'))
                        && id.sym.len() > 1
                        && id.sym[1..].chars().all(|c| c.is_ascii_digit()));
                if is_prim_type {
                    return true;
                }
                let is_local_val = self.locals.contains_key(&id.sym)
                    || (self.current_fn_params.contains(&id.sym)
                        && !self.type_param_names.contains(&id.sym));
                if is_local_val {
                    return false;
                }
                let is_explicit_type = self.type_aliases.contains_key(&id.sym)
                    || self.class_defs.contains_key(&id.sym)
                    || self.enum_defs.contains_key(&id.sym)
                    || self.trait_defs.contains_key(&id.sym)
                    || self.type_namespace_vars.contains(&id.sym);
                let is_value_class_type = self.value_classes.contains(&id.sym)
                    && !Self::is_all_caps_const_ident(&id.sym)
                    && id
                        .sym
                        .chars()
                        .next()
                        .map_or(false, |c| c.is_ascii_uppercase());
                if is_explicit_type || is_value_class_type {
                    return true;
                }
                if self.globals.contains(&id.sym) {
                    return false;
                }
                self.in_type_expr_ctx
                    && id
                        .sym
                        .chars()
                        .next()
                        .map_or(false, |c| c.is_ascii_uppercase())
                    && !Self::is_all_caps_const_ident(&id.sym)
            }
            Expr::Borrow(inner, _) => self.is_type_expr(inner),
            Expr::Question(inner) => self.is_type_expr(inner),
            Expr::Member(mem) => {
                let prop_upper = mem
                    .prop
                    .sym
                    .chars()
                    .next()
                    .map_or(false, |c| c.is_ascii_uppercase())
                    && !Self::is_all_caps_const_ident(&mem.prop.sym);
                prop_upper
                    && (self.in_type_expr_ctx
                        || self.is_type_expr(&mem.obj)
                        || matches!(&*mem.obj, Expr::Ident(o) if self.type_namespace_vars.contains(&o.sym) || o.sym == "std"))
            }
            Expr::Builtin(b) => matches!(
                b.name.as_str(),
                "@This" | "@TypeOf" | "@FieldType" | "@Type" | "@Vector" | "@Int" | "@Child"
            ),
            Expr::Call(c) => {
                self.in_type_expr_ctx
                    || matches!(&*c.callee, Expr::Ident(id) if self.class_defs.contains_key(&id.sym) || self.type_aliases.contains_key(&id.sym))
            }
            _ => false,
        }
    }

    pub(crate) fn generate_expr_error_flow(&mut self, expr: &Expr) -> String {
        match expr {
            Expr::Question(inner) => {
                let is_optional_type_ctx =
                    self.in_container_const || self.in_type_expr_ctx || self.is_type_expr(inner);
                if is_optional_type_ctx {
                    let saved = self.in_type_expr_ctx;
                    self.in_type_expr_ctx = true;
                    let exp = self.generate_expr(inner);
                    self.in_type_expr_ctx = saved;
                    return format!("?{}", exp);
                }
                let old_in_try = self.in_try_region;
                self.in_try_region = false;
                let inner_ty = self.infer_cp_type(inner);
                let exp = self.generate_expr(inner);
                self.in_try_region = old_in_try;

                if self.is_lib_mode && self.try_catch_target.is_none() {
                    return format!("try {}", exp);
                }

                let id = self.lambda_counter;
                self.lambda_counter += 1;

                match inner_ty {
                    Some(Type::ResultType {
                        ok: _,
                        err: src_err,
                    }) => {
                        if self.is_lib_mode && self.try_catch_target.is_none() {
                            return format!("try {}", exp);
                        }
                        let is_fn_native = match &self.current_fn_ret_ty {
                            Some(Type::ResultType { err: fn_err, .. }) => {
                                self.is_native_error_union_err(fn_err)
                            }
                            Some(Type::ErrorUnion(_)) => true,
                            _ => false,
                        };

                        let err_stmt = if let Some((blk_label, err_var, flag_var, target_err)) =
                            self.try_catch_target.clone()
                        {
                            self.verify_error_type_compatibility(&src_err, &target_err);
                            let tgt_zig = self.map_error_type(&target_err);
                            format!(
                                "const __e_{id} = cp_unwrap_err_val(__r_{id}); {err_var} = cp_convert_err({tgt_zig}, __e_{id}); {flag_var} = true; break :{blk_label};"
                            )
                        } else if let Some(Type::ResultType { err: fn_err, .. }) =
                            self.current_fn_ret_ty.clone()
                        {
                            self.verify_error_type_compatibility(&src_err, &fn_err);
                            let tgt_zig = self.map_error_type(&fn_err);
                            if is_fn_native {
                                format!("const __e_{id} = cp_unwrap_err_val(__r_{id}); return cp_convert_err({tgt_zig}, __e_{id});")
                            } else {
                                format!("const __e_{id} = cp_unwrap_err_val(__r_{id}); return .{{ .err = cp_convert_err({tgt_zig}, __e_{id}) }};")
                            }
                        } else if is_fn_native {
                            format!(
                                "const __e_{id} = cp_unwrap_err_val(__r_{id}); return __e_{id};"
                            )
                        } else {
                            panic!("CP Compile Error: Operator '?' cannot be used on '!Error' expression inside a function that does not return '!Error'");
                        };

                        format!(
                            "(blk_q_{id}: {{ const __r_{id} = {exp}; if (cp_is_result_ok(__r_{id})) {{ break :blk_q_{id} cp_unwrap_result_ok(__r_{id}); }} {err_stmt} }})"
                        )
                    }
                    Some(Type::Optional(_)) => {
                        let is_ambiguous_class_call = if !self.ambiguous_class_names.is_empty() {
                            if let Expr::Call(c) = &**inner {
                                if let Expr::Member(m) = &*c.callee {
                                    if let Expr::Ident(id) = &*m.obj {
                                        self.ambiguous_class_names.contains(&id.sym)
                                    } else {
                                        false
                                    }
                                } else {
                                    false
                                }
                            } else {
                                false
                            }
                        } else {
                            false
                        };
                        let null_ret = match &self.current_fn_ret_ty {
                            Some(Type::ResultType {
                                ok: fn_ok,
                                err: fn_err,
                            }) if matches!(&**fn_ok, Type::Optional(_)) => {
                                if self.is_native_error_union_err(fn_err) {
                                    "return null;"
                                } else {
                                    "return .{ .ok = null };"
                                }
                            }
                            Some(Type::ErrorUnion(fn_ok)) if matches!(&**fn_ok, Type::Optional(_)) => {
                                "return null;"
                            }
                            Some(Type::Optional(_)) => "return null;",
                            Some(Type::ResultType { .. } | Type::ErrorUnion(_))
                                if is_ambiguous_class_call =>
                            {
                                return format!("try {}", exp);
                            }
                            _ => panic!(
                                "CP Compile Error: Operator '?' cannot bubble 'null' from '?T' inside a function that does not return an optional '?U' type (in fn '{}', expr '{}')",
                                self.current_zig_fn_name,
                                exp
                            ),
                        };
                        format!(
                            "(blk_q_{id}: {{ const __v_{id} = {exp}; if (__v_{id} == null) {null_ret} break :blk_q_{id} __v_{id}.?; }})"
                        )
                    }
                    _ => format!("try {}", exp),
                }
            }
            Expr::QuestionFallback {
                expr: inner,
                fallback,
                is_return_fallback,
            } => {
                let old_in_try = self.in_try_region;
                self.in_try_region = false;
                let inner_ty = self.infer_cp_type(inner);
                let exp = self.generate_expr(inner);
                self.in_try_region = old_in_try;
                let id = self.lambda_counter;
                self.lambda_counter += 1;

                let is_inner_optional = matches!(inner_ty, Some(Type::Optional(_)));
                let is_inner_error_and_optional = match &inner_ty {
                    Some(Type::ResultType { ok, .. }) => matches!(&**ok, Type::Optional(_)),
                    Some(Type::ErrorUnion(ok)) => matches!(&**ok, Type::Optional(_)),
                    _ => false,
                };

                if *is_return_fallback || matches!(&**fallback, Expr::Return(_, _)) {
                    let ret_inner = match &**fallback {
                        Expr::Return(_, val) => val.as_deref(),
                        other => Some(other),
                    };
                    let ret_stmt = self.build_ret_stmt_for_fallback(ret_inner);

                    if self.is_lib_mode {
                        if is_inner_error_and_optional {
                            format!("((({exp}) catch {{ {ret_stmt} }}) orelse {{ {ret_stmt} }})")
                        } else if is_inner_optional {
                            format!("(({exp}) orelse {{ {ret_stmt} }})")
                        } else {
                            format!("(({exp}) catch {{ {ret_stmt} }})")
                        }
                    } else {
                        format!(
                            "(blk_qf_{id}: {{ const __r_{id} = {exp}; if (cp_has_ok_val(__r_{id})) break :blk_qf_{id} cp_unwrap_ok_val(__r_{id}); {ret_stmt} }})"
                        )
                    }
                } else if matches!(&**fallback, Expr::Continue(_)) {
                    if self.is_lib_mode {
                        if is_inner_error_and_optional {
                            format!("((({exp}) catch continue) orelse continue)")
                        } else if is_inner_optional {
                            format!("(({exp}) orelse continue)")
                        } else {
                            format!("(({exp}) catch continue)")
                        }
                    } else {
                        format!(
                            "(blk_qf_{id}: {{ const __r_{id} = {exp}; if (cp_has_ok_val(__r_{id})) break :blk_qf_{id} cp_unwrap_ok_val(__r_{id}); continue; }})"
                        )
                    }
                } else if let Expr::Break(_, val) = &**fallback {
                    let brk_action = if let Some(v) = val {
                        format!("break {}", self.generate_expr(v))
                    } else {
                        "break".to_string()
                    };
                    if self.is_lib_mode {
                        if is_inner_error_and_optional {
                            format!("((({exp}) catch {brk_action}) orelse {brk_action})")
                        } else if is_inner_optional {
                            format!("(({exp}) orelse {brk_action})")
                        } else {
                            format!("(({exp}) catch {brk_action})")
                        }
                    } else {
                        format!(
                            "(blk_qf_{id}: {{ const __r_{id} = {exp}; if (cp_has_ok_val(__r_{id})) break :blk_qf_{id} cp_unwrap_ok_val(__r_{id}); {brk_action}; }})"
                        )
                    }
                } else {
                    let raw_fb_c = self.generate_expr(fallback);
                    let fb_c = if matches!(&**fallback, Expr::Lit(Lit::Str(_)))
                        && !inner_ty.as_ref().is_some_and(Self::is_sentinel_str_type)
                    {
                        format!("@as([]const u8, {})", raw_fb_c)
                    } else {
                        raw_fb_c
                    };
                    if self.is_lib_mode {
                        if is_inner_error_and_optional {
                            format!("((({exp}) catch {fb_c}) orelse {fb_c})")
                        } else if is_inner_optional {
                            format!("(({exp}) orelse {fb_c})")
                        } else {
                            format!("(({exp}) catch {fb_c})")
                        }
                    } else {
                        format!(
                            "(blk_qf_{id}: {{ const __r_{id} = {exp}; if (cp_has_ok_val(__r_{id})) break :blk_qf_{id} cp_unwrap_ok_val(__r_{id}); break :blk_qf_{id} cp_val({fb_c}); }})"
                        )
                    }
                }
            }
            Expr::NullCoalesce { left, right } => {
                let old_in_try = self.in_try_region;
                self.in_try_region = false;
                let l_ty = self.infer_cp_type(left);
                if matches!(
                    l_ty,
                    Some(Type::ResultType { .. }) | Some(Type::ErrorUnion(_))
                ) {
                    panic!(
                        "CP Compile Error: Operator '??' can only be used on optional '?T' for null coalescing; for '!Error' types use '? default' or 'catch'"
                    );
                }
                let l_code = self.generate_expr(left);
                self.in_try_region = old_in_try;

                match &**right {
                    Expr::Continue(_) => {
                        format!("(({}) orelse continue)", l_code)
                    }
                    Expr::LabeledContinue(_, label) => {
                        format!("(({}) orelse continue :{})", l_code, label.sym)
                    }
                    Expr::Break(_, val) => {
                        if let Some(v) = val {
                            let v_code = self.generate_expr(v);
                            format!("(({}) orelse break {})", l_code, v_code)
                        } else {
                            format!("(({}) orelse break)", l_code)
                        }
                    }
                    Expr::LabeledBreak(_, label, val) => {
                        if let Some(v) = val {
                            let v_code = self.generate_expr(v);
                            format!("(({}) orelse break :{} {})", l_code, label.sym, v_code)
                        } else {
                            format!("(({}) orelse break :{})", l_code, label.sym)
                        }
                    }
                    Expr::Return(_, ret_expr) => {
                        let ret_stmt = self.build_ret_stmt_for_fallback(ret_expr.as_deref());
                        format!("(({}) orelse {{ {} }})", l_code, ret_stmt)
                    }
                    Expr::LabeledBlock { label: None, block } => {
                        let old_case = std::mem::take(&mut self.current_case_content);
                        for s in &block.body {
                            self.generate_stmt(s);
                        }
                        let body_code = std::mem::replace(&mut self.current_case_content, old_case);
                        format!("(({}) orelse {{\n{}\n}})", l_code, body_code.trim_end())
                    }
                    _ => {
                        let raw_r_code = self.generate_expr(right);
                        let r_code = if matches!(&**right, Expr::Lit(Lit::Str(_)))
                            && !l_ty.as_ref().is_some_and(Self::is_sentinel_str_type)
                        {
                            format!("@as([]const u8, {})", raw_r_code)
                        } else {
                            raw_r_code
                        };
                        let r_trimmed = r_code.trim();
                        let is_rhs_noreturn = r_trimmed == "unreachable"
                            || r_trimmed.starts_with("@panic(")
                            || r_trimmed.starts_with("@compileError(");
                        if self.is_lib_mode {
                            if r_trimmed == "unreachable" {
                                format!("(({}) orelse unreachable)", l_code)
                            } else {
                                format!("(({}) orelse ({}))", l_code, r_code)
                            }
                        } else if is_rhs_noreturn {
                            let id = self.lambda_counter;
                            self.lambda_counter += 1;
                            format!(
                                "(blk_nc_{id}: {{ const __nc_l_{id} = ({l}); if (comptime @typeInfo(@TypeOf(__nc_l_{id})) == .optional) {{ break :blk_nc_{id} (__nc_l_{id} orelse {r}); }} else if (comptime @typeInfo(@TypeOf(__nc_l_{id})) == .null) {{ {r}; }} else {{ break :blk_nc_{id} __nc_l_{id}; }} }})",
                                id = id,
                                l = l_code,
                                r = r_trimmed,
                            )
                        } else {
                            let id = self.lambda_counter;
                            self.lambda_counter += 1;
                            format!(
                                "(blk_nc_{id}: {{ const __nc_l_{id} = ({l}); if (comptime @typeInfo(@TypeOf(__nc_l_{id})) == .optional) {{ break :blk_nc_{id} __nc_l_{id} orelse ({r}); }} else if (comptime @typeInfo(@TypeOf(__nc_l_{id})) == .null) {{ break :blk_nc_{id} ({r}); }} else {{ break :blk_nc_{id} __nc_l_{id}; }} }})",
                                id = id,
                                l = l_code,
                                r = r_code,
                            )
                        }
                    }
                }
            }
            Expr::Catch {
                expr: inner,
                err_ident,
                body,
                ..
            } => {
                let old_in_try = self.in_try_region;
                self.in_try_region = false;
                let inner_ty = self.infer_cp_type(inner);
                let exp = self.generate_expr(inner);
                self.in_try_region = old_in_try;
                let id = self.lambda_counter;
                self.lambda_counter += 1;
                let blk_label = format!("blk_catch_{}", id);
                let old_vars = self.var_cp_types.clone();
                let old_locals = self.locals.clone();
                let old_block_locals = self.block_locals.clone();
                let old_local_renames = self.local_renames.clone();
                let err_bind = err_ident
                    .as_ref()
                    .map(|i| {
                        if i.sym == "_" {
                            "_".to_string()
                        } else {
                            self.bind_local_zig_name(&i.sym)
                        }
                    })
                    .unwrap_or_else(|| format!("__ce_{}", id));
                if let Some(eid) = err_ident {
                    self.block_locals.insert(eid.sym.clone());
                    if let Some(Type::ResultType { err, .. }) = &inner_ty {
                        self.var_cp_types
                            .insert(eid.sym.clone(), self.error_type_to_cp_type(err));
                        self.locals
                            .insert(eid.sym.clone(), self.map_error_type(err));
                    } else {
                        self.locals.insert(eid.sym.clone(), "anyerror".to_string());
                    }
                }

                let payload_cp_ty = match &inner_ty {
                    Some(Type::ErrorUnion(t)) => Some(t.as_ref()),
                    Some(Type::ResultType { ok, .. }) => Some(ok.as_ref()),
                    _ => None,
                };
                let target_payload_ty = payload_cp_ty.map(|t| self.map_type(t));
                let target_payload_in_scope = target_payload_ty
                    .as_deref()
                    .map(|t| self.is_zig_type_ident_in_scope(t))
                    .unwrap_or(false);

                let catch_arm_body = match &**body {
                    Stmt::Expr(e) => {
                        if matches!(e, Expr::Bin(bin) if bin.op == BinaryOp::Assign) {
                            let saved = self.current_case_content.clone();
                            self.current_case_content.clear();
                            self.generate_stmt(body);
                            let default_val = if let Some(ty_str) = &target_payload_ty {
                                match ty_str.as_str() {
                                    "bool" => "false",
                                    "void" => "{}",
                                    s if s.starts_with('?') => "null",
                                    _ => "undefined",
                                }
                            } else {
                                "{}"
                            };
                            let brk = if default_val == "null" || default_val == "undefined" {
                                format!("break :{} {};", blk_label, default_val)
                            } else if let Some(ty_str) = &target_payload_ty {
                                if target_payload_in_scope {
                                    format!(
                                        "break :{} @as({}, {});",
                                        blk_label, ty_str, default_val
                                    )
                                } else {
                                    format!("break :{} {};", blk_label, default_val)
                                }
                            } else {
                                format!("break :{} {};", blk_label, default_val)
                            };
                            self.write_to_case(&brk);
                            let code = self.current_case_content.trim().to_string();
                            self.current_case_content = saved;
                            code
                        } else {
                            let ec = if let Some(inner_t) = payload_cp_ty {
                                if let Some(tuple_lit) =
                                    self.generate_expr_with_expected_tuple(e, inner_t)
                                {
                                    tuple_lit
                                } else if let Some(arr_lit) =
                                    self.generate_expr_with_expected_fixed_array(e, inner_t)
                                {
                                    arr_lit
                                } else {
                                    self.generate_expr(e)
                                }
                            } else {
                                self.generate_expr(e)
                            };
                            if self.is_noreturn_catch_expr(e, &ec) {
                                format!("{};", ec)
                            } else if ec == "null" || ec == "undefined" {
                                format!("break :{} {};", blk_label, ec)
                            } else if let Some(ty_str) = &target_payload_ty {
                                if ty_str == "[]u8" && matches!(e, Expr::Lit(Lit::Str(_))) {
                                    format!(
                                        "break :{} @constCast(@as([]const u8, {}));",
                                        blk_label, ec
                                    )
                                } else if target_payload_in_scope {
                                    format!("break :{} @as({}, {});", blk_label, ty_str, ec)
                                } else {
                                    format!("break :{} {};", blk_label, ec)
                                }
                            } else {
                                format!("break :{} {};", blk_label, ec)
                            }
                        }
                    }
                    Stmt::Return(_) => {
                        let saved = self.current_case_content.clone();
                        self.current_case_content.clear();
                        self.generate_stmt(body);
                        let ret_s = self.current_case_content.trim().to_string();
                        self.current_case_content = saved;
                        ret_s
                    }
                    Stmt::Block(b) | Stmt::UnsafeBlock(b) | Stmt::ArenaBlock(b) => {
                        let saved = self.current_case_content.clone();
                        self.current_case_content.clear();
                        let len = b.body.len();
                        for (idx, s) in b.body.iter().enumerate() {
                            if idx + 1 == len {
                                if let Stmt::Expr(e) = s {
                                    if matches!(e, Expr::Bin(bin) if bin.op == BinaryOp::Assign) {
                                        self.generate_stmt(s);
                                        if let Some(ty_str) = &target_payload_ty {
                                            let default_val = match ty_str.as_str() {
                                                "bool" => "false",
                                                "void" => "{}",
                                                s if s.starts_with('?') => "null",
                                                _ => "undefined",
                                            };
                                            if default_val == "null"
                                                || default_val == "undefined"
                                                || !target_payload_in_scope
                                            {
                                                self.write_to_case(&format!(
                                                    "break :{} {};",
                                                    blk_label, default_val
                                                ));
                                            } else {
                                                self.write_to_case(&format!(
                                                    "break :{} @as({}, {});",
                                                    blk_label, ty_str, default_val
                                                ));
                                            }
                                        } else {
                                            self.write_to_case(&format!(
                                                "break :{} {{}};",
                                                blk_label
                                            ));
                                        }
                                        continue;
                                    }
                                    let ec = if let Some(inner_t) = payload_cp_ty {
                                        if let Some(tuple_lit) =
                                            self.generate_expr_with_expected_tuple(e, inner_t)
                                        {
                                            tuple_lit
                                        } else if let Some(arr_lit) =
                                            self.generate_expr_with_expected_fixed_array(e, inner_t)
                                        {
                                            arr_lit
                                        } else {
                                            self.generate_expr(e)
                                        }
                                    } else {
                                        self.generate_expr(e)
                                    };
                                    if self.is_noreturn_catch_expr(e, &ec) {
                                        self.write_to_case(&format!("{};", ec));
                                    } else if ec == "null" || ec == "undefined" {
                                        self.write_to_case(&format!(
                                            "break :{} {};",
                                            blk_label, ec
                                        ));
                                    } else if let Some(ty_str) = &target_payload_ty {
                                        if ty_str == "[]u8" && matches!(e, Expr::Lit(Lit::Str(_))) {
                                            self.write_to_case(&format!(
                                                "break :{} @constCast(@as([]const u8, {}));",
                                                blk_label, ec
                                            ));
                                        } else if target_payload_in_scope {
                                            self.write_to_case(&format!(
                                                "break :{} @as({}, {});",
                                                blk_label, ty_str, ec
                                            ));
                                        } else {
                                            self.write_to_case(&format!(
                                                "break :{} {};",
                                                blk_label, ec
                                            ));
                                        }
                                    } else {
                                        self.write_to_case(&format!(
                                            "break :{} {};",
                                            blk_label, ec
                                        ));
                                    }
                                } else {
                                    self.generate_stmt(s);
                                }
                            } else {
                                self.generate_stmt(s);
                            }
                        }
                        let blk_s = self.current_case_content.trim().to_string();
                        self.current_case_content = saved;
                        blk_s
                    }
                    _ => {
                        let saved = self.current_case_content.clone();
                        self.current_case_content.clear();
                        self.generate_stmt(body);
                        let s_str = self.current_case_content.trim().to_string();
                        self.current_case_content = saved;
                        s_str
                    }
                };

                self.var_cp_types = old_vars;
                self.locals = old_locals;
                self.block_locals = old_block_locals;
                self.local_renames = old_local_renames;

                let is_native_err = match &inner_ty {
                    Some(Type::ResultType { err, .. }) => self.is_native_error_union_err(err),
                    _ => true,
                };

                let err_suppress = if err_bind == "_" {
                    String::new()
                } else {
                    format!("_ = &{err_bind}; ")
                };

                if is_native_err {
                    if catch_arm_body == "unreachable;" && err_ident.is_none() {
                        return format!("(({exp}) catch unreachable)");
                    }
                    if catch_arm_body == format!("break :{} null;", blk_label)
                        && err_ident.is_none()
                    {
                        return format!("(({exp}) catch null)");
                    }
                    if err_ident.as_ref().map_or(false, |id| id.sym == "_") {
                        return format!(
                            "({blk_label}: {{ break :{blk_label} (({exp}) catch {{ {catch_arm_body} }}); }})"
                        );
                    }
                    return format!(
                        "({blk_label}: {{ break :{blk_label} (({exp}) catch |{err_bind}| {{ {err_suppress}{catch_arm_body} }}); }})"
                    );
                }

                format!(
                    "({blk_label}: {{ const __r_{id} = {exp}; if (comptime is_cp_result(@TypeOf(__r_{id}))) {{ switch (__r_{id}) {{ .ok => |__v_{id}| break :{blk_label} __v_{id}, .err => |{err_bind}| {{ {err_suppress}{catch_arm_body} }} }} }} else {{ break :{blk_label} (__r_{id} catch |{err_bind}| {{ {err_suppress}{catch_arm_body} }}); }} }})"
                )
            }
            Expr::ErrWrap(inner) => self.generate_err_value(inner, None),
            Expr::BoxNew(inner) => {
                let trait_name = self.expected_box_trait.clone().unwrap_or_else(|| {
                    panic!("CP Compile Error: Box.new(...) requires a known Box<dyn Trait> target type")
                });
                let inner_unwrapped = match &**inner {
                    Expr::Move(mv) => &**mv,
                    other => other,
                };
                let cls_name = match inner_unwrapped {
                    Expr::Ident(id) => {
                        if self.moved_vars.contains(&id.sym) {
                            self.panic_compile_error_at(
                                id.span,
                                format!("Use of moved value '{}'", id.sym),
                            );
                        }
                        if self.var_borrow_sources.contains_key(&id.sym)
                            || (self.current_fn_params.contains(&id.sym)
                                && !self.move_fn_params.contains(&id.sym))
                        {
                            panic!(
                                "CP Compile Error: Box.new() requires ownership of '{}'; cannot box a borrowed reference",
                                id.sym
                            );
                        }
                        self.check_active_borrows_before_move(&id.sym);
                        self.resolve_var_type_name(&id.sym).unwrap_or_else(|| {
                            panic!(
                                "CP Compile Error: Cannot determine concrete type of '{}' for Box.new()",
                                id.sym
                            )
                        })
                    }
                    Expr::New(nc) => match &*nc.callee {
                        Expr::Ident(cid) => cid.sym.clone(),
                        _ => panic!("CP Compile Error: Invalid New expression inside Box.new()"),
                    },
                    other => {
                        if let Some(Type::Ref(cid)) = self.infer_cp_type(other) {
                            cid.sym.clone()
                        } else {
                            panic!("CP Compile Error: Cannot determine concrete type for Box.new()")
                        }
                    }
                };
                let implements = self
                    .class_defs
                    .get(&cls_name)
                    .map_or(false, |c| c.implements.iter().any(|i| i.sym == trait_name));
                if !implements {
                    panic!(
                        "CP Compile Error: Type '{}' does not implement trait '{}' required by Box<dyn {}>",
                        cls_name, trait_name, trait_name
                    );
                }
                let inner_code = self.generate_expr(inner);
                let move_stmt = if let Expr::Ident(id) = &**inner {
                    self.moved_vars.insert(id.sym.clone());
                    if !self.is_state_machine && self.drop_flag_vars.contains(&id.sym) {
                        format!("__{}_moved = true; ", id.sym)
                    } else {
                        String::new()
                    }
                } else {
                    String::new()
                };
                let id = self.lambda_counter;
                self.lambda_counter += 1;
                format!(
                    "(blk_box_{id}: {{ const __b_ptr_{id} = {inner_code}; {move_stmt}break :blk_box_{id} {trait_name}{{ .ptr = @ptrCast(__b_ptr_{id}), .vtable = &vtable_{trait_name}_{cls_name} }}; }})"
                )
            }
            Expr::Downcast {
                obj,
                target_ty,
                is_mut,
            } => {
                if let Expr::Ident(id) = &**obj {
                    if *is_mut {
                        if let Some((_, is_m)) = self.var_borrow_sources.get(&id.sym) {
                            if !*is_m {
                                panic!(
                                    "CP Compile Error: Cannot take mutable downcast borrow from read-only borrow '{}'",
                                    id.sym
                                );
                            }
                        } else if self.current_fn_params.contains(&id.sym)
                            && !self.mutable_fn_params.contains(&id.sym)
                        {
                            panic!(
                                "CP Compile Error: Cannot take mutable downcast borrow from read-only parameter '{}'",
                                id.sym
                            );
                        }
                    }
                    self.check_borrow_conflict(&id.sym, *is_mut);
                }
                let obj_code = self.generate_expr(obj);
                format!("{}.downcast({})", obj_code, target_ty.sym)
            }
            Expr::EnumInit(ei) => {
                let fields_slice = ei.fields.as_deref().unwrap_or(&[]);
                let tuple_slice = ei.tuple_args.as_deref().unwrap_or(&[]);
                if ei.variant_name.sym.is_empty() && !ei.enum_name.sym.is_empty() {
                    let mut target_sym = ei.enum_name.sym.clone();
                    while let Some(ta) = self.type_aliases.get(&target_sym) {
                        if let Type::Ref(ref tid) = ta.target_ty {
                            target_sym = tid.sym.clone();
                        } else {
                            break;
                        }
                    }
                    let base_name = target_sym.split('<').next().unwrap_or(&target_sym);
                    let cls_opt = self.class_defs.get(base_name).cloned().or_else(|| {
                        if base_name == "@This()" || base_name == "Self" {
                            self.current_class_name
                                .as_deref()
                                .and_then(|cn| self.class_defs.get(cn).cloned())
                        } else {
                            None
                        }
                    });
                    if let Some(ref cls) = cls_opt {
                        if cls.is_static {
                            panic!(
                                "CP Compile Error: Cannot instantiate static class or struct '{}'",
                                ei.enum_name.sym
                            );
                        }
                    }
                    let mut subst_map: std::collections::HashMap<String, String> =
                        std::collections::HashMap::new();
                    let mut generic_args_match_self = true;
                    if let Some(pos) = target_sym.find('<') {
                        if target_sym.ends_with('>') {
                            let args_str = &target_sym[pos + 1..target_sym.len() - 1];
                            let parts = Self::split_generic_args_str(args_str);
                            if let Some(ref cls) = cls_opt {
                                if parts.len() != cls.generic_params.len() {
                                    generic_args_match_self = false;
                                }
                                for (gp, arg) in cls.generic_params.iter().zip(parts.iter()) {
                                    let param_name = match gp {
                                        GenericParam::Type { ident, .. } => &ident.sym,
                                        GenericParam::Const { ident, .. } => &ident.sym,
                                    };
                                    if arg.trim() != param_name.as_str() {
                                        generic_args_match_self = false;
                                    }
                                    subst_map.insert(param_name.clone(), arg.clone());
                                }
                            }
                        }
                    }
                    let mapped_name = if self.current_class_name.as_deref() == Some(base_name)
                        && generic_args_match_self
                        && cls_opt
                            .as_ref()
                            .map_or(false, |c| !c.generic_params.is_empty())
                    {
                        "@This()".to_string()
                    } else if !ei.enum_name.sym.contains('<')
                        && cls_opt
                            .as_ref()
                            .map_or(false, |c| !c.generic_params.is_empty())
                    {
                        if let Some(Type::Ref(ret_id)) = &self.current_fn_ret_ty {
                            if ret_id.sym.starts_with(&format!("{}<", base_name)) {
                                self.map_type_name(&ret_id.sym)
                            } else {
                                self.map_type_name(&ei.enum_name.sym)
                            }
                        } else {
                            self.map_type_name(&ei.enum_name.sym)
                        }
                    } else {
                        self.map_type_name(&ei.enum_name.sym)
                    };
                    if let Some(tuple_args) = &ei.tuple_args {
                        let args_str: Vec<String> = tuple_args
                            .iter()
                            .map(|a| {
                                let raw = self.generate_expr(a);
                                self.wrap_raii_move_expr(a, raw)
                            })
                            .collect();
                        return format!("{}{{ {} }}", mapped_name, args_str.join(", "));
                    }
                    let enum_opt = self.enum_defs.get(base_name).cloned();
                    let mut s = format!("{}{{ ", mapped_name);
                    for (idx, f) in fields_slice.iter().enumerate() {
                        let field_ty_opt = cls_opt
                            .as_ref()
                            .and_then(|cls| cls.fields.iter().find(|fl| fl.ident.sym == f.key.sym))
                            .map(|cf| {
                                let mut ty = cf.ty.clone();
                                if !subst_map.is_empty() {
                                    Self::subst_type_simple(&mut ty, &subst_map);
                                }
                                ty
                            });
                        let is_void_field = matches!(field_ty_opt, Some(Type::Void))
                            || matches!(&field_ty_opt, Some(Type::Ref(id)) if id.sym == "void")
                            || enum_opt.as_ref().map_or(false, |en| {
                                en.variants.iter().any(|v| {
                                    v.ident.sym == f.key.sym
                                        && ((v.fields.is_none()
                                            && v.tuple_type.is_none()
                                            && v.from_err.is_none())
                                            || matches!(v.tuple_type, Some(Type::Void)))
                                })
                            });
                        let raw_val_code = if let Some(ref field_ty) = field_ty_opt {
                            self.generate_expr_with_expected_field_type(&f.val, field_ty)
                        } else {
                            self.generate_expr(&f.val)
                        };
                        let val_code = self.wrap_raii_move_expr(&f.val, raw_val_code);
                        let val_out = if val_code == ".{}"
                            && (is_void_field
                                || matches!(f.key.sym.as_str(), "null" | "none" | "void"))
                        {
                            "{}"
                        } else {
                            val_code.as_str()
                        };
                        s.push_str(&format!(
                            ".{} = {}",
                            Self::escape_zig_ident(&f.key.sym),
                            val_out
                        ));
                        if idx + 1 < fields_slice.len() {
                            s.push_str(", ");
                        }
                    }
                    s.push_str(" }");
                    return s;
                }
                if ei.enum_name.sym.is_empty() {
                    if let Some(tuple_args) = &ei.tuple_args {
                        let is_known_payload_variant = self.enum_defs.values().any(|en| {
                            en.variants.iter().any(|v| {
                                v.ident.sym == ei.variant_name.sym && v.tuple_type.is_some()
                            })
                        });
                        let starts_lower = ei
                            .variant_name
                            .sym
                            .chars()
                            .next()
                            .map_or(false, |c| c.is_lowercase());
                        if tuple_args.is_empty() || (!is_known_payload_variant && starts_lower) {
                            let args_str: Vec<String> =
                                tuple_args.iter().map(|a| self.generate_expr(a)).collect();
                            return format!(".{}({})", ei.variant_name.sym, args_str.join(", "));
                        }
                    }
                    if !tuple_slice.is_empty() {
                        let is_expected_tuple = self.enum_defs.values().any(|en| {
                            en.variants.iter().any(|v| {
                                &v.ident.sym == &ei.variant_name.sym
                                    && matches!(v.tuple_type, Some(Type::Tuple(_)))
                            })
                        });
                        if tuple_slice.len() == 1 {
                            if is_expected_tuple {
                                if let Expr::Array(items) = &tuple_slice[0] {
                                    let args_str: Vec<String> =
                                        items.iter().map(|a| self.generate_expr(a)).collect();
                                    format!(
                                        ".{{ .{} = .{{ {} }} }}",
                                        ei.variant_name.sym,
                                        args_str.join(", ")
                                    )
                                } else {
                                    format!(
                                        ".{{ .{} = {} }}",
                                        ei.variant_name.sym,
                                        self.generate_expr(&tuple_slice[0])
                                    )
                                }
                            } else {
                                format!(
                                    ".{{ .{} = {} }}",
                                    ei.variant_name.sym,
                                    self.generate_expr(&tuple_slice[0])
                                )
                            }
                        } else {
                            let args_str: Vec<String> =
                                tuple_slice.iter().map(|a| self.generate_expr(a)).collect();
                            format!(
                                ".{{ .{} = .{{ {} }} }}",
                                ei.variant_name.sym,
                                args_str.join(", ")
                            )
                        }
                    } else if fields_slice.is_empty() {
                        if ei.variant_name.sym.is_empty() {
                            ".{}".to_string()
                        } else {
                            format!(".{}", ei.variant_name.sym)
                        }
                    } else {
                        let anon_cls_opt = if let Some(Type::Ref(ret_id)) = &self.current_fn_ret_ty
                        {
                            let b = ret_id.sym.split('<').next().unwrap_or(&ret_id.sym);
                            self.class_defs.get(b).cloned().or_else(|| {
                                self.current_class_name
                                    .as_deref()
                                    .and_then(|cn| self.class_defs.get(cn).cloned())
                            })
                        } else if let Some(ref cname) = self.current_class_name {
                            self.class_defs.get(cname).cloned()
                        } else {
                            None
                        };
                        let anon_enum_opt = if let Some(Type::Ref(ret_id)) = &self.current_fn_ret_ty
                        {
                            let b = ret_id.sym.split('<').next().unwrap_or(&ret_id.sym);
                            self.enum_defs.get(b).cloned()
                        } else {
                            None
                        };
                        let mut f_str = String::new();
                        for (idx, f) in fields_slice.iter().enumerate() {
                            let field_ty_opt = anon_cls_opt
                                .as_ref()
                                .and_then(|cls| {
                                    cls.fields.iter().find(|fl| fl.ident.sym == f.key.sym)
                                })
                                .map(|cf| cf.ty.clone());
                            let is_void_field = matches!(field_ty_opt, Some(Type::Void))
                                || matches!(&field_ty_opt, Some(Type::Ref(id)) if id.sym == "void")
                                || anon_enum_opt.as_ref().map_or(false, |en| {
                                    en.variants.iter().any(|v| {
                                        v.ident.sym == f.key.sym
                                            && ((v.fields.is_none()
                                                && v.tuple_type.is_none()
                                                && v.from_err.is_none())
                                                || matches!(v.tuple_type, Some(Type::Void)))
                                    })
                                });
                            let val_code = if let Some(ref field_ty) = field_ty_opt {
                                self.generate_expr_with_expected_field_type(&f.val, field_ty)
                            } else {
                                self.generate_expr(&f.val)
                            };
                            let val_out = if val_code == ".{}"
                                && (is_void_field
                                    || matches!(f.key.sym.as_str(), "null" | "none" | "void"))
                            {
                                "{}"
                            } else {
                                val_code.as_str()
                            };
                            f_str.push_str(&format!(
                                ".{} = {}",
                                Self::escape_zig_ident(&f.key.sym),
                                val_out
                            ));
                            if idx + 1 < fields_slice.len() {
                                f_str.push_str(", ");
                            }
                        }
                        if ei.variant_name.sym.is_empty() {
                            format!(".{{ {} }}", f_str)
                        } else {
                            format!(".{{ .{} = .{{ {} }} }}", ei.variant_name.sym, f_str)
                        }
                    }
                } else if !tuple_slice.is_empty() {
                    let resolved_enum_sym = self.resolve_type_alias_sym(&ei.enum_name.sym);
                    let enum_def = self
                        .enum_defs
                        .get(&ei.enum_name.sym)
                        .or_else(|| self.enum_defs.get(resolved_enum_sym));
                    let is_enum_variant = if let Some(en) = enum_def {
                        let is_method = en
                            .methods
                            .iter()
                            .any(|m| m.ident.sym == ei.variant_name.sym)
                            || en
                                .extra_zig
                                .iter()
                                .any(|z| z.contains(&format!("fn {}(", ei.variant_name.sym)));
                        let has_variant = en
                            .variants
                            .iter()
                            .any(|v| v.ident.sym == ei.variant_name.sym);
                        !is_method && (has_variant || en.variants.is_empty())
                    } else if let Some(cd) = self
                        .class_defs
                        .get(&ei.enum_name.sym)
                        .or_else(|| self.class_defs.get(resolved_enum_sym))
                    {
                        cd.is_union
                            && !cd
                                .methods
                                .iter()
                                .any(|m| m.ident.sym == ei.variant_name.sym)
                            && cd.fields.iter().any(|f| f.ident.sym == ei.variant_name.sym)
                    } else {
                        false
                    };
                    if !is_enum_variant {
                        let args_str: Vec<String> =
                            tuple_slice.iter().map(|a| self.generate_expr(a)).collect();
                        format!(
                            "{}.{}({})",
                            ei.enum_name.sym,
                            ei.variant_name.sym,
                            args_str.join(", ")
                        )
                    } else {
                        let is_expected_tuple = enum_def.map_or(false, |en| {
                            en.variants.iter().any(|v| {
                                v.ident.sym == ei.variant_name.sym
                                    && matches!(v.tuple_type, Some(Type::Tuple(_)))
                            })
                        });
                        if tuple_slice.len() == 1 {
                            if is_expected_tuple {
                                if let Expr::Array(items) = &tuple_slice[0] {
                                    let args_str: Vec<String> =
                                        items.iter().map(|a| self.generate_expr(a)).collect();
                                    format!(
                                        "{}{{ .{} = .{{ {} }} }}",
                                        ei.enum_name.sym,
                                        ei.variant_name.sym,
                                        args_str.join(", ")
                                    )
                                } else {
                                    format!(
                                        "{}{{ .{} = {} }}",
                                        ei.enum_name.sym,
                                        ei.variant_name.sym,
                                        self.generate_expr(&tuple_slice[0])
                                    )
                                }
                            } else {
                                format!(
                                    "{}{{ .{} = {} }}",
                                    ei.enum_name.sym,
                                    ei.variant_name.sym,
                                    self.generate_expr(&tuple_slice[0])
                                )
                            }
                        } else {
                            let args_str: Vec<String> =
                                tuple_slice.iter().map(|a| self.generate_expr(a)).collect();
                            format!(
                                "{}{{ .{} = .{{ {} }} }}",
                                ei.enum_name.sym,
                                ei.variant_name.sym,
                                args_str.join(", ")
                            )
                        }
                    }
                } else if fields_slice.is_empty() {
                    let resolved_enum_sym = self.resolve_type_alias_sym(&ei.enum_name.sym);
                    let enum_def = self
                        .enum_defs
                        .get(&ei.enum_name.sym)
                        .or_else(|| self.enum_defs.get(resolved_enum_sym));
                    let is_enum = enum_def.is_some();
                    let is_enum_method = enum_def.map_or(false, |en| {
                        en.methods
                            .iter()
                            .any(|m| m.ident.sym == ei.variant_name.sym)
                            || en
                                .extra_zig
                                .iter()
                                .any(|z| z.contains(&format!("fn {}(", ei.variant_name.sym)))
                    });
                    if (!is_enum || is_enum_method) && ei.tuple_args.is_some() {
                        format!("{}.{}()", ei.enum_name.sym, ei.variant_name.sym)
                    } else if !is_enum {
                        format!("{}.{}", ei.enum_name.sym, ei.variant_name.sym)
                    } else {
                        let is_pure_enum = enum_def.map_or(false, |en| {
                            en.variants.iter().all(|v| {
                                v.fields.is_none() && v.tuple_type.is_none() && v.from_err.is_none()
                            })
                        });
                        if is_pure_enum {
                            format!("{}.{}", ei.enum_name.sym, ei.variant_name.sym)
                        } else {
                            format!("{}{{ .{} = {{}} }}", ei.enum_name.sym, ei.variant_name.sym)
                        }
                    }
                } else {
                    let resolved_enum_sym = self.resolve_type_alias_sym(&ei.enum_name.sym);
                    let enum_def = self
                        .enum_defs
                        .get(&ei.enum_name.sym)
                        .or_else(|| self.enum_defs.get(resolved_enum_sym));
                    let variant_fields = enum_def
                        .and_then(|en| {
                            en.variants
                                .iter()
                                .find(|v| v.ident.sym == ei.variant_name.sym)
                        })
                        .and_then(|v| v.fields.clone());
                    let is_enum_or_alias = enum_def.is_some();
                    let mut f_str = String::new();
                    for (idx, f) in fields_slice.iter().enumerate() {
                        let field_ty_opt = variant_fields
                            .as_ref()
                            .and_then(|vfs| vfs.iter().find(|fl| fl.ident.sym == f.key.sym))
                            .map(|cf| cf.ty.clone());
                        let raw_val = if let Some(ref field_ty) = field_ty_opt {
                            self.generate_expr_with_expected_field_type(&f.val, field_ty)
                        } else {
                            self.generate_expr(&f.val)
                        };
                        let val_out = if raw_val == ".{}"
                            && (matches!(field_ty_opt, Some(Type::Void))
                                || matches!(&field_ty_opt, Some(Type::Ref(id)) if id.sym == "void")
                                || matches!(f.key.sym.as_str(), "null" | "none" | "void"))
                        {
                            "{}"
                        } else {
                            raw_val.as_str()
                        };
                        f_str.push_str(&format!(
                            ".{} = {}",
                            Self::escape_zig_ident(&f.key.sym),
                            val_out
                        ));
                        if idx + 1 < fields_slice.len() {
                            f_str.push_str(", ");
                        }
                    }
                    if ei.variant_name.sym.is_empty() {
                        format!("{}{{ {} }}", ei.enum_name.sym, f_str)
                    } else if !is_enum_or_alias
                        && ei
                            .variant_name
                            .sym
                            .chars()
                            .next()
                            .map_or(false, |c| c.is_uppercase())
                    {
                        format!(
                            "{}.{}{{ {} }}",
                            ei.enum_name.sym, ei.variant_name.sym, f_str
                        )
                    } else {
                        format!(
                            "{}{{ .{} = .{{ {} }} }}",
                            ei.enum_name.sym, ei.variant_name.sym, f_str
                        )
                    }
                }
            }
            _ => unreachable!(),
        }
    }

    pub(crate) fn is_error_set_name(&self, name: &str) -> bool {
        if name == "anyerror" || self.error_sets.contains_key(name) || name.starts_with("error{") {
            return true;
        }
        let mut curr = name;
        for _ in 0..8 {
            if let Some(ta) = self.type_aliases.get(curr) {
                if let Type::Ref(tid) = &ta.target_ty {
                    if tid.sym == "anyerror"
                        || self.error_sets.contains_key(&tid.sym)
                        || tid.sym.starts_with("error{")
                    {
                        return true;
                    }
                    curr = &tid.sym;
                    continue;
                }
            }
            break;
        }
        false
    }

    pub(crate) fn is_native_error_union_err(&self, err: &ErrorType) -> bool {
        let err_str = self.map_error_type(err);
        let qualified_is_non_error = if let Some((_, last)) = err_str.rsplit_once('.') {
            !self.is_error_set_name(last)
                && (self.class_defs.contains_key(last) || self.enum_defs.contains_key(last))
        } else {
            false
        };
        self.is_lib_mode
            || (err_str.contains('.') && !qualified_is_non_error)
            || err_str == "anyerror"
            || self.is_error_set_name(&err_str)
            || err_str.starts_with('(')
    }

    pub(crate) fn build_ret_stmt_for_fallback(&mut self, fallback_expr: Option<&Expr>) -> String {
        let is_null_fb = match fallback_expr {
            Some(Expr::Lit(Lit::Null)) => true,
            Some(Expr::Ident(id)) if id.sym == "null" => true,
            None => false,
            _ => false,
        };

        if let Some(Type::ResultType { ok, err: fn_err }) = self.current_fn_ret_ty.clone() {
            let is_native_err_union = self.is_native_error_union_err(&fn_err);
            if is_native_err_union {
                if let Some(Expr::ErrWrap(err_inner)) = fallback_expr {
                    let ev = self.generate_err_value(err_inner, Some(&fn_err));
                    return format!("return {};", ev);
                }
                if let Some(Expr::Member(mem)) = fallback_expr {
                    if let Expr::Ident(obj_id) = &*mem.obj {
                        if self.is_error_set_name(&obj_id.sym) {
                            return format!("return error.{};", mem.prop.sym);
                        }
                    }
                }
                if let Some(Expr::EnumInit(ei)) = fallback_expr {
                    if ei.enum_name.sym.is_empty()
                        && !ei.variant_name.sym.is_empty()
                        && ei.fields.is_none()
                        && ei.tuple_args.is_none()
                        && self.should_lower_bare_dot_return_as_error(
                            &ei.variant_name.sym,
                            &ok,
                            &fn_err,
                        )
                    {
                        return format!("return error.{};", ei.variant_name.sym);
                    }
                }
                if is_null_fb || (fallback_expr.is_none() && matches!(&*ok, Type::Optional(_))) {
                    if !matches!(&*ok, Type::Optional(_)) {
                        panic!("CP Compile Error: Cannot return 'null' from function '{}' whose return type is not optional '?T' (actual ret ty: {:?})", self.current_fn_zig_name, self.current_fn_ret_ty);
                    }
                    "return null;".to_string()
                } else if let Some(fb) = fallback_expr {
                    let fb_c = self.generate_expr(fb);
                    format!("return {};", fb_c)
                } else {
                    "return;".to_string()
                }
            } else if let Some(Expr::ErrWrap(err_inner)) = fallback_expr {
                let ev = self.generate_err_value(err_inner, Some(&fn_err));
                format!("return .{{ .err = {} }};", ev)
            } else if is_null_fb || (fallback_expr.is_none() && matches!(&*ok, Type::Optional(_))) {
                if !matches!(&*ok, Type::Optional(_)) {
                    panic!("CP Compile Error: Cannot return 'null' from function '{}' whose return type is not optional '?T' (actual ret ty: {:?})", self.current_fn_zig_name, self.current_fn_ret_ty);
                }
                "return .{ .ok = null };".to_string()
            } else if let Some(fb) = fallback_expr {
                let fb_c = self.generate_expr(fb);
                format!("return .{{ .ok = {} }};", fb_c)
            } else if matches!(&*ok, Type::Void) {
                "return .{ .ok = {} };".to_string()
            } else {
                "return;".to_string()
            }
        } else {
            let allows_null = match &self.current_fn_ret_ty {
                Some(Type::Optional(_)) => true,
                Some(Type::ErrorUnion(inner)) => matches!(&**inner, Type::Optional(_)),
                _ => false,
            };
            if is_null_fb && !allows_null {
                panic!("CP Compile Error: Cannot return 'null' from function '{}' whose return type is not optional '?T' (actual ret ty: {:?})", self.current_fn_zig_name, self.current_fn_ret_ty);
            }
            if let Some(fb) = fallback_expr {
                let fb_c = self.generate_expr(fb);
                format!("return {};", fb_c)
            } else {
                "return;".to_string()
            }
        }
    }

    fn is_type_noreturn(ty: &Type) -> bool {
        matches!(ty, Type::Ref(id) if id.sym == "noreturn" || id.sym == "never")
    }

    pub(crate) fn is_noreturn_catch_expr(&self, e: &Expr, ec: &str) -> bool {
        let t = ec.trim();
        if t == "unreachable"
            || t.starts_with("@panic")
            || t.starts_with("@compileError")
            || t.starts_with("break")
            || t.starts_with("return")
            || t.starts_with("continue")
            || t.starts_with("cp_panic(")
            || t.starts_with("Global.exit(")
            || t.starts_with("bun.Global.exit(")
            || t.starts_with("std.process.exit(")
            || t.starts_with("std.posix.exit(")
            || t.starts_with("std.debug.panic(")
        {
            return true;
        }
        if let Some(cp_ty) = self.infer_cp_type(e) {
            if Self::is_type_noreturn(&cp_ty) {
                return true;
            }
        }
        if self.infer_zig_type(None, Some(e)) == "noreturn" {
            return true;
        }
        if let Expr::Call(call) = e {
            match &*call.callee {
                Expr::Ident(id) => {
                    if let Some(sig) = self.fn_sigs.get(&id.sym) {
                        if sig.return_type.as_ref().is_some_and(Self::is_type_noreturn) {
                            return true;
                        }
                    }
                    if id.sym == "cp_panic" || id.sym == "unreachable" {
                        return true;
                    }
                }
                Expr::Member(mem) => {
                    if let Expr::Ident(ns) = &*mem.obj {
                        if let Some(sig) = self
                            .imported_ns_fn_sigs
                            .get(&(ns.sym.clone(), mem.prop.sym.clone()))
                        {
                            if sig.return_type.as_ref().is_some_and(Self::is_type_noreturn) {
                                return true;
                            }
                        }
                        if (ns.sym == "Global" && mem.prop.sym == "exit")
                            || (ns.sym == "process" && mem.prop.sym == "exit")
                            || (ns.sym == "bun" && mem.prop.sym == "crash")
                        {
                            return true;
                        }
                    } else if let Expr::Member(inner_mem) = &*mem.obj {
                        if (inner_mem.prop.sym == "Global" && mem.prop.sym == "exit")
                            || (inner_mem.prop.sym == "process" && mem.prop.sym == "exit")
                            || (inner_mem.prop.sym == "posix" && mem.prop.sym == "exit")
                            || (inner_mem.prop.sym == "debug" && mem.prop.sym == "panic")
                        {
                            return true;
                        }
                    }
                }
                _ => {}
            }
        }
        false
    }

    pub(crate) fn is_zig_type_ident_in_scope(&self, ty_str: &str) -> bool {
        if !self.modular_mode && !self.is_lib_mode {
            return true;
        }
        let mut s = ty_str.trim();
        loop {
            let prev = s;
            s = s.trim_start();
            if let Some(rest) = s.strip_prefix('?') {
                s = rest;
            } else if let Some(rest) = s.strip_prefix('*') {
                s = rest;
            } else if let Some(rest) = s.strip_prefix('[') {
                if let Some(close) = rest.find(']') {
                    s = &rest[close + 1..];
                } else {
                    break;
                }
            } else if let Some(rest) = s.strip_prefix("const ") {
                s = rest;
            } else if let Some(rest) = s.strip_prefix("allowzero ") {
                s = rest;
            } else if let Some(rest) = s.strip_prefix("volatile ") {
                s = rest;
            } else if let Some(rest) = s.strip_prefix("align(") {
                if let Some(close) = rest.find(')') {
                    s = &rest[close + 1..];
                } else {
                    break;
                }
            }
            if s == prev {
                break;
            }
        }
        let s = s.trim();
        if s.is_empty()
            || s.starts_with('.')
            || s.contains('@')
            || s.contains('(')
            || s.contains('{')
        {
            return true;
        }
        if let Some(dot_idx) = s.find('.') {
            let root = s[..dot_idx].trim();
            return root == "std"
                || self.globals.contains(root)
                || self.locals.contains_key(root)
                || self.modular_import_map.contains_key(root)
                || self.imported_ns_fn_sigs.keys().any(|(ns, _)| ns == root);
        }
        if matches!(
            s,
            "void"
                | "bool"
                | "usize"
                | "isize"
                | "anyerror"
                | "anyopaque"
                | "anytype"
                | "comptime_int"
                | "comptime_float"
                | "noreturn"
                | "type"
                | "string"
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
        ) {
            return true;
        }
        if (s.starts_with('u') || s.starts_with('i'))
            && s.len() > 1
            && s[1..].bytes().all(|b| b.is_ascii_digit())
        {
            return true;
        }
        self.globals.contains(s) || self.locals.contains_key(s)
    }

    pub(crate) fn generate_discard_catch_stmt(
        &mut self,
        inner: &Expr,
        err_ident: &Option<Box<Ident>>,
        body: &Stmt,
    ) {
        let old_in_try = self.in_try_region;
        self.in_try_region = false;
        let inner_ty = self.infer_cp_type(inner);
        let exp = self.generate_expr(inner);
        self.in_try_region = old_in_try;
        let id = self.lambda_counter;
        self.lambda_counter += 1;
        let old_vars = self.var_cp_types.clone();
        let old_locals = self.locals.clone();
        let old_local_renames = self.local_renames.clone();
        let err_bind = err_ident
            .as_ref()
            .map(|i| {
                if i.sym == "_" {
                    "_".to_string()
                } else {
                    self.bind_local_zig_name(&i.sym)
                }
            })
            .unwrap_or_else(|| format!("__ce_{}", id));
        if let Some(eid) = err_ident {
            if let Some(Type::ResultType { err, .. }) = &inner_ty {
                self.var_cp_types
                    .insert(eid.sym.clone(), self.error_type_to_cp_type(err));
                self.locals
                    .insert(eid.sym.clone(), self.map_error_type(err));
            } else {
                self.locals.insert(eid.sym.clone(), "anyerror".to_string());
            }
        }

        let catch_stmts = match body {
            Stmt::Block(b) | Stmt::UnsafeBlock(b) | Stmt::ArenaBlock(b) => {
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                for s in &b.body {
                    self.generate_stmt(s);
                }
                let blk_s = self.current_case_content.trim().to_string();
                self.current_case_content = saved;
                blk_s
            }
            Stmt::Expr(e) => {
                if matches!(e, Expr::Bin(bin) if bin.op == BinaryOp::Assign) {
                    let saved = self.current_case_content.clone();
                    self.current_case_content.clear();
                    self.generate_stmt(body);
                    let code = self.current_case_content.trim().to_string();
                    self.current_case_content = saved;
                    code
                } else {
                    let ec = self.generate_expr(e);
                    if ec == "unreachable"
                        || ec.starts_with("@panic")
                        || ec.starts_with("@compileError")
                        || ec.starts_with("break")
                        || ec.starts_with("return")
                        || ec.starts_with("continue")
                    {
                        format!("{};", ec)
                    } else {
                        format!("_ = {};", ec)
                    }
                }
            }
            _ => {
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                self.generate_stmt(body);
                let s_str = self.current_case_content.trim().to_string();
                self.current_case_content = saved;
                s_str
            }
        };

        self.var_cp_types = old_vars;
        self.locals = old_locals;
        self.local_renames = old_local_renames;

        let is_native_err = match &inner_ty {
            Some(Type::ResultType { err, .. }) => self.is_native_error_union_err(err),
            _ => true,
        };

        let err_suppress = if err_bind == "_" {
            String::new()
        } else {
            format!("_ = &{err_bind}; ")
        };

        if is_native_err {
            if catch_stmts == "unreachable;" && err_ident.is_none() {
                self.write_to_case(&format!("_ = ({exp}) catch unreachable;"));
            } else {
                self.write_to_case(&format!(
                    "if ({exp}) |_| {{}} else |{err_bind}| {{ {err_suppress}{catch_stmts} }}"
                ));
            }
        } else {
            self.write_to_case(&format!(
                "{{ const __r_{id} = {exp}; if (comptime is_cp_result(@TypeOf(__r_{id}))) {{ switch (__r_{id}) {{ .ok => {{}}, .err => |{err_bind}| {{ {err_suppress}{catch_stmts} }} }} }} else {{ if (__r_{id}) |_| {{}} else |{err_bind}| {{ {err_suppress}{catch_stmts} }} }} }}"
            ));
        }
    }
}
