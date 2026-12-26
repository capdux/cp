use super::*;
use std::collections::HashSet;

impl Codegen {
    /// Fast read-only AST pre-scan: returns `false` when a function is guaranteed to be
    /// free of borrows/slices/pointers/moves/async so codegen can take the Borrow Checker
    /// Fast-Path (skipping `compute_last_uses_block`, `var_borrow_sources`, etc.).
    /// Any borrow/slice/pointer/move/spawn/await/local-ref short-circuits to `true` (Slow-Path).
    pub(crate) fn fn_needs_full_borrow_analysis(
        params: &[Param],
        ret_ty: &Option<Type>,
        body: &[Stmt],
    ) -> bool {
        if let Some(rt) = ret_ty {
            if Self::type_contains_borrow_or_ref(rt) {
                return true;
            }
        }
        for p in params {
            if p.is_mut || p.is_move || Self::type_contains_borrow_or_ref(&p.ty) {
                return true;
            }
            if let Some(def) = &p.default {
                if Self::expr_needs_full_borrow_analysis(def) {
                    return true;
                }
            }
        }
        Self::stmts_need_full_borrow_analysis(body)
    }

    fn type_contains_borrow_or_ref(ty: &Type) -> bool {
        if Self::type_ref_depth(ty) > 0 {
            return true;
        }
        match ty {
            Type::Tuple(ts) => ts.iter().any(Self::type_contains_borrow_or_ref),
            Type::Object(fields) => fields
                .iter()
                .any(|f| Self::type_contains_borrow_or_ref(&f.ty)),
            Type::Aligned { inner, .. } => Self::type_contains_borrow_or_ref(inner),
            Type::Conditional(cond, t_ty, f_ty) => {
                Self::expr_needs_full_borrow_analysis(cond)
                    || Self::type_contains_borrow_or_ref(t_ty)
                    || Self::type_contains_borrow_or_ref(f_ty)
            }
            Type::Map(_, _)
            | Type::Dict(_, _)
            | Type::Set(_)
            | Type::Shared(_)
            | Type::BoxDyn(_)
            | Type::BareDyn(_)
            | Type::CStr
            | Type::Fn(_, _)
            | Type::CFn(_, _)
            | Type::Any
            | Type::Unknown => true,
            _ => false,
        }
    }

    fn stmts_need_full_borrow_analysis(stmts: &[Stmt]) -> bool {
        stmts.iter().any(Self::stmt_needs_full_borrow_analysis)
    }

    fn stmt_needs_full_borrow_analysis(stmt: &Stmt) -> bool {
        match stmt {
            Stmt::Expr(e) => Self::expr_needs_full_borrow_analysis(e),
            Stmt::Var(v) => {
                if let Some(ty) = &v.ty {
                    if Self::type_contains_borrow_or_ref(ty) {
                        return true;
                    }
                }
                v.init
                    .as_ref()
                    .is_some_and(Self::expr_needs_full_borrow_analysis)
            }
            Stmt::Return(r) => r
                .arg
                .as_ref()
                .is_some_and(Self::expr_needs_full_borrow_analysis),
            Stmt::Break | Stmt::Continue => false,
            Stmt::If(i) => {
                i.is_ptr_capture
                    || Self::expr_needs_full_borrow_analysis(&i.test)
                    || Self::stmt_needs_full_borrow_analysis(&i.cons)
                    || i.alt
                        .as_deref()
                        .is_some_and(Self::stmt_needs_full_borrow_analysis)
            }
            Stmt::While(w) => {
                w.is_ptr_capture
                    || Self::expr_needs_full_borrow_analysis(&w.test)
                    || w.continue_expr
                        .as_ref()
                        .is_some_and(Self::expr_needs_full_borrow_analysis)
                    || Self::stmt_needs_full_borrow_analysis(&w.body)
            }
            Stmt::For(f) => {
                if !matches!(f.mode, IterMode::Borrow)
                    || f.raw_header.is_some()
                    || !matches!(f.expr, Expr::Range { .. })
                {
                    return true;
                }
                Self::expr_needs_full_borrow_analysis(&f.expr)
                    || Self::stmt_needs_full_borrow_analysis(&f.body)
            }
            Stmt::Match(m) => {
                Self::expr_needs_full_borrow_analysis(&m.disc)
                    || m.arms.iter().any(|arm| {
                        arm.is_capture_ptr
                            || arm
                                .guard
                                .as_ref()
                                .is_some_and(Self::expr_needs_full_borrow_analysis)
                            || Self::stmt_needs_full_borrow_analysis(&arm.body)
                    })
            }
            Stmt::Spawn(_) | Stmt::Func(_) | Stmt::Fuzz(_) => true,
            Stmt::Defer(s) | Stmt::ErrDefer(s) => Self::stmt_needs_full_borrow_analysis(s),
            Stmt::Block(b)
            | Stmt::ComptimeBlock(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ArenaBlock(b) => Self::stmts_need_full_borrow_analysis(&b.body),
            Stmt::TryCatch(tc) => {
                Self::stmts_need_full_borrow_analysis(&tc.try_block.body)
                    || tc
                        .catch_body
                        .as_deref()
                        .is_some_and(Self::stmt_needs_full_borrow_analysis)
            }
        }
    }

    fn expr_needs_full_borrow_analysis(expr: &Expr) -> bool {
        match expr {
            Expr::Borrow(_, _)
            | Expr::Slice(_)
            | Expr::Deref(_)
            | Expr::Move(_)
            | Expr::Spawn(_)
            | Expr::Await(_)
            | Expr::Receive(_)
            | Expr::BoxNew(_)
            | Expr::Downcast { .. }
            | Expr::Arrow(_)
            | Expr::Zig(_)
            | Expr::Array(_)
            | Expr::ArrayRepeat(_, _)
            | Expr::Dict(_)
            | Expr::ComptimeMap { .. } => true,
            Expr::Ident(_)
            | Expr::Lit(_)
            | Expr::PipePlaceholder(_)
            | Expr::Continue(_)
            | Expr::LabeledContinue(_, _)
            | Expr::InlineAsm { .. } => false,
            Expr::ReflectType { target_ty, .. } | Expr::TypeVal { ty: target_ty, .. } => {
                Self::type_contains_borrow_or_ref(target_ty)
            }
            Expr::ReflectOf { expr, .. }
            | Expr::Question(expr)
            | Expr::ErrWrap(expr)
            | Expr::Unwrap(expr)
            | Expr::BitNot(expr)
            | Expr::Neg(expr)
            | Expr::ComptimeExpr(expr) => Self::expr_needs_full_borrow_analysis(expr),
            Expr::Cast {
                expr, target_ty, ..
            } => {
                Self::type_contains_borrow_or_ref(target_ty)
                    || Self::expr_needs_full_borrow_analysis(expr)
            }
            Expr::Bin(b) => {
                Self::expr_needs_full_borrow_analysis(&b.left)
                    || Self::expr_needs_full_borrow_analysis(&b.right)
            }
            Expr::Call(c) | Expr::New(c) | Expr::OptCall(c) => {
                Self::expr_needs_full_borrow_analysis(&c.callee)
                    || c.args.iter().any(Self::expr_needs_full_borrow_analysis)
            }
            Expr::Member(m) | Expr::OptMember(m) => Self::expr_needs_full_borrow_analysis(&m.obj),
            Expr::Index { obj, index } => {
                Self::expr_needs_full_borrow_analysis(obj)
                    || Self::expr_needs_full_borrow_analysis(index)
            }
            Expr::Match(m) => {
                Self::expr_needs_full_borrow_analysis(&m.disc)
                    || m.arms.iter().any(|arm| {
                        arm.is_capture_ptr
                            || arm
                                .guard
                                .as_ref()
                                .is_some_and(Self::expr_needs_full_borrow_analysis)
                            || Self::stmt_needs_full_borrow_analysis(&arm.body)
                    })
            }
            Expr::QuestionFallback { expr, fallback, .. } => {
                Self::expr_needs_full_borrow_analysis(expr)
                    || Self::expr_needs_full_borrow_analysis(fallback)
            }
            Expr::NullCoalesce { left, right } => {
                Self::expr_needs_full_borrow_analysis(left)
                    || Self::expr_needs_full_borrow_analysis(right)
            }
            Expr::Catch { expr, body, .. } => {
                Self::expr_needs_full_borrow_analysis(expr)
                    || Self::stmt_needs_full_borrow_analysis(body)
            }
            Expr::Object(fields) => fields
                .iter()
                .any(|f| Self::expr_needs_full_borrow_analysis(&f.val)),
            Expr::EnumInit(ei) => {
                ei.fields.as_ref().is_some_and(|fs| {
                    fs.iter()
                        .any(|f| Self::expr_needs_full_borrow_analysis(&f.val))
                }) || ei
                    .tuple_args
                    .as_ref()
                    .is_some_and(|args| args.iter().any(Self::expr_needs_full_borrow_analysis))
            }
            Expr::Template(t) => t
                .expressions
                .iter()
                .any(Self::expr_needs_full_borrow_analysis),
            Expr::Builtin(b) => b.args.iter().any(Self::expr_needs_full_borrow_analysis),
            Expr::Range { start, end, .. } => {
                Self::expr_needs_full_borrow_analysis(start)
                    || Self::expr_needs_full_borrow_analysis(end)
            }
            Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => {
                Self::stmts_need_full_borrow_analysis(&b.body)
            }
            Expr::LabeledBlock { block, .. } => Self::stmts_need_full_borrow_analysis(&block.body),
            Expr::If(i) => {
                i.is_ptr_capture
                    || Self::expr_needs_full_borrow_analysis(&i.test)
                    || Self::expr_needs_full_borrow_analysis(&i.cons)
                    || i.alt
                        .as_deref()
                        .is_some_and(Self::expr_needs_full_borrow_analysis)
            }
            Expr::While { stmt, else_expr } => {
                stmt.is_ptr_capture
                    || Self::expr_needs_full_borrow_analysis(&stmt.test)
                    || stmt
                        .continue_expr
                        .as_ref()
                        .is_some_and(Self::expr_needs_full_borrow_analysis)
                    || Self::stmt_needs_full_borrow_analysis(&stmt.body)
                    || else_expr
                        .as_deref()
                        .is_some_and(Self::expr_needs_full_borrow_analysis)
            }
            Expr::Break(_, val) | Expr::LabeledBreak(_, _, val) | Expr::Return(_, val) => val
                .as_deref()
                .is_some_and(Self::expr_needs_full_borrow_analysis),
        }
    }

    fn block_needs_fast_ident_check(stmts: &[Stmt]) -> bool {
        for s in stmts {
            match s {
                Stmt::Var(v) if v.kind == VarDeclKind::Const => return true,
                Stmt::While(w) => {
                    if w.capture.is_some() || Self::stmt_needs_fast_ident_check(&w.body) {
                        return true;
                    }
                }
                Stmt::If(i) => {
                    if Self::stmt_needs_fast_ident_check(&i.cons)
                        || i.alt
                            .as_deref()
                            .is_some_and(Self::stmt_needs_fast_ident_check)
                    {
                        return true;
                    }
                }
                Stmt::For(f) => {
                    if Self::stmt_needs_fast_ident_check(&f.body) {
                        return true;
                    }
                }
                Stmt::Match(m) => {
                    if m.arms
                        .iter()
                        .any(|a| Self::stmt_needs_fast_ident_check(&a.body))
                    {
                        return true;
                    }
                }
                Stmt::Block(b)
                | Stmt::UnsafeBlock(b)
                | Stmt::ArenaBlock(b)
                | Stmt::ComptimeBlock(b) => {
                    if Self::block_needs_fast_ident_check(&b.body) {
                        return true;
                    }
                }
                Stmt::TryCatch(tc) => {
                    if Self::block_needs_fast_ident_check(&tc.try_block.body)
                        || tc
                            .catch_body
                            .as_deref()
                            .is_some_and(Self::stmt_needs_fast_ident_check)
                    {
                        return true;
                    }
                }
                Stmt::Defer(inner) | Stmt::ErrDefer(inner) => {
                    if Self::stmt_needs_fast_ident_check(inner) {
                        return true;
                    }
                }
                _ => {}
            }
        }
        false
    }

    fn stmt_needs_fast_ident_check(stmt: &Stmt) -> bool {
        match stmt {
            Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ArenaBlock(b)
            | Stmt::ComptimeBlock(b) => Self::block_needs_fast_ident_check(&b.body),
            other => Self::block_needs_fast_ident_check(std::slice::from_ref(other)),
        }
    }

    /// Lightweight single-pass referenced-identifier collection for Fast-Path functions that
    /// declare `const` locals or `while` captures (avoids per-statement HashSet allocations
    /// and statement-index tracking while preserving identical Zig unused-local discards).
    pub(crate) fn collect_fast_used_idents_if_needed(block: &BlockStmt, out: &mut HashSet<String>) {
        if !Self::block_needs_fast_ident_check(&block.body) {
            return;
        }
        Self::collect_fast_used_idents_stmts(&block.body, out);
    }

    fn collect_fast_used_idents_stmts(stmts: &[Stmt], out: &mut HashSet<String>) {
        for s in stmts {
            Self::collect_fast_used_idents_stmt(s, out);
        }
    }

    fn collect_fast_used_idents_stmt(stmt: &Stmt, out: &mut HashSet<String>) {
        match stmt {
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    crate::ast_visitor::find_referenced_vars_in_expr(init, out);
                }
            }
            Stmt::Expr(e) => {
                if let Expr::Bin(bin) = e {
                    if bin.op == BinaryOp::Assign {
                        crate::ast_visitor::find_referenced_vars_in_expr(&bin.right, out);
                        match &*bin.left {
                            Expr::Member(mem) => {
                                crate::ast_visitor::find_referenced_vars_in_expr(&mem.obj, out);
                            }
                            Expr::Index { obj, index } => {
                                crate::ast_visitor::find_referenced_vars_in_expr(obj, out);
                                crate::ast_visitor::find_referenced_vars_in_expr(index, out);
                            }
                            _ => {}
                        }
                        return;
                    }
                }
                crate::ast_visitor::find_referenced_vars_in_expr(e, out);
            }
            Stmt::Return(r) => {
                if let Some(arg) = &r.arg {
                    crate::ast_visitor::find_referenced_vars_in_expr(arg, out);
                }
            }
            Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ArenaBlock(b)
            | Stmt::ComptimeBlock(b) => Self::collect_fast_used_idents_stmts(&b.body, out),
            Stmt::If(i) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&i.test, out);
                Self::collect_fast_used_idents_stmt(&i.cons, out);
                if let Some(alt) = &i.alt {
                    Self::collect_fast_used_idents_stmt(alt, out);
                }
            }
            Stmt::While(w) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&w.test, out);
                if let Some(c) = &w.continue_expr {
                    crate::ast_visitor::find_referenced_vars_in_expr(c, out);
                }
                Self::collect_fast_used_idents_stmt(&w.body, out);
            }
            Stmt::For(f) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&f.expr, out);
                Self::collect_fast_used_idents_stmt(&f.body, out);
            }
            Stmt::Match(m) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&m.disc, out);
                for arm in &m.arms {
                    if let Some(g) = &arm.guard {
                        crate::ast_visitor::find_referenced_vars_in_expr(g, out);
                    }
                    Self::collect_fast_used_idents_stmt(&arm.body, out);
                }
            }
            Stmt::TryCatch(tc) => {
                Self::collect_fast_used_idents_stmts(&tc.try_block.body, out);
                if let Some(cb) = &tc.catch_body {
                    Self::collect_fast_used_idents_stmt(cb, out);
                }
            }
            Stmt::Defer(s) | Stmt::ErrDefer(s) => Self::collect_fast_used_idents_stmt(s, out),
            _ => {}
        }
    }

    pub(crate) fn compute_last_uses_block(&mut self, block: &BlockStmt, counter: &mut usize) {
        for s in &block.body {
            self.compute_last_uses_stmt(s, counter);
        }
    }

    pub(crate) fn compute_scoped_var_last_uses_in_branch(
        &self,
        branch: &Stmt,
        extra_var: Option<&str>,
        start_stmt_idx: usize,
    ) -> HashMap<String, usize> {
        let mut names: HashSet<String> = HashSet::new();
        if let Some(v) = extra_var {
            names.insert(v.to_string());
        }
        if let Stmt::Block(b) = branch {
            for s in &b.body {
                if let Stmt::Var(v) = s {
                    if let Pattern::Ident(id) = &v.pat {
                        names.insert(id.sym.clone());
                    }
                }
            }
        } else if let Stmt::Var(v) = branch {
            if let Pattern::Ident(id) = &v.pat {
                names.insert(id.sym.clone());
            }
        }
        let mut out = HashMap::new();
        for name in names {
            let lu = self.compute_scoped_var_last_use_in_if_cons(branch, &name, start_stmt_idx);
            out.insert(name, lu);
        }
        out
    }

    /// Compute the exact last-use statement index of `var_name` scoped to a single `if (cap := ...)`
    /// consequent branch, so another later `if (cap := ...)` with the same capture name does not
    /// extend NLL liveness of the earlier capture.
    pub(crate) fn compute_scoped_var_last_use_in_if_cons(
        &self,
        cons: &Stmt,
        var_name: &str,
        start_stmt_idx: usize,
    ) -> usize {
        let mut counter = start_stmt_idx;
        let mut last_use = start_stmt_idx;
        if let Stmt::Block(b) = cons {
            for s in &b.body {
                Self::scan_var_last_use_stmt(s, var_name, &mut counter, &mut last_use);
            }
        } else {
            Self::scan_var_last_use_stmt(cons, var_name, &mut counter, &mut last_use);
        }
        last_use
    }

    fn scan_var_last_use_stmt(
        stmt: &Stmt,
        var_name: &str,
        counter: &mut usize,
        last_use: &mut usize,
    ) {
        *counter += 1;
        let idx = *counter;
        let mut refs = HashSet::new();
        match stmt {
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    crate::ast_visitor::find_referenced_vars_in_expr(init, &mut refs);
                }
                if refs.contains(var_name) {
                    *last_use = idx;
                }
            }
            Stmt::Expr(e) => {
                if let Expr::Bin(bin) = e {
                    if bin.op == BinaryOp::Assign {
                        crate::ast_visitor::find_referenced_vars_in_expr(&bin.right, &mut refs);
                        match &*bin.left {
                            Expr::Member(mem) => {
                                crate::ast_visitor::find_referenced_vars_in_expr(
                                    &mem.obj, &mut refs,
                                );
                            }
                            Expr::Index { obj, index } => {
                                crate::ast_visitor::find_referenced_vars_in_expr(obj, &mut refs);
                                crate::ast_visitor::find_referenced_vars_in_expr(index, &mut refs);
                            }
                            Expr::Deref(inner) => {
                                crate::ast_visitor::find_referenced_vars_in_expr(inner, &mut refs);
                            }
                            _ => {}
                        }
                        if refs.contains(var_name) {
                            *last_use = idx;
                        }
                        return;
                    }
                }
                crate::ast_visitor::find_referenced_vars_in_expr(e, &mut refs);
                if refs.contains(var_name) {
                    *last_use = idx;
                }
            }
            Stmt::Return(ret) => {
                if let Some(arg) = &ret.arg {
                    crate::ast_visitor::find_referenced_vars_in_expr(arg, &mut refs);
                }
                if refs.contains(var_name) {
                    *last_use = idx;
                }
            }
            Stmt::Break | Stmt::Continue => {}
            Stmt::Block(b) | Stmt::UnsafeBlock(b) | Stmt::ArenaBlock(b) => {
                for s in &b.body {
                    Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                }
            }
            Stmt::If(i) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&i.test, &mut refs);
                if refs.contains(var_name) {
                    *last_use = idx;
                }
                if let Stmt::Block(b) = &*i.cons {
                    for s in &b.body {
                        Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                    }
                } else {
                    Self::scan_var_last_use_stmt(&i.cons, var_name, counter, last_use);
                }
                if let Some(alt) = &i.alt {
                    if let Stmt::Block(b) = &**alt {
                        for s in &b.body {
                            Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                        }
                    } else {
                        Self::scan_var_last_use_stmt(alt, var_name, counter, last_use);
                    }
                }
            }
            Stmt::While(w) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&w.test, &mut refs);
                if let Some(c) = &w.continue_expr {
                    crate::ast_visitor::find_referenced_vars_in_expr(c, &mut refs);
                }
                if refs.contains(var_name) {
                    *last_use = idx;
                }
                if let Stmt::Block(b) = &*w.body {
                    for s in &b.body {
                        Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                    }
                } else {
                    Self::scan_var_last_use_stmt(&w.body, var_name, counter, last_use);
                }
            }
            Stmt::For(f) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&f.expr, &mut refs);
                if refs.contains(var_name) {
                    *last_use = idx;
                }
                if let Stmt::Block(b) = &*f.body {
                    for s in &b.body {
                        Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                    }
                } else {
                    Self::scan_var_last_use_stmt(&f.body, var_name, counter, last_use);
                }
            }
            Stmt::Match(m) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&m.disc, &mut refs);
                if refs.contains(var_name) {
                    *last_use = idx;
                }
                for arm in &m.arms {
                    if let Some(g) = &arm.guard {
                        let mut grefs = HashSet::new();
                        crate::ast_visitor::find_referenced_vars_in_expr(g, &mut grefs);
                        if grefs.contains(var_name) {
                            *last_use = idx;
                        }
                    }
                    Self::scan_var_last_use_stmt(&arm.body, var_name, counter, last_use);
                }
            }
            Stmt::Defer(s) | Stmt::ErrDefer(s) => {
                Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
            }
            Stmt::TryCatch(tc) => {
                for s in &tc.try_block.body {
                    Self::scan_var_last_use_stmt(s, var_name, counter, last_use);
                }
                if let Some(cb) = &tc.catch_body {
                    Self::scan_var_last_use_stmt(cb, var_name, counter, last_use);
                }
            }
            _ => {}
        }
    }

    pub(crate) fn compute_last_uses_stmt(&mut self, stmt: &Stmt, counter: &mut usize) {
        *counter += 1;
        let idx = *counter;
        let mut refs = HashSet::new();
        match stmt {
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    crate::ast_visitor::find_referenced_vars_in_expr(init, &mut refs);
                }
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
            }
            Stmt::Expr(e) => {
                if let Expr::Bin(bin) = e {
                    if bin.op == BinaryOp::Assign {
                        crate::ast_visitor::find_referenced_vars_in_expr(&bin.right, &mut refs);
                        match &*bin.left {
                            Expr::Member(mem) => {
                                crate::ast_visitor::find_referenced_vars_in_expr(
                                    &mem.obj, &mut refs,
                                );
                            }
                            Expr::Deref(inner) => {
                                crate::ast_visitor::find_referenced_vars_in_expr(inner, &mut refs);
                            }
                            Expr::Index { obj, index } => {
                                crate::ast_visitor::find_referenced_vars_in_expr(obj, &mut refs);
                                crate::ast_visitor::find_referenced_vars_in_expr(index, &mut refs);
                            }
                            _ => {}
                        }
                        for r in refs {
                            self.last_use_map.insert(r, idx);
                        }
                        return;
                    }
                }
                crate::ast_visitor::find_referenced_vars_in_expr(e, &mut refs);
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
            }
            Stmt::Return(ret) => {
                if let Some(arg) = &ret.arg {
                    crate::ast_visitor::find_referenced_vars_in_expr(arg, &mut refs);
                }
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
            }
            Stmt::Break | Stmt::Continue => {}
            Stmt::Block(b) | Stmt::UnsafeBlock(b) | Stmt::ArenaBlock(b) => {
                self.compute_last_uses_block(b, counter)
            }
            Stmt::If(i) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&i.test, &mut refs);
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
                if let Stmt::Block(b) = &*i.cons {
                    self.compute_last_uses_block(b, counter);
                } else {
                    self.compute_last_uses_stmt(&i.cons, counter);
                }
                if let Some(alt) = &i.alt {
                    if let Stmt::Block(b) = &**alt {
                        self.compute_last_uses_block(b, counter);
                    } else {
                        self.compute_last_uses_stmt(alt, counter);
                    }
                }
            }
            Stmt::While(w) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&w.test, &mut refs);
                if let Some(c) = &w.continue_expr {
                    crate::ast_visitor::find_referenced_vars_in_expr(c, &mut refs);
                }
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
                if let Stmt::Block(b) = &*w.body {
                    self.compute_last_uses_block(b, counter);
                } else {
                    self.compute_last_uses_stmt(&w.body, counter);
                }
            }
            Stmt::For(f) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&f.expr, &mut refs);
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
                if let Stmt::Block(b) = &*f.body {
                    self.compute_last_uses_block(b, counter);
                } else {
                    self.compute_last_uses_stmt(&f.body, counter);
                }
            }
            Stmt::Match(m) => {
                crate::ast_visitor::find_referenced_vars_in_expr(&m.disc, &mut refs);
                for r in refs {
                    self.last_use_map.insert(r, idx);
                }
                for arm in &m.arms {
                    if let Some(g) = &arm.guard {
                        let mut grefs = HashSet::new();
                        crate::ast_visitor::find_referenced_vars_in_expr(g, &mut grefs);
                        for r in grefs {
                            self.last_use_map.insert(r, idx);
                        }
                    }
                    if let Stmt::Block(b) = &*arm.body {
                        self.compute_last_uses_block(b, counter);
                    } else {
                        self.compute_last_uses_stmt(&arm.body, counter);
                    }
                }
            }
            Stmt::TryCatch(tc) => {
                self.compute_last_uses_block(&tc.try_block, counter);
                if let Some(cb) = &tc.catch_body {
                    if let Stmt::Block(b) = &**cb {
                        self.compute_last_uses_block(b, counter);
                    } else {
                        self.compute_last_uses_stmt(cb, counter);
                    }
                }
            }
            Stmt::Defer(d) => self.compute_last_uses_stmt(d, counter),
            Stmt::ErrDefer(d) => self.compute_last_uses_stmt(d, counter),
            _ => {}
        }
    }

    pub(crate) fn check_active_borrows_before_move(&self, var_name: &str) {
        if self.fast_borrow_path {
            return;
        }
        for (borrower, (sources, _)) in &self.var_borrow_sources {
            if sources.iter().any(|(s, _)| {
                s == var_name
                    || ((s == "this" || s == "_") && (var_name == "this" || var_name == "_"))
            }) {
                let last_use = self.last_use_map.get(borrower).copied().unwrap_or(0);
                if last_use > self.current_stmt_idx {
                    self.panic_compile_error_at(
                        crate::Span { start: 0, end: 0 },
                        format!(
                            "Cannot move '{}' because it is currently borrowed by '{}' (active until statement #{})",
                            var_name, borrower, last_use
                        ),
                    );
                }
            }
        }
    }

    pub(crate) fn check_borrow_conflict(&self, target_var: &str, req_mut: bool) {
        self.check_borrow_conflict_field_excluding(target_var, None, "", req_mut);
    }

    pub(crate) fn check_borrow_conflict_field(
        &self,
        target_var: &str,
        target_field: Option<&str>,
        req_mut: bool,
    ) {
        self.check_borrow_conflict_field_excluding(target_var, target_field, "", req_mut);
    }

    #[allow(dead_code)]
    pub(crate) fn check_borrow_conflict_excluding(
        &self,
        target_var: &str,
        exclude_borrower: &str,
        req_mut: bool,
    ) {
        self.check_borrow_conflict_field_excluding(target_var, None, exclude_borrower, req_mut);
    }

    pub(crate) fn check_borrow_conflict_field_excluding(
        &self,
        target_var: &str,
        target_field: Option<&str>,
        exclude_borrower: &str,
        req_mut: bool,
    ) {
        self.check_borrow_conflict_field_excluding_with_strictness(
            target_var,
            target_field,
            exclude_borrower,
            req_mut,
            true,
        );
    }

    pub(crate) fn check_borrow_conflict_field_excluding_with_strictness(
        &self,
        target_var: &str,
        target_field: Option<&str>,
        exclude_borrower: &str,
        req_mut: bool,
        conflict_on_same_stmt: bool,
    ) {
        if self.fast_borrow_path {
            return;
        }
        for (borrower, (sources, is_mut_borrow)) in &self.var_borrow_sources {
            if borrower == exclude_borrower {
                continue;
            }
            let last_use = self.last_use_map.get(borrower).copied().unwrap_or(0);
            let is_active = if conflict_on_same_stmt {
                last_use >= self.current_stmt_idx
            } else {
                last_use > self.current_stmt_idx
            };
            if is_active {
                // Copying a mutable slice header (`let cur: []u8 = raw;`) onto a cursor variable
                // should not block read-only inspection (`raw.len`, `raw[i]`) of the original slice.
                if !req_mut
                    && matches!(self.var_cp_types.get(target_var), Some(Type::Array(_)))
                    && matches!(self.var_cp_types.get(borrower), Some(Type::Array(_)))
                {
                    continue;
                }
                for (src_var, src_field) in sources {
                    if Self::targets_conflict(
                        target_var,
                        target_field,
                        req_mut,
                        src_var,
                        src_field.as_deref(),
                        *is_mut_borrow,
                    ) {
                        let target_desc = if let Some(f) = target_field {
                            format!("{}.{}", target_var, f)
                        } else {
                            target_var.to_string()
                        };
                        let func_info = format!(
                            "in {}.{}: ",
                            self.current_class_name.as_deref().unwrap_or("<global>"),
                            self.current_func_name.as_deref().unwrap_or("<anon>")
                        );
                        panic!(
                            "CP Compile Error: {}Borrow conflict on '{}': cannot borrow as {} while '{}' is still active (stmt_idx={}, last_use={})",
                            func_info,
                            target_desc,
                            if req_mut { "mutable" } else { "immutable" },
                            borrower,
                            self.current_stmt_idx,
                            last_use
                        );
                    }
                }
            }
        }
    }

    pub(crate) fn targets_conflict(
        target_a: &str,
        field_a: Option<&str>,
        is_mut_a: bool,
        target_b: &str,
        field_b: Option<&str>,
        is_mut_b: bool,
    ) -> bool {
        let is_same_root = target_a == target_b
            || ((target_a == "this" || target_a == "_") && (target_b == "this" || target_b == "_"));
        if !is_same_root {
            return false;
        }
        if !is_mut_a && !is_mut_b {
            return false;
        }
        match (field_a, field_b) {
            (None, _) | (_, None) => true,
            (Some(fa), Some(fb)) => {
                if fa == fb {
                    return true;
                }
                if fa.starts_with(fb) && fa.as_bytes().get(fb.len()) == Some(&b'.') {
                    return true;
                }
                if fb.starts_with(fa) && fb.as_bytes().get(fa.len()) == Some(&b'.') {
                    return true;
                }
                false
            }
        }
    }

    pub(crate) fn extract_member_path(&self, expr: &Expr) -> (Option<String>, Option<String>) {
        match expr {
            Expr::Ident(id) => (Some(id.sym.clone()), None),
            Expr::Member(mem) => {
                let mut parts = vec![mem.prop.sym.clone()];
                let mut curr = &*mem.obj;
                loop {
                    match curr {
                        Expr::Member(inner_mem) => {
                            parts.push(inner_mem.prop.sym.clone());
                            curr = &*inner_mem.obj;
                        }
                        Expr::Ident(id) => {
                            parts.reverse();
                            return (Some(id.sym.clone()), Some(parts.join(".")));
                        }
                        Expr::Deref(inner) | Expr::Unwrap(inner) => {
                            curr = inner;
                        }
                        _ => return (None, None),
                    }
                }
            }
            Expr::Deref(inner) | Expr::Unwrap(inner) => self.extract_member_path(inner),
            _ => (None, None),
        }
    }

    pub(crate) fn resolve_borrow_source_field(
        &self,
        root: &str,
        field: Option<&str>,
    ) -> Vec<(String, Option<String>)> {
        if root == "this" || root == "_" {
            return vec![
                ("this".to_string(), field.map(|f| f.to_string())),
                ("_".to_string(), field.map(|f| f.to_string())),
            ];
        }
        if let Some((orig_sources, _)) = self.var_borrow_sources.get(root) {
            if !orig_sources.is_empty() {
                let mut resolved = Vec::new();
                for (orig_root, orig_field) in orig_sources {
                    let combined_field = match (orig_field, field) {
                        (Some(of), Some(f)) => Some(format!("{}.{}", of, f)),
                        (Some(of), None) => Some(of.clone()),
                        (None, Some(f)) => Some(f.to_string()),
                        (None, None) => None,
                    };
                    resolved.push((orig_root.clone(), combined_field));
                }
                return resolved;
            }
        }
        vec![(root.to_string(), field.map(|f| f.to_string()))]
    }

    pub(crate) fn find_method_borrowed_field(
        &self,
        class_name: &str,
        method_name: &str,
    ) -> Option<String> {
        let mut visited = HashSet::new();
        self.find_method_borrowed_field_depth(class_name, method_name, 0, &mut visited)
    }

    fn find_method_borrowed_field_depth(
        &self,
        class_name: &str,
        method_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
    ) -> Option<String> {
        if depth > 10 || !visited.insert(format!("{}::{}", class_name, method_name)) {
            return None;
        }
        let clean = class_name.trim_start_matches('?').trim_start_matches('*');
        let base_name = if let Some(pos) = clean.find('<') {
            &clean[..pos]
        } else if let Some(pos) = clean.find('(') {
            &clean[..pos]
        } else {
            clean
        };
        let cls = self.class_defs.get(base_name)?;
        let method = cls.methods.iter().find(|m| m.ident.sym == method_name)?;

        let mut found_fields = HashSet::new();
        self.collect_return_borrow_fields(
            &method.body,
            base_name,
            depth,
            visited,
            &mut found_fields,
        );

        if found_fields.len() == 1 {
            return found_fields.into_iter().next();
        }

        if let Some(ret_ty) = &method.return_type {
            if matches!(ret_ty, Type::BorrowType { is_mut: false, .. }) {
                for f in &cls.fields {
                    if (f.ident.sym == "src"
                        || f.ident.sym == "input"
                        || f.ident.sym == "buffer"
                        || f.ident.sym == "buf"
                        || f.ident.sym == "data")
                        && matches!(f.ty, Type::BorrowType { .. } | Type::Array(_))
                    {
                        return Some(f.ident.sym.clone());
                    }
                }
            }
        }

        None
    }

    fn collect_return_borrow_fields(
        &self,
        block: &BlockStmt,
        class_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
        fields: &mut HashSet<String>,
    ) {
        for s in &block.body {
            match s {
                Stmt::Return(ret) => {
                    if let Some(arg) = &ret.arg {
                        if let Some(f) =
                            self.extract_expr_borrowed_field(arg, block, class_name, depth, visited)
                        {
                            fields.insert(f);
                        }
                    }
                }
                Stmt::Block(b)
                | Stmt::UnsafeBlock(b)
                | Stmt::ArenaBlock(b)
                | Stmt::ComptimeBlock(b) => {
                    self.collect_return_borrow_fields(b, class_name, depth, visited, fields);
                }
                Stmt::If(i) => {
                    if let Stmt::Block(b) = &*i.cons {
                        self.collect_return_borrow_fields(b, class_name, depth, visited, fields);
                    } else if let Stmt::Return(r) = &*i.cons {
                        if let Some(arg) = &r.arg {
                            if let Some(f) = self
                                .extract_expr_borrowed_field(arg, block, class_name, depth, visited)
                            {
                                fields.insert(f);
                            }
                        }
                    }
                    if let Some(alt) = &i.alt {
                        if let Stmt::Block(b) = &**alt {
                            self.collect_return_borrow_fields(
                                b, class_name, depth, visited, fields,
                            );
                        } else if let Stmt::Return(r) = &**alt {
                            if let Some(arg) = &r.arg {
                                if let Some(f) = self.extract_expr_borrowed_field(
                                    arg, block, class_name, depth, visited,
                                ) {
                                    fields.insert(f);
                                }
                            }
                        }
                    }
                }
                Stmt::While(w) => {
                    if let Stmt::Block(b) = &*w.body {
                        self.collect_return_borrow_fields(b, class_name, depth, visited, fields);
                    }
                }
                Stmt::For(f) => {
                    if let Stmt::Block(b) = &*f.body {
                        self.collect_return_borrow_fields(b, class_name, depth, visited, fields);
                    }
                }
                Stmt::Match(m) => {
                    for arm in &m.arms {
                        if let Stmt::Block(b) = &*arm.body {
                            self.collect_return_borrow_fields(
                                b, class_name, depth, visited, fields,
                            );
                        } else if let Stmt::Return(r) = &*arm.body {
                            if let Some(arg) = &r.arg {
                                if let Some(f) = self.extract_expr_borrowed_field(
                                    arg, block, class_name, depth, visited,
                                ) {
                                    fields.insert(f);
                                }
                            }
                        }
                    }
                }
                _ => {}
            }
        }
    }

    fn extract_expr_borrowed_field(
        &self,
        expr: &Expr,
        block: &BlockStmt,
        class_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
    ) -> Option<String> {
        match expr {
            Expr::Member(mem) => {
                if matches!(&*mem.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                {
                    return Some(mem.prop.sym.clone());
                }
                let (root, field) = self.extract_member_path(expr);
                if matches!(root.as_deref(), Some("_") | Some("this") | Some("self")) {
                    return field;
                }
                None
            }
            Expr::Index { obj, .. } => {
                self.extract_expr_borrowed_field(obj, block, class_name, depth, visited)
            }
            Expr::Call(call) => {
                match &*call.callee {
                    Expr::Member(mem) => {
                        if matches!(&*mem.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                        {
                            return self.find_method_borrowed_field_depth(
                                class_name,
                                &mem.prop.sym,
                                depth + 1,
                                visited,
                            );
                        }
                    }
                    Expr::Ident(id) => {
                        if let Some(cls) = self.class_defs.get(class_name) {
                            if cls.methods.iter().any(|m| m.ident.sym == id.sym) {
                                return self.find_method_borrowed_field_depth(
                                    class_name,
                                    &id.sym,
                                    depth + 1,
                                    visited,
                                );
                            }
                        }
                    }
                    _ => {}
                }
                None
            }
            Expr::Question(inner) | Expr::Unwrap(inner) | Expr::Deref(inner) => {
                self.extract_expr_borrowed_field(inner, block, class_name, depth, visited)
            }
            Expr::Ident(id) => {
                for s in &block.body {
                    if let Stmt::Var(v) = s {
                        if let Pattern::Ident(ident) = &v.pat {
                            if ident.sym == id.sym {
                                if let Some(init) = &v.init {
                                    return self.extract_expr_borrowed_field(
                                        init, block, class_name, depth, visited,
                                    );
                                }
                            }
                        }
                    }
                }
                None
            }
            _ => None,
        }
    }

    pub(crate) fn find_method_mutated_fields(
        &self,
        class_name: &str,
        method_name: &str,
    ) -> Option<HashSet<String>> {
        let mut visited = HashSet::new();
        self.find_method_mutated_fields_depth(class_name, method_name, 0, &mut visited)
    }

    fn find_method_mutated_fields_depth(
        &self,
        class_name: &str,
        method_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
    ) -> Option<HashSet<String>> {
        if depth > 10 || !visited.insert(format!("{}::{}", class_name, method_name)) {
            return None;
        }
        let clean = class_name.trim_start_matches('?').trim_start_matches('*');
        let base_name = if let Some(pos) = clean.find('<') {
            &clean[..pos]
        } else if let Some(pos) = clean.find('(') {
            &clean[..pos]
        } else {
            clean
        };
        let cls = self.class_defs.get(base_name)?;
        let method = cls.methods.iter().find(|m| m.ident.sym == method_name)?;

        if method.body.body.is_empty() {
            return None;
        }

        let mut mutated = HashSet::new();
        if self.collect_mutated_fields_in_block(
            &method.body,
            base_name,
            depth,
            visited,
            &mut mutated,
        ) {
            Some(mutated)
        } else {
            None
        }
    }

    fn collect_mutated_fields_in_block(
        &self,
        block: &BlockStmt,
        class_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
        mutated: &mut HashSet<String>,
    ) -> bool {
        for s in &block.body {
            if !self.collect_mutated_fields_in_stmt(s, class_name, depth, visited, mutated) {
                return false;
            }
        }
        true
    }

    fn collect_mutated_fields_in_stmt(
        &self,
        stmt: &Stmt,
        class_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
        mutated: &mut HashSet<String>,
    ) -> bool {
        match stmt {
            Stmt::Expr(e) => {
                self.collect_mutated_fields_in_expr(e, class_name, depth, visited, mutated)
            }
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    self.collect_mutated_fields_in_expr(init, class_name, depth, visited, mutated)
                } else {
                    true
                }
            }
            Stmt::Return(r) => {
                if let Some(arg) = &r.arg {
                    self.collect_mutated_fields_in_expr(arg, class_name, depth, visited, mutated)
                } else {
                    true
                }
            }
            Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ArenaBlock(b)
            | Stmt::ComptimeBlock(b) => {
                self.collect_mutated_fields_in_block(b, class_name, depth, visited, mutated)
            }
            Stmt::If(i) => {
                let test_ok = self
                    .collect_mutated_fields_in_expr(&i.test, class_name, depth, visited, mutated);
                let cons_ok = match &*i.cons {
                    Stmt::Block(b) => {
                        self.collect_mutated_fields_in_block(b, class_name, depth, visited, mutated)
                    }
                    other => self
                        .collect_mutated_fields_in_stmt(other, class_name, depth, visited, mutated),
                };
                let alt_ok = if let Some(alt) = &i.alt {
                    match &**alt {
                        Stmt::Block(b) => self.collect_mutated_fields_in_block(
                            b, class_name, depth, visited, mutated,
                        ),
                        other => self.collect_mutated_fields_in_stmt(
                            other, class_name, depth, visited, mutated,
                        ),
                    }
                } else {
                    true
                };
                test_ok && cons_ok && alt_ok
            }
            Stmt::While(w) => {
                let test_ok = self
                    .collect_mutated_fields_in_expr(&w.test, class_name, depth, visited, mutated);
                let body_ok = match &*w.body {
                    Stmt::Block(b) => {
                        self.collect_mutated_fields_in_block(b, class_name, depth, visited, mutated)
                    }
                    other => self
                        .collect_mutated_fields_in_stmt(other, class_name, depth, visited, mutated),
                };
                test_ok && body_ok
            }
            Stmt::For(f) => {
                let iter_ok = self
                    .collect_mutated_fields_in_expr(&f.expr, class_name, depth, visited, mutated);
                let body_ok = match &*f.body {
                    Stmt::Block(b) => {
                        self.collect_mutated_fields_in_block(b, class_name, depth, visited, mutated)
                    }
                    other => self
                        .collect_mutated_fields_in_stmt(other, class_name, depth, visited, mutated),
                };
                iter_ok && body_ok
            }
            Stmt::Match(m) => {
                let disc_ok = self
                    .collect_mutated_fields_in_expr(&m.disc, class_name, depth, visited, mutated);
                if !disc_ok {
                    return false;
                }
                for arm in &m.arms {
                    let ok = match &*arm.body {
                        Stmt::Block(b) => self.collect_mutated_fields_in_block(
                            b, class_name, depth, visited, mutated,
                        ),
                        other => self.collect_mutated_fields_in_stmt(
                            other, class_name, depth, visited, mutated,
                        ),
                    };
                    if !ok {
                        return false;
                    }
                }
                true
            }
            Stmt::TryCatch(tc) => {
                let try_ok = self.collect_mutated_fields_in_block(
                    &tc.try_block,
                    class_name,
                    depth,
                    visited,
                    mutated,
                );
                let catch_ok = if let Some(cb) = &tc.catch_body {
                    self.collect_mutated_fields_in_stmt(cb, class_name, depth, visited, mutated)
                } else {
                    true
                };
                try_ok && catch_ok
            }
            Stmt::Defer(d) | Stmt::ErrDefer(d) => {
                self.collect_mutated_fields_in_stmt(d, class_name, depth, visited, mutated)
            }
            _ => true,
        }
    }

    fn collect_mutated_fields_in_expr(
        &self,
        expr: &Expr,
        class_name: &str,
        depth: usize,
        visited: &mut HashSet<String>,
        mutated: &mut HashSet<String>,
    ) -> bool {
        match expr {
            Expr::Bin(bin) => {
                if bin.op == BinaryOp::Assign {
                    match &*bin.left {
                        Expr::Member(m) => {
                            if matches!(&*m.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                            {
                                mutated.insert(m.prop.sym.clone());
                            } else {
                                let (root, field) = self.extract_member_path(&bin.left);
                                if matches!(
                                    root.as_deref(),
                                    Some("_") | Some("this") | Some("self")
                                ) {
                                    if let Some(f) = field {
                                        mutated.insert(f);
                                    }
                                }
                            }
                        }
                        Expr::Ident(id) => {
                            if id.sym == "_" || id.sym == "this" || id.sym == "self" {
                                return false;
                            }
                            if let Some(cls) = self.class_defs.get(class_name) {
                                if cls.fields.iter().any(|f| f.ident.sym == id.sym) {
                                    mutated.insert(id.sym.clone());
                                }
                            }
                        }
                        Expr::Index { obj, .. } => {
                            let (root, field) = self.extract_member_path(obj);
                            if matches!(root.as_deref(), Some("_") | Some("this") | Some("self")) {
                                if let Some(f) = field {
                                    mutated.insert(f);
                                }
                            }
                        }
                        _ => {}
                    }
                }
                self.collect_mutated_fields_in_expr(&bin.left, class_name, depth, visited, mutated)
                    && self.collect_mutated_fields_in_expr(
                        &bin.right, class_name, depth, visited, mutated,
                    )
            }
            Expr::Call(call) => {
                match &*call.callee {
                    Expr::Member(mem) => {
                        if matches!(&*mem.obj, Expr::Ident(id) if id.sym == "_" || id.sym == "this" || id.sym == "self")
                        {
                            if let Some(sub_mutated) = self.find_method_mutated_fields_depth(
                                class_name,
                                &mem.prop.sym,
                                depth + 1,
                                visited,
                            ) {
                                mutated.extend(sub_mutated);
                            } else {
                                return false;
                            }
                        }
                    }
                    Expr::Ident(id) => {
                        if let Some(cls) = self.class_defs.get(class_name) {
                            if cls.methods.iter().any(|m| m.ident.sym == id.sym) {
                                if let Some(sub_mutated) = self.find_method_mutated_fields_depth(
                                    class_name,
                                    &id.sym,
                                    depth + 1,
                                    visited,
                                ) {
                                    mutated.extend(sub_mutated);
                                } else {
                                    return false;
                                }
                            }
                        }
                    }
                    _ => {}
                }
                for a in &call.args {
                    if !self.collect_mutated_fields_in_expr(a, class_name, depth, visited, mutated)
                    {
                        return false;
                    }
                }
                true
            }
            Expr::Deref(p)
            | Expr::Unwrap(p)
            | Expr::Question(p)
            | Expr::BitNot(p)
            | Expr::Neg(p)
            | Expr::ErrWrap(p)
            | Expr::BoxNew(p)
            | Expr::Await(p)
            | Expr::Move(p)
            | Expr::ComptimeExpr(p) => {
                self.collect_mutated_fields_in_expr(p, class_name, depth, visited, mutated)
            }
            Expr::Member(m) => {
                self.collect_mutated_fields_in_expr(&m.obj, class_name, depth, visited, mutated)
            }
            Expr::Index { obj, index } => {
                self.collect_mutated_fields_in_expr(obj, class_name, depth, visited, mutated)
                    && self
                        .collect_mutated_fields_in_expr(index, class_name, depth, visited, mutated)
            }
            Expr::If(i) => {
                self.collect_mutated_fields_in_expr(&i.test, class_name, depth, visited, mutated)
                    && self.collect_mutated_fields_in_expr(
                        &i.cons, class_name, depth, visited, mutated,
                    )
                    && i.alt.as_ref().map_or(true, |a| {
                        self.collect_mutated_fields_in_expr(a, class_name, depth, visited, mutated)
                    })
            }
            Expr::LabeledBlock { block: b, .. }
            | Expr::Unsafe(b)
            | Expr::Arena(b)
            | Expr::Comptime(b) => {
                self.collect_mutated_fields_in_block(b, class_name, depth, visited, mutated)
            }
            Expr::While { stmt, else_expr } => {
                self.collect_mutated_fields_in_expr(&stmt.test, class_name, depth, visited, mutated)
                    && stmt.continue_expr.as_ref().map_or(true, |c| {
                        self.collect_mutated_fields_in_expr(c, class_name, depth, visited, mutated)
                    })
                    && self.collect_mutated_fields_in_stmt(
                        &stmt.body, class_name, depth, visited, mutated,
                    )
                    && else_expr.as_ref().map_or(true, |e| {
                        self.collect_mutated_fields_in_expr(e, class_name, depth, visited, mutated)
                    })
            }
            Expr::Array(items) => items.iter().all(|i| {
                self.collect_mutated_fields_in_expr(i, class_name, depth, visited, mutated)
            }),
            Expr::Object(fields) => fields.iter().all(|f| {
                self.collect_mutated_fields_in_expr(&f.val, class_name, depth, visited, mutated)
            }),
            Expr::QuestionFallback {
                expr: e, fallback, ..
            } => {
                self.collect_mutated_fields_in_expr(e, class_name, depth, visited, mutated)
                    && self.collect_mutated_fields_in_expr(
                        fallback, class_name, depth, visited, mutated,
                    )
            }
            Expr::NullCoalesce { left, right } => {
                self.collect_mutated_fields_in_expr(left, class_name, depth, visited, mutated)
                    && self
                        .collect_mutated_fields_in_expr(right, class_name, depth, visited, mutated)
            }
            Expr::Catch { expr: e, body, .. } => {
                self.collect_mutated_fields_in_expr(e, class_name, depth, visited, mutated)
                    && self
                        .collect_mutated_fields_in_stmt(body, class_name, depth, visited, mutated)
            }
            Expr::Borrow(inner, _) => {
                self.collect_mutated_fields_in_expr(inner, class_name, depth, visited, mutated)
            }
            _ => true,
        }
    }

    pub(crate) fn is_explicit_ptr_type(&self, ty: &Type) -> bool {
        self.is_explicit_ptr_type_depth(ty, 0)
    }

    fn is_explicit_ptr_type_depth(&self, ty: &Type, depth: usize) -> bool {
        if depth > 8 {
            return false;
        }
        match ty {
            Type::BorrowType { .. }
            | Type::RawPtr { .. }
            | Type::ManyRawPtr(_)
            | Type::CPtr(_)
            | Type::SentinelPtr(_, _) => true,
            Type::Ref(id) => {
                if let Some(ta) = self.type_aliases.get(&id.sym) {
                    self.is_explicit_ptr_type_depth(&ta.target_ty, depth + 1)
                } else {
                    false
                }
            }
            _ => false,
        }
    }

    pub(crate) fn is_implicit_zig_heap_ptr_type(&self, ty: &Type) -> bool {
        if self.is_explicit_ptr_type(ty) {
            return false;
        }
        self.is_zig_heap_ptr_type(ty)
    }

    pub(crate) fn is_zig_heap_ptr_type(&self, ty: &Type) -> bool {
        match ty {
            Type::Map(_, _) | Type::Dict(_, _) | Type::Set(_) => true,
            Type::BorrowType { .. } | Type::RawPtr { .. } => true,
            Type::Ref(cid) => {
                let resolved_sym = self.resolve_type_alias_sym(&cid.sym);
                let base_name = resolved_sym
                    .split('<')
                    .next()
                    .unwrap_or(resolved_sym)
                    .split('(')
                    .next()
                    .unwrap_or(resolved_sym);
                if self.ref_classes.contains(&cid.sym)
                    || self.ref_classes.contains(resolved_sym)
                    || self.ref_classes.contains(base_name)
                    || self.value_classes.contains(&cid.sym)
                    || self.value_classes.contains(resolved_sym)
                    || self.value_classes.contains(base_name)
                    || self.enum_defs.contains_key(&cid.sym)
                    || self.enum_defs.contains_key(resolved_sym)
                    || self.enum_defs.contains_key(base_name)
                {
                    return false;
                }
                if !self.class_defs.contains_key(base_name)
                    && (base_name == "Map"
                        || base_name == "Dict"
                        || base_name == "Set"
                        || base_name == "RegExp"
                        || base_name == "Task"
                        || base_name == "Server"
                        || base_name == "Socket"
                        || base_name == "Request"
                        || base_name == "Response"
                        || base_name == "VecDeque"
                        || base_name == "BinaryHeap"
                        || base_name == "BTreeMap"
                        || base_name == "BTreeSet"
                        || base_name == "HashMap"
                        || base_name == "HashSet")
                {
                    return true;
                }
                self.class_defs
                    .get(&cid.sym)
                    .or_else(|| self.class_defs.get(resolved_sym))
                    .or_else(|| self.class_defs.get(base_name))
                    .map_or(false, |c| {
                        !c.is_ref && !c.is_union && c.generic_params.is_empty()
                    })
            }
            _ => false,
        }
    }

    pub(crate) fn check_mutation_allowed(&self, target_expr: &Expr, op_desc: &str) {
        self.check_mutation_allowed_with_strictness(target_expr, op_desc, true);
    }

    pub(crate) fn check_assignment_mutation_allowed(&self, target_expr: &Expr, op_desc: &str) {
        self.check_mutation_allowed_with_strictness(target_expr, op_desc, false);
    }

    fn check_mutation_allowed_with_strictness(
        &self,
        target_expr: &Expr,
        op_desc: &str,
        conflict_on_same_stmt: bool,
    ) {
        if self.is_lib_mode {
            return;
        }
        match target_expr {
            Expr::Ident(id) => {
                if id.sym == "this" || id.sym == "_" || self.is_class_field(&id.sym) {
                    if self.moved_vars.contains("this") || self.moved_vars.contains("_") {
                        self.panic_compile_error_at(
                            id.span,
                            format!("Use of moved value '{}'", id.sym),
                        );
                    }
                    if self.current_zig_fn_name.ends_with("_init") {
                        return;
                    }
                    if self.is_class_field(&id.sym) {
                        if let Some(c_name) = &self.current_class_name {
                            if let Some(cls) = self.class_defs.get(c_name) {
                                if let Some(f) = cls.fields.iter().find(|f| f.ident.sym == id.sym) {
                                    if matches!(
                                        f.ty,
                                        Type::BorrowType { is_mut: true, .. } | Type::RawPtr { .. }
                                    ) {
                                        return;
                                    }
                                    if matches!(f.ty, Type::BorrowType { is_mut: false, .. })
                                        && !op_desc.starts_with("field assignment")
                                    {
                                        panic!(
                                            "CP Compile Error: Cannot perform mutable operation ({}) through read-only borrow field '{}'",
                                            op_desc, id.sym
                                        );
                                    }
                                }
                            }
                        }
                    }
                    if self.current_receiver_mode == ReceiverMode::ReadOnly {
                        panic!(
                            "CP Compile Error: Cannot perform mutable operation ({}) on '{}' in a read-only method (add '*_' as first parameter)",
                            op_desc, id.sym
                        );
                    }
                    self.check_borrow_conflict_field_excluding_with_strictness(
                        "this",
                        None,
                        "",
                        true,
                        conflict_on_same_stmt,
                    );
                    self.check_borrow_conflict_field_excluding_with_strictness(
                        "_",
                        None,
                        "",
                        true,
                        conflict_on_same_stmt,
                    );
                    return;
                }
                if self.const_vars.contains(&id.sym) && !self.type_namespace_vars.contains(&id.sym)
                {
                    let allow_pointee_mut = op_desc != "assignment '='"
                        && self.var_cp_types.get(&id.sym).map_or(false, |t| {
                            matches!(
                                t,
                                Type::RawPtr { .. }
                                    | Type::ManyRawPtr(_)
                                    | Type::CPtr(_)
                                    | Type::SentinelPtr(_, _)
                                    | Type::BorrowType { is_mut: true, .. }
                                    | Type::Auto
                                    | Type::Array(_)
                            )
                        });
                    if !allow_pointee_mut {
                        panic!(
                            "CP Compile Error: Cannot perform mutable operation ({}) on 'const' variable '{}' (declare with 'let' to allow mutation)",
                            op_desc, id.sym
                        );
                    }
                }
                if self.moved_vars.contains(&id.sym) {
                    self.panic_compile_error_at(
                        id.span,
                        format!("Use of moved value '{}'", id.sym),
                    );
                }
                if self.loop_borrowed_containers.contains(&id.sym) {
                    panic!(
                        "CP Compile Error: Cannot perform mutable operation ({}) on container '{}' while it is borrowed in a 'for' loop",
                        op_desc, id.sym
                    );
                }
                if let Some((sources, is_mut)) = self.var_borrow_sources.get(&id.sym) {
                    if !*is_mut {
                        panic!(
                            "CP Compile Error: Cannot perform mutable operation ({}) through read-only borrow '{}' (use '*...' for mutable borrow)",
                            op_desc, id.sym
                        );
                    }
                    self.check_borrow_conflict_field_excluding_with_strictness(
                        &id.sym,
                        None,
                        "",
                        true,
                        conflict_on_same_stmt,
                    );
                    for (src, src_f) in sources {
                        if self.loop_borrowed_containers.contains(src) {
                            panic!(
                                "CP Compile Error: Cannot perform mutable operation ({}) on '{}' while '{}' is borrowed in a 'for' loop",
                                op_desc, id.sym, src
                            );
                        }
                        self.check_borrow_conflict_field_excluding_with_strictness(
                            src,
                            src_f.as_deref(),
                            &id.sym,
                            true,
                            conflict_on_same_stmt,
                        );
                    }
                } else {
                    if self.current_fn_params.contains(&id.sym)
                        && !self.mutable_fn_params.contains(&id.sym)
                    {
                        if op_desc == "index assignment '[] ='" {
                            if self.is_lib_mode {
                                return;
                            }
                            if let Some(param_ty) = self.var_cp_types.get(&id.sym) {
                                if matches!(param_ty, Type::Array(_) | Type::FixedArray(_, _)) {
                                    return;
                                }
                            }
                        }
                        let is_ptr_or_mut_borrow =
                            if let Some(param_ty) = self.var_cp_types.get(&id.sym) {
                                matches!(
                                    param_ty,
                                    Type::RawPtr { .. }
                                        | Type::ManyRawPtr(_)
                                        | Type::CPtr(_)
                                        | Type::SentinelPtr(_, _)
                                        | Type::BorrowType { is_mut: true, .. }
                                        | Type::Array(_)
                                        | Type::Auto
                                )
                            } else {
                                false
                            };
                        if !is_ptr_or_mut_borrow {
                            panic!(
                                "CP Compile Error: Cannot perform mutable operation ({}) on read-only parameter '{}' (mark parameter with '*{}' or 'mut {}')",
                                op_desc, id.sym, id.sym, id.sym
                            );
                        }
                    }
                    self.check_borrow_conflict_field_excluding_with_strictness(
                        &id.sym,
                        None,
                        "",
                        true,
                        conflict_on_same_stmt,
                    );
                }
            }
            Expr::Member(mem) => {
                if let Some(m_ty) = self.infer_cp_type(target_expr) {
                    if matches!(
                        m_ty,
                        Type::BorrowType { is_mut: true, .. }
                            | Type::RawPtr { .. }
                            | Type::Array(_)
                    ) {
                        return;
                    }
                    if matches!(m_ty, Type::BorrowType { is_mut: false, .. })
                        && !op_desc.starts_with("field assignment")
                    {
                        panic!(
                            "CP Compile Error: Cannot perform mutable operation ({}) through read-only borrow field '{}'",
                            op_desc, mem.prop.sym
                        );
                    }
                }
                let (root_opt, field_opt) = self.extract_member_path(target_expr);
                if let Some(root) = root_opt {
                    if self.loop_borrowed_containers.contains(&root) {
                        panic!(
                            "CP Compile Error: Cannot perform mutable operation ({}) on container '{}' while it is borrowed in a 'for' loop",
                            op_desc, root
                        );
                    }
                    if let Some((sources, is_mut)) = self.var_borrow_sources.get(&root) {
                        if !*is_mut {
                            panic!(
                                "CP Compile Error: Cannot perform mutable operation ({}) through read-only borrow '{}'",
                                op_desc, root
                            );
                        }
                        self.check_borrow_conflict_field_excluding_with_strictness(
                            &root,
                            field_opt.as_deref(),
                            "",
                            true,
                            conflict_on_same_stmt,
                        );
                        for (src, src_f) in sources {
                            let combined_field = match (src_f, &field_opt) {
                                (Some(sf), Some(f)) => Some(format!("{}.{}", sf, f)),
                                (Some(sf), None) => Some(sf.clone()),
                                (None, Some(f)) => Some(f.clone()),
                                (None, None) => None,
                            };
                            self.check_borrow_conflict_field_excluding_with_strictness(
                                src,
                                combined_field.as_deref(),
                                &root,
                                true,
                                conflict_on_same_stmt,
                            );
                        }
                    } else {
                        if self.current_fn_params.contains(&root)
                            && !self.mutable_fn_params.contains(&root)
                        {
                            if op_desc == "index assignment '[] ='" {
                                if self.is_lib_mode {
                                    return;
                                }
                                if let Some(param_ty) = self.var_cp_types.get(&root) {
                                    if matches!(param_ty, Type::Array(_) | Type::FixedArray(_, _)) {
                                        return;
                                    }
                                }
                            }
                            let is_ptr_or_mut_borrow =
                                if let Some(param_ty) = self.var_cp_types.get(&root) {
                                    matches!(
                                        param_ty,
                                        Type::RawPtr { .. }
                                            | Type::ManyRawPtr(_)
                                            | Type::CPtr(_)
                                            | Type::SentinelPtr(_, _)
                                            | Type::BorrowType { is_mut: true, .. }
                                            | Type::Array(_)
                                    )
                                } else {
                                    false
                                };
                            if !is_ptr_or_mut_borrow {
                                panic!(
                                    "CP Compile Error: Cannot perform mutable operation ({}) on read-only parameter '{}' (mark parameter with '*{}' or 'mut {}')",
                                    op_desc, root, root, root
                                );
                            }
                        }
                        self.check_borrow_conflict_field_excluding_with_strictness(
                            &root,
                            field_opt.as_deref(),
                            "",
                            true,
                            conflict_on_same_stmt,
                        );
                    }
                } else {
                    self.check_mutation_allowed_with_strictness(
                        &mem.obj,
                        op_desc,
                        conflict_on_same_stmt,
                    );
                }
            }
            Expr::Deref(inner) | Expr::Unwrap(inner) => {
                self.check_mutation_allowed_with_strictness(inner, op_desc, conflict_on_same_stmt);
            }
            Expr::Index { obj, .. } => {
                self.check_mutation_allowed_with_strictness(obj, op_desc, conflict_on_same_stmt);
            }
            _ => {}
        }
    }

    pub(crate) fn check_read_allowed(&self, target_expr: &Expr) {
        if let Expr::Ident(id) = target_expr {
            if self.moved_vars.contains(&id.sym) {
                self.panic_compile_error_at(id.span, format!("Use of moved value '{}'", id.sym));
            }
            if !self.var_borrow_sources.contains_key(&id.sym) {
                self.check_borrow_conflict(&id.sym, false);
            }
        } else if let Expr::Member(mem) = target_expr {
            let (root_opt, field_opt) = self.extract_member_path(target_expr);
            if let Some(root) = root_opt {
                if self.moved_vars.contains(&root) {
                    self.panic_compile_error_at(mem.span, format!("Use of moved value '{}'", root));
                }
                if !self.var_borrow_sources.contains_key(&root) {
                    self.check_borrow_conflict_field(&root, field_opt.as_deref(), false);
                }
            }
        }
    }

    pub(crate) fn type_ref_depth(ty: &Type) -> usize {
        match ty {
            Type::BorrowType { inner, .. } => match &**inner {
                Type::Array(elem) | Type::FixedArray(elem, _) | Type::SentinelSlice(elem, _) => {
                    1 + Self::type_ref_depth(elem)
                }
                other => 1 + Self::type_ref_depth(other),
            },
            Type::Array(elem) | Type::FixedArray(elem, _) | Type::SentinelSlice(elem, _) => {
                1 + Self::type_ref_depth(elem)
            }
            Type::RawPtr { inner, depth } => *depth + Self::type_ref_depth(inner),
            Type::ManyRawPtr(inner) | Type::CPtr(inner) | Type::SentinelPtr(inner, _) => {
                1 + Self::type_ref_depth(inner)
            }
            Type::Optional(inner) | Type::ErrorUnion(inner) => Self::type_ref_depth(inner),
            Type::ResultType { ok, .. } => Self::type_ref_depth(ok),
            Type::String => 1,
            _ => 0,
        }
    }

    pub(crate) fn extract_array_elem_borrow_sources(
        &self,
        elems: &[Expr],
    ) -> Vec<(String, Option<String>)> {
        let mut sources = Vec::new();
        for elem in elems {
            let (elem_srcs, _, _) = self.extract_expr_borrow_info(elem);
            for src in elem_srcs {
                if !sources.contains(&src) {
                    sources.push(src);
                }
            }
        }
        sources
    }

    pub(crate) fn is_ffi_opaque_or_raw_ptr_borrow(&self, ty: &Type) -> bool {
        let inner = match ty {
            Type::Optional(opt_inner) => opt_inner.as_ref(),
            Type::ErrorUnion(ok_inner) => ok_inner.as_ref(),
            other => other,
        };
        match inner {
            Type::RawPtr { .. }
            | Type::ManyRawPtr(_)
            | Type::CPtr(_)
            | Type::SentinelPtr(_, _)
            | Type::Any
            | Type::USize => true,
            Type::BorrowType { inner: b_inner, .. } => match b_inner.as_ref() {
                Type::Any => true,
                Type::Ref(id) => {
                    if id.sym == "anyopaque" || id.sym == "any" || id.sym.starts_with("c.") {
                        return true;
                    }
                    if let Some(cls) = self.class_defs.get(&id.sym) {
                        if cls.meta.iter().any(|m| {
                            m.name.sym == "opaque" || m.name.sym == "extern" || m.name.sym == "c"
                        }) {
                            return true;
                        }
                    }
                    false
                }
                _ => false,
            },
            _ => false,
        }
    }

    fn is_allocator_type(ty: &Type) -> bool {
        match ty {
            Type::Ref(id) => {
                id.sym == "Allocator"
                    || id.sym == "std.mem.Allocator"
                    || id.sym.ends_with(".Allocator")
            }
            Type::BorrowType { inner, .. }
            | Type::RawPtr { inner, .. }
            | Type::Optional(inner)
            | Type::ErrorUnion(inner) => Self::is_allocator_type(inner),
            _ => false,
        }
    }

    fn is_scalar_primitive_type(ty: &Type) -> bool {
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
                | Type::Void
        )
    }

    fn is_enum_or_scalar_value_param(&self, ty: &Type) -> bool {
        match ty {
            t if Self::is_scalar_primitive_type(t) => true,
            Type::Ref(id) => {
                if self.enum_defs.contains_key(&id.sym) {
                    return true;
                }
                if let Some(cls) = self.class_defs.get(&id.sym) {
                    if cls.meta.iter().any(|m| {
                        m.name.sym == "c" || m.name.sym == "extern" || m.name.sym == "opaque"
                    }) {
                        return true;
                    }
                }
                if let Some(alias_decl) = self.type_aliases.get(&id.sym) {
                    return Self::is_scalar_primitive_type(&alias_decl.target_ty)
                        || matches!(&alias_decl.target_ty, Type::Ref(aid) if self.enum_defs.contains_key(&aid.sym));
                }
                false
            }
            Type::Optional(inner) => self.is_enum_or_scalar_value_param(inner),
            _ => false,
        }
    }

    fn is_allocating_member_call(mem: &MemberExpr) -> bool {
        matches!(
            mem.prop.sym.as_str(),
            "alloc"
                | "allocSentinel"
                | "alignedAlloc"
                | "dupe"
                | "dupeZ"
                | "realloc"
                | "create"
                | "allocPrint"
                | "allocPrintZ"
                | "toOwnedSlice"
                | "toOwnedSliceSentinel"
                | "clone"
        )
    }

    fn is_slice_passthrough_member_call(prop_name: &str) -> bool {
        matches!(
            prop_name,
            "trim"
                | "trimLeft"
                | "trimRight"
                | "trimStart"
                | "trimEnd"
                | "sliceTo"
                | "span"
                | "asBytes"
                | "bytesAsSlice"
                | "sliceAsBytes"
                | "dirname"
                | "basename"
                | "extension"
                | "stem"
        )
    }

    fn is_struct_slice_or_ptr_field(&self, param_ty: &Type, field_name: &str) -> bool {
        let mut cur = param_ty;
        loop {
            match cur {
                Type::BorrowType { inner, .. }
                | Type::RawPtr { inner, .. }
                | Type::Optional(inner) => cur = inner,
                _ => break,
            }
        }
        let struct_name = match cur {
            Type::Ref(id) => &id.sym,
            _ => return false,
        };
        let Some(cls) = self.class_defs.get(struct_name) else {
            return false;
        };
        let Some(field) = cls.fields.iter().find(|f| f.ident.sym == field_name) else {
            return false;
        };
        let mut fty = &field.ty;
        if let Type::Optional(inner) = fty {
            fty = inner;
        }
        Self::is_allocator_type(fty)
            || self.is_ffi_opaque_or_raw_ptr_borrow(fty)
            || self.is_enum_or_scalar_value_param(fty)
            || matches!(
                fty,
                Type::String
                    | Type::Array(_)
                    | Type::RawPtr { .. }
                    | Type::ManyRawPtr(_)
                    | Type::CPtr(_)
                    | Type::SentinelPtr(_, _)
            )
            || matches!(
                fty,
                Type::BorrowType { inner, .. }
                    if matches!(inner.as_ref(), Type::Array(_) | Type::String)
            )
    }

    fn find_fn_returned_borrow_params(
        &self,
        sig: &Function,
        depth: usize,
        visited: &mut HashSet<String>,
    ) -> Option<Vec<usize>> {
        if let Some(cached) = self.fn_borrow_summary_cache.borrow().get(&sig.ident.sym) {
            self.fn_borrow_summary_cache_hits
                .set(self.fn_borrow_summary_cache_hits.get() + 1);
            return cached.clone();
        }
        if sig.body.body.is_empty() || depth > 2 || !visited.insert(sig.ident.sym.clone()) {
            if sig.body.body.is_empty() && depth == 0 {
                self.fn_borrow_summary_cache
                    .borrow_mut()
                    .insert(sig.ident.sym.clone(), None);
            }
            return None;
        }
        let mut local_deps: HashMap<String, HashSet<usize>> = HashMap::new();
        for (idx, param) in sig.params.iter().enumerate() {
            let is_comptime_or_type = param.is_comptime
                || matches!(
                    &param.ty,
                    Type::Ref(id) if id.sym == "type" || id.sym == "anytype"
                );
            if is_comptime_or_type
                || Self::is_allocator_type(&param.ty)
                || self.is_enum_or_scalar_value_param(&param.ty)
                || self.is_ffi_opaque_or_raw_ptr_borrow(&param.ty)
            {
                continue;
            }
            let mut s = HashSet::new();
            s.insert(idx);
            local_deps.insert(param.ident.sym.clone(), s);
        }
        let mut returned_params: HashSet<usize> = HashSet::new();
        self.analyze_fn_block_return_deps(
            &sig.body,
            sig,
            &mut local_deps,
            &mut returned_params,
            depth,
            0,
            visited,
        );
        visited.remove(&sig.ident.sym);
        let mut out: Vec<usize> = returned_params.into_iter().collect();
        out.sort_unstable();
        let res = Some(out);
        if depth == 0 {
            self.fn_borrow_summary_cache
                .borrow_mut()
                .insert(sig.ident.sym.clone(), res.clone());
        }
        res
    }

    fn analyze_fn_block_return_deps(
        &self,
        block: &BlockStmt,
        sig: &Function,
        local_deps: &mut HashMap<String, HashSet<usize>>,
        returned_params: &mut HashSet<usize>,
        depth: usize,
        ast_depth: usize,
        visited: &mut HashSet<String>,
    ) {
        if ast_depth > 48 {
            return;
        }
        for stmt in &block.body {
            self.analyze_fn_stmt_return_deps(
                stmt,
                sig,
                local_deps,
                returned_params,
                depth,
                ast_depth + 1,
                visited,
            );
        }
    }

    fn analyze_fn_stmt_return_deps(
        &self,
        stmt: &Stmt,
        sig: &Function,
        local_deps: &mut HashMap<String, HashSet<usize>>,
        returned_params: &mut HashSet<usize>,
        depth: usize,
        ast_depth: usize,
        visited: &mut HashSet<String>,
    ) {
        if ast_depth > 48 {
            return;
        }
        match stmt {
            Stmt::Var(v) => {
                let deps = v
                    .init
                    .as_ref()
                    .map(|e| {
                        self.analyze_fn_expr_param_deps(
                            e,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        )
                    })
                    .unwrap_or_default();
                if let Pattern::Ident(id) = &v.pat {
                    local_deps.insert(id.sym.clone(), deps);
                }
            }
            Stmt::Return(ret) => {
                if let Some(arg) = &ret.arg {
                    let deps = self.analyze_fn_expr_param_deps(
                        arg,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                    returned_params.extend(deps);
                }
            }
            Stmt::Expr(e) => {
                if let Expr::Bin(bin) = e {
                    if bin.op == BinaryOp::Assign {
                        let rhs_deps = self.analyze_fn_expr_param_deps(
                            &bin.right,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        );
                        if let Expr::Ident(lhs_id) = &*bin.left {
                            local_deps
                                .entry(lhs_id.sym.clone())
                                .or_default()
                                .extend(rhs_deps);
                        }
                        return;
                    }
                }
                let _ = self.analyze_fn_expr_param_deps(
                    e,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
            }
            Stmt::If(first_if) => {
                // Iteratively walk else-if chains to avoid deep recursion on large dispatch functions.
                let mut cur_if = first_if;
                loop {
                    let test_deps = self.analyze_fn_expr_param_deps(
                        &cur_if.test,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                    if let Some(cap) = &cur_if.capture {
                        local_deps.insert(cap.sym.clone(), test_deps);
                    }
                    self.analyze_fn_stmt_return_deps(
                        &cur_if.cons,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                    match cur_if.alt.as_deref() {
                        Some(Stmt::If(next_if)) => {
                            cur_if = next_if;
                        }
                        Some(other_alt) => {
                            self.analyze_fn_stmt_return_deps(
                                other_alt,
                                sig,
                                local_deps,
                                returned_params,
                                depth,
                                ast_depth + 1,
                                visited,
                            );
                            break;
                        }
                        None => break,
                    }
                }
            }
            Stmt::While(w) => {
                let test_deps = self.analyze_fn_expr_param_deps(
                    &w.test,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Some(cap) = &w.capture {
                    local_deps
                        .entry(cap.sym.clone())
                        .or_default()
                        .extend(test_deps);
                }
                self.analyze_fn_stmt_return_deps(
                    &w.body,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Some(cont) = &w.continue_expr {
                    let _ = self.analyze_fn_expr_param_deps(
                        cont,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                }
            }
            Stmt::For(f) => {
                let iter_deps = self.analyze_fn_expr_param_deps(
                    &f.expr,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Pattern::Ident(id) = &f.pat {
                    local_deps
                        .entry(id.sym.clone())
                        .or_default()
                        .extend(iter_deps);
                }
                self.analyze_fn_stmt_return_deps(
                    &f.body,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
            }
            Stmt::Match(m) => {
                let disc_deps = self.analyze_fn_expr_param_deps(
                    &m.disc,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                for arm in &m.arms {
                    if let Some(cap) = &arm.capture {
                        local_deps
                            .entry(cap.sym.clone())
                            .or_default()
                            .extend(disc_deps.iter().copied());
                    }
                    self.analyze_fn_stmt_return_deps(
                        &arm.body,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                }
            }
            Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ComptimeBlock(b)
            | Stmt::ArenaBlock(b) => {
                self.analyze_fn_block_return_deps(
                    b,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
            }
            Stmt::TryCatch(tc) => {
                let TryCatchStmt {
                    try_block,
                    catch_body,
                    ..
                } = tc.as_ref();
                self.analyze_fn_block_return_deps(
                    try_block,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Some(cb) = catch_body {
                    self.analyze_fn_stmt_return_deps(
                        cb,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                }
            }
            Stmt::Defer(_)
            | Stmt::ErrDefer(_)
            | Stmt::Break
            | Stmt::Continue
            | Stmt::Spawn(_)
            | Stmt::Func(_)
            | Stmt::Fuzz(_) => {}
        }
    }

    fn analyze_fn_expr_param_deps(
        &self,
        expr: &Expr,
        sig: &Function,
        local_deps: &mut HashMap<String, HashSet<usize>>,
        returned_params: &mut HashSet<usize>,
        depth: usize,
        ast_depth: usize,
        visited: &mut HashSet<String>,
    ) -> HashSet<usize> {
        if ast_depth > 48 {
            return HashSet::new();
        }
        match expr {
            Expr::Lit(_) => HashSet::new(),
            Expr::Ident(id) => local_deps.get(&id.sym).cloned().unwrap_or_default(),
            Expr::Slice(s) => self.analyze_fn_expr_param_deps(
                &s.obj,
                sig,
                local_deps,
                returned_params,
                depth,
                ast_depth + 1,
                visited,
            ),
            Expr::Index { obj, .. } => self.analyze_fn_expr_param_deps(
                obj,
                sig,
                local_deps,
                returned_params,
                depth,
                ast_depth + 1,
                visited,
            ),
            Expr::Member(mem) | Expr::OptMember(mem) => {
                // Accessing a slice/pointer field on a struct parameter (e.g. `it.input[a..b]`
                // where `it: *RegoIter` and `RegoIter.input: []const u8`) borrows the external
                // backing buffer stored in that field, not the stack slot of `it` itself.
                if let Expr::Ident(obj_id) = &*mem.obj {
                    if let Some(param) = sig.params.iter().find(|p| p.ident.sym == obj_id.sym) {
                        if self.is_struct_slice_or_ptr_field(&param.ty, &mem.prop.sym) {
                            return HashSet::new();
                        }
                    }
                }
                self.analyze_fn_expr_param_deps(
                    &mem.obj,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                )
            }
            Expr::Borrow(inner, _)
            | Expr::Deref(inner)
            | Expr::Question(inner)
            | Expr::Unwrap(inner)
            | Expr::Move(inner)
            | Expr::Await(inner)
            | Expr::ComptimeExpr(inner)
            | Expr::Cast { expr: inner, .. }
            | Expr::Downcast { obj: inner, .. }
            | Expr::ErrWrap(inner) => self.analyze_fn_expr_param_deps(
                inner,
                sig,
                local_deps,
                returned_params,
                depth,
                ast_depth + 1,
                visited,
            ),
            Expr::QuestionFallback { expr, fallback, .. } => {
                let mut out = self.analyze_fn_expr_param_deps(
                    expr,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                out.extend(self.analyze_fn_expr_param_deps(
                    fallback,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                ));
                out
            }
            Expr::NullCoalesce { left, right } => {
                let mut out = self.analyze_fn_expr_param_deps(
                    left,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                out.extend(self.analyze_fn_expr_param_deps(
                    right,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                ));
                out
            }
            Expr::Catch { expr, body, .. } => {
                let mut out = self.analyze_fn_expr_param_deps(
                    expr,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                match &**body {
                    Stmt::Expr(fb) => {
                        out.extend(self.analyze_fn_expr_param_deps(
                            fb,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        ));
                    }
                    other => {
                        self.analyze_fn_stmt_return_deps(
                            other,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        );
                    }
                }
                out
            }
            Expr::Return(_, arg) => {
                if let Some(a) = arg {
                    let deps = self.analyze_fn_expr_param_deps(
                        a,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                    returned_params.extend(deps);
                }
                HashSet::new()
            }
            Expr::If(if_e) => {
                let IfExpr {
                    test,
                    cons,
                    alt,
                    capture,
                    ..
                } = if_e.as_ref();
                let test_deps = self.analyze_fn_expr_param_deps(
                    test,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Some(cap) = capture {
                    local_deps.insert(cap.sym.clone(), test_deps);
                }
                let mut out = self.analyze_fn_expr_param_deps(
                    cons,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                if let Some(a) = alt {
                    out.extend(self.analyze_fn_expr_param_deps(
                        a,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    ));
                }
                out
            }
            Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => self
                .analyze_fn_block_expr_deps(
                    b,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                ),
            Expr::LabeledBlock { block, .. } => self.analyze_fn_block_expr_deps(
                block,
                sig,
                local_deps,
                returned_params,
                depth,
                ast_depth + 1,
                visited,
            ),
            Expr::Match(m) => {
                let disc_deps = self.analyze_fn_expr_param_deps(
                    &m.disc,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
                let mut out = HashSet::new();
                for arm in &m.arms {
                    if let Some(cap) = &arm.capture {
                        local_deps
                            .entry(cap.sym.clone())
                            .or_default()
                            .extend(disc_deps.iter().copied());
                    }
                    match &*arm.body {
                        Stmt::Expr(e) => {
                            out.extend(self.analyze_fn_expr_param_deps(
                                e,
                                sig,
                                local_deps,
                                returned_params,
                                depth,
                                ast_depth + 1,
                                visited,
                            ));
                        }
                        other => {
                            self.analyze_fn_stmt_return_deps(
                                other,
                                sig,
                                local_deps,
                                returned_params,
                                depth,
                                ast_depth + 1,
                                visited,
                            );
                        }
                    }
                }
                out
            }
            Expr::Call(call) | Expr::OptCall(call) => match &*call.callee {
                Expr::Member(mem) => {
                    if Self::is_allocating_member_call(mem) {
                        return HashSet::new();
                    }
                    let mut out = self.analyze_fn_expr_param_deps(
                        &mem.obj,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    );
                    for arg in &call.args {
                        out.extend(self.analyze_fn_expr_param_deps(
                            arg,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        ));
                    }
                    out
                }
                Expr::Ident(fid) => {
                    if fid.sym == "@as" {
                        return call
                            .args
                            .get(1)
                            .map(|a| {
                                self.analyze_fn_expr_param_deps(
                                    a,
                                    sig,
                                    local_deps,
                                    returned_params,
                                    depth,
                                    ast_depth + 1,
                                    visited,
                                )
                            })
                            .unwrap_or_default();
                    }
                    if fid.sym == "@ptrCast"
                        || fid.sym == "@alignCast"
                        || fid.sym == "@fieldParentPtr"
                    {
                        return call
                            .args
                            .last()
                            .map(|a| {
                                self.analyze_fn_expr_param_deps(
                                    a,
                                    sig,
                                    local_deps,
                                    returned_params,
                                    depth,
                                    ast_depth + 1,
                                    visited,
                                )
                            })
                            .unwrap_or_default();
                    }
                    if fid.sym == sig.ident.sym || visited.contains(&fid.sym) {
                        // Self-recursive or mutually recursive call: any borrowed parameter
                        // returned via recursion must originate from a non-recursive base return.
                        return HashSet::new();
                    }
                    if let Some(callee_sig) = self.fn_sigs.get(&fid.sym).cloned() {
                        if let Some(ret_params) =
                            self.find_fn_returned_borrow_params(&callee_sig, depth + 1, visited)
                        {
                            let mut out = HashSet::new();
                            for p_idx in ret_params {
                                if let Some(arg) = call.args.get(p_idx) {
                                    out.extend(self.analyze_fn_expr_param_deps(
                                        arg,
                                        sig,
                                        local_deps,
                                        returned_params,
                                        depth,
                                        ast_depth + 1,
                                        visited,
                                    ));
                                }
                            }
                            return out;
                        }
                        if callee_sig
                            .params
                            .iter()
                            .any(|p| Self::is_allocator_type(&p.ty))
                        {
                            return HashSet::new();
                        }
                    }
                    let mut out = HashSet::new();
                    for arg in &call.args {
                        out.extend(self.analyze_fn_expr_param_deps(
                            arg,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        ));
                    }
                    out
                }
                _ => {
                    let mut out = HashSet::new();
                    for arg in &call.args {
                        out.extend(self.analyze_fn_expr_param_deps(
                            arg,
                            sig,
                            local_deps,
                            returned_params,
                            depth,
                            ast_depth + 1,
                            visited,
                        ));
                    }
                    out
                }
            },
            Expr::Array(elems) => {
                let mut out = HashSet::new();
                for elem in elems {
                    out.extend(self.analyze_fn_expr_param_deps(
                        elem,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    ));
                }
                out
            }
            Expr::Break(_, Some(val)) | Expr::LabeledBreak(_, _, Some(val)) => self
                .analyze_fn_expr_param_deps(
                    val,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                ),
            _ => HashSet::new(),
        }
    }

    fn analyze_fn_block_expr_deps(
        &self,
        block: &BlockStmt,
        sig: &Function,
        local_deps: &mut HashMap<String, HashSet<usize>>,
        returned_params: &mut HashSet<usize>,
        depth: usize,
        ast_depth: usize,
        visited: &mut HashSet<String>,
    ) -> HashSet<usize> {
        if ast_depth > 48 {
            return HashSet::new();
        }
        let mut out = HashSet::new();
        for (i, stmt) in block.body.iter().enumerate() {
            let is_last = i + 1 == block.body.len();
            if is_last {
                if let Stmt::Expr(e) = stmt {
                    out.extend(self.analyze_fn_expr_param_deps(
                        e,
                        sig,
                        local_deps,
                        returned_params,
                        depth,
                        ast_depth + 1,
                        visited,
                    ));
                    continue;
                }
            }
            if let Stmt::Expr(Expr::Break(_, Some(val)) | Expr::LabeledBreak(_, _, Some(val))) =
                stmt
            {
                out.extend(self.analyze_fn_expr_param_deps(
                    val,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                ));
            } else {
                self.analyze_fn_stmt_return_deps(
                    stmt,
                    sig,
                    local_deps,
                    returned_params,
                    depth,
                    ast_depth + 1,
                    visited,
                );
            }
        }
        out
    }

    fn collect_call_arg_borrow_sources(
        &self,
        arg: &Expr,
        param_ty: &Type,
        ret_ty: &Type,
        sources: &mut Vec<(String, Option<String>)>,
    ) {
        if Self::is_allocator_type(param_ty)
            || self.is_enum_or_scalar_value_param(param_ty)
            || self.is_ffi_opaque_or_raw_ptr_borrow(param_ty)
        {
            return;
        }
        let unwrapped_ret = match ret_ty {
            Type::Optional(inner) => inner.as_ref(),
            Type::ErrorUnion(ok_ty) => ok_ty.as_ref(),
            other => other,
        };
        // A mutable return reference/slice cannot borrow from a read-only input parameter.
        let ret_is_mut_ref_or_slice = matches!(
            unwrapped_ret,
            Type::Array(_) | Type::BorrowType { is_mut: true, .. }
        );
        let param_is_immut_ref_or_slice = matches!(
            param_ty,
            Type::String | Type::BorrowType { is_mut: false, .. }
        );
        if ret_is_mut_ref_or_slice && param_is_immut_ref_or_slice {
            return;
        }
        let is_scalar_borrow_param = match param_ty {
            Type::BorrowType { inner, .. } => Self::is_scalar_primitive_type(inner),
            _ => false,
        };
        let is_slice_like_ret = match unwrapped_ret {
            Type::Array(_) | Type::String => true,
            Type::BorrowType { inner, .. } => {
                matches!(inner.as_ref(), Type::Array(_) | Type::String)
            }
            _ => false,
        };
        if is_scalar_borrow_param && is_slice_like_ret {
            return;
        }
        let unwrapped_param = match param_ty {
            Type::Optional(inner) => inner.as_ref(),
            other => other,
        };
        let param_is_slice = matches!(unwrapped_param, Type::String | Type::Array(_))
            || matches!(
                unwrapped_param,
                Type::BorrowType { inner, .. }
                    if matches!(inner.as_ref(), Type::Array(_) | Type::String)
            );
        let ret_is_immut_primitive_slice = match unwrapped_ret {
            Type::String => true,
            Type::BorrowType {
                is_mut: false,
                inner,
                ..
            } => match inner.as_ref() {
                Type::Array(elem) => {
                    Self::is_scalar_primitive_type(elem) || matches!(elem.as_ref(), Type::String)
                }
                Type::String => true,
                _ => false,
            },
            _ => false,
        };
        let param_is_mut_struct_borrow = match param_ty {
            Type::BorrowType {
                is_mut: true,
                inner,
                ..
            } => matches!(inner.as_ref(), Type::Ref(_)),
            _ => false,
        };
        if ret_is_immut_primitive_slice && param_is_mut_struct_borrow {
            if let Expr::Ident(arg_id) = arg {
                if self.current_fn_params.contains(&arg_id.sym) {
                    // Consistent with method return lifetime elision (`is_slice_of_primitive`):
                    // a helper taking a state pointer param `st: *State` and returning a read-only
                    // primitive slice (`[]const u8` / `([]const u8)?`) should not lock `st` against
                    // subsequent state operations (E0202).
                    return;
                }
            }
        }
        let derefs_to_elem = Self::type_ref_depth(ret_ty) < Self::type_ref_depth(param_ty);
        match arg {
            Expr::Ident(arg_id) => {
                if !self.locals.contains_key(&arg_id.sym) && Self::is_builtin_type_name(&arg_id.sym)
                {
                    return;
                }
                if derefs_to_elem {
                    if let Some(elem_srcs) = self.var_elem_borrow_sources.get(&arg_id.sym) {
                        sources.extend(elem_srcs.clone());
                        return;
                    }
                }
                if let Some((orig, _)) = self.var_borrow_sources.get(&arg_id.sym) {
                    sources.extend(orig.clone());
                } else {
                    // Passing a local slice/pointer variable by value (not `&x`) copies its fat
                    // pointer header `{ ptr, len }` and never takes the address of the local slot
                    // itself. If it is not a stack `FixedArray` and not tracked in
                    // `var_borrow_sources`, its backing storage is non-local (static/heap/external).
                    if param_is_slice && !self.current_fn_params.contains(&arg_id.sym) {
                        let is_local_stack_buf = matches!(
                            self.var_cp_types.get(&arg_id.sym),
                            Some(Type::FixedArray(_, _))
                        );
                        if !is_local_stack_buf {
                            return;
                        }
                    }
                    sources.push((arg_id.sym.clone(), None));
                }
            }
            Expr::Borrow(inner, _) => match &**inner {
                Expr::Ident(arg_id) => {
                    if self.local_trampolines.contains(&arg_id.sym)
                        || self.is_static_class_field(&arg_id.sym)
                    {
                        return;
                    }
                    if derefs_to_elem {
                        if let Some(elem_srcs) = self.var_elem_borrow_sources.get(&arg_id.sym) {
                            sources.extend(elem_srcs.clone());
                            return;
                        }
                    }
                    if let Some((orig, _)) = self.var_borrow_sources.get(&arg_id.sym) {
                        if !orig.is_empty() {
                            sources.extend(orig.clone());
                            return;
                        }
                    }
                    sources.push((arg_id.sym.clone(), None));
                }
                Expr::Array(elems) => {
                    if derefs_to_elem {
                        sources.extend(self.extract_array_elem_borrow_sources(elems));
                    }
                }
                _ => {
                    let (sub, _, _) = self.extract_expr_borrow_info(arg);
                    sources.extend(sub);
                }
            },
            Expr::Slice(s) => {
                if derefs_to_elem {
                    if let Expr::Ident(arg_id) = &*s.obj {
                        if let Some(elem_srcs) = self.var_elem_borrow_sources.get(&arg_id.sym) {
                            sources.extend(elem_srcs.clone());
                            return;
                        }
                    }
                }
                let (sub, _, _) = self.extract_expr_borrow_info(arg);
                sources.extend(sub);
            }
            _ => {
                let (sub, _, _) = self.extract_expr_borrow_info(arg);
                sources.extend(sub);
            }
        }
    }

    pub(crate) fn extract_expr_borrow_info(
        &self,
        expr: &Expr,
    ) -> (Vec<(String, Option<String>)>, bool, bool) {
        if self.fast_borrow_path {
            return (vec![], false, false);
        }
        // Returns: (source_vars, is_mut_borrow, is_ref_struct)
        match expr {
            Expr::Downcast { obj, is_mut, .. } => {
                if let Expr::Ident(id) = &**obj {
                    self.check_borrow_conflict(&id.sym, *is_mut);
                    let mut sources = vec![(id.sym.clone(), None)];
                    if let Some((orig, _)) = self.var_borrow_sources.get(&id.sym) {
                        if !orig.is_empty() {
                            sources = orig.clone();
                        }
                    }
                    return (sources, *is_mut, false);
                }
                (vec![], *is_mut, false)
            }
            Expr::Question(inner)
            | Expr::Unwrap(inner)
            | Expr::QuestionFallback { expr: inner, .. }
            | Expr::NullCoalesce { left: inner, .. }
            | Expr::Catch { expr: inner, .. } => self.extract_expr_borrow_info(inner),
            Expr::Borrow(inner, is_mut) => {
                match &**inner {
                    Expr::Ident(id) => {
                        if self.local_trampolines.contains(&id.sym)
                            || self.is_static_class_field(&id.sym)
                        {
                            return (vec![], false, false);
                        }
                        if id.sym == "this" || id.sym == "_" || self.is_class_field(&id.sym) {
                            if *is_mut && self.current_receiver_mode == ReceiverMode::ReadOnly {
                                panic!(
                                    "CP Compile Error: Cannot take mutable borrow '*' of '{}' in a read-only method (add '*_' as first parameter)",
                                    id.sym
                                );
                            }
                            if self.is_class_field(&id.sym) {
                                self.check_borrow_conflict_field("this", Some(&id.sym), *is_mut);
                                return (
                                    vec![
                                        ("this".to_string(), Some(id.sym.clone())),
                                        ("_".to_string(), Some(id.sym.clone())),
                                    ],
                                    *is_mut,
                                    false,
                                );
                            }
                            self.check_borrow_conflict("this", *is_mut);
                            return (
                                vec![("this".to_string(), None), ("_".to_string(), None)],
                                *is_mut,
                                false,
                            );
                        }
                        self.check_borrow_conflict(&id.sym, *is_mut);
                        let mut sources = vec![(id.sym.clone(), None)];
                        if let Some((orig, _)) = self.var_borrow_sources.get(&id.sym) {
                            if !orig.is_empty() {
                                sources = orig.clone();
                            }
                        }
                        return (sources, *is_mut, false);
                    }
                    Expr::Member(_) => {
                        let (root_opt, field_opt) = self.extract_member_path(inner);
                        if let Some(root) = root_opt {
                            if root == "this" || root == "_" {
                                if *is_mut && self.current_receiver_mode == ReceiverMode::ReadOnly {
                                    panic!(
                                        "CP Compile Error: Cannot take mutable borrow '*{}.{}' in a read-only method (add '*_' as first parameter)",
                                        root, field_opt.as_deref().unwrap_or("")
                                    );
                                }
                                self.check_borrow_conflict_field(
                                    "this",
                                    field_opt.as_deref(),
                                    *is_mut,
                                );
                                return (
                                    vec![
                                        ("this".to_string(), field_opt.clone()),
                                        ("_".to_string(), field_opt),
                                    ],
                                    *is_mut,
                                    false,
                                );
                            }
                            let is_obj_ptr =
                                self.locals.get(&root).map_or(false, |t| {
                                    t.starts_with('*')
                                        || t.starts_with("?*")
                                        || t.contains("=> *")
                                        || t.contains("=> ?*")
                                }) || self.var_cp_types.get(&root).map_or(false, |t| {
                                    matches!(
                                        t,
                                        Type::RawPtr { .. }
                                            | Type::BorrowType { .. }
                                            | Type::CPtr(_)
                                            | Type::ManyRawPtr(_)
                                    )
                                });

                            self.check_borrow_conflict_field(&root, field_opt.as_deref(), *is_mut);
                            let resolved =
                                self.resolve_borrow_source_field(&root, field_opt.as_deref());
                            if is_obj_ptr {
                                if let Some((orig, _)) = self.var_borrow_sources.get(&root) {
                                    if !orig.is_empty() {
                                        return (resolved, *is_mut, false);
                                    }
                                }
                                if self.current_fn_params.contains(&root) {
                                    return (resolved, *is_mut, false);
                                }
                                return (vec![], *is_mut, false);
                            }
                            return (resolved, *is_mut, false);
                        }
                    }
                    _ => {}
                }
                (vec![], *is_mut, false)
            }
            Expr::Slice(s) => {
                if let Expr::Ident(id) = &*s.obj {
                    if let Some((sources, is_m)) = self.var_borrow_sources.get(&id.sym) {
                        return (sources.clone(), *is_m, false);
                    }
                    if self.current_fn_params.contains(&id.sym) {
                        let is_m = self.mutable_fn_params.contains(&id.sym)
                            || matches!(
                                self.var_cp_types.get(&id.sym),
                                Some(
                                    Type::BorrowType { is_mut: true, .. }
                                        | Type::Array(_)
                                        | Type::RawPtr { .. }
                                        | Type::ManyRawPtr(_)
                                        | Type::CPtr(_)
                                        | Type::SentinelPtr(_, _)
                                )
                            );
                        return (vec![(id.sym.clone(), None)], is_m, false);
                    }
                    if let Some(Type::FixedArray(_, sz)) = self.var_cp_types.get(&id.sym) {
                        let is_zero_len_slice = sz.as_usize() == Some(0)
                            || matches!(
                                (s.start.as_deref(), s.end.as_deref()),
                                (Some(Expr::Lit(Lit::Int(a))), Some(Expr::Lit(Lit::Int(b)))) if a == b
                            );
                        if is_zero_len_slice {
                            return (vec![], false, false);
                        }
                        let is_m = !self.const_vars.contains(&id.sym);
                        return (vec![(id.sym.clone(), None)], is_m, false);
                    }
                }
                (vec![], false, false)
            }
            Expr::Ident(id) => {
                let is_ref_st = self.var_is_ref_struct.contains(&id.sym);
                if let Some((sources, is_m)) = self.var_borrow_sources.get(&id.sym) {
                    return (sources.clone(), *is_m, is_ref_st);
                }
                if self.current_fn_params.contains(&id.sym) {
                    let is_m = self.mutable_fn_params.contains(&id.sym)
                        || matches!(
                            self.var_cp_types.get(&id.sym),
                            Some(
                                Type::BorrowType { is_mut: true, .. }
                                    | Type::Array(_)
                                    | Type::RawPtr { .. }
                                    | Type::ManyRawPtr(_)
                                    | Type::CPtr(_)
                                    | Type::SentinelPtr(_, _)
                            )
                        );
                    return (vec![(id.sym.clone(), None)], is_m, is_ref_st);
                }
                (vec![], false, is_ref_st)
            }
            Expr::New(call) => {
                if let Expr::Ident(cid) = &*call.callee {
                    if self.ref_classes.contains(&cid.sym) {
                        let mut sources = Vec::new();
                        let mut any_mut = false;
                        for arg in &call.args {
                            match arg {
                                Expr::Borrow(inner, is_m) => {
                                    let (root_opt, field_opt) = self.extract_member_path(inner);
                                    if let Some(root) = root_opt {
                                        self.check_borrow_conflict_field(
                                            &root,
                                            field_opt.as_deref(),
                                            *is_m,
                                        );
                                        let resolved = self.resolve_borrow_source_field(
                                            &root,
                                            field_opt.as_deref(),
                                        );
                                        sources.extend(resolved);
                                    }
                                    if *is_m {
                                        any_mut = true;
                                    }
                                }
                                Expr::Ident(aid) => {
                                    if let Some((orig, is_m)) =
                                        self.var_borrow_sources.get(&aid.sym)
                                    {
                                        sources.extend(orig.clone());
                                        if *is_m {
                                            any_mut = true;
                                        }
                                    } else {
                                        sources.push((aid.sym.clone(), None));
                                    }
                                }
                                _ => {}
                            }
                        }
                        return (sources, any_mut, true);
                    }
                }
                (vec![], false, false)
            }
            Expr::Call(call) => {
                if let Expr::Member(mem) = &*call.callee {
                    if let Expr::Ident(obj_id) = &*mem.obj {
                        if let Some(type_name) = self.resolve_var_type_name(&obj_id.sym) {
                            if let Some((params, Some(ret_ty), recv_mode)) =
                                self.lookup_method(&type_name, &mem.prop.sym)
                            {
                                let non_recv_params: Vec<&Param> = params
                                    .iter()
                                    .filter(|p| {
                                        p.ident.sym != "this"
                                            && p.ident.sym != "_"
                                            && p.ident.sym != "self"
                                    })
                                    .collect();
                                match ret_ty {
                                    Type::BorrowType {
                                        is_mut,
                                        lifetimes,
                                        inner,
                                        ..
                                    } => {
                                        let is_slice_of_primitive = !is_mut
                                            && match &*inner {
                                                Type::Array(elem) => matches!(
                                                    &**elem,
                                                    Type::U8
                                                        | Type::I8
                                                        | Type::U16
                                                        | Type::I16
                                                        | Type::U32
                                                        | Type::I32
                                                        | Type::U64
                                                        | Type::I64
                                                        | Type::F32
                                                        | Type::F64
                                                        | Type::Bool
                                                        | Type::String
                                                ),
                                                Type::U8
                                                | Type::I8
                                                | Type::U16
                                                | Type::I16
                                                | Type::U32
                                                | Type::I32
                                                | Type::U64
                                                | Type::I64
                                                | Type::F32
                                                | Type::F64
                                                | Type::Bool
                                                | Type::String => true,
                                                _ => false,
                                            };
                                        let mut sources = Vec::new();
                                        // Tier 1: Method Return Lifetime Elision (default binds to receiver `_`/`this`)
                                        if !is_slice_of_primitive
                                            && (lifetimes.is_empty()
                                                || lifetimes
                                                    .iter()
                                                    .any(|l| l == "this" || l == "_"))
                                        {
                                            let field = self.find_method_borrowed_field(
                                                &type_name,
                                                &mem.prop.sym,
                                            );
                                            if obj_id.sym == "this" || obj_id.sym == "_" {
                                                sources.push(("this".to_string(), field.clone()));
                                                sources.push(("_".to_string(), field));
                                            } else if let Some((orig, _)) =
                                                self.var_borrow_sources.get(&obj_id.sym)
                                            {
                                                for (src_root, src_f) in orig {
                                                    let comb_f = match (src_f, &field) {
                                                        (Some(sf), Some(f)) => {
                                                            Some(format!("{}.{}", sf, f))
                                                        }
                                                        (Some(sf), None) => Some(sf.clone()),
                                                        (None, Some(f)) => Some(f.clone()),
                                                        (None, None) => None,
                                                    };
                                                    sources.push((src_root.clone(), comb_f));
                                                }
                                            } else {
                                                sources.push((obj_id.sym.clone(), field));
                                            }
                                        }
                                        // Tier 3: Explicit parameter binding on method (e.g. `: &other Tensor`)
                                        for lt_name in &lifetimes {
                                            if let Some(pos) = non_recv_params
                                                .iter()
                                                .position(|p| &p.ident.sym == lt_name)
                                            {
                                                if pos < call.args.len() {
                                                    if let Expr::Ident(arg_id) = &call.args[pos] {
                                                        if let Some((orig, _)) =
                                                            self.var_borrow_sources.get(&arg_id.sym)
                                                        {
                                                            sources.extend(orig.clone());
                                                        } else {
                                                            sources
                                                                .push((arg_id.sym.clone(), None));
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        return (sources, is_mut, false);
                                    }
                                    Type::Ref(cid) if self.ref_classes.contains(&cid.sym) => {
                                        let mut sources = Vec::new();
                                        if obj_id.sym == "this" || obj_id.sym == "_" {
                                            sources.push(("this".to_string(), None));
                                            sources.push(("_".to_string(), None));
                                        } else if let Some((orig, _)) =
                                            self.var_borrow_sources.get(&obj_id.sym)
                                        {
                                            sources.extend(orig.clone());
                                        } else {
                                            sources.push((obj_id.sym.clone(), None));
                                        }
                                        return (sources, recv_mode == ReceiverMode::Mut, true);
                                    }
                                    _ => {}
                                }
                            }
                        }
                    }
                    // Propagate borrow sources through known external/Zig slice-passthrough helpers
                    // (e.g. `std.mem.trim(u8, ref_raw, " \t\r\n")`, `std.fs.path.dirname(p)`).
                    // These helpers return a shared read-only view, never an exclusive mutable borrow.
                    if Self::is_slice_passthrough_member_call(&mem.prop.sym) {
                        let mut sources = Vec::new();
                        for arg in &call.args {
                            if let Expr::Ident(aid) = arg {
                                if !self.locals.contains_key(&aid.sym)
                                    && Self::is_builtin_type_name(&aid.sym)
                                {
                                    continue;
                                }
                            }
                            if matches!(arg, Expr::Lit(_)) {
                                continue;
                            }
                            let (sub, _, _) = self.extract_expr_borrow_info(arg);
                            sources.extend(sub);
                        }
                        if !sources.is_empty() {
                            return (sources, false, false);
                        }
                    }
                } else if let Expr::Ident(fid) = &*call.callee {
                    if fid.sym == "@fieldParentPtr"
                        || fid.sym == "@alignCast"
                        || fid.sym == "@ptrCast"
                    {
                        if let Some(last_arg) = call.args.last() {
                            return self.extract_expr_borrow_info(last_arg);
                        }
                    } else if fid.sym == "@as" {
                        if let Some(val_arg) = call.args.get(1) {
                            return self.extract_expr_borrow_info(val_arg);
                        }
                    }
                    // Check if `fid` is an omitted-receiver method call on current_class_name
                    if let Some(c_name) = &self.current_class_name {
                        if !self.locals.contains_key(&fid.sym) {
                            if let Some((_, Some(ret_ty), recv_mode)) =
                                self.lookup_method(c_name, &fid.sym)
                            {
                                match ret_ty {
                                    Type::BorrowType { is_mut, .. } => {
                                        let field =
                                            self.find_method_borrowed_field(c_name, &fid.sym);
                                        return (
                                            vec![
                                                ("this".to_string(), field.clone()),
                                                ("_".to_string(), field),
                                            ],
                                            is_mut,
                                            false,
                                        );
                                    }
                                    Type::Ref(cid) if self.ref_classes.contains(&cid.sym) => {
                                        return (
                                            vec![
                                                ("this".to_string(), None),
                                                ("_".to_string(), None),
                                            ],
                                            recv_mode == ReceiverMode::Mut,
                                            true,
                                        );
                                    }
                                    _ => {}
                                }
                            }
                        }
                    }
                    if let Some(sig) = self.fn_sigs.get(&fid.sym).cloned() {
                        let is_comptime_or_type_param = |p: &Param| {
                            p.is_comptime
                                || matches!(
                                    &p.ty,
                                    Type::Ref(id) if id.sym == "type" || id.sym == "anytype"
                                )
                        };
                        // Also check param modifiers (`mut` / `move`) at call site
                        for (idx, param) in sig.params.iter().enumerate() {
                            if is_comptime_or_type_param(param) {
                                continue;
                            }
                            if idx < call.args.len() {
                                if let Expr::Ident(arg_id) = &call.args[idx] {
                                    if param.is_mut {
                                        self.check_borrow_conflict(&arg_id.sym, true);
                                    } else if !param.is_move {
                                        self.check_borrow_conflict(&arg_id.sym, false);
                                    }
                                }
                            }
                        }
                        if let Some(ret_ty) = &sig.return_type {
                            let borrow_ret_info = if self.is_ffi_opaque_or_raw_ptr_borrow(ret_ty) {
                                None
                            } else {
                                match ret_ty {
                                    Type::BorrowType {
                                        is_mut, lifetimes, ..
                                    } => Some((*is_mut, lifetimes.as_slice())),
                                    Type::Optional(inner) | Type::ErrorUnion(inner) => {
                                        match &**inner {
                                            Type::BorrowType {
                                                is_mut, lifetimes, ..
                                            } => Some((*is_mut, lifetimes.as_slice())),
                                            _ => None,
                                        }
                                    }
                                    _ => None,
                                }
                            };
                            if let Some((is_mut, lifetimes)) = borrow_ret_info {
                                let mut sources = Vec::new();
                                if !lifetimes.is_empty() {
                                    // Tier 3: Explicit parameter name binding (&x T or &(x | y) T)
                                    for lt_name in lifetimes {
                                        if let Some(pos) =
                                            sig.params.iter().position(|p| &p.ident.sym == lt_name)
                                        {
                                            if pos < call.args.len() {
                                                self.collect_call_arg_borrow_sources(
                                                    &call.args[pos],
                                                    &sig.params[pos].ty,
                                                    ret_ty,
                                                    &mut sources,
                                                );
                                            }
                                        }
                                    }
                                } else if let Some(ret_param_indices) = {
                                    let mut visited = HashSet::new();
                                    self.find_fn_returned_borrow_params(&sig, 0, &mut visited)
                                } {
                                    // Exact intra-module return-borrow summary: only collect borrow
                                    // sources from parameters actually returned by the callee body
                                    // (eliminates false positives for allocator-returning functions,
                                    // global pool interners, and literal-returning enum mappers).
                                    for pos in ret_param_indices {
                                        if pos < sig.params.len() && pos < call.args.len() {
                                            let param = &sig.params[pos];
                                            if is_comptime_or_type_param(param)
                                                || Self::is_allocator_type(&param.ty)
                                                || self.is_enum_or_scalar_value_param(&param.ty)
                                            {
                                                continue;
                                            }
                                            self.collect_call_arg_borrow_sources(
                                                &call.args[pos],
                                                &param.ty,
                                                ret_ty,
                                                &mut sources,
                                            );
                                        }
                                    }
                                } else if sig.params.iter().any(|p| Self::is_allocator_type(&p.ty))
                                {
                                    // External/bodyless function taking an Allocator returns heap
                                    // memory rather than borrowing input slices.
                                } else {
                                    // If a function returns a read-only slice (`[]const T` / `string`)
                                    // and accepts a mutable output buffer slice (`[]T`) of the same
                                    // element type (e.g. `normalizePosix(path: []const u8, buf: []u8): []const u8`),
                                    // the returned slice comes from the output buffer rather than read-only inputs.
                                    let ret_immut_slice_elem: Option<&Type> = match match ret_ty {
                                        Type::Optional(inner) => inner.as_ref(),
                                        Type::ErrorUnion(ok_ty) => ok_ty.as_ref(),
                                        other => other,
                                    } {
                                        Type::String => Some(&Type::U8),
                                        Type::BorrowType {
                                            is_mut: false,
                                            inner,
                                            ..
                                        } => match inner.as_ref() {
                                            Type::Array(elem) => Some(elem.as_ref()),
                                            _ => None,
                                        },
                                        _ => None,
                                    };
                                    let has_matching_mut_out_slice =
                                        ret_immut_slice_elem.map_or(false, |ret_elem| {
                                            sig.params.iter().any(|p| match &p.ty {
                                                Type::Array(elem) => elem.as_ref() == ret_elem,
                                                Type::BorrowType {
                                                    is_mut: true,
                                                    inner,
                                                    ..
                                                } => matches!(
                                                    inner.as_ref(),
                                                    Type::Array(elem) if elem.as_ref() == ret_elem
                                                ),
                                                _ => false,
                                            })
                                        });
                                    // Tier 1 & Tier 2: Automatic Elision (single ref param) or Default Union (all object/ref params)
                                    for (pos, param) in sig.params.iter().enumerate() {
                                        if is_comptime_or_type_param(param)
                                            || Self::is_allocator_type(&param.ty)
                                            || self.is_enum_or_scalar_value_param(&param.ty)
                                        {
                                            continue;
                                        }
                                        if has_matching_mut_out_slice {
                                            let is_immut_slice_param = matches!(
                                                &param.ty,
                                                Type::String
                                            ) || matches!(
                                                &param.ty,
                                                Type::BorrowType {
                                                    is_mut: false,
                                                    inner,
                                                    ..
                                                } if matches!(inner.as_ref(), Type::Array(_))
                                            );
                                            if is_immut_slice_param {
                                                continue;
                                            }
                                        }
                                        let is_obj_param = matches!(
                                            param.ty,
                                            Type::Ref(_)
                                                | Type::BorrowType { .. }
                                                | Type::String
                                                | Type::Array(_)
                                        );
                                        if is_obj_param && pos < call.args.len() {
                                            self.collect_call_arg_borrow_sources(
                                                &call.args[pos],
                                                &param.ty,
                                                ret_ty,
                                                &mut sources,
                                            );
                                        }
                                    }
                                }
                                return (sources, is_mut, false);
                            }
                            if let Type::Ref(cid) = ret_ty {
                                if self.ref_classes.contains(&cid.sym) {
                                    let mut sources = Vec::new();
                                    for (pos, param) in sig.params.iter().enumerate() {
                                        if is_comptime_or_type_param(param) {
                                            continue;
                                        }
                                        if pos < call.args.len() {
                                            if let Expr::Ident(arg_id) = &call.args[pos] {
                                                if !self.locals.contains_key(&arg_id.sym)
                                                    && Self::is_builtin_type_name(&arg_id.sym)
                                                {
                                                    continue;
                                                }
                                                if let Some((orig, _)) =
                                                    self.var_borrow_sources.get(&arg_id.sym)
                                                {
                                                    sources.extend(orig.clone());
                                                } else {
                                                    sources.push((arg_id.sym.clone(), None));
                                                }
                                            }
                                        }
                                    }
                                    return (sources, false, true);
                                }
                            }
                        }
                    }
                }
                (vec![], false, false)
            }
            _ => (vec![], false, false),
        }
    }
}
