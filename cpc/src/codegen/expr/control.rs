use super::super::*;
use std::fmt::Write;

impl Codegen {
    pub(crate) fn is_untyped_numeric_lit(expr: &Expr) -> Option<bool> {
        match expr {
            Expr::Lit(Lit::Float(_)) => Some(true),
            Expr::Lit(Lit::Int(_)) => Some(false),
            Expr::Neg(inner) => Self::is_untyped_numeric_lit(inner),
            Expr::If(i) if i.alt.is_some() && !i.is_comptime => {
                let alt = i.alt.as_ref().unwrap();
                match (
                    Self::is_untyped_numeric_lit(&i.cons),
                    Self::is_untyped_numeric_lit(alt),
                ) {
                    (Some(c_float), Some(a_float)) => Some(c_float || a_float),
                    _ => None,
                }
            }
            _ => None,
        }
    }

    pub(crate) fn numeric_target_zig_type_for_if_lit(
        &self,
        ty: &Type,
        if_expr: &Expr,
    ) -> Option<String> {
        if !matches!(if_expr, Expr::If(i) if i.alt.is_some() && !i.is_comptime) {
            return None;
        }
        if !Self::is_numeric_type(ty) {
            return None;
        }
        let is_float_lit = Self::is_untyped_numeric_lit(if_expr)?;
        if is_float_lit && !matches!(ty, Type::F32 | Type::F64) {
            return None;
        }
        Some(self.map_type(ty))
    }

    pub(crate) fn generate_runtime_if_with_numeric_type(
        &mut self,
        expr: &Expr,
        target_zig_ty: &str,
    ) -> Option<String> {
        let Expr::If(if_e) = expr else {
            return None;
        };
        if if_e.is_comptime {
            return None;
        }
        let Some(alt) = if_e.alt.as_ref() else {
            return None;
        };
        let test = &if_e.test;
        let cons = &if_e.cons;
        let capture = &if_e.capture;
        let is_ptr_capture = &if_e.is_ptr_capture;
        Self::is_untyped_numeric_lit(cons)?;
        Self::is_untyped_numeric_lit(alt)?;

        let not_null_vars = Self::extract_not_null_vars(test);
        let is_null_vars = Self::extract_is_null_vars(test);
        let test_s = if *is_ptr_capture {
            self.generate_lvalue_expr(test)
        } else {
            self.generate_expr(test)
        };
        let old_narrowed = self.narrowed_null_vars.clone();
        let old_locals = self.locals.clone();
        let old_block_locals = self.block_locals.clone();
        let old_local_renames = self.local_renames.clone();
        self.narrowed_null_vars.extend(not_null_vars);
        let cap_zig = if let Some(cap) = capture {
            self.locals.insert(cap.sym.clone(), "anytype".to_string());
            self.block_locals.insert(cap.sym.clone());
            Some(if cap.sym == "_" {
                "_".to_string()
            } else {
                self.bind_local_zig_name(&cap.sym)
            })
        } else {
            None
        };
        let cons_s = self
            .generate_runtime_if_with_numeric_type(cons, target_zig_ty)
            .unwrap_or_else(|| format!("@as({}, {})", target_zig_ty, self.generate_expr(cons)));
        self.locals = old_locals;
        self.block_locals = old_block_locals;
        self.local_renames = old_local_renames;
        self.narrowed_null_vars = old_narrowed.clone();
        self.narrowed_null_vars.extend(is_null_vars);
        let alt_s = self
            .generate_runtime_if_with_numeric_type(alt, target_zig_ty)
            .unwrap_or_else(|| self.generate_expr(alt));
        self.narrowed_null_vars = old_narrowed;
        let cap_s = if let Some(cap_z) = cap_zig {
            if *is_ptr_capture {
                format!(" |*{}|", cap_z)
            } else {
                format!(" |{}|", cap_z)
            }
        } else {
            String::new()
        };
        Some(format!(
            "(if ({}){} {} else {})",
            test_s, cap_s, cons_s, alt_s
        ))
    }

    pub(crate) fn generate_expr_control(&mut self, expr: &Expr) -> String {
        match expr {
            Expr::OptMember(mem) => {
                let obj_code = self.generate_expr(&mem.obj);
                let prop = match mem.prop.sym.as_str() {
                    "length" => "len".to_string(),
                    other => Self::escape_zig_ident(other),
                };
                let id = self.lambda_counter;
                self.lambda_counter += 1;
                format!(
                    "(blk_om_{id}: {{ const __o_{id} = {obj_code}; const __R_{id} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{id}).{prop})); if (cp_opt_is_null(__o_{id})) break :blk_om_{id} @as(__R_{id}, null); break :blk_om_{id} @as(__R_{id}, cp_opt_unwrap(__o_{id}).{prop}); }})"
                )
            }
            Expr::OptCall(call) => {
                if let Expr::OptMember(mem) | Expr::Member(mem) = &*call.callee {
                    let obj_code = self.generate_expr(&mem.obj);
                    let prop = Self::escape_zig_ident(&mem.prop.sym);
                    let mut args = String::new();
                    for (idx, arg) in call.args.iter().enumerate() {
                        args.push_str(&self.generate_expr(arg));
                        if idx + 1 < call.args.len() {
                            args.push_str(", ");
                        }
                    }
                    let id = self.lambda_counter;
                    self.lambda_counter += 1;
                    format!(
                        "(blk_oc_{id}: {{ const __o_{id} = {obj_code}; const __R_{id} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{id}).{prop}({args}))); if (cp_opt_is_null(__o_{id})) break :blk_oc_{id} @as(__R_{id}, null); break :blk_oc_{id} @as(__R_{id}, cp_opt_unwrap(__o_{id}).{prop}({args})); }})"
                    )
                } else {
                    "null".to_string()
                }
            }
            Expr::Match(m) => self.generate_switch(m, true),
            Expr::If(if_e) => {
                let IfExpr {
                    test,
                    cons,
                    alt,
                    is_comptime,
                    capture,
                    is_ptr_capture,
                    ..
                } = if_e.as_ref();
                let not_null_vars = Self::extract_not_null_vars(test);
                let is_null_vars = Self::extract_is_null_vars(test);
                let test_s = if *is_ptr_capture {
                    self.generate_lvalue_expr(test)
                } else {
                    self.generate_expr(test)
                };
                let old_narrowed = self.narrowed_null_vars.clone();
                let old_locals = self.locals.clone();
                let old_block_locals = self.block_locals.clone();
                let old_local_renames = self.local_renames.clone();
                self.narrowed_null_vars.extend(not_null_vars);
                let cap_zig = if let Some(cap) = capture {
                    self.locals.insert(cap.sym.clone(), "anytype".to_string());
                    self.block_locals.insert(cap.sym.clone());
                    Some(if cap.sym == "_" {
                        "_".to_string()
                    } else {
                        self.bind_local_zig_name(&cap.sym)
                    })
                } else {
                    None
                };
                let cons_s = self.generate_expr(cons);
                self.locals = old_locals;
                self.block_locals = old_block_locals;
                self.local_renames = old_local_renames;
                self.narrowed_null_vars = old_narrowed.clone();
                let alt_s = if let Some(a) = alt {
                    self.narrowed_null_vars.extend(is_null_vars);
                    let res = self.generate_expr(a);
                    self.narrowed_null_vars = old_narrowed;
                    res
                } else {
                    "null".to_string()
                };
                let cap_s = if let Some(cap_z) = cap_zig {
                    if *is_ptr_capture {
                        format!(" |*{}|", cap_z)
                    } else {
                        format!(" |{}|", cap_z)
                    }
                } else {
                    String::new()
                };
                if *is_comptime {
                    format!(
                        "(if (comptime {}){} {} else {})",
                        test_s, cap_s, cons_s, alt_s
                    )
                } else {
                    format!("(if ({}){} {} else {})", test_s, cap_s, cons_s, alt_s)
                }
            }
            Expr::New(call) => {
                let raw_class_name = match &*call.callee {
                    Expr::Ident(id) => id.sym.clone(),
                    _ => "Unknown".to_string(),
                };
                let class_name = self.map_type_name(&raw_class_name);
                let base_name = if let Some(pos) = raw_class_name.find('<') {
                    &raw_class_name[..pos]
                } else {
                    &raw_class_name
                };
                if let Some(cls) = self.class_defs.get(base_name) {
                    if cls.is_static {
                        panic!("CP Compile Error: Cannot instantiate static class or struct '{}' with 'new'", raw_class_name);
                    }
                }
                if class_name == "Error" {
                    let code = if !call.args.is_empty() {
                        self.generate_expr(&call.args[0])
                    } else {
                        "0".to_string()
                    };
                    let msg = if call.args.len() > 1 {
                        self.generate_expr(&call.args[1])
                    } else {
                        "\"\"".to_string()
                    };
                    return format!("Error.init({}, {})", code, msg);
                }
                let init_params: Vec<Param> = self
                    .lookup_method(base_name, "init")
                    .map(|(p, _, _)| {
                        p.into_iter()
                            .filter(|param| {
                                param.ident.sym != "this"
                                    && param.ident.sym != "_"
                                    && param.ident.sym != "self"
                            })
                            .collect()
                    })
                    .unwrap_or_default();
                let mut args = String::new();
                for (idx, arg) in call.args.iter().enumerate() {
                    let mut arg_is_move_param = false;
                    if idx < init_params.len() {
                        let param = &init_params[idx];
                        if let Expr::Ident(arg_id) = arg {
                            if param.is_mut {
                                self.check_borrow_conflict(&arg_id.sym, true);
                            } else if param.is_move {
                                self.check_active_borrows_before_move(&arg_id.sym);
                                arg_is_move_param = true;
                            } else {
                                self.check_borrow_conflict(&arg_id.sym, false);
                            }
                        }
                    }
                    let gen_arg = self.generate_expr(arg);
                    if arg_is_move_param {
                        if let Expr::Ident(arg_id) = arg {
                            self.moved_vars.insert(arg_id.sym.clone());
                            if !self.is_state_machine && self.drop_flag_vars.contains(&arg_id.sym) {
                                args.push_str(&format!(
                                    "(blk_arg: {{ __{}_moved = true; break :blk_arg {}; }})",
                                    arg_id.sym, gen_arg
                                ));
                            } else {
                                args.push_str(&gen_arg);
                            }
                        } else {
                            args.push_str(&gen_arg);
                        }
                    } else {
                        args.push_str(&gen_arg);
                    }
                    if idx < call.args.len() - 1 {
                        args.push_str(", ");
                    }
                }
                self.tmp_counter += 1;
                let blk_lbl = format!("blk_new_{}", self.tmp_counter);
                if args.is_empty() {
                    format!("({}: {{ const _obj = {}._create({}) catch unreachable; if (@hasDecl({}, \"init\")) {{ if (@typeInfo(@TypeOf({}.init)).@\"fn\".param_types.len == 1) {{ const RType = @typeInfo(@TypeOf({}.init)).@\"fn\".return_type.?; if (@typeInfo(RType) == .error_union) {{ _obj.init() catch unreachable; }} else {{ _obj.init(); }} }} }} break :{} _obj; }})", blk_lbl, class_name, self.current_allocator(), class_name, class_name, class_name, blk_lbl)
                } else {
                    format!("({}: {{ const _obj = {}._create({}) catch unreachable; if (@hasDecl({}, \"init\")) {{ const RType = @typeInfo(@TypeOf({}.init)).@\"fn\".return_type.?; if (@typeInfo(RType) == .error_union) {{ _obj.init({}) catch unreachable; }} else {{ _obj.init({}); }} }} break :{} _obj; }})", blk_lbl, class_name, self.current_allocator(), class_name, class_name, args, args, blk_lbl)
                }
            }
            Expr::Await(inner) => {
                if let Expr::Call(call) = &**inner {
                    if let Expr::Ident(id) = &*call.callee {
                        if id.sym == "join" || id.sym == "@task_join" {
                            if self.is_state_machine {
                                let next_pc = self.pc_counter + 1;
                                let current_fn = if let Some(c) = &self.current_class_name {
                                    format!("{}.{}", c, self.current_fn_zig_name)
                                } else {
                                    self.current_zig_fn_name.clone()
                                };
                                let mut reg_tasks = String::new();
                                for (idx, arg) in call.args.iter().enumerate() {
                                    let arg_code = self.generate_expr(arg);
                                    reg_tasks.push_str(&format!(
                                        "const __t{idx}: *CpTask = @ptrCast(@alignCast({arg_code})); \
                                        __t{idx}.lock.acquire(); \
                                        if (__t{idx}.state == 2) {{ \
                                            const __res{idx} = __t{idx}.base.await_result orelse Message{{ .string = \"\" }}; \
                                            __t{idx}.lock.release(); \
                                            barrier.on_task_done({idx}, __res{idx}); \
                                        }} else {{ \
                                            __t{idx}.join_barrier = barrier; \
                                            __t{idx}.join_idx = {idx}; \
                                            __t{idx}.lock.release(); \
                                        }} "
                                    ));
                                }
                                let logic = format!(
                                    "const barrier = JoinBarrier.init(ctx.arena.?.allocator(), {0}) catch unreachable; \
                                    barrier.waiter_ctx = @ptrCast(ctx); \
                                    barrier.waiter_fn = @ptrCast(&{1}); \
                                    {2} \
                                    ctx.pc = {3}; \
                                    if (barrier.finish_setup_and_should_suspend()) return; \
                                    continue;",
                                    call.args.len(), current_fn, reg_tasks, next_pc
                                );
                                self.write_to_case(&logic);
                                self.next_state();
                                return "ctx.await_result".to_string();
                            }
                        }
                    }
                    if self.is_state_machine {
                        let is_local_or_non_async_ident = match &*call.callee {
                            Expr::Ident(id) => {
                                self.locals.contains_key(&id.sym)
                                    || !self.fn_sigs.get(&id.sym).map_or(false, |f| f.is_async)
                            }
                            Expr::Member(mem) => {
                                let obj_type = self.infer_zig_type(None, Some(&mem.obj));
                                let base = obj_type
                                    .trim_start_matches('*')
                                    .trim_start_matches("const ");
                                let is_valid_type_ident = !base.is_empty()
                                    && base
                                        .chars()
                                        .next()
                                        .map_or(false, |c| c.is_ascii_alphabetic() || c == '_')
                                    && base.chars().all(|c| c.is_ascii_alphanumeric() || c == '_');
                                let is_prim = matches!(
                                    base,
                                    "anytype"
                                        | "anyopaque"
                                        | "void"
                                        | "bool"
                                        | "i8"
                                        | "i16"
                                        | "i32"
                                        | "i64"
                                        | "i128"
                                        | "isize"
                                        | "u8"
                                        | "u16"
                                        | "u32"
                                        | "u64"
                                        | "u128"
                                        | "usize"
                                        | "f32"
                                        | "f64"
                                );
                                !is_valid_type_ident || is_prim
                            }
                            _ => false,
                        };
                        if is_local_or_non_async_ident {
                            return self.generate_expr(inner);
                        }
                        let (callee_init, callee_fn) = match &*call.callee {
                            Expr::Ident(id) => (id.sym.clone(), id.sym.clone()),
                            Expr::Member(mem) => {
                                let obj_type = self.infer_zig_type(None, Some(&mem.obj));
                                let base = obj_type.trim_start_matches('*');
                                let prop = &mem.prop;
                                (
                                    format!("{}.{}_{}", base, base, prop.sym),
                                    format!("{}.{}", base, prop.sym),
                                )
                            }
                            _ => ("Unknown".to_string(), "Unknown".to_string()),
                        };
                        let mut args_str = String::new();
                        if let Expr::Member(mem) = &*call.callee {
                            args_str.push_str(", ");
                            args_str.push_str(&self.generate_expr(&mem.obj));
                        }
                        for arg in &call.args {
                            args_str.push_str(", ");
                            args_str.push_str(&self.generate_expr(arg));
                        }
                        let next_pc = self.pc_counter + 1;
                        let current_fn = if let Some(c) = &self.current_class_name {
                            format!("{}.{}", c, self.current_fn_zig_name)
                        } else {
                            self.current_zig_fn_name.clone()
                        };
                        let logic = format!(
                            "const child_ctx = {}_init(ctx.arena.?, @ptrCast(ctx), @ptrCast(&{}){}); \
                            schedule(@ptrCast(&{}), @ptrCast(child_ctx)); \
                            ctx.pc = {}; \
                            return;",
                            callee_init, current_fn, args_str, callee_fn, next_pc
                        );
                        self.write_to_case(&logic);
                        self.next_state();

                        let inferred = self.infer_zig_type(None, Some(inner));
                        if inferred == "void" {
                            "(blk: { break :blk {}; })".to_string()
                        } else if inferred == "[]const u8" {
                            "ctx.await_result.?.string".to_string()
                        } else if inferred == "i32" || inferred == "usize" || inferred == "u32" {
                            format!("@as({}, @intCast(ctx.await_result.?.int))", inferred)
                        } else if inferred.starts_with('*') {
                            format!(
                                "@as({}, @ptrCast(@alignCast(ctx.await_result.?.any)))",
                                inferred
                            )
                        } else if inferred.starts_with("struct {") {
                            format!(
                                "@as(*{}, @ptrCast(@alignCast(ctx.await_result.?.any))).*",
                                inferred
                            )
                        } else {
                            "ctx.await_result".to_string()
                        }
                    } else {
                        self.generate_expr(inner)
                    }
                } else if matches!(&**inner, Expr::Builtin(_)) {
                    self.generate_expr(inner)
                } else if self.is_state_machine {
                    let task_code = self.generate_expr(inner);
                    let next_pc = self.pc_counter + 1;
                    let current_fn = if let Some(c) = &self.current_class_name {
                        format!("{}.{}", c, self.current_fn_zig_name)
                    } else {
                        self.current_zig_fn_name.clone()
                    };
                    let logic = format!(
                        "const __single_task: *CpTask = @ptrCast(@alignCast({0})); \
                        __single_task.lock.acquire(); \
                        if (__single_task.state == 2) {{ \
                            ctx.await_result = __single_task.base.await_result; \
                            const __th_det = __single_task.os_thread; \
                            __single_task.os_thread = null; \
                            __single_task.lock.release(); \
                            if (__th_det) |__th| {{ __th.detach(); }} \
                            ctx.pc = {2}; \
                            continue; \
                        }} else {{ \
                            __single_task.waiter_ctx = @ptrCast(ctx); \
                            __single_task.waiter_fn = @ptrCast(&{1}); \
                            ctx.pc = {2}; \
                            __single_task.lock.release(); \
                            return; \
                        }}",
                        task_code, current_fn, next_pc
                    );
                    self.write_to_case(&logic);
                    self.next_state();
                    "ctx.await_result".to_string()
                } else {
                    self.generate_expr(inner)
                }
            }
            Expr::Member(member) => {
                let is_call_callee = self.in_call_callee;
                self.in_call_callee = false;
                let is_lvalue = self.in_lvalue;
                if self.is_testing_allocator_member(member) {
                    return "(if (@import(\"builtin\").is_test) std.testing.allocator else std.heap.page_allocator)".to_string();
                }
                if let Expr::Ident(id) = &*member.obj {
                    if id.sym == "error"
                        && member
                            .prop
                            .sym
                            .chars()
                            .next()
                            .map_or(false, |c| c.is_ascii_uppercase())
                    {
                        return format!("error.{}", member.prop.sym);
                    }
                    if id.sym == "Math" {
                        if member.prop.sym == "PI" {
                            return "@import(\"std\").math.pi".to_string();
                        }
                        if member.prop.sym == "E" {
                            return "@import(\"std\").math.e".to_string();
                        }
                    }
                    let resolved_id_sym = self.resolve_type_alias_sym(&id.sym);
                    if let Some(en) = self
                        .enum_defs
                        .get(&id.sym)
                        .or_else(|| self.enum_defs.get(resolved_id_sym))
                    {
                        let is_pure_enum = en.variants.iter().all(|v| {
                            v.fields.is_none() && v.tuple_type.is_none() && v.from_err.is_none()
                        });
                        let is_variant = en.variants.iter().any(|v| v.ident.sym == member.prop.sym);
                        if is_pure_enum || is_call_callee || !is_variant {
                            return format!("{}.{}", id.sym, member.prop.sym);
                        } else {
                            return format!("{}{{ .{} = {{}} }}", id.sym, member.prop.sym);
                        }
                    }
                    if self.error_sets.contains_key(&id.sym) {
                        return format!("{}.{}", id.sym, member.prop.sym);
                    }
                    if id.sym.contains('<') && id.sym.ends_with('>') {
                        let mapped = self.map_type_name(&id.sym);
                        return format!("{}.{}", mapped, member.prop.sym);
                    }
                } else if !is_call_callee {
                    if let Expr::Member(outer_mem) = &*member.obj {
                        let enum_name = &outer_mem.prop.sym;
                        let resolved_enum_sym = self.resolve_type_alias_sym(enum_name);
                        if let Some(en) = self
                            .enum_defs
                            .get(enum_name)
                            .or_else(|| self.enum_defs.get(resolved_enum_sym))
                        {
                            let is_pure_enum = en.variants.iter().all(|v| {
                                v.fields.is_none() && v.tuple_type.is_none() && v.from_err.is_none()
                            });
                            let is_variant =
                                en.variants.iter().any(|v| v.ident.sym == member.prop.sym);
                            if !is_pure_enum && is_variant {
                                let obj_code = self.generate_expr(&member.obj);
                                return format!("{}{{ .{} = {{}} }}", obj_code, member.prop.sym);
                            }
                        }
                    }
                }
                if matches!(&*member.obj, Expr::OptMember(_) | Expr::OptCall(_)) {
                    let obj_code = self.generate_expr(&member.obj);
                    let prop = match member.prop.sym.as_str() {
                        "length" => "len".to_string(),
                        other => Self::escape_zig_ident(other),
                    };
                    let id = self.lambda_counter;
                    self.lambda_counter += 1;
                    return format!(
                        "(blk_om_{id}: {{ const __o_{id} = {obj_code}; const __R_{id} = CpOptType(@TypeOf(cp_opt_unwrap(__o_{id}).{prop})); if (cp_opt_is_null(__o_{id})) break :blk_om_{id} @as(__R_{id}, null); break :blk_om_{id} @as(__R_{id}, cp_opt_unwrap(__o_{id}).{prop}); }})"
                    );
                }
                let raw_obj = self.generate_expr(&member.obj);
                let obj = Self::wrap_receiver_if_needed(&member.obj, raw_obj);
                let cp_ty = self.infer_cp_type(&member.obj);
                let obj_ty = self.infer_zig_type(None, Some(&member.obj));

                let is_array_or_string = match &cp_ty {
                    Some(Type::String) | Some(Type::Array(_)) | Some(Type::FixedArray(_, _)) => {
                        true
                    }
                    _ => false,
                };
                let prop_str = if is_array_or_string && member.prop.sym == "length" {
                    "len".to_string()
                } else {
                    member.prop.sym.clone()
                };
                let prop = prop_str.as_str();
                let is_guard = obj_ty.contains("LockGuard(")
                    || obj_ty.contains("ReadGuard(")
                    || obj_ty.contains("WriteGuard(");
                let safe_prop = Self::escape_zig_ident(prop);
                if is_guard && prop != "release" && prop != "unlock" {
                    return if obj_ty.starts_with('?') {
                        format!("({}).?.data.{}", obj, safe_prop)
                    } else {
                        format!("{}.data.{}", obj, safe_prop)
                    };
                }

                let is_struct_or_class = match &cp_ty {
                    Some(t) => {
                        let mut cur = t;
                        loop {
                            match cur {
                                Type::BorrowType { inner, .. }
                                | Type::RawPtr { inner, .. }
                                | Type::Optional(inner) => cur = inner,
                                _ => break,
                            }
                        }
                        matches!(cur, Type::Ref(id) if self.class_defs.contains_key(&id.sym))
                    }
                    None => false,
                };

                let is_enum = match &cp_ty {
                    Some(t) => {
                        let mut cur = t;
                        loop {
                            match cur {
                                Type::BorrowType { inner, .. } | Type::RawPtr { inner, .. } => {
                                    cur = inner
                                }
                                _ => break,
                            }
                        }
                        matches!(cur, Type::Ref(id) if self.enum_defs.contains_key(&id.sym))
                    }
                    None => false,
                };
                if !is_struct_or_class && !is_call_callee {
                    if is_enum && member.prop.sym == "name" {
                        if obj_ty.starts_with('*') && !obj_ty.starts_with("[*") {
                            return format!("@tagName({}.*)", obj);
                        }
                        return format!("@tagName({})", obj);
                    }
                    if is_enum && member.prop.sym == "value" {
                        if obj_ty.starts_with('*') && !obj_ty.starts_with("[*") {
                            return format!("@intFromEnum({}.*)", obj);
                        }
                        return format!("@intFromEnum({})", obj);
                    }
                    if !is_lvalue {
                        if member.prop.sym == "name" {
                            return format!(
                                "(if (@typeInfo(@TypeOf({0})) == .@\"enum\" or @typeInfo(@TypeOf({0})) == .@\"union\") @tagName({0}) else if (@typeInfo(@TypeOf({0})) == .pointer and @typeInfo(@TypeOf({0})).pointer.size == .one and (@typeInfo(@typeInfo(@TypeOf({0})).pointer.child) == .@\"enum\" or @typeInfo(@typeInfo(@TypeOf({0})).pointer.child) == .@\"union\")) @tagName({0}.*) else {0}.name)",
                                obj
                            );
                        }
                        if member.prop.sym == "value" {
                            return format!(
                                "(if (@typeInfo(@TypeOf({0})) == .@\"enum\") @intFromEnum({0}) else {0}.value)",
                                obj
                            );
                        }
                    }
                }

                let is_cstr = matches!(cp_ty, Some(Type::CStr)) || obj_ty.contains("[*:0]");
                if is_cstr && (member.prop.sym == "len" || member.prop.sym == "length") {
                    return format!("std.mem.span({}).len", obj);
                }

                if obj_ty.starts_with('?') {
                    format!("({}).?.{}", obj, safe_prop)
                } else if obj_ty.starts_with("*[]") {
                    format!("{}.*.{}", obj, safe_prop)
                } else {
                    format!("{}.{}", obj, safe_prop)
                }
            }
            Expr::Arrow(arrow) => {
                let lambda_name = format!("lambda_{}", self.lambda_counter);
                self.lambda_counter += 1;
                let old_fn = self.current_zig_fn_name.clone();
                let mut lambda_output = String::new();
                let mut lambda_gen = Codegen::new();
                lambda_gen.lambda_counter = self.lambda_counter;
                lambda_gen.modular_mode = self.modular_mode;
                lambda_gen.is_lib_mode = self.is_lib_mode;
                lambda_gen.is_beam_mode = self.is_beam_mode;
                lambda_gen.build_profile = self.build_profile.clone();
                lambda_gen.globals = self.globals.clone();
                lambda_gen.class_defs = self.class_defs.clone();
                lambda_gen.ambiguous_class_names = self.ambiguous_class_names.clone();
                lambda_gen.ref_classes = self.ref_classes.clone();
                lambda_gen.value_classes = self.value_classes.clone();
                lambda_gen.enum_defs = self.enum_defs.clone();
                lambda_gen.enum_def_variants_all = self.enum_def_variants_all.clone();
                lambda_gen.error_sets = self.error_sets.clone();
                lambda_gen.open_error_sets = self.open_error_sets.clone();
                lambda_gen.std_aliases = self.std_aliases.clone();
                lambda_gen.testing_aliases = self.testing_aliases.clone();
                lambda_gen.fn_sigs = self.fn_sigs.clone();
                lambda_gen.fn_sigs_all = self.fn_sigs_all.clone();
                lambda_gen.imported_ns_fn_sigs = self.imported_ns_fn_sigs.clone();
                lambda_gen.trait_defs = self.trait_defs.clone();
                lambda_gen.var_cp_types = self.var_cp_types.clone();
                lambda_gen.global_var_types = self.global_var_types.clone();
                lambda_gen.anon_obj_structs = self.anon_obj_structs.clone();
                lambda_gen.type_aliases = self.type_aliases.clone();
                lambda_gen.is_state_machine = true;
                lambda_gen.current_fn_is_async = true;
                lambda_gen.current_zig_fn_name = lambda_name.clone();
                lambda_gen.current_fn_ret_ty = arrow.return_type.clone();
                let ctx_name = format!("{}_Context", lambda_name);
                writeln!(lambda_output, "const {} = struct {{ pc: u32 = 0, _self: PID = undefined, _parent: ?*anyopaque = null, _parent_fn: ?*const fn(*anyopaque) anyerror!void = null, arena: ?*std.heap.ArenaAllocator = null, received_msg: ?Message = null, received_sender: ?PID = null, await_result: ?Message = null,", ctx_name).unwrap();

                let mut refs = std::collections::HashSet::new();
                match &*arrow.body {
                    ArrowBody::Expr(e) => {
                        crate::ast_visitor::find_referenced_vars_in_expr(e, &mut refs)
                    }
                    ArrowBody::Block(b) => {
                        crate::ast_visitor::find_referenced_vars_in_block(b, &mut refs)
                    }
                }
                let decls = match &*arrow.body {
                    ArrowBody::Expr(_) => std::collections::HashSet::new(),
                    ArrowBody::Block(b) => crate::ast_visitor::get_declared_vars_in_block(b),
                };
                for d in decls {
                    refs.remove(&d);
                }
                for param in &arrow.params {
                    if let Pattern::Ident(pid) = param {
                        refs.remove(&pid.sym);
                    }
                }
                let mut captured = Vec::new();
                for r in refs {
                    if r == "this" || r == "_" {
                        if let Some(self_ty) = self.locals.get("self") {
                            captured.push(("self".to_string(), self_ty.clone()));
                        } else if let Some(c) = &self.current_class_name {
                            captured.push(("self".to_string(), format!("*{}", c)));
                        }
                    } else if let Some(ty) = self.locals.get(&r) {
                        if self.moved_vars.contains(&r) {
                            panic!("CP Compile Error: Use of moved variable '{}'", r);
                        }
                        captured.push((r.clone(), ty.clone()));
                    }
                }
                self.captured_vars
                    .insert(lambda_name.clone(), captured.clone());

                for (r, ty) in &captured {
                    let safe_ty_owned = if ty == "anytype" {
                        "Message".to_string()
                    } else if let Some(rest) = ty.strip_prefix('!') {
                        format!("anyerror!{}", rest)
                    } else {
                        ty.clone()
                    };
                    let safe_ty = safe_ty_owned.as_str();
                    lambda_gen.locals.insert(r.clone(), safe_ty.to_string());
                    if r != "self" || self.current_receiver_mode != ReceiverMode::Mut {
                        lambda_gen.current_fn_params.insert(r.clone());
                    }
                    if !self.const_vars.contains(r)
                        && (!self.current_fn_params.contains(r)
                            || self.mutable_fn_params.contains(r))
                    {
                        lambda_gen.mutable_fn_params.insert(r.clone());
                    }
                    if !self.var_borrow_sources.contains_key(r)
                        && (!self.current_fn_params.contains(r) || self.move_fn_params.contains(r))
                    {
                        lambda_gen.move_fn_params.insert(r.clone());
                    }
                    writeln!(
                        lambda_output,
                        "    {}: {},",
                        Self::escape_zig_ident(r),
                        safe_ty
                    )
                    .unwrap();
                }

                for param in &arrow.params {
                    if let Pattern::Ident(pid) = param {
                        lambda_gen
                            .locals
                            .insert(pid.sym.clone(), "?*anyopaque".to_string());
                        writeln!(
                            lambda_output,
                            "    {}: ?*anyopaque = null,",
                            Self::escape_zig_ident(&pid.sym)
                        )
                        .unwrap();
                    }
                }

                let is_sync_block_lambda = !self.is_beam_mode
                    && captured.is_empty()
                    && arrow.params.is_empty()
                    && matches!(&*arrow.body, ArrowBody::Block(b) if !lambda_gen.block_needs_state_machine(b));

                if is_sync_block_lambda {
                    writeln!(lambda_output, "}};").unwrap();
                    writeln!(
                        lambda_output,
                        "pub fn {}(__cp_raw_ptr: *anyopaque) anyerror!void {{",
                        lambda_name
                    )
                    .unwrap();
                    writeln!(
                        lambda_output,
                        "    const __cp_lambda_ctx: *{} = @ptrCast(@alignCast(__cp_raw_ptr));\n    _ = &__cp_lambda_ctx;",
                        ctx_name
                    )
                    .unwrap();
                    lambda_gen.is_state_machine = false;
                    lambda_gen.current_fn_is_async = false;
                    lambda_gen.indent_level = 1;
                    if let ArrowBody::Block(b) = &*arrow.body {
                        for s in &b.body {
                            lambda_gen.generate_stmt(s);
                        }
                        lambda_output.push_str(&lambda_gen.current_case_content);
                        if !matches!(b.body.last(), Some(Stmt::Return(_))) {
                            writeln!(
                                lambda_output,
                                "    if (__cp_lambda_ctx._parent) |__cp_parent| {{ schedule(__cp_lambda_ctx._parent_fn.?, __cp_parent); }}\n    return;"
                            )
                            .unwrap();
                        }
                    }
                    writeln!(lambda_output, "}}\n").unwrap();
                } else {
                    if let ArrowBody::Block(b) = &*arrow.body {
                        lambda_gen.extract_local_vars_to_str(b, &mut lambda_output);
                    }
                    writeln!(lambda_output, "}};").unwrap();
                    writeln!(
                        lambda_output,
                        "pub fn {}(__cp_raw_ptr: *anyopaque) anyerror!void {{",
                        lambda_name
                    )
                    .unwrap();
                    writeln!(
                        lambda_output,
                        "    const ctx: *{} = @ptrCast(@alignCast(__cp_raw_ptr)); while (true) {{ switch (ctx.pc) {{",
                        ctx_name
                    )
                    .unwrap();
                    lambda_gen.indent_level = 2;
                    match &*arrow.body {
                        ArrowBody::Expr(e) => {
                            let is_assign_expr =
                                matches!(e, Expr::Bin(b) if matches!(b.op, BinaryOp::Assign));
                            let ec = lambda_gen.generate_expr(e);
                            if is_assign_expr {
                                lambda_gen.write_to_case(&format!(
                                    "{}; const __ret_val = {{}}; if (ctx._parent) |__cp_parent| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_parent)); base.await_result = cp_message_from(__ret_val); schedule(ctx._parent_fn.?, __cp_parent); }} return;",
                                    ec
                                ));
                            } else {
                                lambda_gen.write_to_case(&format!(
                                    "const __ret_val = {}; if (ctx._parent) |__cp_parent| {{ const base: *BaseContext = @ptrCast(@alignCast(__cp_parent)); base.await_result = cp_message_from(__ret_val); schedule(ctx._parent_fn.?, __cp_parent); }} return;",
                                    ec
                                ));
                            }
                        }
                        ArrowBody::Block(b) => {
                            for s in &b.body {
                                lambda_gen.generate_stmt(s);
                            }
                        }
                    }
                    lambda_gen.emit_current_case();
                    for case in &lambda_gen.cases {
                        lambda_output.push_str(case);
                    }
                    writeln!(
                        lambda_output,
                        "        else => unreachable,\n    }} }} }}\n"
                    )
                    .unwrap();
                }
                self.lambda_counter = lambda_gen.lambda_counter;
                self.lambda_funcs.extend(lambda_gen.lambda_funcs);
                for (k, v) in lambda_gen.captured_vars {
                    self.captured_vars.insert(k, v);
                }
                self.lambda_funcs.push(lambda_output);

                self.lambda_moved_vars
                    .insert(lambda_name.clone(), lambda_gen.moved_vars.clone());
                for moved in &lambda_gen.moved_vars {
                    if self.locals.contains_key(moved) {
                        self.check_active_borrows_before_move(moved);
                        self.moved_vars.insert(moved.clone());
                    }
                }

                self.current_zig_fn_name = old_fn;
                lambda_name
            }
            Expr::Unsafe(b) => {
                let lbl_id = self.tmp_counter;
                self.tmp_counter += 1;
                let lbl = format!("blk_u_{}", lbl_id);
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                let len = b.body.len();
                for (idx, s) in b.body.iter().enumerate() {
                    if idx + 1 == len {
                        if let Stmt::Expr(e) = s {
                            let ec = self.generate_expr(e);
                            self.write_to_case(&format!("break :{} {};", lbl, ec));
                        } else {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(s);
                    }
                }
                let body_str = self.current_case_content.clone();
                self.current_case_content = saved;
                format!("({}: {{\n{}\n}})", lbl, body_str)
            }
            Expr::ComptimeExpr(e) => {
                if self.is_comptime {
                    self.generate_expr(e)
                } else {
                    let saved_comptime = self.is_comptime;
                    self.is_comptime = true;
                    let inner = self.generate_expr(e);
                    self.is_comptime = saved_comptime;
                    format!("(comptime {})", inner)
                }
            }
            Expr::Comptime(b) => {
                let lbl_id = self.tmp_counter;
                self.tmp_counter += 1;
                let lbl = format!("blk_ct_{}", lbl_id);
                let saved = self.current_case_content.clone();
                let saved_sm = self.is_state_machine;
                let saved_comptime = self.is_comptime;
                self.is_state_machine = false;
                self.is_comptime = true;
                self.current_case_content.clear();
                let len = b.body.len();
                for (idx, s) in b.body.iter().enumerate() {
                    if idx + 1 == len {
                        if let Stmt::Expr(e) = s {
                            let ec = self.generate_expr(e);
                            self.write_to_case(&format!("break :{} {};", lbl, ec));
                        } else {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(s);
                    }
                }
                let body_str = self.current_case_content.clone();
                self.current_case_content = saved;
                self.is_state_machine = saved_sm;
                self.is_comptime = saved_comptime;
                format!("comptime ({}: {{\n{}\n}})", lbl, body_str)
            }
            Expr::Arena(b) => {
                let arena_id = self.tmp_counter;
                self.tmp_counter += 1;
                let blk_label = format!("blk_arena_{}", arena_id);
                let arena_var = format!("__arena_{}", arena_id);
                let alloc_var = format!("__arena_alloc_{}", arena_id);
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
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
                let len = b.body.len();
                if len == 0 {
                    self.write_to_case(&format!("break :{} {{}};", blk_label));
                } else {
                    for (idx, s) in b.body.iter().enumerate() {
                        if idx + 1 == len {
                            if let Stmt::Expr(e) = s {
                                let ec = self.generate_expr(e);
                                self.write_to_case(&format!("break :{} {};", blk_label, ec));
                            } else {
                                self.generate_stmt(s);
                                self.write_to_case(&format!("break :{} {{}};", blk_label));
                            }
                        } else {
                            self.generate_stmt(s);
                        }
                    }
                }
                self.arena_allocator_stack.pop();
                let body_str = self.current_case_content.clone();
                self.current_case_content = saved;
                format!("({}: {{\n{}\n}})", blk_label, body_str)
            }
            _ => unreachable!(),
        }
    }
}
