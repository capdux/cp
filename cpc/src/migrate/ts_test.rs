// TypeScript Test Suite -> CP `cap:test` Lowering Pass
// Converts TS test files (`*.test.ts`, `*.spec.ts`, `__tests__/*`, or files importing
// `bun:test`, `@playwright/test`, `vitest`, `node:test`) into runnable CP `cap:test` code:
//   - Rewrites test library imports to `import { test, expect_eq } from "cap:test";`
//   - Strips `describe(...)` wrappers while preserving inner `test(...)` calls
//   - Removes `async`/`await` and untyped callback params (`async ({ page }) =>` -> `() =>`)
//   - Lowers `expect(...)` matcher chains into `expect_eq(...)`
//   - Wraps top-level `test(...)` statements into `fn main() { ... }` when no `main` exists

use super::ts::count_braces;

fn is_ident_byte(b: u8) -> bool {
    b.is_ascii_alphanumeric() || b == b'_' || b == b'$'
}

fn split_inline_comment(line: &str) -> (&str, &str) {
    let bytes = line.as_bytes();
    let mut i = 0;
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;
    while i < bytes.len() {
        let b = bytes[i];
        if in_double {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'"' {
                in_double = false;
            }
        } else if in_single {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'\'' {
                in_single = false;
            }
        } else if in_backtick {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'`' {
                in_backtick = false;
            }
        } else if b == b'"' {
            in_double = true;
        } else if b == b'\'' {
            in_single = true;
        } else if b == b'`' {
            in_backtick = true;
        } else if b == b'/' && i + 1 < bytes.len() && bytes[i + 1] == b'/' {
            return (&line[..i], &line[i..]);
        }
        i += 1;
    }
    (line, "")
}

fn find_matching_delim(s: &str, open_idx: usize, open: u8, close: u8) -> Option<usize> {
    let bytes = s.as_bytes();
    if open_idx >= bytes.len() || bytes[open_idx] != open {
        return None;
    }
    let mut depth = 0i32;
    let mut i = open_idx;
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;
    while i < bytes.len() {
        let b = bytes[i];
        if in_double {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'"' {
                in_double = false;
            }
        } else if in_single {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'\'' {
                in_single = false;
            }
        } else if in_backtick {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'`' {
                in_backtick = false;
            }
        } else if b == b'"' {
            in_double = true;
        } else if b == b'\'' {
            in_single = true;
        } else if b == b'`' {
            in_backtick = true;
        } else if b == open {
            depth += 1;
        } else if b == close {
            depth -= 1;
            if depth == 0 {
                return Some(i);
            }
        }
        i += 1;
    }
    None
}

/// Detect whether a TS file is a test file by path or test framework import.
pub fn is_ts_test_file(rel_path: &str, source: &str) -> bool {
    let lower = rel_path.to_ascii_lowercase();
    if lower.ends_with(".test.ts")
        || lower.ends_with(".spec.ts")
        || lower.ends_with(".test.tsx")
        || lower.ends_with(".spec.tsx")
        || lower.ends_with(".test.mts")
        || lower.ends_with(".spec.mts")
        || lower.ends_with(".test.js")
        || lower.ends_with(".spec.js")
        || lower.contains("__tests__/")
        || lower.starts_with("__tests__/")
    {
        return true;
    }

    const TEST_PKGS: &[&str] = &[
        "\"cap:test\"",
        "'cap:test'",
        "\"bun:test\"",
        "'bun:test'",
        "\"@playwright/test\"",
        "'@playwright/test'",
        "\"vitest\"",
        "'vitest'",
        "\"node:test\"",
        "'node:test'",
        "./pageTest",
        "./browserTest",
        "./contextTest",
        "./harness",
        "test as it",
    ];
    TEST_PKGS.iter().any(|pat| source.contains(pat))
}

fn is_test_framework_import_line(trimmed: &str) -> bool {
    if !trimmed.starts_with("import ") {
        return false;
    }
    const TARGETS: &[&str] = &[
        "from \"cap:test\"",
        "from 'cap:test'",
        "from \"bun:test\"",
        "from 'bun:test'",
        "from \"@playwright/test\"",
        "from '@playwright/test'",
        "from \"vitest\"",
        "from 'vitest'",
        "from \"node:test\"",
        "from 'node:test'",
        "pageTest",
        "browserTest",
        "contextTest",
        "./harness",
    ];
    TARGETS.iter().any(|t| trimmed.contains(t))
}

/// Remove standalone `await ` keywords outside of string literals and `//` comments.
pub(crate) fn strip_await_keyword(line: &str) -> String {
    if !line.contains("await") {
        return line.to_string();
    }
    let bytes = line.as_bytes();
    let mut out = String::with_capacity(line.len());
    let mut i = 0;
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;

    while i < bytes.len() {
        let b = bytes[i];
        if !in_double
            && !in_single
            && !in_backtick
            && b == b'/'
            && i + 1 < bytes.len()
            && bytes[i + 1] == b'/'
        {
            out.push_str(&line[i..]);
            break;
        }
        if in_double {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'"' {
                in_double = false;
            }
            i += 1;
            continue;
        }
        if in_single {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'\'' {
                in_single = false;
            }
            i += 1;
            continue;
        }
        if in_backtick {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'`' {
                in_backtick = false;
            }
            i += 1;
            continue;
        }
        if b == b'"' {
            in_double = true;
            out.push('"');
            i += 1;
            continue;
        }
        if b == b'\'' {
            in_single = true;
            out.push('\'');
            i += 1;
            continue;
        }
        if b == b'`' {
            in_backtick = true;
            out.push('`');
            i += 1;
            continue;
        }

        if i + 5 <= bytes.len() && &bytes[i..i + 5] == b"await" {
            let prev_ok = i == 0 || !is_ident_byte(bytes[i - 1]);
            let next_b = bytes.get(i + 5).copied();
            let next_ok = matches!(next_b, Some(b' ') | Some(b'\t') | Some(b'('));
            if prev_ok && next_ok {
                i += 5;
                while i < bytes.len() && (bytes[i] == b' ' || bytes[i] == b'\t') {
                    i += 1;
                }
                continue;
            }
        }

        let ch = line[i..].chars().next().unwrap();
        out.push(ch);
        i += ch.len_utf8();
    }
    out
}

/// Strip `async ` before arrow callbacks `async (...) =>` outside strings/comments.
fn strip_async_arrows(line: &str) -> String {
    if !line.contains("async") {
        return line.to_string();
    }
    let bytes = line.as_bytes();
    let mut out = String::with_capacity(line.len());
    let mut i = 0;
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;

    while i < bytes.len() {
        let b = bytes[i];
        if !in_double
            && !in_single
            && !in_backtick
            && b == b'/'
            && i + 1 < bytes.len()
            && bytes[i + 1] == b'/'
        {
            out.push_str(&line[i..]);
            break;
        }
        if in_double {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'"' {
                in_double = false;
            }
            i += 1;
            continue;
        }
        if in_single {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'\'' {
                in_single = false;
            }
            i += 1;
            continue;
        }
        if in_backtick {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'`' {
                in_backtick = false;
            }
            i += 1;
            continue;
        }
        if b == b'"' {
            in_double = true;
            out.push('"');
            i += 1;
            continue;
        }
        if b == b'\'' {
            in_single = true;
            out.push('\'');
            i += 1;
            continue;
        }
        if b == b'`' {
            in_backtick = true;
            out.push('`');
            i += 1;
            continue;
        }

        if i + 5 <= bytes.len() && &bytes[i..i + 5] == b"async" {
            let prev_ok = i == 0 || !is_ident_byte(bytes[i - 1]);
            let rest = &line[i + 5..];
            let trimmed_rest = rest.trim_start();
            let is_async_arrow = trimmed_rest.starts_with('(') && rest.contains("=>");
            if prev_ok && is_async_arrow {
                i += 5;
                while i < bytes.len() && (bytes[i] == b' ' || bytes[i] == b'\t') {
                    i += 1;
                }
                continue;
            }
        }

        let ch = line[i..].chars().next().unwrap();
        out.push(ch);
        i += ch.len_utf8();
    }
    out
}

/// Normalize `test("name", async ({ page }) => {` / `it("name", async (_p) => {`
/// to `test("name", () => {`.
fn normalize_test_call_line(line: &str) -> String {
    let indent_len = line.len() - line.trim_start().len();
    let indent = &line[..indent_len];
    let trimmed = line.trim();

    // Comment out runtime test annotation/modifier calls without a test callback
    // (e.g. `it.fail(true, "reason");`, `test.fixme(...)`, `test.slow()`, `test.skip(cond, "msg");`, `it.setTimeout(...)`)
    let is_modifier_call = trimmed.starts_with("it.fail(")
        || trimmed.starts_with("it.fixme(")
        || trimmed.starts_with("it.slow(")
        || trimmed.starts_with("it.setTimeout(")
        || trimmed.starts_with("it.use(")
        || trimmed.starts_with("it.info(")
        || trimmed.starts_with("test.fail(")
        || trimmed.starts_with("test.fixme(")
        || trimmed.starts_with("test.slow(")
        || trimmed.starts_with("test.setTimeout(")
        || trimmed.starts_with("test.use(")
        || trimmed.starts_with("test.info(")
        || ((trimmed.starts_with("it.skip(") || trimmed.starts_with("test.skip(")) && {
            let after = trimmed
                .split_once('(')
                .map(|(_, r)| r.trim_start())
                .unwrap_or("");
            !(after.starts_with('"') || after.starts_with('\'') || after.starts_with('`'))
                || !trimmed.contains("=>")
        });
    if is_modifier_call {
        return format!("{}// [cap-migrate] {}", indent, trimmed);
    }

    let rest_after_callee = if let Some(r) = trimmed.strip_prefix("test(") {
        Some(r)
    } else if let Some(r) = trimmed.strip_prefix("it(") {
        Some(r)
    } else if let Some(r) = trimmed.strip_prefix("test.only(") {
        Some(r)
    } else if let Some(r) = trimmed.strip_prefix("test.skip(") {
        Some(r)
    } else if let Some(r) = trimmed.strip_prefix("it.only(") {
        Some(r)
    } else if let Some(r) = trimmed.strip_prefix("it.skip(") {
        Some(r)
    } else {
        None
    };

    let Some(args_rest) = rest_after_callee else {
        return line.to_string();
    };

    // Find the top-level comma separating test name and callback
    let bytes = args_rest.as_bytes();
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;
    let mut depth_paren = 0i32;
    let mut comma_idx = None;
    let mut i = 0;
    while i < bytes.len() {
        let b = bytes[i];
        if in_double {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'"' {
                in_double = false;
            }
        } else if in_single {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'\'' {
                in_single = false;
            }
        } else if in_backtick {
            if b == b'\\' {
                i += 2;
                continue;
            }
            if b == b'`' {
                in_backtick = false;
            }
        } else {
            match b {
                b'"' => in_double = true,
                b'\'' => in_single = true,
                b'`' => in_backtick = true,
                b'(' => depth_paren += 1,
                b')' => depth_paren -= 1,
                b',' if depth_paren == 0 => {
                    comma_idx = Some(i);
                    break;
                }
                _ => {}
            }
        }
        i += 1;
    }

    let Some(cidx) = comma_idx else {
        return format!("{}test({}", indent, args_rest);
    };

    let name_arg = args_rest[..cidx].trim();
    let mut cb = args_rest[cidx + 1..].trim_start();
    // Support 3-arg Playwright `test("name", { annotation: ... }, async (...) => {`
    if cb.starts_with('{') {
        if let Some(close_b) = find_matching_delim(cb, 0, b'{', b'}') {
            let after_opts = cb[close_b + 1..].trim_start();
            if let Some(after_comma) = after_opts.strip_prefix(',') {
                cb = after_comma.trim_start();
            }
        }
    }
    if let Some(r) = cb.strip_prefix("async ") {
        cb = r.trim_start();
    }
    // Support `async function({ page }) {` / `function({ page }) {` / `function name({ page }) {`
    if let Some(after_fn) = cb.strip_prefix("function") {
        let after_fn_trim = after_fn.trim_start();
        if after_fn_trim.starts_with('(') {
            cb = after_fn_trim;
        } else if let Some(lp) = after_fn_trim.find('(') {
            let fn_name = after_fn_trim[..lp].trim();
            if fn_name
                .chars()
                .all(|c| c.is_ascii_alphanumeric() || c == '_')
            {
                cb = &after_fn_trim[lp..];
            }
        }
    }

    // Rewrite `(...) => <tail>` / `function(...) {` to `() => <tail>` so CP `test(name, () => { ... })` matches signature
    // and inject local stub bindings for destructured Playwright fixtures like `({ page, server })`
    if cb.starts_with('(') {
        if let Some(close_p) = find_matching_delim(cb, 0, b'(', b')') {
            let param_inner = cb[1..close_p].trim();
            // Split top-level comma-separated params respecting `{ ... }`, `[ ... ]`, `( ... )`
            let mut top_parts: Vec<&str> = Vec::new();
            {
                let mut depth = 0i32;
                let mut start = 0usize;
                for (bi, ch) in param_inner.char_indices() {
                    match ch {
                        '{' | '[' | '(' => depth += 1,
                        '}' | ']' | ')' => depth -= 1,
                        ',' if depth == 0 => {
                            top_parts.push(&param_inner[start..bi]);
                            start = bi + 1;
                        }
                        _ => {}
                    }
                }
                top_parts.push(&param_inner[start..]);
            }
            let mut fixture_names: Vec<String> = Vec::new();
            for top_part in top_parts {
                let tp = top_part.trim();
                if tp.is_empty() || tp.starts_with("...") {
                    continue;
                }
                if tp.starts_with('{') {
                    if let Some(cb_end) = find_matching_delim(tp, 0, b'{', b'}') {
                        let obj_inner = &tp[1..cb_end];
                        for part in obj_inner.split(',') {
                            let pt = part.trim();
                            if pt.is_empty() || pt.starts_with("...") {
                                continue;
                            }
                            let no_def = pt.split('=').next().unwrap_or("").trim();
                            let bind_name = if let Some((_, alias)) = no_def.split_once(':') {
                                alias.trim()
                            } else {
                                no_def
                            };
                            if !bind_name.is_empty()
                                && bind_name != "_"
                                && bind_name
                                    .chars()
                                    .all(|c| c.is_ascii_alphanumeric() || c == '_')
                            {
                                fixture_names.push(bind_name.to_string());
                            }
                        }
                    }
                } else {
                    let no_def = tp.split('=').next().unwrap_or("").trim();
                    let bind_name = no_def
                        .split(':')
                        .next()
                        .unwrap_or("")
                        .trim()
                        .trim_end_matches('?')
                        .trim();
                    let is_placeholder = bind_name == "_p"
                        || (bind_name.starts_with("_p")
                            && bind_name[2..].chars().all(|c| c.is_ascii_digit()));
                    if !bind_name.is_empty()
                        && bind_name != "_"
                        && !is_placeholder
                        && bind_name
                            .chars()
                            .next()
                            .map(|c| c.is_ascii_alphabetic() || c == '_')
                            .unwrap_or(false)
                        && bind_name
                            .chars()
                            .all(|c| c.is_ascii_alphanumeric() || c == '_')
                    {
                        fixture_names.push(bind_name.to_string());
                    }
                }
            }
            let after_p = cb[close_p + 1..].trim_start();
            let after_body_opt = after_p.strip_prefix("=>").or_else(|| {
                if after_p.starts_with('{') {
                    Some(after_p)
                } else {
                    None
                }
            });
            if let Some(after_arrow) = after_body_opt {
                let arrow_sep = if after_arrow.starts_with('{') {
                    " "
                } else {
                    ""
                };
                if !fixture_names.is_empty() {
                    if let Some(lb) = after_arrow.find('{') {
                        let mut decls = String::new();
                        for fname in &fixture_names {
                            decls.push_str(&format!(" let {} = {{}};", fname));
                        }
                        return format!(
                            "{}test({}, () =>{}{}{}{}",
                            indent,
                            name_arg,
                            arrow_sep,
                            &after_arrow[..=lb],
                            decls,
                            &after_arrow[lb + 1..]
                        );
                    }
                }
                return format!(
                    "{}test({}, () =>{}{}",
                    indent, name_arg, arrow_sep, after_arrow
                );
            }
        }
    }

    format!("{}test({}, {}", indent, name_arg, cb)
}

/// Lower `expect(a).<matcher>(b)`, `expect.poll(() => a).<matcher>(b)`, `expect.soft(a).<matcher>(b)` chains to CP `expect_eq(...)`.
pub fn rewrite_ts_expect_calls(line: &str) -> String {
    if !line.contains("expect(") && !line.contains("expect.poll(") && !line.contains("expect.soft(")
    {
        return line.to_string();
    }
    let (code_part, comment_part) = split_inline_comment(line);
    let bytes = code_part.as_bytes();
    let mut out = String::with_capacity(code_part.len() + 32);
    let mut i = 0;
    let mut in_double = false;
    let mut in_single = false;
    let mut in_backtick = false;

    while i < bytes.len() {
        let b = bytes[i];
        if in_double {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'"' {
                in_double = false;
            }
            i += 1;
            continue;
        }
        if in_single {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'\'' {
                in_single = false;
            }
            i += 1;
            continue;
        }
        if in_backtick {
            out.push(b as char);
            if b == b'\\' && i + 1 < bytes.len() {
                i += 1;
                out.push(bytes[i] as char);
            } else if b == b'`' {
                in_backtick = false;
            }
            i += 1;
            continue;
        }
        if b == b'"' {
            in_double = true;
            out.push('"');
            i += 1;
            continue;
        }
        if b == b'\'' {
            in_single = true;
            out.push('\'');
            i += 1;
            continue;
        }
        if b == b'`' {
            in_backtick = true;
            out.push('`');
            i += 1;
            continue;
        }

        let expect_prefix_len = if i + 12 <= bytes.len()
            && (&bytes[i..i + 12] == b"expect.poll(" || &bytes[i..i + 12] == b"expect.soft(")
        {
            Some(12usize)
        } else if i + 7 <= bytes.len() && &bytes[i..i + 7] == b"expect(" {
            Some(7usize)
        } else {
            None
        };
        if let Some(plen) = expect_prefix_len {
            let prev_ok = i == 0 || !is_ident_byte(bytes[i - 1]);
            if prev_ok {
                if let Some(close_expect) = find_matching_delim(code_part, i + plen - 1, b'(', b')')
                {
                    let full_expect_args = code_part[i + plen..close_expect].trim();
                    // Strip optional 2nd custom-message arg in `expect(actual, "msg")`
                    let raw_actual = {
                        let ab = full_expect_args.as_bytes();
                        let mut d_p = 0i32;
                        let mut d_b = 0i32;
                        let mut d_c = 0i32;
                        let mut in_s = false;
                        let mut in_d = false;
                        let mut in_t = false;
                        let mut first_comma = None;
                        let mut k = 0usize;
                        while k < ab.len() {
                            let c = ab[k];
                            if in_s || in_d || in_t {
                                if c == b'\\' && k + 1 < ab.len() {
                                    k += 2;
                                    continue;
                                }
                                if (in_s && c == b'\'')
                                    || (in_d && c == b'"')
                                    || (in_t && c == b'`')
                                {
                                    in_s = false;
                                    in_d = false;
                                    in_t = false;
                                }
                                k += 1;
                                continue;
                            }
                            match c {
                                b'\'' => in_s = true,
                                b'"' => in_d = true,
                                b'`' => in_t = true,
                                b'(' => d_p += 1,
                                b')' => d_p -= 1,
                                b'[' => d_b += 1,
                                b']' => d_b -= 1,
                                b'{' => d_c += 1,
                                b'}' => d_c -= 1,
                                b',' if d_p == 0 && d_b == 0 && d_c == 0 => {
                                    first_comma = Some(k);
                                    break;
                                }
                                _ => {}
                            }
                            k += 1;
                        }
                        match first_comma {
                            Some(idx) => full_expect_args[..idx].trim(),
                            None => full_expect_args,
                        }
                    };
                    let actual = if plen == 12 {
                        let unwrapped = raw_actual
                            .strip_prefix("() =>")
                            .or_else(|| raw_actual.strip_prefix("()=>"))
                            .map(|s| s.trim());
                        match unwrapped {
                            Some(expr) if !expr.starts_with('{') => expr,
                            _ => raw_actual,
                        }
                    } else {
                        raw_actual
                    };
                    let mut pos = close_expect + 1;
                    while pos < bytes.len() && (bytes[pos] == b' ' || bytes[pos] == b'\t') {
                        pos += 1;
                    }
                    if pos < bytes.len() && bytes[pos] == b'.' {
                        pos += 1;
                        let mut negated = false;
                        if code_part[pos..].starts_with("not.") {
                            negated = true;
                            pos += 4;
                        }
                        let m_start = pos;
                        while pos < bytes.len()
                            && (bytes[pos].is_ascii_alphanumeric() || bytes[pos] == b'_')
                        {
                            pos += 1;
                        }
                        let matcher = &code_part[m_start..pos];
                        if pos < bytes.len() && bytes[pos] == b'(' {
                            if let Some(close_m) = find_matching_delim(code_part, pos, b'(', b')') {
                                let expected = code_part[pos + 1..close_m].trim();
                                let lowered = match matcher {
                                    "toBe" | "toEqual" | "toStrictEqual" => {
                                        if negated {
                                            Some(format!(
                                                "expect_eq({} != {}, true)",
                                                actual, expected
                                            ))
                                        } else {
                                            Some(format!("expect_eq({}, {})", actual, expected))
                                        }
                                    }
                                    "toBeTruthy" => {
                                        let target = if negated { "false" } else { "true" };
                                        Some(format!("expect_eq({}, {})", actual, target))
                                    }
                                    "toBeFalsy" => {
                                        let target = if negated { "true" } else { "false" };
                                        Some(format!("expect_eq({}, {})", actual, target))
                                    }
                                    "toBeNull" | "toBeUndefined" => {
                                        let op = if negated { "!=" } else { "==" };
                                        Some(format!("expect_eq({} {} null, true)", actual, op))
                                    }
                                    "toBeDefined" => {
                                        let op = if negated { "==" } else { "!=" };
                                        Some(format!("expect_eq({} {} null, true)", actual, op))
                                    }
                                    "toContain" => {
                                        let op = if negated { "==" } else { "!=" };
                                        Some(format!(
                                            "expect_eq(std.mem.indexOf(u8, {}, {}) {} null, true)",
                                            actual, expected, op
                                        ))
                                    }
                                    "toBeGreaterThan" => {
                                        let op = if negated { "<=" } else { ">" };
                                        Some(format!(
                                            "expect_eq({} {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toBeGreaterThanOrEqual" => {
                                        let op = if negated { "<" } else { ">=" };
                                        Some(format!(
                                            "expect_eq({} {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toBeLessThan" => {
                                        let op = if negated { ">=" } else { "<" };
                                        Some(format!(
                                            "expect_eq({} {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toBeLessThanOrEqual" => {
                                        let op = if negated { ">" } else { "<=" };
                                        Some(format!(
                                            "expect_eq({} {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toHaveLength" | "toHaveCount" => {
                                        let op = if negated { "!=" } else { "==" };
                                        Some(format!(
                                            "expect_eq(({}).len {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toHaveText" | "toContainText" | "toHaveURL"
                                    | "toHaveTitle" | "toHaveValue" | "toMatch"
                                    | "toMatchObject" => {
                                        let op = if negated { "!=" } else { "==" };
                                        Some(format!(
                                            "expect_eq({} {} {}, true)",
                                            actual, op, expected
                                        ))
                                    }
                                    "toBeVisible" | "toBeChecked" | "toBeEnabled" | "toPass" => {
                                        let target = if negated { "false" } else { "true" };
                                        Some(format!("expect_eq({}, {})", actual, target))
                                    }
                                    "toBeHidden" | "toBeDisabled" => {
                                        let target = if negated { "true" } else { "false" };
                                        Some(format!("expect_eq({}, {})", actual, target))
                                    }
                                    _ => None,
                                };
                                if let Some(rep) = lowered {
                                    out.push_str(&rep);
                                    i = close_m + 1;
                                    continue;
                                }
                            }
                        }
                    }
                }
            }
        }

        let ch = code_part[i..].chars().next().unwrap();
        out.push(ch);
        i += ch.len_utf8();
    }

    out.push_str(comment_part);
    out
}

fn is_describe_open_line(trimmed: &str) -> bool {
    let s = trimmed
        .strip_prefix("await ")
        .unwrap_or(trimmed)
        .trim_start();
    let starts_describe = s.starts_with("describe(")
        || s.starts_with("test.describe(")
        || s.starts_with("describe.only(")
        || s.starts_with("describe.skip(")
        || s.starts_with("test.describe.only(")
        || s.starts_with("test.describe.skip(")
        || s.starts_with("test.step(");
    if !starts_describe {
        return false;
    }
    let (o, c) = count_braces(trimmed);
    o > c
}

fn is_describe_close_line(trimmed: &str) -> bool {
    let (code, _) = split_inline_comment(trimmed);
    let c = code.trim();
    c == "});" || c == "})"
}

/// Wrap top-level `test(...)` statements into `fn main() { ... }` if no `fn main(` exists.
fn wrap_top_level_tests_in_main(code: &str) -> String {
    if code.contains("fn main(") || code.contains("fn main (") {
        return code.to_string();
    }

    let lines: Vec<&str> = code.lines().collect();
    let mut outer_lines: Vec<String> = Vec::with_capacity(lines.len());
    let mut main_lines: Vec<String> = Vec::new();

    let mut brace_depth = 0i32;
    let mut in_test_block = false;
    let mut test_base_indent = 0usize;

    for raw in lines {
        let trimmed = raw.trim();

        if !in_test_block && brace_depth == 0 && trimmed.starts_with("test(") {
            in_test_block = true;
            test_base_indent = raw.len() - raw.trim_start().len();
            let mut stripped = raw.get(test_base_indent..).unwrap_or(trimmed).to_string();
            let (o, c) = count_braces(&stripped);
            brace_depth += o - c;
            if brace_depth <= 0 {
                brace_depth = 0;
                if stripped.trim_end().ends_with(')') {
                    stripped.push(';');
                }
                in_test_block = false;
            }
            main_lines.push(format!("    {}", stripped));
            continue;
        }

        if in_test_block {
            let (o, c) = count_braces(raw);
            brace_depth += o - c;
            let stripped = if raw.len() >= test_base_indent
                && raw[..test_base_indent]
                    .chars()
                    .all(|ch| ch == ' ' || ch == '\t')
            {
                &raw[test_base_indent..]
            } else {
                raw
            };
            if brace_depth <= 0 {
                brace_depth = 0;
                in_test_block = false;
                let mut line_out = stripped.to_string();
                let (code_p, _) = split_inline_comment(&line_out);
                if code_p.trim_end().ends_with("})") {
                    line_out = format!("{};", line_out.trim_end());
                }
                main_lines.push(format!("    {}", line_out));
            } else if stripped.trim().is_empty() {
                main_lines.push(String::new());
            } else {
                main_lines.push(format!("    {}", stripped));
            }
            continue;
        }

        let (o, c) = count_braces(raw);
        brace_depth = (brace_depth + o - c).max(0);
        outer_lines.push(raw.to_string());
    }

    if main_lines.is_empty() {
        return code.to_string();
    }

    let mut result = outer_lines.join("\n");
    if !result.ends_with('\n') {
        result.push('\n');
    }
    if !result.ends_with("\n\n") {
        result.push('\n');
    }
    result.push_str("fn main() {\n");
    for ml in main_lines {
        result.push_str(&ml);
        result.push('\n');
    }
    result.push_str("}\n");
    result
}

/// Full TS test lowering pipeline applied to transpiled CP output before parser self-check.
pub fn lower_ts_test_to_cap_test(cp_code: &str) -> String {
    let (masked_input, utf8_runs) = crate::migrate::ts::mask_non_ascii_utf8(cp_code);
    let cp_code = masked_input.as_str();
    let mut out_lines: Vec<String> = Vec::new();
    let mut emitted_cap_test_import = false;
    let mut brace_depth = 0i32;
    let mut describe_depths: Vec<i32> = Vec::new();

    let raw_lines: Vec<&str> = cp_code.lines().collect();
    let mut li = 0usize;
    while li < raw_lines.len() {
        let mut combined_buf: Option<String> = None;
        let cur_trim = raw_lines[li].trim();
        let starts_test_hdr = cur_trim.starts_with("test(")
            || cur_trim.starts_with("it(")
            || cur_trim.starts_with("test.only(")
            || cur_trim.starts_with("test.skip(")
            || cur_trim.starts_with("test.fixme(")
            || cur_trim.starts_with("test.fail(")
            || cur_trim.starts_with("test.slow(")
            || cur_trim.starts_with("it.only(")
            || cur_trim.starts_with("it.skip(");
        if starts_test_hdr && !cur_trim.contains("=>") && !cur_trim.ends_with(';') {
            let mut merged = raw_lines[li].to_string();
            let mut look = li;
            while look + 1 < raw_lines.len() && look - li < 12 {
                look += 1;
                merged.push(' ');
                merged.push_str(raw_lines[look].trim());
                if merged.contains("=>") && merged.contains('{') {
                    li = look;
                    combined_buf = Some(merged);
                    break;
                }
            }
        }
        let raw_line = combined_buf.as_deref().unwrap_or(raw_lines[li]);
        li += 1;
        let trimmed = raw_line.trim();
        let indent_len = raw_line.len() - raw_line.trim_start().len();
        let indent = &raw_line[..indent_len];

        // 1. Rewrite test framework imports to canonical `cap:test` import
        if brace_depth == 0 && is_test_framework_import_line(trimmed) {
            if !emitted_cap_test_import {
                out_lines.push("import { test, expect_eq } from \"cap:test\";".to_string());
                emitted_cap_test_import = true;
            }
            // Preserve any inline `type Foo` specifiers (e.g. `import { test, type BrowserFactory } from "./harness"`)
            // as lightweight type aliases so downstream parameter annotations resolve cleanly.
            if let (Some(lb), Some(rb)) = (trimmed.find('{'), trimmed.rfind('}')) {
                if rb > lb {
                    for part in trimmed[lb + 1..rb].split(',') {
                        let pt = part.trim();
                        if let Some(after_ty) = pt.strip_prefix("type ") {
                            let tname = after_ty.split_whitespace().last().unwrap_or("").trim();
                            if !tname.is_empty()
                                && tname.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
                            {
                                out_lines.push(format!("type {} = string;", tname));
                            }
                        }
                    }
                }
            }
            continue;
        }

        // 2. Unwrap `describe("...", () => {` and its matching `});`
        if is_describe_open_line(trimmed) {
            describe_depths.push(brace_depth);
            out_lines.push(format!("{}// [cap-test] {}", indent, trimmed));
            continue;
        }
        if is_describe_close_line(trimmed) && describe_depths.last() == Some(&brace_depth) {
            describe_depths.pop();
            out_lines.push(format!("{}// [cap-test] {}", indent, trimmed));
            continue;
        }

        // 3. Lower `test(...)` callback headers, `async`/`await`, and `expect(...)` chains
        let mut line = normalize_test_call_line(raw_line);
        line = strip_async_arrows(&line);
        line = strip_await_keyword(&line);
        line = rewrite_ts_expect_calls(&line);

        let (o, c) = count_braces(&line);
        brace_depth = (brace_depth + o - c).max(0);
        out_lines.push(line);
    }

    // Ensure `import { test, expect_eq } from "cap:test";` is present if test/expect_eq is used
    let mut joined = out_lines.join("\n");
    if !joined.ends_with('\n') {
        joined.push('\n');
    }
    if !emitted_cap_test_import && (joined.contains("test(") || joined.contains("expect_eq(")) {
        let mut with_import = String::with_capacity(joined.len() + 64);
        let mut inserted = false;
        for line in joined.lines() {
            with_import.push_str(line);
            with_import.push('\n');
            if !inserted && line.starts_with("// Migrated from TypeScript") {
                with_import.push_str("\nimport { test, expect_eq } from \"cap:test\";\n");
                inserted = true;
            }
        }
        if !inserted {
            with_import = format!(
                "import {{ test, expect_eq }} from \"cap:test\";\n{}",
                joined
            );
        }
        joined = with_import;
    }

    // Lower Playwright `test.info()` to a lightweight info object stub so Zig keyword `test` is never emitted as a value
    if joined.contains("test.info()") {
        joined = joined.replace(
            "test.info()",
            "({ outputDir: \"\", title: \"\", retry: 0 })",
        );
    }

    // Inject lightweight stubs for any test-runner globals that remain referenced (e.g. multiline expect(), beforeEach)
    let mut test_stubs = String::new();
    for &g in &["expect", "beforeEach", "afterEach", "beforeAll", "afterAll"] {
        let used = joined.lines().any(|l| {
            let t = l.trim();
            if t.starts_with("//")
                || t.starts_with("import ")
                || t.starts_with("export {")
                || t.starts_with("export *")
            {
                return false;
            }
            let bytes = t.as_bytes();
            let mut from = 0;
            while let Some(pos) = t[from..].find(g) {
                let abs = from + pos;
                let prev_ok =
                    abs == 0 || (!is_ident_byte(bytes[abs - 1]) && bytes[abs - 1] != b'.');
                let end = abs + g.len();
                let next_ok = end >= bytes.len() || !is_ident_byte(bytes[end]);
                if prev_ok && next_ok {
                    return true;
                }
                from = abs + g.len();
            }
            false
        });
        let declared = joined.contains(&format!("const {} ", g))
            || joined.contains(&format!("let {} ", g))
            || joined.contains(&format!("fn {}(", g));
        if used && !declared {
            test_stubs.push_str(&format!("const {} = {{}};\n", g));
        }
    }
    if !test_stubs.is_empty() {
        if let Some(pos) = joined.find("\n\n") {
            joined.insert_str(pos + 2, &format!("{}\n", test_stubs));
        } else {
            joined = format!("{}\n{}", test_stubs, joined);
        }
    }

    // 3.5 Deduplicate colliding top-level `const`/`let` names created when multiple `describe(...)` blocks are flattened
    {
        let mut seen_top: std::collections::HashSet<String> = std::collections::HashSet::new();
        let mut rename_stack: Vec<Vec<(String, String)>> = Vec::new();
        let mut bdepth: i32 = 0;
        let mut deduped: Vec<String> = Vec::new();
        for raw_l in joined.lines() {
            let mut l = raw_l.to_string();
            let t = l.trim();
            if t.starts_with("// [cap-test] ") {
                let inner_c = t.trim_start_matches("// [cap-test] ").trim();
                if inner_c.starts_with("});") || inner_c == "})" || inner_c == "}" {
                    rename_stack.pop();
                } else {
                    rename_stack.push(Vec::new());
                }
                deduped.push(l);
                continue;
            }
            // Check for duplicate top-level `const`/`let` declaration inside a flattened describe block
            if bdepth == 0 && !rename_stack.is_empty() {
                let decl_rest = t.strip_prefix("const ").or_else(|| t.strip_prefix("let "));
                if let Some(rest) = decl_rest {
                    let vname: String = rest
                        .chars()
                        .take_while(|c| c.is_ascii_alphanumeric() || *c == '_')
                        .collect();
                    if !vname.is_empty() {
                        if seen_top.contains(&vname) {
                            let mut suffix = 2usize;
                            let mut new_name = format!("{}_{}", vname, suffix);
                            while seen_top.contains(&new_name) {
                                suffix += 1;
                                new_name = format!("{}_{}", vname, suffix);
                            }
                            seen_top.insert(new_name.clone());
                            if let Some(frame) = rename_stack.last_mut() {
                                frame.push((vname.clone(), new_name));
                            }
                        } else {
                            seen_top.insert(vname);
                        }
                    }
                }
            } else if bdepth == 0 {
                let decl_rest = t.strip_prefix("const ").or_else(|| t.strip_prefix("let "));
                if let Some(rest) = decl_rest {
                    let vname: String = rest
                        .chars()
                        .take_while(|c| c.is_ascii_alphanumeric() || *c == '_')
                        .collect();
                    if !vname.is_empty() {
                        seen_top.insert(vname);
                    }
                }
            }
            // Apply active describe-scoped renames to this line (outside strings/comments)
            if rename_stack.iter().any(|f| !f.is_empty()) && !t.starts_with("//") {
                for frame in rename_stack.iter().rev() {
                    for (old_v, new_v) in frame {
                        let lb = l.as_bytes();
                        let pb = old_v.as_bytes();
                        let mut out_l = String::with_capacity(l.len() + 8);
                        let (mut qd, mut qs) = (false, false);
                        let mut k = 0usize;
                        while k < lb.len() {
                            let c = lb[k];
                            if !qd && !qs && c == b'/' && lb.get(k + 1) == Some(&b'/') {
                                out_l.push_str(&l[k..]);
                                break;
                            }
                            if qd {
                                out_l.push(c as char);
                                if c == b'\\' && k + 1 < lb.len() {
                                    k += 1;
                                    out_l.push(lb[k] as char);
                                } else if c == b'"' {
                                    qd = false;
                                }
                                k += 1;
                                continue;
                            }
                            if qs {
                                out_l.push(c as char);
                                if c == b'\\' && k + 1 < lb.len() {
                                    k += 1;
                                    out_l.push(lb[k] as char);
                                } else if c == b'\'' {
                                    qs = false;
                                }
                                k += 1;
                                continue;
                            }
                            if c == b'"' {
                                qd = true;
                                out_l.push('"');
                                k += 1;
                                continue;
                            }
                            if c == b'\'' {
                                qs = true;
                                out_l.push('\'');
                                k += 1;
                                continue;
                            }
                            if lb[k..].starts_with(pb) {
                                let prev_ok =
                                    k == 0 || (!is_ident_byte(lb[k - 1]) && lb[k - 1] != b'.');
                                let next_pos = k + pb.len();
                                let next_ok = next_pos == lb.len() || !is_ident_byte(lb[next_pos]);
                                if prev_ok && next_ok {
                                    out_l.push_str(new_v);
                                    k += pb.len();
                                    continue;
                                }
                            }
                            let ch = l[k..].chars().next().unwrap();
                            out_l.push(ch);
                            k += ch.len_utf8();
                        }
                        l = out_l;
                    }
                }
            }
            let (o, c) = count_braces(&l);
            bdepth = (bdepth + o - c).max(0);
            deduped.push(l);
        }
        joined = deduped.join("\n") + "\n";
    }

    // 4. Wrap top-level `test(...)` statements into `fn main() { ... }`
    let wrapped = wrap_top_level_tests_in_main(&joined);
    crate::migrate::ts::unmask_non_ascii_utf8(&wrapped, &utf8_runs)
}
