use super::super::*;
use crate::ast::*;

enum IterAdapter<'a> {
    Enumerate,
    Filter(&'a Expr),
    Map(&'a Expr),
    Rev,
    Skip(&'a Expr),
    Take(&'a Expr),
    Zip(&'a Expr),
}

enum IterTerminal<'a> {
    Fold(&'a Expr, &'a Expr),
    Any(&'a Expr),
    All(&'a Expr),
    Find(&'a Expr),
    Position(&'a Expr),
    Count,
    Sum,
    Min,
    Max,
    ForEach(&'a Expr),
}

impl Codegen {
    fn next_iter_id(&mut self) -> u32 {
        let id = self.tmp_counter;
        self.tmp_counter += 1;
        id
    }

    /// Lower a single statement inside an inlined iterator lambda block, rewriting
    /// `Stmt::Return` into `break :<label> <val>;` so zero-allocation inlining works
    /// with multi-statement blocks, early returns, and local variable captures.
    fn emit_inlined_stmt(&mut self, stmt: &Stmt, label: &str, out: &mut String) {
        match stmt {
            Stmt::Return(r) => {
                if let Some(arg) = &r.arg {
                    let val = self.generate_expr(arg);
                    out.push_str(&format!("break :{} {}; ", label, val));
                } else {
                    out.push_str(&format!("break :{} {{}}; ", label));
                }
            }
            Stmt::Block(blk) => {
                out.push_str("{ ");
                for s in &blk.body {
                    self.emit_inlined_stmt(s, label, out);
                }
                out.push_str("} ");
            }
            Stmt::If(if_stmt) => {
                let cond = self.generate_expr(&if_stmt.test);
                if let Some(cap) = &if_stmt.capture {
                    let ptr_prefix = if if_stmt.is_ptr_capture { "*" } else { "" };
                    out.push_str(&format!(
                        "if ({}) |{}{}| {{ ",
                        cond, ptr_prefix, cap.sym
                    ));
                } else {
                    out.push_str(&format!("if ({}) {{ ", cond));
                }
                self.emit_inlined_stmt(&if_stmt.cons, label, out);
                out.push_str("} ");
                if let Some(alt) = &if_stmt.alt {
                    out.push_str("else { ");
                    self.emit_inlined_stmt(alt, label, out);
                    out.push_str("} ");
                }
            }
            Stmt::Var(v) => {
                let kw = if v.kind == VarDeclKind::Const {
                    "const"
                } else {
                    "var"
                };
                if let Pattern::Ident(id) = &v.pat {
                    let ty_ann = v
                        .ty
                        .as_ref()
                        .map(|t| format!(": {}", self.map_type(t)))
                        .unwrap_or_default();
                    let init_str = v
                        .init
                        .as_ref()
                        .map(|e| self.generate_expr(e))
                        .unwrap_or_else(|| "undefined".to_string());
                    out.push_str(&format!(
                        "{} {}{} = {}; ",
                        kw,
                        Self::escape_zig_ident(&id.sym),
                        ty_ann,
                        init_str
                    ));
                }
            }
            Stmt::Expr(e) => {
                let code = self.generate_expr(e);
                match e {
                    Expr::Bin(b) if matches!(b.op, BinaryOp::Assign) => {
                        out.push_str(&format!("{}; ", code));
                    }
                    _ => {
                        out.push_str(&format!("_ = {}; ", code));
                    }
                }
            }
            _ => {
                let saved = std::mem::take(&mut self.output);
                self.generate_stmt(stmt);
                let chunk = std::mem::replace(&mut self.output, saved);
                out.push_str(&chunk);
                out.push(' ');
            }
        }
    }

    fn emit_iter_fn_call(&mut self, fn_expr: &Expr, args: &[String]) -> String {
        if let Expr::Arrow(arrow) = fn_expr {
            let fn_id = self.next_iter_id();
            let label = format!("__cp_ifn_{}", fn_id);
            let mut body = format!("({}: {{ ", label);
            for (idx, pat) in arrow.params.iter().enumerate() {
                if let Some(arg_expr) = args.get(idx) {
                    match pat {
                        Pattern::Ident(id) => {
                            if id.sym == "_" {
                                body.push_str(&format!("_ = {}; ", arg_expr));
                            } else {
                                body.push_str(&format!(
                                    "const {} = {}; ",
                                    Self::escape_zig_ident(&id.sym),
                                    arg_expr
                                ));
                            }
                        }
                        _ => {
                            body.push_str(&format!("_ = {}; ", arg_expr));
                        }
                    }
                }
            }
            match &*arrow.body {
                ArrowBody::Expr(e) => {
                    let val = self.generate_expr(e);
                    body.push_str(&format!("break :{} {}; ", label, val));
                }
                ArrowBody::Block(blk) => {
                    for s in &blk.body {
                        self.emit_inlined_stmt(s, &label, &mut body);
                    }
                    if !matches!(blk.body.last(), Some(Stmt::Return(_))) {
                        body.push_str(&format!("break :{} {{}}; ", label));
                    }
                }
            }
            body.push_str("})");
            body
        } else {
            let callee = self.generate_expr(fn_expr);
            format!("{}({})", callee, args.join(", "))
        }
    }

    fn normalize_slice_expr(&mut self, expr: &Expr, src_var: &str, sl_var: &str, is_mut: bool) -> String {
        let mut target = expr;
        // Allow `.zip(other.iter())` or `.zip(other)` seamlessly.
        if let Expr::Call(c) = expr {
            if c.args.is_empty() {
                if let Expr::Member(m) = &*c.callee {
                    if m.prop.sym == "iter" || m.prop.sym == "iterMut" {
                        target = &m.obj;
                    }
                }
            }
        }
        let base_code = self.generate_expr(target);
        if is_mut {
            format!(
                "var {src} = {base}; const {sl} = if (comptime @typeInfo(@TypeOf({src})) == .@\"struct\" and @hasField(@TypeOf({src}), \"items\")) {src}.items else if (comptime @typeInfo(@TypeOf({src})) == .array) {src}[0..] else {src}; ",
                src = src_var,
                base = base_code,
                sl = sl_var
            )
        } else {
            format!(
                "const {src} = {base}; const {sl} = if (comptime @typeInfo(@TypeOf({src})) == .@\"struct\" and @hasField(@TypeOf({src}), \"items\")) {src}.items else if (comptime @typeInfo(@TypeOf({src})) == .array) {src}[0..] else {src}; ",
                src = src_var,
                base = base_code,
                sl = sl_var
            )
        }
    }

    /// Detect and fuse a zero-cost Rust-style iterator chain rooted at `<slice>.iter()` or `<slice>.iterMut()`.
    pub(crate) fn try_generate_iter_chain(&mut self, call: &CallExpr) -> Option<String> {
        let term_mem = match &*call.callee {
            Expr::Member(m) => m,
            _ => return None,
        };
        let terminal = match (term_mem.prop.sym.as_str(), call.args.len()) {
            ("fold", 2) => IterTerminal::Fold(&call.args[0], &call.args[1]),
            ("any", 1) => IterTerminal::Any(&call.args[0]),
            ("all", 1) => IterTerminal::All(&call.args[0]),
            ("find", 1) => IterTerminal::Find(&call.args[0]),
            ("position", 1) => IterTerminal::Position(&call.args[0]),
            ("count", 0) => IterTerminal::Count,
            ("sum", 0) => IterTerminal::Sum,
            ("min", 0) => IterTerminal::Min,
            ("max", 0) => IterTerminal::Max,
            ("forEach", 1) => IterTerminal::ForEach(&call.args[0]),
            _ => return None,
        };

        let mut adapters: Vec<IterAdapter<'_>> = Vec::new();
        let mut cursor: &Expr = &term_mem.obj;
        let (base_expr, is_mut) = loop {
            match cursor {
                Expr::Call(c) => {
                    let m = match &*c.callee {
                        Expr::Member(m) => m,
                        _ => return None,
                    };
                    match (m.prop.sym.as_str(), c.args.len()) {
                        ("iter", 0) => break (&*m.obj, false),
                        ("iterMut", 0) => break (&*m.obj, true),
                        ("enumerate", 0) => adapters.push(IterAdapter::Enumerate),
                        ("filter", 1) => adapters.push(IterAdapter::Filter(&c.args[0])),
                        ("map", 1) => adapters.push(IterAdapter::Map(&c.args[0])),
                        ("rev", 0) => adapters.push(IterAdapter::Rev),
                        ("skip", 1) => adapters.push(IterAdapter::Skip(&c.args[0])),
                        ("take", 1) => adapters.push(IterAdapter::Take(&c.args[0])),
                        ("zip", 1) => adapters.push(IterAdapter::Zip(&c.args[0])),
                        _ => return None,
                    }
                    cursor = &m.obj;
                }
                _ => return None,
            }
        };
        adapters.reverse();

        let id = self.next_iter_id();
        let lbl = format!("__cp_it_{}", id);
        let src_var = format!("__cp_src_{}", id);
        let sl_var = format!("__cp_sl_{}", id);
        let idx_var = format!("__cp_i_{}", id);

        let rev_count = adapters
            .iter()
            .filter(|a| matches!(a, IterAdapter::Rev))
            .count();
        let is_rev = (rev_count % 2) == 1;

        let mut out = format!("({}: {{ ", lbl);
        out.push_str(&self.normalize_slice_expr(base_expr, &src_var, &sl_var, is_mut));

        // Pre-loop state for adapters (enumerate / skip / take / zip).
        let mut adapter_states: Vec<Option<String>> = Vec::with_capacity(adapters.len());
        for (k, ad) in adapters.iter().enumerate() {
            match ad {
                IterAdapter::Enumerate => {
                    let ev = format!("__cp_en_{}_{}", id, k);
                    out.push_str(&format!("var {}: usize = 0; ", ev));
                    adapter_states.push(Some(ev));
                }
                IterAdapter::Skip(n_expr) => {
                    let sv = format!("__cp_sk_{}_{}", id, k);
                    let lim = format!("__cp_skl_{}_{}", id, k);
                    let n_code = self.generate_expr(n_expr);
                    out.push_str(&format!(
                        "var {}: usize = 0; const {}: usize = @intCast({}); ",
                        sv, lim, n_code
                    ));
                    adapter_states.push(Some(sv));
                }
                IterAdapter::Take(n_expr) => {
                    let tv = format!("__cp_tk_{}_{}", id, k);
                    let lim = format!("__cp_tkl_{}_{}", id, k);
                    let n_code = self.generate_expr(n_expr);
                    out.push_str(&format!(
                        "var {}: usize = 0; const {}: usize = @intCast({}); ",
                        tv, lim, n_code
                    ));
                    adapter_states.push(Some(tv));
                }
                IterAdapter::Zip(other_expr) => {
                    let zsrc = format!("__cp_zsrc_{}_{}", id, k);
                    let zsl = format!("__cp_zsl_{}_{}", id, k);
                    let zi = format!("__cp_zi_{}_{}", id, k);
                    out.push_str(&self.normalize_slice_expr(other_expr, &zsrc, &zsl, false));
                    out.push_str(&format!("var {}: usize = 0; ", zi));
                    adapter_states.push(Some(zsl));
                }
                _ => adapter_states.push(None),
            }
        }

        // Comptime element type probe for sum / min / max (works even on empty slices & after .map()).
        let needs_elem_type = matches!(
            terminal,
            IterTerminal::Sum | IterTerminal::Min | IterTerminal::Max
        );
        let elem_ty_var = format!("__cp_ElemT_{}", id);
        if needs_elem_type {
            let probe_lbl = format!("__cp_probe_{}", id);
            let mut probe = format!("const {} = @TypeOf({}: {{ ", elem_ty_var, probe_lbl);
            let mut pv = format!("__cp_pv0_{}", id);
            if is_mut {
                probe.push_str(&format!(
                    "var __cp_z0_{} = std.mem.zeroes(std.meta.Elem(@TypeOf({}))); const {} = &__cp_z0_{}; ",
                    id, sl_var, pv, id
                ));
            } else {
                probe.push_str(&format!(
                    "const {} = std.mem.zeroes(std.meta.Elem(@TypeOf({}))); ",
                    pv, sl_var
                ));
            }
            for (k, ad) in adapters.iter().enumerate() {
                let next_pv = format!("__cp_pv{}_{}", k + 1, id);
                match ad {
                    IterAdapter::Enumerate => {
                        probe.push_str(&format!(
                            "const {} = .{{ .index = @as(usize, 0), .value = {} }}; ",
                            next_pv, pv
                        ));
                        pv = next_pv;
                    }
                    IterAdapter::Map(f_expr) => {
                        let mapped = self.emit_iter_fn_call(f_expr, &[pv.clone()]);
                        probe.push_str(&format!("const {} = {}; ", next_pv, mapped));
                        pv = next_pv;
                    }
                    IterAdapter::Zip(_) => {
                        let zsl = adapter_states[k].as_ref().unwrap();
                        probe.push_str(&format!(
                            "const {} = .{{ .first = {}, .second = std.mem.zeroes(std.meta.Elem(@TypeOf({}))) }}; ",
                            next_pv, pv, zsl
                        ));
                        pv = next_pv;
                    }
                    _ => {}
                }
            }
            probe.push_str(&format!("break :{} {}; }}); ", probe_lbl, pv));
            out.push_str(&probe);
        }

        // Pre-loop accumulator for terminal.
        let acc_var = format!("__cp_acc_{}", id);
        match terminal {
            IterTerminal::Fold(init_expr, _) => {
                let init_code = self.generate_expr(init_expr);
                out.push_str(&format!("var {} = {}; ", acc_var, init_code));
            }
            IterTerminal::Any(_) => {
                out.push_str(&format!("var {}: bool = false; ", acc_var));
            }
            IterTerminal::All(_) => {
                out.push_str(&format!("var {}: bool = true; ", acc_var));
            }
            IterTerminal::Position(_) => {
                out.push_str(&format!("var {}: usize = 0; ", acc_var));
            }
            IterTerminal::Count => {
                out.push_str(&format!("var {}: usize = 0; ", acc_var));
            }
            IterTerminal::Sum => {
                out.push_str(&format!("var {}: {} = 0; ", acc_var, elem_ty_var));
            }
            IterTerminal::Min | IterTerminal::Max => {
                out.push_str(&format!("var {}: ?{} = null; ", acc_var, elem_ty_var));
            }
            IterTerminal::Find(_) | IterTerminal::ForEach(_) => {}
        }

        // Loop header (forward or reverse).
        if is_rev {
            out.push_str(&format!(
                "var {}: usize = {}.len; while ({} > 0) {{ {} -= 1; ",
                idx_var, sl_var, idx_var, idx_var
            ));
        } else {
            out.push_str(&format!(
                "var {}: usize = 0; while ({} < {}.len) : ({} += 1) {{ ",
                idx_var, idx_var, sl_var, idx_var
            ));
        }

        // Initial element binding.
        let mut cur_val = format!("__cp_v0_{}", id);
        if is_mut {
            out.push_str(&format!("const {} = &{}[{}]; ", cur_val, sl_var, idx_var));
        } else {
            out.push_str(&format!("const {} = {}[{}]; ", cur_val, sl_var, idx_var));
        }

        // Adapter pipeline inside fused loop.
        for (k, ad) in adapters.iter().enumerate() {
            let next_val = format!("__cp_v{}_{}", k + 1, id);
            match ad {
                IterAdapter::Enumerate => {
                    let ev = adapter_states[k].as_ref().unwrap();
                    out.push_str(&format!(
                        "const {} = .{{ .index = {}, .value = {} }}; {} += 1; ",
                        next_val, ev, cur_val, ev
                    ));
                    cur_val = next_val;
                }
                IterAdapter::Filter(pred) => {
                    let cond = self.emit_iter_fn_call(pred, &[cur_val.clone()]);
                    out.push_str(&format!("if (!({})) continue; ", cond));
                }
                IterAdapter::Map(f_expr) => {
                    let mapped = self.emit_iter_fn_call(f_expr, &[cur_val.clone()]);
                    out.push_str(&format!("const {} = {}; ", next_val, mapped));
                    cur_val = next_val;
                }
                IterAdapter::Skip(_) => {
                    let sv = adapter_states[k].as_ref().unwrap();
                    let lim = format!("__cp_skl_{}_{}", id, k);
                    out.push_str(&format!(
                        "if ({} < {}) {{ {} += 1; continue; }} ",
                        sv, lim, sv
                    ));
                }
                IterAdapter::Take(_) => {
                    let tv = adapter_states[k].as_ref().unwrap();
                    let lim = format!("__cp_tkl_{}_{}", id, k);
                    out.push_str(&format!(
                        "if ({} >= {}) break; {} += 1; ",
                        tv, lim, tv
                    ));
                }
                IterAdapter::Zip(_) => {
                    let zsl = adapter_states[k].as_ref().unwrap();
                    let zi = format!("__cp_zi_{}_{}", id, k);
                    out.push_str(&format!(
                        "if ({} >= {}.len) break; const {} = .{{ .first = {}, .second = {}[{}] }}; {} += 1; ",
                        zi, zsl, next_val, cur_val, zsl, zi, zi
                    ));
                    cur_val = next_val;
                }
                IterAdapter::Rev => {}
            }
        }

        // Terminal consumer inside loop.
        match terminal {
            IterTerminal::Fold(_, f_expr) => {
                let next_acc = self.emit_iter_fn_call(f_expr, &[acc_var.clone(), cur_val.clone()]);
                out.push_str(&format!("{} = {}; ", acc_var, next_acc));
            }
            IterTerminal::Any(pred) => {
                let cond = self.emit_iter_fn_call(pred, &[cur_val.clone()]);
                out.push_str(&format!("if ({}) {{ {} = true; break; }} ", cond, acc_var));
            }
            IterTerminal::All(pred) => {
                let cond = self.emit_iter_fn_call(pred, &[cur_val.clone()]);
                out.push_str(&format!("if (!({})) {{ {} = false; break; }} ", cond, acc_var));
            }
            IterTerminal::Find(pred) => {
                let cond = self.emit_iter_fn_call(pred, &[cur_val.clone()]);
                out.push_str(&format!(
                    "if ({}) break :{} @as(?@TypeOf({}), {}); ",
                    cond, lbl, cur_val, cur_val
                ));
            }
            IterTerminal::Position(pred) => {
                let cond = self.emit_iter_fn_call(pred, &[cur_val.clone()]);
                out.push_str(&format!(
                    "if ({}) break :{} @as(?usize, {}); {} += 1; ",
                    cond, lbl, acc_var, acc_var
                ));
            }
            IterTerminal::Count => {
                out.push_str(&format!("_ = {}; {} += 1; ", cur_val, acc_var));
            }
            IterTerminal::Sum => {
                out.push_str(&format!("{} += {}; ", acc_var, cur_val));
            }
            IterTerminal::Min => {
                out.push_str(&format!(
                    "if ({} == null or {} < {}.?) {} = {}; ",
                    acc_var, cur_val, acc_var, acc_var, cur_val
                ));
            }
            IterTerminal::Max => {
                out.push_str(&format!(
                    "if ({} == null or {} > {}.?) {} = {}; ",
                    acc_var, cur_val, acc_var, acc_var, cur_val
                ));
            }
            IterTerminal::ForEach(f_expr) => {
                let step = self.emit_iter_fn_call(f_expr, &[cur_val.clone()]);
                out.push_str(&format!("_ = {}; ", step));
            }
        }

        // Loop close + block result.
        out.push_str("} ");
        match terminal {
            IterTerminal::Find(_) => out.push_str(&format!("break :{} null; ", lbl)),
            IterTerminal::Position(_) => out.push_str(&format!("break :{} @as(?usize, null); ", lbl)),
            IterTerminal::ForEach(_) => out.push_str(&format!("break :{} {{}}; ", lbl)),
            _ => out.push_str(&format!("break :{} {}; ", lbl, acc_var)),
        }
        out.push_str("})");
        Some(out)
    }
}
