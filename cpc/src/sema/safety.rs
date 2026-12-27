use super::*;
use crate::ast::*;
use crate::Span;
use std::collections::HashMap;

impl Analyzer {
    pub(super) fn enter_scope(&mut self) {
        self.scopes.push(HashMap::new());
        self.known_lengths_stack.push(HashMap::new());
        self.const_int_vars_stack.push(HashMap::new());
    }
    pub(super) fn exit_scope(&mut self) {
        self.scopes.pop();
        self.known_lengths_stack.pop();
        self.const_int_vars_stack.pop();
    }

    pub fn get_known_length(&self, name: &str) -> Option<usize> {
        for scope in self.known_lengths_stack.iter().rev() {
            if let Some(len) = scope.get(name) {
                return Some(*len);
            }
        }
        None
    }

    pub fn set_known_length(&mut self, name: String, len: usize) {
        if let Some(scope) = self.known_lengths_stack.last_mut() {
            scope.insert(name, len);
        }
    }

    pub fn clear_known_length(&mut self, name: &str) {
        for scope in self.known_lengths_stack.iter_mut() {
            scope.remove(name);
        }
    }

    pub fn get_const_int(&self, name: &str) -> Option<i64> {
        for scope in self.const_int_vars_stack.iter().rev() {
            if let Some(val) = scope.get(name) {
                return Some(*val);
            }
        }
        None
    }

    pub fn set_const_int(&mut self, name: String, val: i64) {
        if let Some(scope) = self.const_int_vars_stack.last_mut() {
            scope.insert(name, val);
        }
    }

    pub fn eval_int_expr(&self, expr: &Expr) -> Option<i64> {
        match expr {
            Expr::Lit(Lit::Int(n)) => i64::try_from(*n).ok(),
            Expr::Ident(id) => self.get_const_int(&id.sym),
            Expr::Bin(bin) => {
                let l = self.eval_int_expr(&bin.left)?;
                let r = self.eval_int_expr(&bin.right)?;
                match bin.op {
                    BinaryOp::Add => Some(l.wrapping_add(r)),
                    BinaryOp::Sub => Some(l.wrapping_sub(r)),
                    BinaryOp::Mul => Some(l.wrapping_mul(r)),
                    BinaryOp::Div => {
                        if r != 0 {
                            Some(l.wrapping_div(r))
                        } else {
                            None
                        }
                    }
                    BinaryOp::Mod => {
                        if r != 0 {
                            Some(l.wrapping_rem(r))
                        } else {
                            None
                        }
                    }
                    BinaryOp::Shl => {
                        if (0..64).contains(&r) {
                            Some(l << r)
                        } else {
                            None
                        }
                    }
                    BinaryOp::Shr => {
                        if (0..64).contains(&r) {
                            Some(l >> r)
                        } else {
                            None
                        }
                    }
                    BinaryOp::BitAnd => Some(l & r),
                    BinaryOp::BitOr => Some(l | r),
                    BinaryOp::BitXor => Some(l ^ r),
                    _ => None,
                }
            }
            _ => None,
        }
    }

    pub fn infer_known_length(&self, ty: &Type, init_opt: Option<&Expr>) -> Option<usize> {
        let mut curr_ty = ty;
        while let Type::BorrowType { inner, .. } = curr_ty {
            curr_ty = inner;
        }
        if let Type::FixedArray(_, len) = curr_ty {
            return len.as_usize();
        }

        if let Some(init) = init_opt {
            match init {
                Expr::Lit(Lit::Str(s)) => {
                    return Some(s.len());
                }
                Expr::Array(elements) => {
                    if elements.is_empty() && !matches!(curr_ty, Type::FixedArray(..)) {
                        return None;
                    }
                    return Some(elements.len());
                }
                Expr::ArrayRepeat(_, count) => {
                    if let Some(n) = self.eval_int_expr(count) {
                        if n >= 0 {
                            return Some(n as usize);
                        }
                    }
                }
                Expr::Borrow(inner, _) => match &**inner {
                    Expr::Ident(id) => {
                        if let Some(len) = self.get_known_length(&id.sym) {
                            return Some(len);
                        }
                    }
                    Expr::Index { obj, index } => {
                        if let Expr::Ident(id) = &**obj {
                            if let Some(buf_len) = self.get_known_length(&id.sym) {
                                if let Some(idx_val) = self.eval_int_expr(index) {
                                    if idx_val >= 0 && (idx_val as usize) <= buf_len {
                                        return Some(buf_len - idx_val as usize);
                                    }
                                }
                            }
                        }
                    }
                    _ => {}
                },
                Expr::Slice(slice) => {
                    if let (Some(s_expr), Some(e_expr)) = (&slice.start, &slice.end) {
                        if let (Some(s_val), Some(e_val)) =
                            (self.eval_int_expr(s_expr), self.eval_int_expr(e_expr))
                        {
                            if e_val >= s_val && s_val >= 0 {
                                return Some((e_val - s_val) as usize);
                            }
                        }
                    }
                }
                Expr::Ident(id) => {
                    if let Some(len) = self.get_known_length(&id.sym) {
                        return Some(len);
                    }
                }
                _ => {}
            }
        }
        None
    }

    pub fn check_index_expr(
        &mut self,
        obj: &Expr,
        index: &Expr,
        is_write: bool,
        span: Span,
    ) -> SemaResult<()> {
        let idx_opt = self.eval_int_expr(index);

        if let Some(idx) = idx_opt {
            if idx < 0 {
                return Err(SemaError::NegativeIndex { index: idx, span });
            }
        }

        let mut known_len = None;
        if let Expr::Ident(id) = obj {
            known_len = self.get_known_length(&id.sym);
        }
        if known_len.is_none() {
            if let Ok(obj_ty) = self.infer_type(obj) {
                let mut curr_ty = &obj_ty;
                while let Type::BorrowType { inner, .. } = curr_ty {
                    curr_ty = inner;
                }
                if let Type::FixedArray(_, len) = curr_ty {
                    known_len = len.as_usize();
                }
            }
        }
        if known_len.is_none() {
            if let Expr::Lit(Lit::Str(s)) = obj {
                known_len = Some(s.len());
            }
        }

        if let (Some(idx), Some(len)) = (idx_opt, known_len) {
            if (idx as usize) >= len {
                return Err(SemaError::CompileTimeIndexOutOfBounds {
                    index: idx,
                    len,
                    span,
                });
            }
        }

        let obj_ty_res = self.infer_type(obj);
        if let Ok(ty) = obj_ty_res {
            let mut base_ty = &ty;
            while let Type::BorrowType { inner, .. } = base_ty {
                base_ty = inner;
            }
            let is_raw_ptr = matches!(
                base_ty,
                Type::ManyRawPtr(_) | Type::CPtr(_) | Type::SentinelPtr(_, _) | Type::RawPtr { .. }
            );
            let is_unbounded_ptr_or_cstr = is_raw_ptr
                || matches!(base_ty, Type::CStr)
                || matches!(base_ty, Type::Ref(id) if id.sym == "cstring" || id.sym == "cstr");

            if is_write {
                if is_unbounded_ptr_or_cstr && !self.is_in_unsafe() {
                    let is_statically_proven_safe =
                        if let (Some(idx), Some(len)) = (idx_opt, known_len) {
                            idx >= 0 && (idx as usize) < len
                        } else {
                            false
                        };

                    if !is_statically_proven_safe {
                        let var_name = if let Expr::Ident(id) = obj {
                            id.sym.clone()
                        } else {
                            "pointer".to_string()
                        };
                        return Err(SemaError::UnboundedRawPointerMutation(var_name, span));
                    }
                }
            } else if is_raw_ptr && !self.is_in_unsafe() {
                let var_name = if let Expr::Ident(id) = obj {
                    id.sym.clone()
                } else {
                    "pointer".to_string()
                };
                self.errors.push(SemaError::UnsafeRequired(
                    format!(
                        "Indexing raw pointer '{}' requires an unsafe block or unsafe function",
                        var_name
                    ),
                    span,
                ));
            }
        }

        Ok(())
    }

    pub fn is_safe_concurrency_type(&self, ty: &Type) -> bool {
        match ty {
            Type::U8
            | Type::I8
            | Type::U16
            | Type::I16
            | Type::I32
            | Type::U32
            | Type::I64
            | Type::U64
            | Type::I128
            | Type::U128
            | Type::ISize
            | Type::USize
            | Type::F32
            | Type::F64
            | Type::Bool
            | Type::Void
            | Type::PID
            | Type::String => true,

            Type::Shared(_) => true,
            Type::Ref(id) => {
                let name = &id.sym;
                if name == "Shared"
                    || name.starts_with("Shared<")
                    || name == "Atomic"
                    || name.starts_with("Atomic<")
                    || name.starts_with("std.atomic.")
                    || name == "std.Thread.Mutex"
                    || name == "std.Thread.RwLock"
                    || name == "SharedTensor"
                    || name == "Mutex"
                    || name.starts_with("Mutex<")
                    || name == "RwLock"
                    || name.starts_with("RwLock<")
                    || name == "PID"
                {
                    return true;
                }
                if let Some(cls) = self.classes.get(name) {
                    if cls.is_ref {
                        return false;
                    }
                    if cls
                        .fields
                        .iter()
                        .all(|f| self.is_safe_concurrency_type(&f.ty))
                    {
                        return true;
                    }
                }
                false
            }
            Type::Optional(inner) | Type::ErrorUnion(inner) => self.is_safe_concurrency_type(inner),
            Type::ResultType { ok, .. } => self.is_safe_concurrency_type(ok),
            Type::Tuple(elems) => elems.iter().all(|t| self.is_safe_concurrency_type(t)),
            Type::FixedArray(elem, _) => self.is_safe_concurrency_type(elem),
            _ => false,
        }
    }

    pub fn find_ident_span_in_arrow(arrow: &ArrowExpr, name: &str) -> Option<Span> {
        fn find_in_expr(expr: &Expr, name: &str) -> Option<Span> {
            match expr {
                Expr::Ident(id) if id.sym == name => Some(id.span),
                Expr::Bin(b) => {
                    find_in_expr(&b.left, name).or_else(|| find_in_expr(&b.right, name))
                }
                Expr::Deref(inner) => find_in_expr(inner, name),
                Expr::Borrow(inner, _) => find_in_expr(inner, name),
                Expr::Call(c) => find_in_expr(&c.callee, name).or_else(|| {
                    for a in &c.args {
                        if let Some(s) = find_in_expr(a, name) {
                            return Some(s);
                        }
                    }
                    None
                }),
                Expr::Member(m) => find_in_expr(&m.obj, name),
                _ => None,
            }
        }
        fn find_in_block(block: &BlockStmt, name: &str) -> Option<Span> {
            for s in &block.body {
                match s {
                    Stmt::Expr(e) => {
                        if let Some(sp) = find_in_expr(e, name) {
                            return Some(sp);
                        }
                    }
                    Stmt::Var(v) => {
                        if let Some(init) = &v.init {
                            if let Some(sp) = find_in_expr(init, name) {
                                return Some(sp);
                            }
                        }
                    }
                    Stmt::Block(b) => {
                        if let Some(sp) = find_in_block(b, name) {
                            return Some(sp);
                        }
                    }
                    _ => {}
                }
            }
            None
        }
        match &*arrow.body {
            ArrowBody::Expr(e) => find_in_expr(e, name),
            ArrowBody::Block(b) => find_in_block(b, name),
        }
    }

    pub(super) fn find_moved_vars_in_arrow(
        arrow: &ArrowExpr,
        moved: &mut std::collections::HashSet<String>,
    ) {
        fn find_in_expr(expr: &Expr, moved: &mut std::collections::HashSet<String>) {
            match expr {
                Expr::Move(inner) => {
                    if let Expr::Ident(id) = &**inner {
                        moved.insert(id.sym.clone());
                    }
                }
                Expr::Bin(b) => {
                    find_in_expr(&b.left, moved);
                    find_in_expr(&b.right, moved);
                }
                Expr::Call(c) => {
                    find_in_expr(&c.callee, moved);
                    for a in &c.args {
                        find_in_expr(a, moved);
                    }
                }
                _ => {}
            }
        }
        fn find_in_block(block: &BlockStmt, moved: &mut std::collections::HashSet<String>) {
            for s in &block.body {
                match s {
                    Stmt::Expr(e) => find_in_expr(e, moved),
                    Stmt::Var(v) => {
                        if let Some(init) = &v.init {
                            find_in_expr(init, moved);
                        }
                    }
                    Stmt::Block(b) => find_in_block(b, moved),
                    _ => {}
                }
            }
        }
        match &*arrow.body {
            ArrowBody::Expr(e) => find_in_expr(e, moved),
            ArrowBody::Block(b) => find_in_block(b, moved),
        }
    }

    pub fn check_async_boundary_arg(&mut self, arg: &Expr, _call_span: Span) -> SemaResult<()> {
        if let Expr::Arrow(arrow) = arg {
            let mut refs = std::collections::HashSet::new();
            match &*arrow.body {
                ArrowBody::Expr(e) => {
                    crate::ast_visitor::find_referenced_vars_in_expr(e, &mut refs);
                }
                ArrowBody::Block(b) => {
                    crate::ast_visitor::find_referenced_vars_in_block(b, &mut refs);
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
                let mut param_vars = std::collections::HashSet::new();
                crate::ast_visitor::extract_idents_from_pat(param, &mut param_vars);
                for pv in param_vars {
                    refs.remove(&pv);
                }
            }

            let mut moved_in_closure = std::collections::HashSet::new();
            Self::find_moved_vars_in_arrow(arrow, &mut moved_in_closure);

            let mut mutated_in_closure = HashMap::new();
            Self::find_mutated_vars_in_arrow(arrow, &mut mutated_in_closure);
            let inner_decls = match &*arrow.body {
                ArrowBody::Expr(_) => std::collections::HashSet::new(),
                ArrowBody::Block(b) => crate::ast_visitor::get_declared_vars_in_block(b),
            };
            let mut inner_params = std::collections::HashSet::new();
            for param in &arrow.params {
                crate::ast_visitor::extract_idents_from_pat(param, &mut inner_params);
            }
            for (var_name, span) in mutated_in_closure {
                if var_name == "this"
                    || var_name == "_"
                    || var_name == "self"
                    || inner_decls.contains(&var_name)
                    || inner_params.contains(&var_name)
                {
                    continue;
                }
                if let Some(SymbolKind::Var { .. }) = self.resolve(&var_name) {
                    return Err(SemaError::Diagnostic(
                        Diagnostic::new(
                            "E0209",
                            format!(
                                "cannot mutate captured outer variable '{}' inside concurrent 'spawn' task",
                                var_name
                            ),
                        )
                        .with_span(span)
                        .with_cause(format!(
                            "concurrent tasks spawned via 'spawn' cannot directly mutate captured outer local variable '{}', which would cause a data race.",
                            var_name
                        ))
                        .with_help(
                            "return the computed value from the task and aggregate after 'await join(...)', or wrap shared mutable state in 'Atomic<T>' / 'Mutex<T>'."
                                .to_string(),
                        )
                        .with_suggestion(format!(
                            "avoid assigning to '{}' inside 'spawn'; declare a local variable inside the closure or use 'Atomic' / 'Mutex'",
                            var_name
                        )),
                    ));
                }
            }

            for r in refs {
                if r == "this" || r == "_" || r == "self" {
                    continue;
                }
                if let Some(kind) = self.resolve(&r) {
                    if let SymbolKind::Var { ty, .. } = kind {
                        let is_borrow_ptr = matches!(
                            ty,
                            Type::BorrowType { .. }
                                | Type::RawPtr { .. }
                                | Type::ManyRawPtr(_)
                                | Type::CPtr(_)
                        );
                        let is_local_borrow = self.local_borrow_vars.contains(&r);
                        if is_borrow_ptr || is_local_borrow {
                            let span =
                                Self::find_ident_span_in_arrow(arrow, &r).unwrap_or(arrow.span);
                            return Err(SemaError::AsyncIsolationViolation {
                                name: r.clone(),
                                span,
                            });
                        }
                        if !self.is_safe_concurrency_type(ty) && !moved_in_closure.contains(&r) {
                            let span =
                                Self::find_ident_span_in_arrow(arrow, &r).unwrap_or(arrow.span);
                            return Err(SemaError::AsyncIsolationViolation {
                                name: r.clone(),
                                span,
                            });
                        }
                    }
                }
            }
            return Ok(());
        }

        match arg {
            Expr::Move(_) => Ok(()),
            Expr::Borrow(_, _) => Err(SemaError::AsyncIsolationViolation {
                name: String::new(),
                span: arg.span(),
            }),
            Expr::Slice(_) => Err(SemaError::AsyncIsolationViolation {
                name: String::new(),
                span: arg.span(),
            }),
            Expr::Lit(Lit::Str(_)) => Ok(()),
            Expr::Ident(id) => {
                if self.local_borrow_vars.contains(&id.sym) {
                    return Err(SemaError::AsyncIsolationViolation {
                        name: id.sym.clone(),
                        span: id.span,
                    });
                }
                if let Some(SymbolKind::Var { ty, .. }) = self.resolve(&id.sym) {
                    if matches!(
                        ty,
                        Type::BorrowType { .. }
                            | Type::RawPtr { .. }
                            | Type::ManyRawPtr(_)
                            | Type::CPtr(_)
                    ) {
                        return Err(SemaError::AsyncIsolationViolation {
                            name: id.sym.clone(),
                            span: id.span,
                        });
                    }
                }
                Ok(())
            }
            _ => {
                if let Ok(arg_ty) = self.infer_type(arg) {
                    if matches!(
                        arg_ty,
                        Type::BorrowType { .. }
                            | Type::RawPtr { .. }
                            | Type::ManyRawPtr(_)
                            | Type::CPtr(_)
                    ) {
                        return Err(SemaError::AsyncIsolationViolation {
                            name: String::new(),
                            span: arg.span(),
                        });
                    }
                }
                Ok(())
            }
        }
    }

    pub fn check_async_isolation_for_call(&mut self, call: &CallExpr) -> SemaResult<()> {
        let callee_name = match &*call.callee {
            Expr::Ident(id) => id.sym.clone(),
            Expr::Member(mem) => {
                if let Expr::Ident(obj_id) = &*mem.obj {
                    if obj_id.sym == "spawn" && mem.prop.sym == "cpu" {
                        "spawn.cpu".to_string()
                    } else if mem.prop.sym == "send" {
                        "method_send".to_string()
                    } else {
                        String::new()
                    }
                } else if mem.prop.sym == "send" {
                    "method_send".to_string()
                } else {
                    String::new()
                }
            }
            _ => String::new(),
        };

        if callee_name == "spawn"
            || callee_name == "@task_spawn"
            || callee_name == "@task_spawn_cpu"
            || callee_name == "@worker_spawn"
            || callee_name == "spawn.cpu"
        {
            for arg in &call.args {
                self.check_async_boundary_arg(arg, call.span)?;
            }
        } else if callee_name == "send" {
            if call.args.len() >= 2 {
                self.check_async_boundary_arg(&call.args[1], call.span)?;
            }
        } else if callee_name == "method_send" {
            if !call.args.is_empty() {
                self.check_async_boundary_arg(&call.args[0], call.span)?;
            }
        }
        Ok(())
    }

    pub fn check_async_isolation_for_builtin(&mut self, call: &BuiltinCall) -> SemaResult<()> {
        if call.name == "@spawn"
            || call.name == "@task_spawn"
            || call.name == "@task_spawn_cpu"
            || call.name == "@worker_spawn"
        {
            for arg in &call.args {
                self.check_async_boundary_arg(arg, call.span)?;
            }
        } else if call.name == "@send" {
            if call.args.len() >= 2 {
                self.check_async_boundary_arg(&call.args[1], call.span)?;
            }
        }
        Ok(())
    }

    pub(super) fn define(&mut self, name: String, kind: SymbolKind, _span: Span) -> SemaResult<()> {
        if self.scopes.last().unwrap().contains_key(&name) {
            // Already defined in current scope
        }
        self.scopes.last_mut().unwrap().insert(name, kind);
        Ok(())
    }
    pub(super) fn resolve(&self, name: &str) -> Option<&SymbolKind> {
        for scope in self.scopes.iter().rev() {
            if let Some(kind) = scope.get(name) {
                return Some(kind);
            }
        }
        None
    }

    pub fn unwrap_optional_type(ty: &Type) -> Type {
        match ty {
            Type::Optional(inner) => *inner.clone(),
            Type::BorrowType {
                inner,
                is_mut,
                lifetimes,
            } => {
                if let Type::Optional(opt_inner) = &**inner {
                    Type::BorrowType {
                        inner: opt_inner.clone(),
                        is_mut: *is_mut,
                        lifetimes: lifetimes.clone(),
                    }
                } else {
                    ty.clone()
                }
            }
            _ => ty.clone(),
        }
    }

    pub fn extract_not_null_vars(expr: &Expr) -> Vec<String> {
        let mut vars = Vec::new();
        match expr {
            Expr::Bin(bin) => {
                if bin.op == BinaryOp::NotEq {
                    if matches!(&*bin.right, Expr::Lit(Lit::Null))
                        || matches!(&*bin.right, Expr::Ident(id) if id.sym == "null")
                    {
                        if let Expr::Ident(id) = &*bin.left {
                            if id.sym != "null" && id.sym != "undefined" {
                                vars.push(id.sym.clone());
                            }
                        }
                    } else if matches!(&*bin.left, Expr::Lit(Lit::Null))
                        || matches!(&*bin.left, Expr::Ident(id) if id.sym == "null")
                    {
                        if let Expr::Ident(id) = &*bin.right {
                            if id.sym != "null" && id.sym != "undefined" {
                                vars.push(id.sym.clone());
                            }
                        }
                    }
                } else if bin.op == BinaryOp::LogicalAnd {
                    vars.extend(Self::extract_not_null_vars(&bin.left));
                    vars.extend(Self::extract_not_null_vars(&bin.right));
                }
            }
            Expr::Builtin(call) if call.name == "@not" && call.args.len() == 1 => {
                vars.extend(Self::extract_is_null_vars(&call.args[0]));
            }
            _ => {}
        }
        vars
    }

    pub fn extract_is_null_vars(expr: &Expr) -> Vec<String> {
        let mut vars = Vec::new();
        match expr {
            Expr::Bin(bin) => {
                if bin.op == BinaryOp::Eq {
                    if matches!(&*bin.right, Expr::Lit(Lit::Null))
                        || matches!(&*bin.right, Expr::Ident(id) if id.sym == "null")
                    {
                        if let Expr::Ident(id) = &*bin.left {
                            if id.sym != "null" && id.sym != "undefined" {
                                vars.push(id.sym.clone());
                            }
                        }
                    } else if matches!(&*bin.left, Expr::Lit(Lit::Null))
                        || matches!(&*bin.left, Expr::Ident(id) if id.sym == "null")
                    {
                        if let Expr::Ident(id) = &*bin.right {
                            if id.sym != "null" && id.sym != "undefined" {
                                vars.push(id.sym.clone());
                            }
                        }
                    }
                } else if bin.op == BinaryOp::LogicalOr {
                    vars.extend(Self::extract_is_null_vars(&bin.left));
                    vars.extend(Self::extract_is_null_vars(&bin.right));
                }
            }
            Expr::Builtin(call) if call.name == "@not" && call.args.len() == 1 => {
                vars.extend(Self::extract_not_null_vars(&call.args[0]));
            }
            _ => {}
        }
        vars
    }

    pub(super) fn find_mutated_vars_in_arrow(
        arrow: &ArrowExpr,
        mutated: &mut HashMap<String, Span>,
    ) {
        fn scan_expr(expr: &Expr, mutated: &mut HashMap<String, Span>) {
            match expr {
                Expr::Bin(b) => {
                    if b.op == BinaryOp::Assign {
                        if let Expr::Ident(id) = &*b.left {
                            mutated.entry(id.sym.clone()).or_insert(b.span);
                        }
                    }
                    scan_expr(&b.left, mutated);
                    scan_expr(&b.right, mutated);
                }
                Expr::Call(c) | Expr::New(c) | Expr::OptCall(c) => {
                    scan_expr(&c.callee, mutated);
                    for a in &c.args {
                        scan_expr(a, mutated);
                    }
                }
                Expr::Member(m) | Expr::OptMember(m) => scan_expr(&m.obj, mutated),
                Expr::Index { obj, index } => {
                    scan_expr(obj, mutated);
                    scan_expr(index, mutated);
                }
                Expr::Array(elems) => {
                    for e in elems {
                        scan_expr(e, mutated);
                    }
                }
                Expr::If(i) => {
                    scan_expr(&i.test, mutated);
                    scan_expr(&i.cons, mutated);
                    if let Some(a) = &i.alt {
                        scan_expr(a, mutated);
                    }
                }
                Expr::LabeledBlock { block, .. }
                | Expr::Unsafe(block)
                | Expr::Comptime(block)
                | Expr::Arena(block) => scan_block(block, mutated),
                Expr::Match(m) => {
                    scan_expr(&m.disc, mutated);
                    for arm in &m.arms {
                        scan_stmt(&arm.body, mutated);
                    }
                }
                Expr::Await(e)
                | Expr::Move(e)
                | Expr::Borrow(e, _)
                | Expr::Deref(e)
                | Expr::Unwrap(e)
                | Expr::Question(e)
                | Expr::ErrWrap(e)
                | Expr::BoxNew(e)
                | Expr::Neg(e)
                | Expr::BitNot(e) => scan_expr(e, mutated),
                Expr::Builtin(b) => {
                    for a in &b.args {
                        scan_expr(a, mutated);
                    }
                }
                Expr::Return(_, Some(e)) | Expr::Break(_, Some(e)) => scan_expr(e, mutated),
                _ => {}
            }
        }
        fn scan_stmt(stmt: &Stmt, mutated: &mut HashMap<String, Span>) {
            match stmt {
                Stmt::Expr(e) => scan_expr(e, mutated),
                Stmt::Var(v) => {
                    if let Some(init) = &v.init {
                        scan_expr(init, mutated);
                    }
                }
                Stmt::Return(r) => {
                    if let Some(arg) = &r.arg {
                        scan_expr(arg, mutated);
                    }
                }
                Stmt::Block(b)
                | Stmt::UnsafeBlock(b)
                | Stmt::ComptimeBlock(b)
                | Stmt::ArenaBlock(b) => scan_block(b, mutated),
                Stmt::If(i) => {
                    scan_expr(&i.test, mutated);
                    scan_stmt(&i.cons, mutated);
                    if let Some(a) = &i.alt {
                        scan_stmt(a, mutated);
                    }
                }
                Stmt::While(w) => {
                    scan_expr(&w.test, mutated);
                    scan_stmt(&w.body, mutated);
                }
                Stmt::For(f) => {
                    scan_expr(&f.expr, mutated);
                    scan_stmt(&f.body, mutated);
                }
                Stmt::Match(m) => {
                    scan_expr(&m.disc, mutated);
                    for arm in &m.arms {
                        scan_stmt(&arm.body, mutated);
                    }
                }
                Stmt::Defer(s) | Stmt::ErrDefer(s) => scan_stmt(s, mutated),
                Stmt::TryCatch(tc) => {
                    scan_block(&tc.try_block, mutated);
                    if let Some(cb) = &tc.catch_body {
                        scan_stmt(cb, mutated);
                    }
                }
                _ => {}
            }
        }
        fn scan_block(block: &BlockStmt, mutated: &mut HashMap<String, Span>) {
            for s in &block.body {
                scan_stmt(s, mutated);
            }
        }
        match &*arrow.body {
            ArrowBody::Expr(e) => scan_expr(e, mutated),
            ArrowBody::Block(b) => scan_block(b, mutated),
        }
    }

    pub fn is_mutating_container_method(name: &str) -> bool {
        matches!(
            name,
            "push"
                | "push_back"
                | "push_front"
                | "clear"
                | "delete"
                | "pop"
                | "pop_back"
                | "pop_front"
                | "set"
                | "put_all"
                | "add"
                | "insert"
                | "remove"
        )
    }

    pub fn is_container_type(ty: &Type) -> bool {
        match ty {
            Type::Array(_)
            | Type::FixedArray(_, _)
            | Type::Tuple(_)
            | Type::Map(_, _)
            | Type::Dict(_, _)
            | Type::Set(_) => true,
            Type::Ref(id) => {
                let base = id.sym.split('<').next().unwrap_or(&id.sym);
                matches!(
                    base,
                    "Map" | "Set" | "Dict" | "Array" | "CpVec" | "Vec" | "List"
                )
            }
            _ => false,
        }
    }

    pub fn is_scalar_uninit_trackable(ty: &Type) -> bool {
        matches!(
            ty,
            Type::U8
                | Type::I8
                | Type::U16
                | Type::I16
                | Type::I32
                | Type::U32
                | Type::I64
                | Type::U64
                | Type::I128
                | Type::U128
                | Type::ISize
                | Type::USize
                | Type::F32
                | Type::F64
                | Type::Bool
                | Type::String
        )
    }

    pub fn stmt_diverges(stmt: &Stmt) -> bool {
        match stmt {
            Stmt::Return(_) | Stmt::Break | Stmt::Continue => true,
            Stmt::Block(b) => b.body.last().map_or(false, Self::stmt_diverges),
            Stmt::If(i) => i.alt.as_ref().map_or(false, |a| {
                Self::stmt_diverges(&i.cons) && Self::stmt_diverges(a)
            }),
            _ => false,
        }
    }

    fn collect_container_mut_calls_in_expr(expr: &Expr, out: &mut Vec<(String, String, Span)>) {
        match expr {
            Expr::Call(call) | Expr::OptCall(call) => {
                if let Expr::Member(mem) = &*call.callee {
                    if let Expr::Ident(obj_id) = &*mem.obj {
                        if Self::is_mutating_container_method(&mem.prop.sym) {
                            out.push((obj_id.sym.clone(), mem.prop.sym.clone(), mem.prop.span));
                        }
                    }
                }
                Self::collect_container_mut_calls_in_expr(&call.callee, out);
                for a in &call.args {
                    Self::collect_container_mut_calls_in_expr(a, out);
                }
            }
            Expr::Bin(b) => {
                Self::collect_container_mut_calls_in_expr(&b.left, out);
                Self::collect_container_mut_calls_in_expr(&b.right, out);
            }
            Expr::Await(e) | Expr::Question(e) | Expr::Unwrap(e) => {
                Self::collect_container_mut_calls_in_expr(e, out);
            }
            _ => {}
        }
    }

    fn collect_container_mut_calls_in_stmt(stmt: &Stmt, out: &mut Vec<(String, String, Span)>) {
        match stmt {
            Stmt::Expr(e) => Self::collect_container_mut_calls_in_expr(e, out),
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    Self::collect_container_mut_calls_in_expr(init, out);
                }
            }
            Stmt::Return(r) => {
                if let Some(arg) = &r.arg {
                    Self::collect_container_mut_calls_in_expr(arg, out);
                }
            }
            _ => {}
        }
    }

    pub(super) fn check_block_nll_borrows(&mut self, stmts: &[Stmt]) {
        // Maps active local borrow variable name -> owner variable name
        let mut active_borrows: HashMap<String, String> = HashMap::new();

        for i in 0..stmts.len() {
            let stmt = &stmts[i];

            // Compute variables referenced in subsequent statements stmts[i+1..]
            let mut later_refs = std::collections::HashSet::new();
            if !active_borrows.is_empty() && i + 1 < stmts.len() {
                for later_stmt in &stmts[i + 1..] {
                    crate::ast_visitor::find_referenced_vars_in_stmt(later_stmt, &mut later_refs);
                }
            }

            if !active_borrows.is_empty() && !later_refs.is_empty() {
                // 1. Check mutating container method call on an owner with a live borrow
                let mut mut_calls = Vec::new();
                Self::collect_container_mut_calls_in_stmt(stmt, &mut mut_calls);
                for (owner_name, _method_name, span) in mut_calls {
                    if let Some((borrow_name, _)) = active_borrows
                        .iter()
                        .find(|(b, o)| o.as_str() == owner_name.as_str() && later_refs.contains(*b))
                    {
                        let is_container = match self.resolve(&owner_name) {
                            Some(SymbolKind::Var { ty, .. }) => Self::is_container_type(ty),
                            _ => false,
                        };
                        if is_container {
                            self.errors.push(SemaError::Diagnostic(
                                Diagnostic::new(
                                    "E0202",
                                    format!(
                                        "cannot mutate '{}' because it is currently borrowed by '{}'",
                                        owner_name, borrow_name
                                    ),
                                )
                                .with_span(span)
                                .with_cause(format!(
                                    "borrow '{}' of '{}' is still used later in this block.",
                                    borrow_name, owner_name
                                ))
                                .with_help(format!(
                                    "finish using '{}' before mutating '{}', or clone '{}' first.",
                                    borrow_name, owner_name, owner_name
                                ))
                                .with_suggestion(format!(
                                    "move all reads of '{}' before mutating '{}'",
                                    borrow_name, owner_name
                                )),
                            ));
                        }
                    }
                }

                // 2. Check moving an owner (RAII class or explicit `move`) while a borrow is live
                if let Stmt::Var(var) = stmt {
                    if let Some(init) = &var.init {
                        let moved_owner_opt: Option<(String, Span, bool)> = match init {
                            Expr::Move(inner) => {
                                if let Expr::Ident(id) = &**inner {
                                    Some((id.sym.clone(), id.span, true))
                                } else {
                                    None
                                }
                            }
                            Expr::Ident(id) => Some((id.sym.clone(), id.span, false)),
                            _ => None,
                        };
                        if let Some((owner_name, span, is_explicit_move)) = moved_owner_opt {
                            if let Some((borrow_name, _)) = active_borrows.iter().find(|(b, o)| {
                                o.as_str() == owner_name.as_str() && later_refs.contains(*b)
                            }) {
                                let is_owned_move = is_explicit_move
                                    || match self.resolve(&owner_name).cloned() {
                                        Some(SymbolKind::Var { ty, .. }) => {
                                            self.find_owned_raii_destructor(&ty).is_some()
                                        }
                                        _ => false,
                                    };
                                if is_owned_move {
                                    self.errors.push(SemaError::Diagnostic(
                                        Diagnostic::new(
                                            "E0202",
                                            format!(
                                                "cannot move '{}' because it is currently borrowed by '{}'",
                                                owner_name, borrow_name
                                            ),
                                        )
                                        .with_span(span)
                                        .with_cause(format!(
                                            "borrow '{}' of '{}' is still accessed later in this block (NLL).",
                                            borrow_name, owner_name
                                        ))
                                        .with_help(format!(
                                            "ensure the last use of '{}' occurs before moving '{}'.",
                                            borrow_name, owner_name
                                        ))
                                        .with_suggestion(format!(
                                            "move all uses of '{}' before moving '{}'",
                                            borrow_name, owner_name
                                        )),
                                    ));
                                }
                            }
                        }
                    }
                }
            }

            // Register new local borrows `let r = &owner;` / `let r = *owner;`
            if let Stmt::Var(var) = stmt {
                if let Pattern::Ident(r_id) = &var.pat {
                    if let Some(Expr::Borrow(inner, _)) = &var.init {
                        if let Expr::Ident(owner_id) = &**inner {
                            if owner_id.sym != "_"
                                && owner_id.sym != "this"
                                && owner_id.sym != "self"
                            {
                                active_borrows.insert(r_id.sym.clone(), owner_id.sym.clone());
                            }
                        }
                    } else {
                        active_borrows.remove(&r_id.sym);
                    }
                }
            } else if let Stmt::Expr(Expr::Bin(b)) = stmt {
                if b.op == BinaryOp::Assign {
                    if let Expr::Ident(lhs_id) = &*b.left {
                        if let Expr::Borrow(inner, _) = &*b.right {
                            if let Expr::Ident(owner_id) = &**inner {
                                if owner_id.sym != "_"
                                    && owner_id.sym != "this"
                                    && owner_id.sym != "self"
                                {
                                    active_borrows.insert(lhs_id.sym.clone(), owner_id.sym.clone());
                                }
                            }
                        } else {
                            active_borrows.remove(&lhs_id.sym);
                        }
                    }
                }
            }
        }
    }

    pub(super) fn check_question_error_conversion(
        &mut self,
        inner: &Expr,
        span: Span,
    ) -> SemaResult<()> {
        if self.try_depth > 0 {
            return Ok(());
        }
        let Some(Type::ResultType {
            err: ErrorType::Named(dst_err_id),
            ..
        }) = self.current_fn_return_type.clone()
        else {
            return Ok(());
        };
        if matches!(
            dst_err_id.sym.as_str(),
            "Error" | "Err" | "AnyErr" | "anyerror"
        ) {
            return Ok(());
        }
        let Ok(Type::ResultType {
            err: ErrorType::Named(src_err_id),
            ..
        }) = self.infer_type(inner)
        else {
            return Ok(());
        };
        if src_err_id.sym == dst_err_id.sym {
            return Ok(());
        }
        if let Some(SymbolKind::Enum(dst_enum)) = self.resolve(&dst_err_id.sym) {
            let has_from = dst_enum.variants.iter().any(|v| {
                v.from_err
                    .as_ref()
                    .map_or(false, |f| f.sym == src_err_id.sym)
            });
            if !has_from {
                return Err(SemaError::Diagnostic(
                    Diagnostic::new(
                        "E0220",
                        format!(
                            "cannot propagate error '{}' into '{}' via '?' without a 'from {}' declaration",
                            src_err_id.sym, dst_err_id.sym, src_err_id.sym
                        ),
                    )
                    .with_span(span)
                    .with_cause(format!(
                        "enum '{}' does not declare any variant with 'from {}'.",
                        dst_err_id.sym, src_err_id.sym
                    ))
                    .with_help(format!(
                        "add a declarative conversion variant 'from {}' to '{}' or handle the error explicitly with 'catch' / 'switch'.",
                        src_err_id.sym, dst_err_id.sym
                    ))
                    .with_suggestion(format!(
                        "add a conversion variant to enum '{}': {}({}) from {}",
                        dst_err_id.sym, src_err_id.sym, src_err_id.sym, src_err_id.sym
                    )),
                ));
            }
        }
        Ok(())
    }

    pub(super) fn check_match_exhaustiveness(&mut self, m: &MatchExpr) -> SemaResult<()> {
        let Ok(Type::ResultType { ok, err }) = self.infer_type(&m.disc) else {
            return Ok(());
        };
        // If any unguarded arm is a top-level wildcard `*`, the switch is exhaustive.
        for arm in &m.arms {
            if arm.guard.is_none() && matches!(arm.pat, Pattern::Wildcard) {
                return Ok(());
            }
        }

        let needs_null = matches!(ok.as_ref(), Type::Optional(_));
        let mut has_null = false;
        let mut has_err_wildcard = false;
        let mut covered_variants = std::collections::HashSet::new();

        fn collect_err_inner(
            pat: &Pattern,
            covered: &mut std::collections::HashSet<String>,
            has_err_wildcard: &mut bool,
        ) {
            match pat {
                Pattern::Wildcard
                | Pattern::Ident(_)
                | Pattern::TypeMatch { .. }
                | Pattern::Binding { .. } => {
                    *has_err_wildcard = true;
                }
                Pattern::Enum(ep) => {
                    covered.insert(ep.variant_name.sym.clone());
                }
                Pattern::Or(pats) => {
                    for p in pats {
                        collect_err_inner(p, covered, has_err_wildcard);
                    }
                }
                Pattern::Expr(e) => {
                    if let Expr::Member(mem) = &**e {
                        covered.insert(mem.prop.sym.clone());
                    }
                }
                _ => {}
            }
        }

        fn collect_arm_pat(
            pat: &Pattern,
            has_null: &mut bool,
            covered: &mut std::collections::HashSet<String>,
            has_err_wildcard: &mut bool,
        ) {
            match pat {
                Pattern::Wildcard => {
                    *has_null = true;
                    *has_err_wildcard = true;
                }
                Pattern::Null | Pattern::Lit(Lit::Null) => {
                    *has_null = true;
                }
                Pattern::Err(inner) => {
                    collect_err_inner(inner, covered, has_err_wildcard);
                }
                Pattern::Enum(ep) => {
                    covered.insert(ep.variant_name.sym.clone());
                }
                Pattern::Or(pats) => {
                    for p in pats {
                        collect_arm_pat(p, has_null, covered, has_err_wildcard);
                    }
                }
                Pattern::Expr(e) => {
                    if let Expr::Member(mem) = &**e {
                        covered.insert(mem.prop.sym.clone());
                    }
                }
                _ => {}
            }
        }

        for arm in &m.arms {
            if arm.guard.is_none() {
                collect_arm_pat(
                    &arm.pat,
                    &mut has_null,
                    &mut covered_variants,
                    &mut has_err_wildcard,
                );
            }
        }

        let mut missing = Vec::new();
        if needs_null && !has_null {
            missing.push("null".to_string());
        }
        if !has_err_wildcard {
            if let ErrorType::Named(err_id) = &err {
                if let Some(SymbolKind::Enum(enum_decl)) = self.resolve(&err_id.sym) {
                    if !enum_decl.variants.is_empty() {
                        for v in &enum_decl.variants {
                            if !covered_variants.contains(&v.ident.sym) {
                                missing.push(format!("Err({}.{})", err_id.sym, v.ident.sym));
                            }
                        }
                    }
                }
            }
        }

        if !missing.is_empty() {
            let missing_list = missing.join(", ");
            return Err(SemaError::Diagnostic(
                Diagnostic::new(
                    "E0221",
                    format!(
                        "non-exhaustive switch expression: missing {}",
                        missing_list
                    ),
                )
                .with_span(m.span)
                .with_cause(format!(
                    "switch on result/optional type does not cover all possible cases ({}).",
                    missing_list
                ))
                .with_help(
                    "handle every missing branch explicitly or add a wildcard '* => ...' fallback arm."
                        .to_string(),
                )
                .with_suggestion(format!(
                    "add the missing arm(s) ({}) or a wildcard '* => ...' arm",
                    missing_list
                )),
            ));
        }

        Ok(())
    }

    /// Check whether a call expression performs manual heap allocation/free
    /// on an allocator-like receiver in safe CP (`--strict-raii`, E0230).
    pub(super) fn check_strict_raii_call(&mut self, call: &CallExpr) {
        const MANUAL_ALLOC_METHODS: &[&str] = &[
            "alloc", "dupe", "dupeZ", "free", "create", "destroy", "realloc",
        ];
        let mem = match &*call.callee {
            Expr::Member(m) | Expr::OptMember(m) => m,
            _ => return,
        };
        if !MANUAL_ALLOC_METHODS.contains(&mem.prop.sym.as_str()) {
            return;
        }
        if let Some(recv_desc) = self.is_allocator_receiver(&mem.obj) {
            self.errors.push(SemaError::ManualHeapAllocation {
                receiver: recv_desc,
                method: mem.prop.sym.clone(),
                span: call.span,
            });
        }
    }

    fn is_allocator_receiver(&mut self, obj: &Expr) -> Option<String> {
        const ALLOCATOR_RECEIVER_NAMES: &[&str] = &["alloc", "allocator", "gpa", "arena", "fa"];
        match obj {
            Expr::Ident(id) => {
                if ALLOCATOR_RECEIVER_NAMES.contains(&id.sym.as_str()) {
                    return Some(id.sym.clone());
                }
            }
            Expr::Member(m) | Expr::OptMember(m) => {
                if ALLOCATOR_RECEIVER_NAMES.contains(&m.prop.sym.as_str()) {
                    return Some(m.prop.sym.clone());
                }
                if m.prop.sym.ends_with("_allocator") {
                    let is_std_heap = match &*m.obj {
                        Expr::Member(outer) | Expr::OptMember(outer) => {
                            matches!(&*outer.obj, Expr::Ident(id) if id.sym == "std")
                                && outer.prop.sym == "heap"
                        }
                        Expr::Ident(id) => id.sym == "heap",
                        _ => false,
                    };
                    if is_std_heap {
                        return Some(format!("std.heap.{}", m.prop.sym));
                    }
                }
            }
            _ => {}
        }

        if let Ok(obj_ty) = self.infer_type(obj) {
            let mut base_ty = &obj_ty;
            loop {
                match base_ty {
                    Type::BorrowType { inner, .. }
                    | Type::RawPtr { inner, .. }
                    | Type::Optional(inner)
                    | Type::ErrorUnion(inner) => base_ty = inner.as_ref(),
                    _ => break,
                }
            }
            if let Type::Ref(tid) = base_ty {
                if tid.sym.contains("Allocator") {
                    let desc = match obj {
                        Expr::Ident(id) => id.sym.clone(),
                        Expr::Member(m) | Expr::OptMember(m) => m.prop.sym.clone(),
                        _ => tid.sym.clone(),
                    };
                    return Some(desc);
                }
            }
        }
        None
    }

    /// Check whether a member expression references an unmanaged Zig container
    /// (`std.ArrayListUnmanaged`, `std.ArrayList`, `std.StringHashMapUnmanaged`,
    /// `std.AutoHashMapUnmanaged`, `std.ArrayHashMapUnmanaged`) in safe CP (`--strict-raii`, E0231).
    pub(super) fn check_strict_raii_member(&mut self, member: &MemberExpr) {
        const ZIG_UNMANAGED: &[&str] = &[
            "ArrayListUnmanaged",
            "ArrayList",
            "StringHashMapUnmanaged",
            "AutoHashMapUnmanaged",
            "ArrayHashMapUnmanaged",
        ];
        if matches!(&*member.obj, Expr::Ident(id) if id.sym == "std")
            && ZIG_UNMANAGED.contains(&member.prop.sym.as_str())
        {
            self.errors.push(SemaError::UnmanagedZigContainer {
                container: format!("std.{}", member.prop.sym),
                span: member.span,
            });
        }
    }

    fn detect_unmanaged_zig_container_in_sym(sym: &str) -> Option<&'static str> {
        const CONTAINERS: &[&str] = &[
            "std.ArrayListUnmanaged",
            "std.StringHashMapUnmanaged",
            "std.AutoHashMapUnmanaged",
            "std.ArrayHashMapUnmanaged",
            "std.ArrayList",
        ];
        for &pat in CONTAINERS {
            if let Some(pos) = sym.find(pat) {
                let before_ok = pos == 0
                    || !sym.as_bytes()[pos - 1].is_ascii_alphanumeric()
                        && sym.as_bytes()[pos - 1] != b'_';
                let after_idx = pos + pat.len();
                let after_ok = after_idx >= sym.len()
                    || (!sym.as_bytes()[after_idx].is_ascii_alphanumeric()
                        && sym.as_bytes()[after_idx] != b'_');
                if before_ok && after_ok {
                    return Some(pat);
                }
            }
        }
        None
    }

    /// Recursively check type annotations for unmanaged Zig containers (`--strict-raii`, E0231).
    pub(super) fn check_strict_raii_type(&mut self, ty: &Type, fallback_span: Span) {
        match ty {
            Type::Ref(id) => {
                if let Some(container) = Self::detect_unmanaged_zig_container_in_sym(&id.sym) {
                    let span = if id.span.start == 0 && id.span.end == 0 {
                        fallback_span
                    } else {
                        id.span
                    };
                    self.errors.push(SemaError::UnmanagedZigContainer {
                        container: container.to_string(),
                        span,
                    });
                }
            }
            Type::Array(inner)
            | Type::FixedArray(inner, _)
            | Type::Set(inner)
            | Type::ErrorUnion(inner)
            | Type::Optional(inner)
            | Type::BorrowType { inner, .. }
            | Type::Shared(inner)
            | Type::RawPtr { inner, .. }
            | Type::ManyRawPtr(inner)
            | Type::CPtr(inner)
            | Type::SentinelPtr(inner, _)
            | Type::SentinelSlice(inner, _)
            | Type::Aligned { inner, .. } => self.check_strict_raii_type(inner, fallback_span),
            Type::Map(k, v) | Type::Dict(k, v) => {
                self.check_strict_raii_type(k, fallback_span);
                self.check_strict_raii_type(v, fallback_span);
            }
            Type::Tuple(items) => {
                for t in items {
                    self.check_strict_raii_type(t, fallback_span);
                }
            }
            Type::Object(fields) => {
                for f in fields {
                    self.check_strict_raii_type(&f.ty, f.span);
                }
            }
            Type::Fn(params, ret) | Type::CFn(params, ret) => {
                for p in params {
                    self.check_strict_raii_type(p, fallback_span);
                }
                self.check_strict_raii_type(ret, fallback_span);
            }
            Type::ResultType { ok, .. } => self.check_strict_raii_type(ok, fallback_span),
            Type::Conditional(_, t1, t2) => {
                self.check_strict_raii_type(t1, fallback_span);
                self.check_strict_raii_type(t2, fallback_span);
            }
            _ => {}
        }
    }
}
