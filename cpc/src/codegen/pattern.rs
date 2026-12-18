use super::*;
use crate::Span;
use std::collections::HashSet;

impl Codegen {
    pub(crate) fn extract_or_enum_capture(pats: &[Pattern]) -> Option<Option<&Ident>> {
        if pats.is_empty() {
            return None;
        }
        let mut caps: Vec<Option<&Ident>> = Vec::with_capacity(pats.len());
        for p in pats {
            match p {
                Pattern::Enum(ep) if ep.fields.is_none() => match &ep.tuple_pats {
                    None => caps.push(None),
                    Some(tp) if tp.len() == 1 => {
                        if let Pattern::Ident(id) = &tp[0] {
                            caps.push(Some(id));
                        } else {
                            return None;
                        }
                    }
                    _ => return None,
                },
                _ => return None,
            }
        }
        if caps.iter().all(|c| c.is_none()) {
            return Some(None);
        }
        // `.a, .b v =>` parses as `[Enum(.a, None), Enum(.b, Some([Ident(v)]))]`
        if let Some(Some(last_id)) = caps.last().copied() {
            if caps[..caps.len() - 1].iter().all(|c| c.is_none()) {
                return Some(Some(last_id));
            }
            if caps
                .iter()
                .all(|c| matches!(c, Some(id) if id.sym == last_id.sym))
            {
                return Some(Some(last_id));
            }
        }
        None
    }

    pub fn is_simple_literal_switch(m: &MatchExpr) -> bool {
        if m.arms.is_empty() {
            return false;
        }
        for arm in &m.arms {
            if arm.guard.is_some() {
                return false;
            }
            match &arm.pat {
                Pattern::Lit(_)
                | Pattern::Wildcard
                | Pattern::Range { .. }
                | Pattern::Expr(_)
                | Pattern::Type(_) => {}
                Pattern::Ident(_) => {}
                Pattern::Enum(ep)
                    if ep.fields.is_none()
                        && (ep.tuple_pats.is_none()
                            || ep.tuple_pats.as_ref().map_or(false, |p| {
                                p.len() == 1 && matches!(&p[0], Pattern::Ident(_))
                            })) => {}
                Pattern::Or(pats) => {
                    if Self::extract_or_enum_capture(pats).is_none()
                        && !pats.iter().all(|p| {
                            matches!(
                                p,
                                Pattern::Lit(_)
                                    | Pattern::Range { .. }
                                    | Pattern::Expr(_)
                                    | Pattern::Type(_)
                                    | Pattern::Ident(_)
                                    | Pattern::Enum(crate::ast::EnumPattern {
                                        fields: None,
                                        tuple_pats: None,
                                        ..
                                    })
                            )
                        })
                    {
                        return false;
                    }
                }
                _ => return false,
            }
        }
        true
    }

    pub(crate) fn collect_err_variants_for_type(&self, err_ty: &ErrorType) -> Vec<String> {
        let mut out = Vec::new();
        match err_ty {
            ErrorType::Named(id) => {
                if let Some(en) = self.enum_defs.get(&id.sym) {
                    for v in &en.variants {
                        out.push(v.ident.sym.clone());
                    }
                } else if let Some(es) = self.error_sets.get(&id.sym) {
                    for v in es {
                        out.push(v.sym.clone());
                    }
                }
            }
            ErrorType::AnonSet(ids) => {
                for id in ids {
                    out.push(id.sym.clone());
                }
            }
            ErrorType::Union(ids) => {
                for id in ids {
                    if id.sym.starts_with("error{") && id.sym.ends_with('}') {
                        let inner = &id.sym[6..id.sym.len() - 1];
                        for item in inner.split(',') {
                            let item = item.trim().to_string();
                            if !item.is_empty() && !out.contains(&item) {
                                out.push(item);
                            }
                        }
                    } else {
                        let sub = self.collect_err_variants_for_type(&ErrorType::Named(id.clone()));
                        for s in sub {
                            if !out.contains(&s) {
                                out.push(s);
                            }
                        }
                    }
                }
            }
            _ => {}
        }
        out
    }

    pub(crate) fn collect_covered_err_variants(
        pat: &Pattern,
        known_variants: &[String],
        covered: &mut HashSet<String>,
        has_err_catchall: &mut bool,
    ) {
        match pat {
            Pattern::Wildcard => {
                *has_err_catchall = true;
            }
            Pattern::Ident(id) => {
                if known_variants.contains(&id.sym) {
                    covered.insert(id.sym.clone());
                } else {
                    *has_err_catchall = true;
                }
            }
            Pattern::Enum(ep) => {
                if ep.variant_name.sym.is_empty() {
                    *has_err_catchall = true;
                } else {
                    covered.insert(ep.variant_name.sym.clone());
                }
            }
            Pattern::Tuple(_) | Pattern::Object(_) => {
                *has_err_catchall = true;
            }
            Pattern::Or(pats) => {
                for p in pats {
                    Self::collect_covered_err_variants(
                        p,
                        known_variants,
                        covered,
                        has_err_catchall,
                    );
                }
            }
            Pattern::Binding { subpat, .. } => {
                Self::collect_covered_err_variants(
                    subpat,
                    known_variants,
                    covered,
                    has_err_catchall,
                );
            }
            Pattern::TypeMatch { .. } => {
                *has_err_catchall = true;
            }
            _ => {}
        }
    }

    pub(crate) fn check_switch_exhaustiveness(&self, m: &MatchExpr, disc_cp_ty: Option<&Type>) {
        if self.is_lib_mode {
            return;
        }
        let has_global_wildcard = m
            .arms
            .iter()
            .any(|a| a.guard.is_none() && matches!(a.pat, Pattern::Wildcard));
        if has_global_wildcard {
            return;
        }
        if let Some(ty) = disc_cp_ty {
            match ty {
                Type::ResultType { ok, err } => {
                    let is_opt = matches!(&**ok, Type::Optional(_));
                    let mut has_ok_catchall = false;
                    let mut has_null = false;
                    let mut has_err_catchall = false;
                    let required_err_variants = self.collect_err_variants_for_type(err);
                    let mut covered_err_variants = HashSet::new();

                    for arm in &m.arms {
                        if arm.guard.is_some() {
                            continue;
                        }
                        match &arm.pat {
                            Pattern::Wildcard => {
                                return;
                            }
                            Pattern::Null => {
                                has_null = true;
                            }
                            Pattern::Err(inner_pat) => {
                                Self::collect_covered_err_variants(
                                    inner_pat,
                                    &required_err_variants,
                                    &mut covered_err_variants,
                                    &mut has_err_catchall,
                                );
                            }
                            Pattern::Enum(ep)
                                if required_err_variants.contains(&ep.variant_name.sym)
                                    || ep.enum_name.sym == "err"
                                    || ep.enum_name.sym == "error" =>
                            {
                                covered_err_variants.insert(ep.variant_name.sym.clone());
                            }
                            Pattern::Ident(_) => {
                                has_ok_catchall = true;
                            }
                            Pattern::Or(pats) => {
                                for p in pats {
                                    match p {
                                        Pattern::Null => has_null = true,
                                        Pattern::Err(ip) => Self::collect_covered_err_variants(
                                            ip,
                                            &required_err_variants,
                                            &mut covered_err_variants,
                                            &mut has_err_catchall,
                                        ),
                                        Pattern::Enum(ep)
                                            if required_err_variants
                                                .contains(&ep.variant_name.sym)
                                                || ep.enum_name.sym == "err"
                                                || ep.enum_name.sym == "error" =>
                                        {
                                            covered_err_variants
                                                .insert(ep.variant_name.sym.clone());
                                        }
                                        Pattern::Ident(_) => has_ok_catchall = true,
                                        _ => {}
                                    }
                                }
                            }
                            _ => {}
                        }
                    }

                    if is_opt && !has_null {
                        panic!(
                            "CP Compile Error: Non-exhaustive switch on '?T ! E': missing 'null' branch (or '*' wildcard)"
                        );
                    }
                    if !has_err_catchall {
                        if required_err_variants.is_empty() {
                            panic!(
                                "CP Compile Error: Non-exhaustive switch on 'T ! E': missing 'Err(e)' branch (or '*' wildcard)"
                            );
                        }
                        let missing: Vec<String> = required_err_variants
                            .into_iter()
                            .filter(|v| !covered_err_variants.contains(v))
                            .collect();
                        if !missing.is_empty() {
                            panic!(
                                "CP Compile Error: Non-exhaustive switch: missing error variant(s): {}",
                                missing.join(", ")
                            );
                        }
                    }
                    if !has_ok_catchall && **ok != Type::Void {
                        // Also allow exhaustive enum/bool on ok if covered, otherwise require ok branch
                        let has_any_ok_arm = m.arms.iter().any(|a| {
                            !matches!(a.pat, Pattern::Null | Pattern::Err(_) | Pattern::Wildcard)
                        });
                        if !has_any_ok_arm {
                            panic!(
                                "CP Compile Error: Non-exhaustive switch on 'T ! E': missing success branch"
                            );
                        }
                    }
                }
                Type::Optional(_) => {
                    let has_null = m
                        .arms
                        .iter()
                        .any(|a| a.guard.is_none() && matches!(a.pat, Pattern::Null));
                    if !has_null {
                        panic!(
                            "CP Compile Error: Non-exhaustive switch on optional '?T': missing 'null' branch (or '*' wildcard)"
                        );
                    }
                }
                Type::Ref(ename) => {
                    let mut candidate_sets: Vec<Vec<String>> = Vec::new();
                    if let Some(all_defs) = self.enum_def_variants_all.get(&ename.sym) {
                        for vlist in all_defs {
                            if !vlist.is_empty() {
                                candidate_sets.push(vlist.clone());
                            }
                        }
                    }
                    if candidate_sets.is_empty() {
                        let mut req_variants = Vec::new();
                        if let Some(en) = self.enum_defs.get(&ename.sym) {
                            for v in &en.variants {
                                req_variants.push(v.ident.sym.clone());
                            }
                        } else if let Some(es) = self.error_sets.get(&ename.sym) {
                            for v in es {
                                req_variants.push(v.sym.clone());
                            }
                        }
                        if !req_variants.is_empty() {
                            candidate_sets.push(req_variants);
                        }
                    }
                    if !candidate_sets.is_empty() {
                        let mut any_satisfied = false;
                        let mut last_missing: Vec<String> = Vec::new();
                        for req_variants in candidate_sets {
                            let mut covered = HashSet::new();
                            let mut has_catchall = false;
                            for arm in &m.arms {
                                if arm.guard.is_some() {
                                    continue;
                                }
                                Self::collect_covered_err_variants(
                                    &arm.pat,
                                    &req_variants,
                                    &mut covered,
                                    &mut has_catchall,
                                );
                            }
                            if has_catchall {
                                any_satisfied = true;
                                break;
                            }
                            let missing: Vec<String> = req_variants
                                .into_iter()
                                .filter(|v| !covered.contains(v))
                                .collect();
                            if missing.is_empty() {
                                any_satisfied = true;
                                break;
                            }
                            last_missing = missing;
                        }
                        if !any_satisfied && !last_missing.is_empty() {
                            panic!(
                                "CP Compile Error: Non-exhaustive switch on enum '{}': missing variant(s): {}",
                                ename.sym,
                                last_missing.join(", ")
                            );
                        }
                    }
                }
                _ => {}
            }
        }
    }

    pub fn escape_zig_string(s: &str) -> String {
        let mut out = String::new();
        let chars: Vec<char> = s.chars().collect();
        let mut i = 0;
        while i < chars.len() {
            if chars[i] == '\\' && i + 1 < chars.len() && chars[i + 1] == '\\' {
                out.push('\\');
                out.push('\\');
                i += 2;
            } else if chars[i] == '\\' && i + 1 < chars.len() && chars[i + 1] == '\"' {
                out.push('\\');
                out.push('\"');
                i += 2;
            } else if chars[i] == '\\'
                && i + 5 < chars.len()
                && chars[i + 1] == 'u'
                && chars[i + 2] != '{'
                && chars[i + 2..i + 6].iter().all(|c| c.is_ascii_hexdigit())
            {
                out.push_str("\\u{");
                for &hc in &chars[i + 2..i + 6] {
                    out.push(hc);
                }
                out.push('}');
                i += 6;
            } else if chars[i] == '\\'
                && i + 1 < chars.len()
                && (!matches!(
                    chars[i + 1],
                    'n' | 'r' | 't' | '\\' | '\'' | '\"' | 'x' | 'u'
                ) || (chars[i + 1] == 'x'
                    && (i + 3 >= chars.len()
                        || !chars[i + 2].is_ascii_hexdigit()
                        || !chars[i + 3].is_ascii_hexdigit()))
                    || (chars[i + 1] == 'u' && (i + 2 >= chars.len() || chars[i + 2] != '{')))
            {
                out.push('\\');
                out.push('\\');
                out.push(chars[i + 1]);
                i += 2;
            } else if chars[i] == '\"' {
                out.push('\\');
                out.push('\"');
                i += 1;
            } else if chars[i] == '\n' {
                out.push_str("\\n");
                i += 1;
            } else if chars[i] == '\r' {
                out.push_str("\\r");
                i += 1;
            } else if chars[i] == '\t' {
                out.push_str("\\t");
                i += 1;
            } else {
                out.push(chars[i]);
                i += 1;
            }
        }
        out
    }

    pub fn escape_zig_fmt_string(s: &str) -> String {
        let mut out = String::new();
        let chars: Vec<char> = s.chars().collect();
        let mut i = 0;
        while i < chars.len() {
            if chars[i] == '{' {
                out.push_str("{{");
                i += 1;
            } else if chars[i] == '}' {
                out.push_str("}}");
                i += 1;
            } else if chars[i] == '\\' && i + 1 < chars.len() && chars[i + 1] == '\\' {
                out.push('\\');
                out.push('\\');
                i += 2;
            } else if chars[i] == '\\' && i + 1 < chars.len() && chars[i + 1] == '\"' {
                out.push('\\');
                out.push('\"');
                i += 2;
            } else if chars[i] == '\\'
                && i + 5 < chars.len()
                && chars[i + 1] == 'u'
                && chars[i + 2] != '{'
                && chars[i + 2..i + 6].iter().all(|c| c.is_ascii_hexdigit())
            {
                out.push_str("\\u{");
                for &hc in &chars[i + 2..i + 6] {
                    out.push(hc);
                }
                out.push('}');
                i += 6;
            } else if chars[i] == '\n' {
                out.push_str("\\n");
                i += 1;
            } else if chars[i] == '\r' {
                out.push_str("\\r");
                i += 1;
            } else if chars[i] == '\t' {
                out.push_str("\\t");
                i += 1;
            } else if chars[i] == '\\'
                && i + 1 < chars.len()
                && (!matches!(
                    chars[i + 1],
                    'n' | 'r' | 't' | '\\' | '\'' | '\"' | 'x' | 'u'
                ) || (chars[i + 1] == 'x'
                    && (i + 3 >= chars.len()
                        || !chars[i + 2].is_ascii_hexdigit()
                        || !chars[i + 3].is_ascii_hexdigit()))
                    || (chars[i + 1] == 'u' && (i + 2 >= chars.len() || chars[i + 2] != '{')))
            {
                out.push('\\');
                out.push('\\');
                out.push(chars[i + 1]);
                i += 2;
            } else if chars[i] == '\"' {
                out.push('\\');
                out.push('\"');
                i += 1;
            } else if chars[i] == '\n' {
                out.push_str("\\n");
                i += 1;
            } else if chars[i] == '\r' {
                out.push_str("\\r");
                i += 1;
            } else {
                out.push(chars[i]);
                i += 1;
            }
        }
        out
    }

    pub(crate) fn generate_pipeline(&mut self, left: &Expr, right: &Expr) -> String {
        let pipe_id = self.lambda_counter;
        self.lambda_counter += 1;
        let pipe_var = format!("__pipe_{}", pipe_id);
        let l_code = self.generate_expr(left);
        let left_ty = self.infer_cp_type(left);
        if let Some(ref ty) = left_ty {
            self.var_cp_types.insert(pipe_var.clone(), ty.clone());
        }
        let transformed_rhs = transform_pipeline_rhs(right, &pipe_var);
        let r_code = self.generate_expr(&transformed_rhs);
        if left_ty.is_some() {
            self.var_cp_types.remove(&pipe_var);
        }
        format!(
            "(blk_p_{id}: {{ const {var} = {l_code}; break :blk_p_{id} {r_code}; }})",
            id = pipe_id,
            var = pipe_var,
            l_code = l_code,
            r_code = r_code
        )
    }

    pub(crate) fn generate_pattern_match(
        &mut self,
        val_expr: &str,
        known_variants: &[String],
        pat: &Pattern,
        bound_types: &mut Vec<(String, Type)>,
        val_cp_ty: Option<&Type>,
    ) -> (String, String) {
        match pat {
            Pattern::Wildcard => ("true".to_string(), String::new()),
            Pattern::Null => (format!("cp_is_null_val({})", val_expr), String::new()),
            Pattern::Lit(Lit::Int(v)) => {
                if let Some(Type::Ref(id)) = val_cp_ty {
                    if id.sym == "Err" || id.sym == "Error" {
                        return (format!("({}.code == {})", val_expr, v), String::new());
                    }
                }
                (format!("cp_eq({}, {})", val_expr, v), String::new())
            }
            Pattern::Lit(Lit::Float(f)) => (format!("cp_eq({}, {})", val_expr, f), String::new()),
            Pattern::Lit(Lit::Bool(b)) => (format!("cp_eq({}, {})", val_expr, b), String::new()),
            Pattern::Lit(Lit::Str(s)) => {
                if let Some(Type::Ref(id)) = val_cp_ty {
                    if id.sym == "Err" || id.sym == "Error" {
                        return (
                            format!(
                                "cp_eq({}.msg, \"{}\")",
                                val_expr,
                                Self::escape_zig_string(s)
                            ),
                            String::new(),
                        );
                    }
                }
                (
                    format!("cp_eq({}, \"{}\")", val_expr, Self::escape_zig_string(s)),
                    String::new(),
                )
            }
            Pattern::Range {
                start,
                end,
                inclusive,
            } => {
                let start_str = match start {
                    crate::ast::RangeBound::Int(v) => format!("{}", v),
                    crate::ast::RangeBound::Ident(id) => id.sym.clone(),
                    crate::ast::RangeBound::NegIdent(id) => format!("-{}", id.sym),
                };
                let end_str = match end {
                    crate::ast::RangeBound::Int(v) => format!("{}", v),
                    crate::ast::RangeBound::Ident(id) => id.sym.clone(),
                    crate::ast::RangeBound::NegIdent(id) => format!("-{}", id.sym),
                };
                if *inclusive {
                    (
                        format!("({0} >= {1} and {0} <= {2})", val_expr, start_str, end_str),
                        String::new(),
                    )
                } else {
                    (
                        format!("({0} >= {1} and {0} < {2})", val_expr, start_str, end_str),
                        String::new(),
                    )
                }
            }
            Pattern::Ident(id) => {
                if id.sym == "_" {
                    ("true".to_string(), String::new())
                } else if known_variants.contains(&id.sym) {
                    (
                        format!("cp_match_tag({}, .{})", val_expr, id.sym),
                        String::new(),
                    )
                } else {
                    if let Some(t) = val_cp_ty {
                        bound_types.push((id.sym.clone(), t.clone()));
                    }
                    let zig_id = self.bind_local_zig_name(&id.sym);
                    let defer_drop = if matches!(val_cp_ty, Some(Type::BoxDyn(_))) {
                        format!("defer {}.__cp_deinit(); ", zig_id)
                    } else {
                        String::new()
                    };
                    (
                        "true".to_string(),
                        format!(
                            "const {0} = {1}; _ = &{0}; {2}",
                            zig_id, val_expr, defer_drop
                        ),
                    )
                }
            }
            Pattern::Tuple(pats) => {
                if let Some(Type::Ref(id)) = val_cp_ty {
                    if (id.sym == "Err" || id.sym == "Error") && pats.len() == 2 {
                        let code_expr = format!("{}.code", val_expr);
                        let msg_expr = format!("{}.msg", val_expr);
                        let (c0, b0) = self.generate_pattern_match(
                            &code_expr,
                            known_variants,
                            &pats[0],
                            bound_types,
                            Some(&Type::I32),
                        );
                        let (c1, b1) = self.generate_pattern_match(
                            &msg_expr,
                            known_variants,
                            &pats[1],
                            bound_types,
                            Some(&Type::String),
                        );
                        let mut conds = Vec::new();
                        if c0 != "true" {
                            conds.push(c0);
                        }
                        if c1 != "true" {
                            conds.push(c1);
                        }
                        let cond_str = if conds.is_empty() {
                            "true".to_string()
                        } else {
                            format!("({})", conds.join(" and "))
                        };
                        return (cond_str, format!("{}{}", b0, b1));
                    }
                }
                let mut conds = Vec::new();
                let mut binds = String::new();
                let rest_pos = pats.iter().position(|p| matches!(p, Pattern::Rest(_)));
                for (idx, sub_pat) in pats.iter().enumerate() {
                    if let Pattern::Rest(inner) = sub_pat {
                        if let Pattern::Ident(id) = &**inner {
                            if id.sym == "_" {
                                continue;
                            }
                            let suffix_len = pats.len() - 1 - idx;
                            let slice_expr =
                                format!("cp_unpack_slice({}, {}, {})", val_expr, idx, suffix_len);
                            let read_only_slice = |elem: Type| Type::BorrowType {
                                inner: Box::new(Type::Array(Box::new(elem))),
                                is_mut: false,
                                lifetimes: vec![],
                            };
                            if let Some(Type::BorrowType {
                                inner,
                                is_mut: false,
                                ..
                            }) = val_cp_ty
                            {
                                if let Type::Array(elem_ty) = &**inner {
                                    bound_types.push((
                                        id.sym.clone(),
                                        read_only_slice((**elem_ty).clone()),
                                    ));
                                }
                            } else if let Some(Type::Array(elem_ty)) = val_cp_ty {
                                bound_types
                                    .push((id.sym.clone(), read_only_slice((**elem_ty).clone())));
                            } else if let Some(Type::Tuple(tys)) = val_cp_ty {
                                let elem_ty = tys
                                    .get(idx)
                                    .cloned()
                                    .or_else(|| tys.first().cloned())
                                    .unwrap_or(Type::I32);
                                bound_types.push((id.sym.clone(), read_only_slice(elem_ty)));
                            } else if let Some(Type::Object(fields)) = val_cp_ty {
                                let elem_ty = fields
                                    .get(idx)
                                    .map(|f| f.ty.clone())
                                    .or_else(|| fields.first().map(|f| f.ty.clone()))
                                    .unwrap_or(Type::I32);
                                bound_types.push((id.sym.clone(), read_only_slice(elem_ty)));
                            }
                            let zig_id = self.bind_local_zig_name(&id.sym);
                            binds.push_str(&format!(
                                "const {0} = {1}; _ = &{0}; ",
                                zig_id, slice_expr
                            ));
                        }
                        continue;
                    }
                    let elem_expr = if let Some(r_idx) = rest_pos {
                        if idx > r_idx {
                            let offset_from_end = pats.len() - idx;
                            format!("cp_unpack_tail({}, {})", val_expr, offset_from_end)
                        } else {
                            format!("cp_unpack_elem({}, {})", val_expr, idx)
                        }
                    } else {
                        format!("cp_unpack_elem({}, {})", val_expr, idx)
                    };
                    let sub_ty = match val_cp_ty {
                        Some(Type::Tuple(tys)) => {
                            if let Some(r_idx) = rest_pos {
                                if idx > r_idx {
                                    let offset = pats.len() - idx;
                                    tys.len().checked_sub(offset).and_then(|ti| tys.get(ti))
                                } else {
                                    tys.get(idx)
                                }
                            } else {
                                tys.get(idx)
                            }
                        }
                        Some(Type::Object(fields)) => {
                            if let Some(r_idx) = rest_pos {
                                if idx > r_idx {
                                    let offset = pats.len() - idx;
                                    fields
                                        .len()
                                        .checked_sub(offset)
                                        .and_then(|ti| fields.get(ti))
                                        .map(|f| &f.ty)
                                } else {
                                    fields.get(idx).map(|f| &f.ty)
                                }
                            } else {
                                fields.get(idx).map(|f| &f.ty)
                            }
                        }
                        Some(Type::Array(elem_ty)) => Some(&**elem_ty),
                        _ => None,
                    };
                    let (c, b) = self.generate_pattern_match(
                        &elem_expr,
                        known_variants,
                        sub_pat,
                        bound_types,
                        sub_ty,
                    );
                    if c != "true" {
                        conds.push(c);
                    }
                    binds.push_str(&b);
                }
                let cond_str = if conds.is_empty() {
                    "true".to_string()
                } else {
                    format!("({})", conds.join(" and "))
                };
                (cond_str, binds)
            }
            Pattern::Object(props) => {
                let mut conds = Vec::new();
                let mut binds = String::new();
                let non_rest_keys: HashSet<String> = props
                    .iter()
                    .filter(|p| !p.is_rest)
                    .map(|p| p.key.sym.clone())
                    .collect();

                for prop in props {
                    if prop.is_rest {
                        if prop.key.sym == "*"
                            || prop.key.sym == "_"
                            || matches!(prop.val, Some(Pattern::Wildcard))
                        {
                            continue;
                        }
                        let remaining_fields = if let Some(Type::Object(fields)) = &val_cp_ty {
                            fields
                                .iter()
                                .filter(|f| !non_rest_keys.contains(&f.ident.sym))
                                .cloned()
                                .collect::<Vec<_>>()
                        } else {
                            vec![]
                        };
                        let rest_rhs = if remaining_fields.is_empty() {
                            ".{}".to_string()
                        } else {
                            let inits: Vec<String> = remaining_fields
                                .iter()
                                .map(|f| format!(".{} = {}.{}", f.ident.sym, val_expr, f.ident.sym))
                                .collect();
                            format!(".{{ {} }}", inits.join(", "))
                        };
                        let rest_ty = Type::Object(remaining_fields);
                        bound_types.push((prop.key.sym.clone(), rest_ty));
                        binds.push_str(&format!(
                            "const {0} = {1}; _ = &{0}; ",
                            prop.key.sym, rest_rhs
                        ));
                        continue;
                    }

                    let field_expr = format!("{}.{}", val_expr, prop.key.sym);
                    if let Some(sub_pat) = &prop.val {
                        let (c, b) = self.generate_pattern_match(
                            &field_expr,
                            known_variants,
                            sub_pat,
                            bound_types,
                            None,
                        );
                        if c != "true" {
                            conds.push(c);
                        }
                        binds.push_str(&b);
                    } else if prop.key.sym != "_" {
                        binds.push_str(&format!(
                            "const {0} = {1}; _ = &{0}; ",
                            prop.key.sym, field_expr
                        ));
                    }
                }
                let cond_str = if conds.is_empty() {
                    "true".to_string()
                } else {
                    format!("({})", conds.join(" and "))
                };
                (cond_str, binds)
            }
            Pattern::Enum(ep) => {
                let vname = &ep.variant_name.sym;
                let base_cond = format!("cp_match_tag({}, .{})", val_expr, vname);
                if let Some(tuple_pats) = &ep.tuple_pats {
                    let payload_expr = format!("@field({}, \"{}\")", val_expr, vname);
                    if tuple_pats.len() == 1 {
                        let mut sub_ty = None;
                        if !ep.enum_name.sym.is_empty() {
                            if let Some(en) = self.enum_defs.get(&ep.enum_name.sym) {
                                if let Some(v) = en.variants.iter().find(|v| &v.ident.sym == vname)
                                {
                                    sub_ty = v.tuple_type.clone();
                                }
                            }
                        }
                        let (sub_c, sub_b) = self.generate_pattern_match(
                            &payload_expr,
                            known_variants,
                            &tuple_pats[0],
                            bound_types,
                            sub_ty.as_ref(),
                        );
                        let full_cond = if sub_c == "true" {
                            base_cond
                        } else {
                            format!("({} and {})", base_cond, sub_c)
                        };
                        return (full_cond, sub_b);
                    } else {
                        let mut binds = String::new();
                        let mut conds = vec![base_cond.clone()];
                        for (idx, p) in tuple_pats.iter().enumerate() {
                            let elem_expr = format!("cp_unpack_elem({}, {})", payload_expr, idx);
                            let (c, b) = self.generate_pattern_match(
                                &elem_expr,
                                known_variants,
                                p,
                                bound_types,
                                None,
                            );
                            if c != "true" {
                                conds.push(c);
                            }
                            binds.push_str(&b);
                        }
                        let cond_str = if conds.is_empty() {
                            "true".to_string()
                        } else {
                            format!("({})", conds.join(" and "))
                        };
                        return (cond_str, binds);
                    }
                } else if let Some(fields) = &ep.fields {
                    let is_struct_pattern = ep.variant_name.sym.is_empty();
                    let payload_expr = if is_struct_pattern {
                        val_expr.to_string()
                    } else {
                        format!("@field({}, \"{}\")", val_expr, vname)
                    };
                    let mut binds = String::new();
                    let mut conds = if is_struct_pattern {
                        vec![]
                    } else {
                        vec![base_cond]
                    };
                    let is_tuple_variant = if !ep.enum_name.sym.is_empty() {
                        self.enum_defs
                            .get(&ep.enum_name.sym)
                            .and_then(|en| en.variants.iter().find(|v| &v.ident.sym == vname))
                            .map_or(false, |v| v.tuple_type.is_some())
                    } else {
                        false
                    };
                    for f in fields {
                        if f.is_rest {
                            if f.key.sym != "_" && f.key.sym != "*" {
                                binds.push_str(&format!(
                                    "const {0} = {1}; _ = &{0}; ",
                                    f.key.sym, payload_expr
                                ));
                            }
                            continue;
                        }
                        let f_expr = if is_tuple_variant {
                            payload_expr.clone()
                        } else {
                            format!("{}.{}", payload_expr, f.key.sym)
                        };
                        if let Some(sub_pat) = &f.val {
                            let (c, b) = self.generate_pattern_match(
                                &f_expr,
                                known_variants,
                                sub_pat,
                                bound_types,
                                None,
                            );
                            if c != "true" {
                                conds.push(c);
                            }
                            binds.push_str(&b);
                        } else if f.key.sym != "_" {
                            binds.push_str(&format!(
                                "const {0} = {1}; _ = &{0}; ",
                                f.key.sym, f_expr
                            ));
                        }
                    }
                    let cond_str = if conds.is_empty() {
                        "true".to_string()
                    } else {
                        format!("({})", conds.join(" and "))
                    };
                    return (cond_str, binds);
                }
                (base_cond, String::new())
            }
            Pattern::Binding { ident, subpat } => {
                if let Pattern::Ident(type_id) = &**subpat {
                    if self.class_defs.contains_key(&type_id.sym)
                        || self.trait_defs.contains_key(&type_id.sym)
                        || type_id
                            .sym
                            .chars()
                            .next()
                            .map_or(false, |c| c.is_uppercase())
                    {
                        if let Some(Type::Ref(src_id)) = val_cp_ty {
                            if src_id.sym == "Err" || src_id.sym == "Error" {
                                let cond =
                                    format!("({0}.downcast({1}) != null)", val_expr, type_id.sym);
                                let bind = if ident.sym == "_" {
                                    String::new()
                                } else {
                                    format!(
                                        "const {0}: *const {1} = {2}.downcast({1}).?; _ = &{0}; ",
                                        ident.sym, type_id.sym, val_expr
                                    )
                                };
                                return (cond, bind);
                            }
                        }
                        let cond = format!(
                            "({0}.vtable.__type_id == {1}.__TYPE_ID)",
                            val_expr, type_id.sym
                        );
                        let bind = if ident.sym == "_" {
                            String::new()
                        } else {
                            format!(
                                "const {0}: *{1} = @ptrCast(@alignCast({2}.ptr)); _ = &{0}; ",
                                ident.sym, type_id.sym, val_expr
                            )
                        };
                        return (cond, bind);
                    }
                }
                let (sub_c, sub_b) = self.generate_pattern_match(
                    val_expr,
                    known_variants,
                    subpat,
                    bound_types,
                    val_cp_ty,
                );
                if ident.sym != "_" {
                    if let Some(t) = val_cp_ty {
                        bound_types.push((ident.sym.clone(), t.clone()));
                    }
                }
                let bind_self = if ident.sym == "_" {
                    String::new()
                } else {
                    format!("const {0} = {1}; _ = &{0}; ", ident.sym, val_expr)
                };
                (sub_c, format!("{}{}", bind_self, sub_b))
            }
            Pattern::TypeMatch { ident, ty } => {
                if ident.sym != "_" {
                    bound_types.push((ident.sym.clone(), ty.clone()));
                }
                let is_discard = ident.sym == "_";
                match ty {
                    Type::String => {
                        let cond = format!("(std.meta.activeTag({}) == .string)", val_expr);
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!("const {0} = {1}.string; _ = &{0}; ", ident.sym, val_expr)
                        };
                        (cond, bind)
                    }
                    Type::I32 => {
                        let cond = format!("(std.meta.activeTag({}) == .int)", val_expr);
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!("const {0} = {1}.int; _ = &{0}; ", ident.sym, val_expr)
                        };
                        (cond, bind)
                    }
                    Type::F32 | Type::F64 => {
                        let cond = format!("(std.meta.activeTag({}) == .float)", val_expr);
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!("const {0} = {1}.float; _ = &{0}; ", ident.sym, val_expr)
                        };
                        (cond, bind)
                    }
                    Type::Bool => {
                        let cond = format!("(std.meta.activeTag({}) == .boolean)", val_expr);
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!("const {0} = {1}.boolean; _ = &{0}; ", ident.sym, val_expr)
                        };
                        (cond, bind)
                    }
                    Type::Ref(ref_id) => {
                        if let Some(Type::Ref(src_id)) = val_cp_ty {
                            if src_id.sym == "Err" || src_id.sym == "Error" {
                                let cond =
                                    format!("({0}.downcast({1}) != null)", val_expr, ref_id.sym);
                                let bind = if is_discard {
                                    String::new()
                                } else {
                                    format!(
                                        "const {0}: *const {1} = {2}.downcast({1}).?; _ = &{0}; ",
                                        ident.sym, ref_id.sym, val_expr
                                    )
                                };
                                return (cond, bind);
                            }
                        }
                        let cond = format!(
                            "({0}.vtable.__type_id == {1}.__TYPE_ID)",
                            val_expr, ref_id.sym
                        );
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!(
                                "const {0}: *{1} = @ptrCast(@alignCast({2}.ptr)); _ = &{0}; ",
                                ident.sym, ref_id.sym, val_expr
                            )
                        };
                        (cond, bind)
                    }
                    _ => {
                        let cond = "true".to_string();
                        let bind = if is_discard {
                            String::new()
                        } else {
                            format!("const {0} = {1}; _ = &{0}; ", ident.sym, val_expr)
                        };
                        (cond, bind)
                    }
                }
            }
            Pattern::Or(pats) => {
                let mut conds = Vec::new();
                for p in pats {
                    let (c, _) = self.generate_pattern_match(
                        val_expr,
                        known_variants,
                        p,
                        bound_types,
                        val_cp_ty,
                    );
                    conds.push(c);
                }
                let bind = if let Some(Some(cap)) = Self::extract_or_enum_capture(pats) {
                    if cap.sym != "_" {
                        let tag_arms: Vec<String> = pats
                            .iter()
                            .filter_map(|p| match p {
                                Pattern::Enum(ep) => {
                                    let tag = if ep.enum_name.sym.is_empty() {
                                        format!(".{}", ep.variant_name.sym)
                                    } else {
                                        format!("{}.{}", ep.enum_name.sym, ep.variant_name.sym)
                                    };
                                    Some(format!("{} => |__cp_or_p| __cp_or_p", tag))
                                }
                                _ => None,
                            })
                            .collect();
                        if !tag_arms.is_empty() {
                            format!(
                                "const {0} = switch ({1}) {{ {2}, else => unreachable }}; _ = &{0}; ",
                                cap.sym,
                                val_expr,
                                tag_arms.join(", ")
                            )
                        } else {
                            String::new()
                        }
                    } else {
                        String::new()
                    }
                } else {
                    String::new()
                };
                (format!("({})", conds.join(" or ")), bind)
            }
            Pattern::Type(ty) => {
                let t_str = self.map_type(ty);
                (format!("({} == {})", val_expr, t_str), String::new())
            }
            Pattern::Expr(expr) => {
                let e_code = Self::format_simple_expr(expr);
                (format!("cp_eq({}, {})", val_expr, e_code), String::new())
            }
            _ => ("true".to_string(), String::new()),
        }
    }

    pub(crate) fn format_simple_expr(expr: &Expr) -> String {
        match expr {
            Expr::Ident(id) => id.sym.clone(),
            Expr::Lit(Lit::Str(s)) => format!("\"{}\"", Self::escape_zig_string(s)),
            Expr::Lit(Lit::Int(v)) => v.to_string(),
            Expr::Lit(Lit::Float(f)) => f.to_string(),
            Expr::Lit(Lit::Bool(b)) => b.to_string(),
            Expr::Member(m) => format!("{}.{}", Self::format_simple_expr(&m.obj), m.prop.sym),
            Expr::Builtin(b) => {
                let args: Vec<String> = b.args.iter().map(Self::format_simple_expr).collect();
                format!("{}({})", b.name, args.join(", "))
            }
            _ => String::new(),
        }
    }

    pub(crate) fn error_type_to_cp_type(&self, err_ty: &ErrorType) -> Type {
        match err_ty {
            ErrorType::Named(id) => Type::Ref(id.clone()),
            ErrorType::BoxDyn(id) => Type::BoxDyn(id.clone()),
            ErrorType::DefaultError => Type::Ref(Ident {
                span: Span { start: 0, end: 0 },
                sym: "Err".to_string(),
            }),
            ErrorType::AnyErr => Type::Ref(Ident {
                span: Span { start: 0, end: 0 },
                sym: "anyerror".to_string(),
            }),
            ErrorType::AnonSet(_) | ErrorType::Union(_) => Type::Ref(Ident {
                span: Span { start: 0, end: 0 },
                sym: self.map_error_type(err_ty),
            }),
        }
    }

    pub(crate) fn format_simple_pat(pat: &Pattern, has_else: &mut bool) -> String {
        match pat {
            Pattern::Expr(expr) => Self::format_simple_expr(expr),
            Pattern::Lit(Lit::Int(v)) => {
                if *v >= 32 && *v <= 126 {
                    let ch = *v as u8;
                    match ch {
                        b'\'' => "'\\''".to_string(),
                        b'\\' => "'\\\\'".to_string(),
                        _ => format!("'{}'", ch as char),
                    }
                } else {
                    v.to_string()
                }
            }
            Pattern::Lit(Lit::Float(f)) => f.to_string(),
            Pattern::Lit(Lit::Str(s)) => format!("\"{}\"", Self::escape_zig_string(s)),
            Pattern::Lit(Lit::Bool(b)) => {
                if *b {
                    "true".to_string()
                } else {
                    "false".to_string()
                }
            }
            Pattern::Range {
                start,
                end,
                inclusive,
            } => {
                let start_str = match start {
                    crate::ast::RangeBound::Int(v) => format!("{}", v),
                    crate::ast::RangeBound::Ident(id) => id.sym.clone(),
                    crate::ast::RangeBound::NegIdent(id) => format!("-{}", id.sym),
                };
                let end_str = match end {
                    crate::ast::RangeBound::Int(v) => {
                        if *inclusive {
                            format!("{}", v)
                        } else {
                            format!("{}", v.saturating_sub(1))
                        }
                    }
                    crate::ast::RangeBound::Ident(id) => id.sym.clone(),
                    crate::ast::RangeBound::NegIdent(id) => format!("-{}", id.sym),
                };
                format!("{}...{}", start_str, end_str)
            }
            Pattern::Or(pats) => {
                let parts: Vec<String> = pats
                    .iter()
                    .map(|p| Self::format_simple_pat(p, has_else))
                    .collect();
                parts.join(", ")
            }
            Pattern::Wildcard => {
                *has_else = true;
                "else".to_string()
            }
            Pattern::Ident(id) if id.sym == "_" || id.sym == "else" => {
                *has_else = true;
                "else".to_string()
            }
            Pattern::Ident(id) => id.sym.clone(),
            Pattern::Enum(ep)
                if ep.fields.is_none()
                    && (ep.tuple_pats.is_none()
                        || ep.tuple_pats.as_ref().map_or(false, |p| {
                            p.len() == 1 && matches!(&p[0], Pattern::Ident(_))
                        })) =>
            {
                if ep.enum_name.sym.is_empty() {
                    format!(".{}", ep.variant_name.sym)
                } else if ep.enum_name.sym == "err" || ep.enum_name.sym == "error" {
                    format!("error.{}", ep.variant_name.sym)
                } else {
                    format!("{}.{}", ep.enum_name.sym, ep.variant_name.sym)
                }
            }
            _ => {
                *has_else = true;
                "else".to_string()
            }
        }
    }

    pub(crate) fn collect_pat_variants(pat: &Pattern, set: &mut std::collections::HashSet<String>) {
        match pat {
            Pattern::Enum(ep) if ep.fields.is_none() => {
                set.insert(ep.variant_name.sym.clone());
            }
            Pattern::Or(pats) => {
                for p in pats {
                    Self::collect_pat_variants(p, set);
                }
            }
            _ => {}
        }
    }

    pub(crate) fn pattern_contains_type(pat: &Pattern) -> bool {
        match pat {
            Pattern::Type(_) => true,
            Pattern::Or(pats) => pats.iter().any(Self::pattern_contains_type),
            _ => false,
        }
    }

    pub(crate) fn format_type_switch_cond(&self, pat: &Pattern, disc_expr: &str) -> Option<String> {
        match pat {
            Pattern::Type(ty) => Some(format!("({} == {})", disc_expr, self.map_type(ty))),
            Pattern::Ident(id) if id.sym == "_" || id.sym == "else" => None,
            Pattern::Wildcard => None,
            Pattern::Ident(id) => Some(format!("({} == {})", disc_expr, id.sym)),
            Pattern::Enum(ep) if ep.fields.is_none() && ep.tuple_pats.is_none() => {
                if ep.enum_name.sym.is_empty() {
                    Some(format!("({} == .{})", disc_expr, ep.variant_name.sym))
                } else {
                    Some(format!(
                        "({} == {}.{})",
                        disc_expr, ep.enum_name.sym, ep.variant_name.sym
                    ))
                }
            }
            Pattern::Or(pats) => {
                let mut parts = Vec::new();
                for p in pats {
                    if let Some(c) = self.format_type_switch_cond(p, disc_expr) {
                        parts.push(c);
                    } else {
                        return None;
                    }
                }
                if parts.is_empty() {
                    None
                } else {
                    Some(format!("({})", parts.join(" or ")))
                }
            }
            Pattern::Expr(e) => {
                let ec = Self::format_simple_expr(e);
                Some(format!("({} == {})", disc_expr, ec))
            }
            _ => None,
        }
    }

    fn collect_covered_uint_values(
        pat: &Pattern,
        max_val: u64,
        covered: &mut std::collections::HashSet<u64>,
    ) {
        match pat {
            Pattern::Lit(Lit::Int(v)) => {
                if *v >= 0 && (*v as u64) <= max_val {
                    covered.insert(*v as u64);
                }
            }
            Pattern::Expr(e) => {
                if let Expr::Lit(Lit::Int(v)) = &**e {
                    if *v >= 0 && (*v as u64) <= max_val {
                        covered.insert(*v as u64);
                    }
                }
            }
            Pattern::Range {
                start: crate::ast::RangeBound::Int(s),
                end: crate::ast::RangeBound::Int(e),
                inclusive,
            } => {
                let end_incl = if *inclusive { *e } else { e.saturating_sub(1) };
                if *s <= end_incl && end_incl >= 0 {
                    let lo = (*s).max(0) as u64;
                    let hi = (end_incl as u64).min(max_val);
                    for v in lo..=hi {
                        covered.insert(v);
                    }
                }
            }
            Pattern::Or(pats) => {
                for p in pats {
                    Self::collect_covered_uint_values(p, max_val, covered);
                }
            }
            _ => {}
        }
    }

    fn collect_covered_bool_values(pat: &Pattern, has_true: &mut bool, has_false: &mut bool) {
        match pat {
            Pattern::Lit(Lit::Bool(b)) => {
                if *b {
                    *has_true = true;
                } else {
                    *has_false = true;
                }
            }
            Pattern::Expr(e) => {
                if let Expr::Lit(Lit::Bool(b)) = &**e {
                    if *b {
                        *has_true = true;
                    } else {
                        *has_false = true;
                    }
                }
            }
            Pattern::Or(pats) => {
                for p in pats {
                    Self::collect_covered_bool_values(p, has_true, has_false);
                }
            }
            _ => {}
        }
    }

    fn is_exhaustive_small_int_or_bool(m: &MatchExpr, disc_cp_ty: Option<&Type>) -> bool {
        let mut ty = match disc_cp_ty {
            Some(t) => t,
            None => return false,
        };
        while let Type::BorrowType { inner, .. } | Type::Aligned { inner, .. } = ty {
            ty = inner;
        }
        match ty {
            Type::Bool => {
                let mut has_true = false;
                let mut has_false = false;
                for arm in &m.arms {
                    if arm.guard.is_none() {
                        Self::collect_covered_bool_values(&arm.pat, &mut has_true, &mut has_false);
                    }
                }
                has_true && has_false
            }
            Type::Ref(id) if id.sym == "bool" => {
                let mut has_true = false;
                let mut has_false = false;
                for arm in &m.arms {
                    if arm.guard.is_none() {
                        Self::collect_covered_bool_values(&arm.pat, &mut has_true, &mut has_false);
                    }
                }
                has_true && has_false
            }
            Type::U8 => {
                let total = 1usize << 8;
                let max_val = (total - 1) as u64;
                let mut covered = std::collections::HashSet::new();
                for arm in &m.arms {
                    if arm.guard.is_none() {
                        Self::collect_covered_uint_values(&arm.pat, max_val, &mut covered);
                    }
                }
                covered.len() == total
            }
            Type::Ref(id) if id.sym.starts_with('u') => {
                if let Ok(bits) = id.sym[1..].parse::<u32>() {
                    if (1..=8).contains(&bits) {
                        let total = 1usize << bits;
                        let max_val = (total - 1) as u64;
                        let mut covered = std::collections::HashSet::new();
                        for arm in &m.arms {
                            if arm.guard.is_none() {
                                Self::collect_covered_uint_values(&arm.pat, max_val, &mut covered);
                            }
                        }
                        return covered.len() == total;
                    }
                }
                false
            }
            _ => false,
        }
    }

    fn is_switch_arm_tail_value_expr(e: &Expr) -> bool {
        match e {
            Expr::Bin(bin) if bin.op == BinaryOp::Assign => false,
            Expr::Bin(bin)
                if bin.op == BinaryOp::LogicalOr
                    && matches!(
                        &*bin.right,
                        Expr::Continue(_) | Expr::Break(_, _) | Expr::Return(_, _)
                    ) =>
            {
                false
            }
            Expr::LabeledBreak(_, _, _)
            | Expr::LabeledContinue(_, _)
            | Expr::Break(_, _)
            | Expr::Continue(_)
            | Expr::Return(_, _)
            | Expr::Zig(_) => false,
            _ => true,
        }
    }

    fn generate_switch_expr_arm_body(&mut self, body: &Stmt) -> String {
        match body {
            Stmt::Expr(e) => self.generate_expr(e),
            Stmt::Block(b) | Stmt::UnsafeBlock(b) => {
                if b.body.len() == 1 {
                    if let Stmt::Expr(e) = &b.body[0] {
                        if Self::is_switch_arm_tail_value_expr(e) {
                            return self.generate_expr(e);
                        }
                    }
                }
                let has_tail_val = matches!(
                    b.body.last(),
                    Some(Stmt::Expr(e)) if Self::is_switch_arm_tail_value_expr(e)
                );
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
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                let res = if has_tail_val {
                    let blk_id = self.tmp_counter;
                    self.tmp_counter += 1;
                    let blk_lbl = format!("blk_sw_arm_{}", blk_id);
                    let len = b.body.len();
                    for (idx, s) in b.body.iter().enumerate() {
                        if idx + 1 == len {
                            if let Stmt::Expr(tail_e) = s {
                                let ec = self.generate_expr(tail_e);
                                self.write_to_case(&format!("break :{} {};", blk_lbl, ec));
                            }
                        } else {
                            self.generate_stmt(s);
                        }
                    }
                    let s_str = self.current_case_content.trim().to_string();
                    format!("{}: {{\n{}\n}}", blk_lbl, s_str)
                } else {
                    for s in &b.body {
                        self.generate_stmt(s);
                    }
                    let s_str = self.current_case_content.trim().to_string();
                    format!("{{\n{}\n}}", s_str)
                };
                self.current_case_content = saved;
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
                res
            }
            _ => {
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                self.generate_stmt(body);
                let s_str = self.current_case_content.trim().to_string();
                self.current_case_content = saved;
                format!("{{\n{}\n}}", s_str)
            }
        }
    }

    pub(crate) fn generate_switch(&mut self, m: &MatchExpr, is_expr: bool) -> String {
        let disc_cp_ty = self.infer_cp_type(&m.disc);
        self.check_switch_exhaustiveness(m, disc_cp_ty.as_ref());

        let is_pure_error_disc = matches!(
            &disc_cp_ty,
            Some(Type::Ref(id)) if id.sym == "anyerror" || self.error_sets.contains_key(&id.sym)
        );
        let is_result_disc = if is_pure_error_disc {
            false
        } else {
            matches!(
                disc_cp_ty,
                Some(Type::ResultType { .. }) | Some(Type::ErrorUnion(_))
            ) || m.arms.iter().any(|a| match &a.pat {
                Pattern::Err(_) => true,
                Pattern::Enum(ep) => {
                    ep.enum_name.sym == "err"
                        || ep.enum_name.sym == "error"
                        || self.error_sets.contains_key(&ep.enum_name.sym)
                }
                _ => false,
            })
        };

        let is_type_switch = matches!(&disc_cp_ty, Some(Type::Ref(id)) if id.sym == "type")
            || m.arms.iter().any(|a| Self::pattern_contains_type(&a.pat));
        if is_type_switch && Self::is_simple_literal_switch(m) {
            let disc_code = self.generate_expr(&m.disc);
            let mut branches: Vec<(Option<String>, String)> = Vec::new();
            for arm in &m.arms {
                let cond = self.format_type_switch_cond(&arm.pat, &disc_code);
                let body_str = if is_expr {
                    self.generate_switch_expr_arm_body(&arm.body)
                } else {
                    let saved = self.current_case_content.clone();
                    self.current_case_content.clear();
                    if let Stmt::Block(b) = &*arm.body {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&arm.body);
                    }
                    let s_str = self.current_case_content.trim().to_string();
                    self.current_case_content = saved;
                    format!("{{\n{}\n}}", s_str)
                };
                branches.push((cond, body_str));
            }
            let mut out = String::new();
            let mut has_else = false;
            for (idx, (cond, body)) in branches.into_iter().enumerate() {
                if let Some(c) = cond {
                    if idx == 0 {
                        out.push_str(&format!("if {} {}", c, body));
                    } else {
                        out.push_str(&format!(" else if {} {}", c, body));
                    }
                } else {
                    has_else = true;
                    if idx == 0 {
                        out.push_str(&body);
                    } else {
                        out.push_str(&format!(" else {}", body));
                    }
                }
            }
            if !has_else && is_expr {
                out.push_str(" else unreachable");
            }
            return if is_expr { format!("({})", out) } else { out };
        }

        if !is_result_disc && Self::is_simple_literal_switch(m) {
            let is_self_ptr_switch =
                self.is_self_ptr_receiver() && Self::is_self_receiver_ident(&m.disc);
            let disc_code = {
                let raw = self.generate_expr(&m.disc);
                if is_self_ptr_switch {
                    format!("{}.*", raw)
                } else {
                    raw
                }
            };
            let mut arms_code = String::new();
            let mut has_else = false;

            let is_exhaustive_enum = if let Some(Type::Ref(id)) = &disc_cp_ty {
                if let Some(en) = self.enum_defs.get(&id.sym) {
                    let is_pure = !en.variants.is_empty()
                        && en
                            .variants
                            .iter()
                            .all(|v| v.fields.is_none() && v.from_err.is_none());
                    if is_pure {
                        let mut covered_variants = std::collections::HashSet::new();
                        for arm in &m.arms {
                            if arm.guard.is_none() {
                                Self::collect_pat_variants(&arm.pat, &mut covered_variants);
                            }
                        }
                        en.variants
                            .iter()
                            .all(|v| covered_variants.contains(&v.ident.sym))
                    } else {
                        false
                    }
                } else if let Some(es) = self.error_sets.get(&id.sym) {
                    if es.is_empty() || self.open_error_sets.contains(&id.sym) {
                        false
                    } else {
                        let mut covered_variants = std::collections::HashSet::new();
                        for arm in &m.arms {
                            if arm.guard.is_none() {
                                Self::collect_pat_variants(&arm.pat, &mut covered_variants);
                            }
                        }
                        es.iter().all(|v| covered_variants.contains(&v.sym))
                    }
                } else {
                    false
                }
            } else {
                false
            };

            let is_exhaustive_small_int_or_bool =
                Self::is_exhaustive_small_int_or_bool(m, disc_cp_ty.as_ref());

            for arm in &m.arms {
                if (is_exhaustive_enum || is_exhaustive_small_int_or_bool)
                    && (matches!(arm.pat, Pattern::Wildcard)
                        || matches!(&arm.pat, Pattern::Ident(id) if id.sym == "_" || id.sym == "else"))
                {
                    continue;
                }
                let mut bound_ident = None;
                let old_arm_local_renames = self.local_renames.clone();
                let pat_arm_str = match &arm.pat {
                    Pattern::Enum(ep) if ep.fields.is_none() => {
                        let base = if ep.enum_name.sym.is_empty() {
                            format!(".{}", ep.variant_name.sym)
                        } else if ep.enum_name.sym == "err" || ep.enum_name.sym == "error" {
                            format!("error.{}", ep.variant_name.sym)
                        } else {
                            format!("{}.{}", ep.enum_name.sym, ep.variant_name.sym)
                        };
                        let inline_prefix = if arm.is_inline { "inline " } else { "" };
                        if let Some(tup) = &ep.tuple_pats {
                            if tup.len() == 1 {
                                if let Pattern::Ident(id) = &tup[0] {
                                    if id.sym == "_" {
                                        format!("{}{} =>", inline_prefix, base)
                                    } else {
                                        bound_ident = Some(id.sym.clone());
                                        let zig_cap = self.bind_local_zig_name(&id.sym);
                                        let auto_ptr = is_self_ptr_switch
                                            && self.should_auto_ptr_capture_self_variant(
                                                &ep.variant_name.sym,
                                                &id.sym,
                                                &arm.body,
                                            );
                                        let ptr_prefix = if auto_ptr { "*" } else { "" };
                                        format!(
                                            "{}{} => |{}{}|",
                                            inline_prefix, base, ptr_prefix, zig_cap
                                        )
                                    }
                                } else {
                                    format!("{}{} =>", inline_prefix, base)
                                }
                            } else {
                                format!("{}{} =>", inline_prefix, base)
                            }
                        } else if let Some(cap) = &arm.capture {
                            if cap.sym == "_" {
                                format!("{}{} =>", inline_prefix, base)
                            } else {
                                bound_ident = Some(cap.sym.clone());
                                let zig_cap = self.bind_local_zig_name(&cap.sym);
                                let auto_ptr = !arm.is_capture_ptr
                                    && is_self_ptr_switch
                                    && self.should_auto_ptr_capture_self_variant(
                                        &ep.variant_name.sym,
                                        &cap.sym,
                                        &arm.body,
                                    );
                                let ptr_prefix = if arm.is_capture_ptr || auto_ptr {
                                    "*"
                                } else {
                                    ""
                                };
                                format!("{}{} => |{}{}|", inline_prefix, base, ptr_prefix, zig_cap)
                            }
                        } else {
                            format!("{}{} =>", inline_prefix, base)
                        }
                    }
                    Pattern::Ident(id) if id.sym != "_" && id.sym != "else" => {
                        let inline_prefix = if arm.is_inline { "inline " } else { "" };
                        let is_constant_match =
                            self.const_vars.contains(&id.sym)
                                || self.locals.contains_key(&id.sym)
                                || (id.sym.chars().all(|c| {
                                    c.is_ascii_uppercase() || c.is_ascii_digit() || c == '_'
                                }) && id.sym.chars().any(|c| c.is_ascii_uppercase()));
                        if is_constant_match {
                            format!(
                                "{}{} =>",
                                inline_prefix,
                                self.resolve_local_zig_name(&id.sym)
                            )
                        } else {
                            has_else = true;
                            let mut body_vars = std::collections::HashSet::new();
                            crate::ast_visitor::find_referenced_vars_in_stmt(
                                &arm.body,
                                &mut body_vars,
                            );
                            if body_vars.contains(&id.sym) {
                                bound_ident = Some(id.sym.clone());
                                let zig_cap = self.bind_local_zig_name(&id.sym);
                                format!("else => |{}|", zig_cap)
                            } else {
                                "else =>".to_string()
                            }
                        }
                    }
                    other => {
                        let s = Self::format_simple_pat(other, &mut has_else);
                        let inline_prefix = if arm.is_inline { "inline " } else { "" };
                        let effective_cap = arm.capture.as_ref().or_else(|| {
                            if let Pattern::Or(pats) = other {
                                Self::extract_or_enum_capture(pats).flatten()
                            } else {
                                None
                            }
                        });
                        let cap_suffix = if let Some(cap) = effective_cap {
                            if cap.sym == "_" {
                                "".to_string()
                            } else {
                                let mut body_vars = std::collections::HashSet::new();
                                crate::ast_visitor::find_referenced_vars_in_stmt(
                                    &arm.body,
                                    &mut body_vars,
                                );
                                if body_vars.contains(&cap.sym) {
                                    bound_ident = Some(cap.sym.clone());
                                    let zig_cap = self.bind_local_zig_name(&cap.sym);
                                    let ptr_prefix = if arm.is_capture_ptr { "*" } else { "" };
                                    format!(" |{}{}|", ptr_prefix, zig_cap)
                                } else {
                                    "".to_string()
                                }
                            }
                        } else {
                            "".to_string()
                        };
                        format!("{}{} =>{}", inline_prefix, s, cap_suffix)
                    }
                };

                if let Some(b_id) = &bound_ident {
                    self.locals.insert(b_id.clone(), "anytype".to_string());
                    self.block_locals.insert(b_id.clone());
                }

                let body_str = if is_expr {
                    self.generate_switch_expr_arm_body(&arm.body)
                } else {
                    let saved = self.current_case_content.clone();
                    self.current_case_content.clear();
                    if let Stmt::Block(b) = &*arm.body {
                        for s in &b.body {
                            self.generate_stmt(s);
                        }
                    } else {
                        self.generate_stmt(&arm.body);
                    }
                    let s_str = self.current_case_content.trim().to_string();
                    self.current_case_content = saved;
                    format!("{{\n{}\n}}", s_str)
                };

                if let Some(b_id) = &bound_ident {
                    self.locals.remove(b_id);
                    self.block_locals.remove(b_id);
                }
                self.local_renames = old_arm_local_renames;

                arms_code.push_str(&format!("{} {},\n", pat_arm_str, body_str));
            }
            let all_arms_are_enums = !is_pure_error_disc
                && !m.arms.is_empty()
                && m.arms.iter().all(|a| {
                    matches!(a.pat, Pattern::Enum(_))
                        || matches!(&a.pat, Pattern::Or(pats) if pats.iter().all(|p| matches!(p, Pattern::Enum(_))))
                });
            if !has_else
                && !is_exhaustive_enum
                && !is_exhaustive_small_int_or_bool
                && !all_arms_are_enums
            {
                arms_code.push_str("else => unreachable,\n");
            }
            if is_expr {
                return format!("(switch ({}) {{\n{}}})", disc_code, arms_code);
            } else {
                return format!("switch ({}) {{\n{}}}", disc_code, arms_code);
            }
        }

        let sw_id = self.tmp_counter;
        self.tmp_counter += 1;
        let disc_code = {
            let raw = self.generate_expr(&m.disc);
            if self.is_self_ptr_receiver() && Self::is_self_receiver_ident(&m.disc) {
                format!("{}.*", raw)
            } else {
                raw
            }
        };
        let blk_label = format!("__sw_blk_{}", sw_id);
        let has_ptr_capture = m.arms.iter().any(|a| a.is_capture_ptr);
        let disc_decl_var = if has_ptr_capture {
            format!("__disc_ptr_{}", sw_id)
        } else {
            format!("__disc_{}", sw_id)
        };
        let disc_var = if has_ptr_capture {
            format!("{}.*", disc_decl_var)
        } else {
            disc_decl_var.clone()
        };

        let (ok_cp_ty, err_cp_ty, err_variants) = match &disc_cp_ty {
            Some(Type::ResultType { ok, err }) => {
                let unwrapped_ok = match &**ok {
                    Type::Optional(inner) => (**inner).clone(),
                    other => other.clone(),
                };
                (
                    Some(unwrapped_ok),
                    Some(self.error_type_to_cp_type(err)),
                    self.collect_err_variants_for_type(err),
                )
            }
            Some(Type::ErrorUnion(ok)) => {
                let unwrapped_ok = match &**ok {
                    Type::Optional(inner) => (**inner).clone(),
                    other => other.clone(),
                };
                (
                    Some(unwrapped_ok),
                    Some(Type::Ref(Ident {
                        sym: "anyerror".to_string(),
                        span: Span { start: 0, end: 0 },
                    })),
                    vec![],
                )
            }
            Some(Type::Optional(inner)) => (Some((**inner).clone()), None, vec![]),
            Some(Type::Ref(ename)) => {
                let mut vs = Vec::new();
                if let Some(en) = self.enum_defs.get(&ename.sym) {
                    for v in &en.variants {
                        vs.push(v.ident.sym.clone());
                    }
                } else if let Some(es) = self.error_sets.get(&ename.sym) {
                    for v in es {
                        vs.push(v.sym.clone());
                    }
                }
                (Some(Type::Ref(ename.clone())), None, vs)
            }
            other => (other.clone(), None, vec![]),
        };

        let mut arms_code = String::new();
        for arm in &m.arms {
            let mut bound_types = Vec::new();
            let is_err_pat = if !is_result_disc {
                false
            } else {
                match &arm.pat {
                    Pattern::Err(_) => true,
                    Pattern::Enum(ep) => {
                        ep.enum_name.sym == "err"
                            || ep.enum_name.sym == "error"
                            || self.error_sets.contains_key(&ep.enum_name.sym)
                            || (!ep.variant_name.sym.is_empty()
                                && err_variants.contains(&ep.variant_name.sym))
                    }
                    Pattern::Or(pats) => pats.iter().all(|p| match p {
                        Pattern::Err(_) => true,
                        Pattern::Enum(ep) => {
                            ep.enum_name.sym == "err"
                                || ep.enum_name.sym == "error"
                                || self.error_sets.contains_key(&ep.enum_name.sym)
                                || (!ep.variant_name.sym.is_empty()
                                    && err_variants.contains(&ep.variant_name.sym))
                        }
                        _ => false,
                    }),
                    _ => false,
                }
            };

            let old_arm_local_renames = self.local_renames.clone();
            let (outer_cond, inner_setup, pat_cond, mut pat_binds) = match &arm.pat {
                Pattern::Wildcard => (
                    "true".to_string(),
                    String::new(),
                    "true".to_string(),
                    String::new(),
                ),
                Pattern::Null => (
                    format!("cp_is_null_val({})", disc_var),
                    String::new(),
                    "true".to_string(),
                    String::new(),
                ),
                _ if is_err_pat => {
                    let err_val_var = format!("__err_v_{}", sw_id);
                    let actual_pat = match &arm.pat {
                        Pattern::Err(inner) => &**inner,
                        other => other,
                    };
                    let (ec, eb) = self.generate_pattern_match(
                        &err_val_var,
                        &err_variants,
                        actual_pat,
                        &mut bound_types,
                        err_cp_ty.as_ref(),
                    );
                    (
                        format!("(!cp_has_ok_val({0}) and !cp_is_null_val({0}))", disc_var),
                        format!(
                            "const {0} = cp_unwrap_err_val({1}); _ = &{0}; ",
                            err_val_var, disc_var
                        ),
                        ec,
                        eb,
                    )
                }
                other_pat => {
                    if is_result_disc
                        || matches!(disc_cp_ty, Some(Type::Optional(_)))
                        || m.arms.iter().any(|a| matches!(a.pat, Pattern::Null))
                    {
                        let ok_val_var = format!("__ok_v_{}", sw_id);
                        let (oc, ob) = self.generate_pattern_match(
                            &ok_val_var,
                            &err_variants,
                            other_pat,
                            &mut bound_types,
                            ok_cp_ty.as_ref(),
                        );
                        (
                            format!("cp_has_ok_val({})", disc_var),
                            format!(
                                "const {0} = cp_unwrap_ok_val({1}); _ = &{0}; ",
                                ok_val_var, disc_var
                            ),
                            oc,
                            ob,
                        )
                    } else {
                        let (oc, ob) = self.generate_pattern_match(
                            &disc_var,
                            &err_variants,
                            other_pat,
                            &mut bound_types,
                            ok_cp_ty.as_ref(),
                        );
                        ("true".to_string(), String::new(), oc, ob)
                    }
                }
            };

            if let Some(cap) = &arm.capture {
                if cap.sym != "_" {
                    let zig_cap = self.bind_local_zig_name(&cap.sym);
                    let ptr_prefix = if arm.is_capture_ptr { "*" } else { "" };
                    let cap_bind = match &arm.pat {
                        Pattern::Enum(ep) if ep.fields.is_none() && ep.tuple_pats.is_none() => {
                            let tag = if ep.enum_name.sym.is_empty() {
                                format!(".{}", ep.variant_name.sym)
                            } else {
                                format!("{}.{}", ep.enum_name.sym, ep.variant_name.sym)
                            };
                            format!(
                                "const {0} = switch ({1}) {{ {2} => |{3}__cp_cap| __cp_cap, else => unreachable }}; _ = &{0}; ",
                                zig_cap, disc_var, tag, ptr_prefix
                            )
                        }
                        Pattern::Or(pats) if pats.iter().all(|p| matches!(p, Pattern::Enum(_))) => {
                            let tag_arms: Vec<String> = pats
                                .iter()
                                .filter_map(|p| match p {
                                    Pattern::Enum(ep) => {
                                        let tag = if ep.enum_name.sym.is_empty() {
                                            format!(".{}", ep.variant_name.sym)
                                        } else {
                                            format!("{}.{}", ep.enum_name.sym, ep.variant_name.sym)
                                        };
                                        Some(format!(
                                            "{} => |{}__cp_cap| __cp_cap",
                                            tag, ptr_prefix
                                        ))
                                    }
                                    _ => None,
                                })
                                .collect();
                            if !tag_arms.is_empty() {
                                format!(
                                    "const {0} = switch ({1}) {{ {2}, else => unreachable }}; _ = &{0}; ",
                                    zig_cap,
                                    disc_var,
                                    tag_arms.join(", ")
                                )
                            } else {
                                String::new()
                            }
                        }
                        _ => {
                            if arm.is_capture_ptr {
                                format!("const {0} = &({1}); _ = &{0}; ", zig_cap, disc_var)
                            } else {
                                format!("const {0} = {1}; _ = &{0}; ", zig_cap, disc_var)
                            }
                        }
                    };
                    if !cap_bind.is_empty() {
                        pat_binds.push_str(&cap_bind);
                        self.block_locals.insert(cap.sym.clone());
                    }
                }
            }

            let old_var_cp_types = self.var_cp_types.clone();
            let saved_arm_scope = if !self.is_state_machine {
                Some((
                    self.locals.clone(),
                    self.var_scope_depth.clone(),
                    self.const_vars.clone(),
                ))
            } else {
                None
            };
            for (b_name, b_ty) in &bound_types {
                self.var_cp_types.insert(b_name.clone(), b_ty.clone());
                self.block_locals.insert(b_name.clone());
            }

            let guard_cond = if let Some(g) = &arm.guard {
                self.generate_expr(g)
            } else {
                "true".to_string()
            };

            let body_code = if is_expr {
                match &*arm.body {
                    Stmt::Expr(e) => {
                        let ec = self.generate_expr(e);
                        format!("break :{} cp_val({});", blk_label, ec)
                    }
                    Stmt::Return(_) => {
                        let saved = self.current_case_content.clone();
                        self.current_case_content.clear();
                        self.generate_stmt(&arm.body);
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
                                    let ec = self.generate_expr(e);
                                    self.write_to_case(&format!(
                                        "break :{} cp_val({});",
                                        blk_label, ec
                                    ));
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
                        self.generate_stmt(&arm.body);
                        let s_str = self.current_case_content.trim().to_string();
                        self.current_case_content = saved;
                        format!("{} break :{} {{}};", s_str, blk_label)
                    }
                }
            } else {
                let saved = self.current_case_content.clone();
                self.current_case_content.clear();
                if let Stmt::Block(b) = &*arm.body {
                    for s in &b.body {
                        self.generate_stmt(s);
                    }
                } else {
                    self.generate_stmt(&arm.body);
                }
                let s_str = self.current_case_content.trim().to_string();
                self.current_case_content = saved;
                if s_str.ends_with("return;")
                    || s_str.contains("\nreturn")
                    || s_str.starts_with("return ")
                {
                    s_str
                } else {
                    format!("{} break :{};", s_str, blk_label)
                }
            };

            for (b_name, _) in &bound_types {
                self.block_locals.remove(b_name);
            }
            if let Some(cap) = &arm.capture {
                self.block_locals.remove(&cap.sym);
            }
            self.var_cp_types = old_var_cp_types;
            self.local_renames = old_arm_local_renames;
            if let Some((l, d, c)) = saved_arm_scope {
                self.locals = l;
                self.var_scope_depth = d;
                self.const_vars = c;
            }

            let inner_check = if pat_cond == "true" && guard_cond == "true" {
                format!("{}{} {}", inner_setup, pat_binds, body_code)
            } else if guard_cond == "true" {
                format!(
                    "{}if ({}) {{ {} {} }}",
                    inner_setup, pat_cond, pat_binds, body_code
                )
            } else if pat_cond == "true" {
                format!(
                    "{}{} if ({}) {{ {} }}",
                    inner_setup, pat_binds, guard_cond, body_code
                )
            } else {
                format!(
                    "{}if ({}) {{ {} if ({}) {{ {} }} }}",
                    inner_setup, pat_cond, pat_binds, guard_cond, body_code
                )
            };

            if outer_cond == "true" {
                arms_code.push_str(&format!("{{ {} }} ", inner_check));
            } else {
                arms_code.push_str(&format!("if ({}) {{ {} }} ", outer_cond, inner_check));
            }
        }

        let disc_init = if has_ptr_capture {
            format!("&({})", disc_code)
        } else {
            disc_code
        };
        if is_expr {
            format!(
                "({}: {{ const {} = {}; _ = &{}; {} unreachable; }})",
                blk_label, disc_decl_var, disc_init, disc_decl_var, arms_code
            )
        } else {
            format!(
                "{}: {{ const {} = {}; _ = &{}; {} }}",
                blk_label, disc_decl_var, disc_init, disc_decl_var, arms_code
            )
        }
    }

    pub(crate) fn generate_err_value(
        &mut self,
        err_inner: &Expr,
        target_err: Option<&ErrorType>,
    ) -> String {
        match err_inner {
            Expr::Lit(Lit::Str(s)) => {
                format!("Err.init(0, \"{}\")", Self::escape_zig_string(s))
            }
            Expr::Lit(Lit::Int(c)) => {
                format!("Err.init({}, \"\")", c)
            }
            Expr::EnumInit(ei) if ei.enum_name.sym.is_empty() => {
                if let Some(dst_err) = target_err {
                    let dst_zig = self.map_error_type(dst_err);
                    if self.error_sets.contains_key(&dst_zig) || dst_zig == "anyerror" {
                        return format!("error.{}", ei.variant_name.sym);
                    }
                    if ei.fields.is_none() && ei.tuple_args.is_none() {
                        return format!("@as({}, .{})", dst_zig, ei.variant_name.sym);
                    }
                    let val_expr = self.generate_expr(err_inner);
                    if val_expr.starts_with(".{") {
                        return format!("{}{}", dst_zig, &val_expr[1..]);
                    }
                    return format!("cp_convert_err({}, {})", dst_zig, val_expr);
                }
                self.generate_expr(err_inner)
            }
            Expr::Ident(id)
                if !self.locals.contains_key(&id.sym)
                    && !self.var_cp_types.contains_key(&id.sym)
                    && !self.is_class_field(&id.sym)
                    && !self.is_static_class_field(&id.sym) =>
            {
                if let Some(dst_err) = target_err {
                    let dst_zig = self.map_error_type(dst_err);
                    if self.error_sets.contains_key(&dst_zig) || dst_zig == "anyerror" {
                        return format!("error.{}", id.sym);
                    }
                    return format!("@as({}, .{})", dst_zig, id.sym);
                }
                format!(".{}", id.sym)
            }
            Expr::Member(mem) => {
                if let Expr::Ident(oid) = &*mem.obj {
                    if self.enum_defs.contains_key(&oid.sym)
                        || self.error_sets.contains_key(&oid.sym)
                    {
                        if let Some(dst_err) = target_err {
                            self.verify_error_type_compatibility(
                                &ErrorType::Named(oid.clone()),
                                dst_err,
                            );
                            let dst_zig = self.map_error_type(dst_err);
                            return format!(
                                "cp_convert_err({}, {}.{})",
                                dst_zig, oid.sym, mem.prop.sym
                            );
                        }
                        return format!("{}.{}", oid.sym, mem.prop.sym);
                    }
                }
                let raw = self.generate_expr(err_inner);
                if let Some(dst_err) = target_err {
                    let dst_zig = self.map_error_type(dst_err);
                    format!("cp_convert_err({}, {})", dst_zig, raw)
                } else {
                    raw
                }
            }
            Expr::Call(call) => {
                if let Expr::Member(mem) = &*call.callee {
                    if let Expr::Ident(oid) = &*mem.obj {
                        if self.enum_defs.contains_key(&oid.sym) {
                            if let Some(dst_err) = target_err {
                                self.verify_error_type_compatibility(
                                    &ErrorType::Named(oid.clone()),
                                    dst_err,
                                );
                                let dst_zig = self.map_error_type(dst_err);
                                let raw = self.generate_expr(err_inner);
                                return format!("cp_convert_err({}, {})", dst_zig, raw);
                            }
                        }
                    }
                }
                let raw = self.generate_expr(err_inner);
                if let Some(dst_err) = target_err {
                    let dst_zig = self.map_error_type(dst_err);
                    format!("cp_convert_err({}, {})", dst_zig, raw)
                } else {
                    raw
                }
            }
            Expr::BoxNew(_) => {
                let old_box = self.expected_box_trait.clone();
                if let Some(ErrorType::BoxDyn(tr_id)) = target_err {
                    self.expected_box_trait = Some(tr_id.sym.clone());
                }
                let raw = self.generate_expr(err_inner);
                self.expected_box_trait = old_box;
                raw
            }
            _ => {
                if let Expr::Ident(id) = err_inner {
                    if let Some(Type::Ref(src_id)) = self.var_cp_types.get(&id.sym).cloned() {
                        if let Some(dst_err) = target_err {
                            self.verify_error_type_compatibility(
                                &ErrorType::Named(src_id),
                                dst_err,
                            );
                        }
                    } else if let Some(Type::BoxDyn(tr_id)) =
                        self.var_cp_types.get(&id.sym).cloned()
                    {
                        if let Some(dst_err) = target_err {
                            self.verify_error_type_compatibility(
                                &ErrorType::BoxDyn(tr_id),
                                dst_err,
                            );
                        }
                        self.check_active_borrows_before_move(&id.sym);
                        let gen = self.generate_expr(err_inner);
                        self.moved_vars.insert(id.sym.clone());
                        if !self.is_state_machine {
                            return format!(
                                "(blk_emv: {{ __{}_moved = true; break :blk_emv {}; }})",
                                id.sym, gen
                            );
                        }
                        return gen;
                    }
                }
                let raw = self.generate_expr(err_inner);
                if let Some(dst_err) = target_err {
                    let dst_zig = self.map_error_type(dst_err);
                    format!("cp_convert_err({}, {})", dst_zig, raw)
                } else {
                    raw
                }
            }
        }
    }

    pub(crate) fn is_value_container_payload(&self, ty: &Type) -> bool {
        match ty {
            Type::FixedArray(_, _) | Type::Object(_) => true,
            Type::Ref(id) => {
                if Self::returns_borrowed_view(ty) {
                    return false;
                }
                if matches!(
                    id.sym.as_str(),
                    "u8" | "i8"
                        | "u16"
                        | "i16"
                        | "u32"
                        | "i32"
                        | "u64"
                        | "i64"
                        | "u128"
                        | "i128"
                        | "usize"
                        | "isize"
                        | "f16"
                        | "f32"
                        | "f64"
                        | "f128"
                        | "bool"
                        | "void"
                        | "anyerror"
                        | "type"
                        | "comptime_int"
                        | "comptime_float"
                ) {
                    return false;
                }
                if let Some(en) = self.enum_defs.get(&id.sym) {
                    let is_pure = !en.variants.iter().any(|v| {
                        v.fields.is_some() || v.tuple_type.is_some() || v.from_err.is_some()
                    });
                    if is_pure {
                        return false;
                    }
                }
                true
            }
            _ => false,
        }
    }

    pub(crate) fn lookup_self_variant_payload_ty(&self, variant_name: &str) -> Option<Type> {
        let c = self.current_class_name.as_ref()?;
        if let Some(cls) = self.class_defs.get(c) {
            if let Some(f) = cls.fields.iter().find(|f| f.ident.sym == variant_name) {
                return Some(f.ty.clone());
            }
        }
        if let Some(en) = self.enum_defs.get(c) {
            if let Some(v) = en.variants.iter().find(|v| v.ident.sym == variant_name) {
                if let Some(tty) = &v.tuple_type {
                    return Some(tty.clone());
                }
            }
        }
        None
    }

    fn walk_capture_usage_expr(
        expr: &Expr,
        name: &str,
        has_deref_use: &mut bool,
        has_bare_use: &mut bool,
    ) {
        match expr {
            Expr::Ident(id) => {
                if id.sym == name {
                    *has_bare_use = true;
                }
            }
            Expr::Slice(s) => {
                if matches!(&*s.obj, Expr::Ident(id) if id.sym == name) {
                    *has_deref_use = true;
                } else {
                    Self::walk_capture_usage_expr(&s.obj, name, has_deref_use, has_bare_use);
                }
                if let Some(st) = &s.start {
                    Self::walk_capture_usage_expr(st, name, has_deref_use, has_bare_use);
                }
                if let Some(e) = &s.end {
                    Self::walk_capture_usage_expr(e, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Index { obj, index } => {
                if matches!(&**obj, Expr::Ident(id) if id.sym == name) {
                    *has_deref_use = true;
                } else {
                    Self::walk_capture_usage_expr(obj, name, has_deref_use, has_bare_use);
                }
                Self::walk_capture_usage_expr(index, name, has_deref_use, has_bare_use);
            }
            Expr::Member(m) | Expr::OptMember(m) => {
                if matches!(&*m.obj, Expr::Ident(id) if id.sym == name) {
                    *has_deref_use = true;
                } else {
                    Self::walk_capture_usage_expr(&m.obj, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Call(c) | Expr::OptCall(c) | Expr::New(c) => {
                Self::walk_capture_usage_expr(&c.callee, name, has_deref_use, has_bare_use);
                for a in &c.args {
                    Self::walk_capture_usage_expr(a, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Bin(b) => {
                Self::walk_capture_usage_expr(&b.left, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_expr(&b.right, name, has_deref_use, has_bare_use);
            }
            Expr::Deref(inner)
            | Expr::Unwrap(inner)
            | Expr::BitNot(inner)
            | Expr::Neg(inner)
            | Expr::ComptimeExpr(inner)
            | Expr::Question(inner)
            | Expr::ErrWrap(inner)
            | Expr::BoxNew(inner)
            | Expr::Await(inner)
            | Expr::Move(inner)
            | Expr::Borrow(inner, _)
            | Expr::ReflectOf { expr: inner, .. } => {
                Self::walk_capture_usage_expr(inner, name, has_deref_use, has_bare_use);
            }
            Expr::EnumInit(e) => {
                if let Some(fs) = &e.fields {
                    for f in fs {
                        Self::walk_capture_usage_expr(&f.val, name, has_deref_use, has_bare_use);
                    }
                }
                if let Some(args) = &e.tuple_args {
                    for a in args {
                        Self::walk_capture_usage_expr(a, name, has_deref_use, has_bare_use);
                    }
                }
            }
            Expr::Object(fs) | Expr::Dict(fs) => {
                for f in fs {
                    Self::walk_capture_usage_expr(&f.val, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Array(elems) => {
                for e in elems {
                    Self::walk_capture_usage_expr(e, name, has_deref_use, has_bare_use);
                }
            }
            Expr::QuestionFallback { expr, fallback, .. } => {
                Self::walk_capture_usage_expr(expr, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_expr(fallback, name, has_deref_use, has_bare_use);
            }
            Expr::NullCoalesce { left, right } => {
                Self::walk_capture_usage_expr(left, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_expr(right, name, has_deref_use, has_bare_use);
            }
            Expr::Cast { expr, .. } => {
                Self::walk_capture_usage_expr(expr, name, has_deref_use, has_bare_use);
            }
            Expr::If {
                test, cons, alt, ..
            } => {
                Self::walk_capture_usage_expr(test, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_expr(cons, name, has_deref_use, has_bare_use);
                if let Some(a) = alt {
                    Self::walk_capture_usage_expr(a, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Builtin(b) => {
                for a in &b.args {
                    Self::walk_capture_usage_expr(a, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Unsafe(b) | Expr::Comptime(b) | Expr::Arena(b) => {
                for s in &b.body {
                    Self::walk_capture_usage_stmt(s, name, has_deref_use, has_bare_use);
                }
            }
            Expr::LabeledBlock { block, .. } => {
                for s in &block.body {
                    Self::walk_capture_usage_stmt(s, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Break(_, val) | Expr::Return(_, val) | Expr::LabeledBreak(_, _, val) => {
                if let Some(v) = val {
                    Self::walk_capture_usage_expr(v, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Match(m) => {
                Self::walk_capture_usage_expr(&m.disc, name, has_deref_use, has_bare_use);
                for arm in &m.arms {
                    if let Some(g) = &arm.guard {
                        Self::walk_capture_usage_expr(g, name, has_deref_use, has_bare_use);
                    }
                    Self::walk_capture_usage_stmt(&arm.body, name, has_deref_use, has_bare_use);
                }
            }
            Expr::Catch { expr, body, .. } => {
                Self::walk_capture_usage_expr(expr, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_stmt(body, name, has_deref_use, has_bare_use);
            }
            Expr::Zig(z) => {
                if Self::code_contains_word(&z.code, name) {
                    *has_bare_use = true;
                }
            }
            _ => {}
        }
    }

    fn walk_capture_usage_stmt(
        stmt: &Stmt,
        name: &str,
        has_deref_use: &mut bool,
        has_bare_use: &mut bool,
    ) {
        match stmt {
            Stmt::Expr(e) => Self::walk_capture_usage_expr(e, name, has_deref_use, has_bare_use),
            Stmt::Return(r) => {
                if let Some(arg) = &r.arg {
                    Self::walk_capture_usage_expr(arg, name, has_deref_use, has_bare_use);
                }
            }
            Stmt::Block(b)
            | Stmt::UnsafeBlock(b)
            | Stmt::ComptimeBlock(b)
            | Stmt::ArenaBlock(b) => {
                for s in &b.body {
                    Self::walk_capture_usage_stmt(s, name, has_deref_use, has_bare_use);
                }
            }
            Stmt::Var(v) => {
                if let Some(init) = &v.init {
                    Self::walk_capture_usage_expr(init, name, has_deref_use, has_bare_use);
                }
            }
            Stmt::If(i) => {
                Self::walk_capture_usage_expr(&i.test, name, has_deref_use, has_bare_use);
                Self::walk_capture_usage_stmt(&i.cons, name, has_deref_use, has_bare_use);
                if let Some(alt) = &i.alt {
                    Self::walk_capture_usage_stmt(alt, name, has_deref_use, has_bare_use);
                }
            }
            _ => {}
        }
    }

    pub(crate) fn should_auto_ptr_capture_self_variant(
        &self,
        variant_name: &str,
        cap_name: &str,
        arm_body: &Stmt,
    ) -> bool {
        let Some(payload_ty) = self.lookup_self_variant_payload_ty(variant_name) else {
            return false;
        };
        if !self.is_value_container_payload(&payload_ty) {
            return false;
        }
        let mut has_deref_use = false;
        let mut has_bare_use = false;
        Self::walk_capture_usage_stmt(arm_body, cap_name, &mut has_deref_use, &mut has_bare_use);
        has_deref_use && !has_bare_use
    }
}
