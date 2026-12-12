// lib/css/less.cp
// Pure-CP Less CSS Preprocessor Compiler
// Supports @variables, @{interpolation}, arithmetic expressions, nested rules with `&` parent combinator,
// `@media`/`@supports` bubbling, parametric & default-arg mixins, `@import` resolution, `#wiapage-id` scoping, and minification.

const std = @import("std");

pub const LessError = error{
    UnexpectedEof,
    UnclosedBlock,
    CircularImport,
    InvalidSyntax,
    OutOfMemory,
};

/// Optional import loader callback: given `(ctx, import_path)` returns owned Less source bytes or `null`.
pub type LessImportResolver = *const fn ((*anyopaque)?, std.mem.Allocator, []const u8) anyerror!(([]u8)?);

pub struct LessCompileOptions {
    pub minify: bool = false,
    pub page_scope_id: ([]const u8)? = null,
    pub max_import_depth: usize = 16,
    pub resolver: LessImportResolver? = null,
    pub resolver_ctx: (*anyopaque)? = null,

    pub static fn default(): LessCompileOptions {
        return LessCompileOptions{};
    }
}

pub struct LessVar {
    pub name: []const u8,
    pub value: []u8,
}

pub struct LessMixinParam {
    pub name: []const u8,
    pub default_val: ([]const u8)?,
}

pub struct LessMixin {
    pub name: []const u8,
    pub params_raw: []const u8,
    pub body: []const u8,
}

pub struct LessContext {
    pub allocator: std.mem.Allocator,
    pub vars: std.ArrayListUnmanaged(LessVar),
    pub mixins: std.ArrayListUnmanaged(LessMixin),
    pub owned_imports: std.ArrayListUnmanaged([]u8),
    pub options: LessCompileOptions,
    pub import_depth: usize,

    pub static fn init(allocator: std.mem.Allocator, options: LessCompileOptions): LessContext {
        return LessContext{
            .allocator = allocator,
            .vars = .empty,
            .mixins = .empty,
            .owned_imports = .empty,
            .options = options,
            .import_depth = 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.vars.items.len) {
            _.allocator.free(_.vars.items[i].value);
            i += 1;
        }
        _.vars.deinit(_.allocator);
        _.mixins.deinit(_.allocator);
        let j: usize = 0;
        while (j < _.owned_imports.items.len) {
            _.allocator.free(_.owned_imports.items[j]);
            j += 1;
        }
        _.owned_imports.deinit(_.allocator);
    }

    pub fn setVar(*_, name: []const u8, value: []const u8): !void {
        const dup = try _.allocator.dupe(u8, value);
        errdefer _.allocator.free(dup);
        let i: usize = _.vars.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                _.allocator.free(_.vars.items[i].value);
                _.vars.items[i].value = dup;
                return;
            }
        }
        try _.vars.append(_.allocator, LessVar{ .name = name, .value = dup });
    }

    pub fn getVar(name: []const u8): ([]const u8)? {
        let i: usize = _.vars.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                return _.vars.items[i].value;
            }
        }
        return null;
    }

    pub fn addMixin(*_, name: []const u8, params_raw: []const u8, body: []const u8): !void {
        try _.mixins.append(_.allocator, LessMixin{
            .name = name,
            .params_raw = params_raw,
            .body = body,
        });
    }

    pub fn findMixin(name: []const u8): LessMixin? {
        let i: usize = _.mixins.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.mixins.items[i].name, name)) {
                return _.mixins.items[i];
            }
        }
        return null;
    }
}

/// Compile a Less stylesheet string into standard CSS.
pub fn compileLess(allocator: std.mem.Allocator, source: []const u8, options: LessCompileOptions): ![]u8 {
    let ctx = LessContext.init(allocator, options);
    defer ctx.deinit();

    const stripped = try stripLessComments(allocator, source);
    defer allocator.free(stripped);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    try compileBlock(&ctx, stripped, "", "", &out);

    let result = try out.toOwnedSlice(allocator);
    if (scope_id := options.page_scope_id) {
        const replaced = try replaceAll(allocator, result, "#wiapage-id", scope_id);
        allocator.free(result);
        result = replaced;
    }
    if (options.minify) {
        const minified = try minifyCssOutput(allocator, result);
        allocator.free(result);
        result = minified;
    }
    return result;
}

/// Strip `// ...` single-line Less comments while preserving URLs (`http://`, `https://`, `data:`) and strings.
pub fn stripLessComments(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    let in_quote: u8 = 0;
    while (i < src.len) {
        const ch = src[i];
        if (in_quote != 0) {
            try out.append(allocator, ch);
            if (ch == '\\' and i + 1 < src.len) {
                i += 1;
                try out.append(allocator, src[i]);
            } else if (ch == in_quote) {
                in_quote = 0;
            }
            i += 1;
            continue;
        }
        if (ch == '"' or ch == '\'') {
            in_quote = ch;
            try out.append(allocator, ch);
            i += 1;
            continue;
        }
        if (ch == '/' and i + 1 < src.len and src[i + 1] == '*') {
            const close_c = std.mem.indexOfPos(u8, src, i + 2, "*/") orelse (src.len - 2);
            i = if (close_c + 2 <= src.len) close_c + 2 else src.len;
            continue;
        }
        if (ch == '/' and i + 1 < src.len and src[i + 1] == '/') {
            // Preserve `http://` / `https://` / `url(//...)`
            const is_url_slash = (i > 0 and (src[i - 1] == ':' or src[i - 1] == '('));
            if (!is_url_slash) {
                const nl = std.mem.indexOfScalarPos(u8, src, i, '\n') orelse src.len;
                i = nl;
                continue;
            }
        }
        try out.append(allocator, ch);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn compileBlock(
    ctx: *LessContext,
    block: []const u8,
    parent_selector: []const u8,
    enclosing_at: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): anyerror!void {
    const alloc = ctx.allocator;
    let decls: std.ArrayListUnmanaged(u8) = .empty;
    defer decls.deinit(alloc);
    let nested_out: std.ArrayListUnmanaged(u8) = .empty;
    defer nested_out.deinit(alloc);

    let i: usize = 0;
    while (i < block.len) {
        i = skipWs(block, i);
        if (i >= block.len) break;

        // 1. `@import "..." ;`
        if (std.mem.startsWith(u8, block[i..], "@import")) {
            const semi = std.mem.indexOfScalarPos(u8, block, i, ';') orelse block.len;
            const stmt = std.mem.trim(u8, block[i..semi], " \t\r\n");
            if (ctx.options.resolver != null and ctx.import_depth < ctx.options.max_import_depth) {
                if (imp_path := extractImportPath(stmt)) {
                    const resolver = ctx.options.resolver.?;
                    if (loaded := try resolver(ctx.options.resolver_ctx, alloc, imp_path)) {
                        try ctx.owned_imports.append(alloc, loaded);
                        const clean = try stripLessComments(alloc, loaded);
                        defer alloc.free(clean);
                        ctx.import_depth += 1;
                        try compileBlock(ctx, clean, parent_selector, enclosing_at, out);
                        ctx.import_depth -= 1;
                    }
                }
            } else {
                // Keep CSS `@import` verbatim when no resolver is configured.
                try out.appendSlice(alloc, stmt);
                try out.appendSlice(alloc, ";\n");
            }
            i = if (semi < block.len) semi + 1 else block.len;
            continue;
        }

        // Scan forward to next top-level `;` or `{`
        const delim_idx = scanNextDelimiter(block, i);
        if (delim_idx >= block.len) {
            const tail = std.mem.trim(u8, block[i..], " \t\r\n");
            if (tail.len > 0) {
                try handleStatement(ctx, tail, &decls, parent_selector, enclosing_at, &nested_out);
            }
            break;
        }

        if (block[delim_idx] == ';') {
            const stmt = std.mem.trim(u8, block[i..delim_idx], " \t\r\n");
            if (stmt.len > 0) {
                try handleStatement(ctx, stmt, &decls, parent_selector, enclosing_at, &nested_out);
            }
            i = delim_idx + 1;
            continue;
        }

        // Found `{` -> find matching `}`
        const close_brace = findMatchingBrace(block, delim_idx) orelse return LessError.UnclosedBlock;
        const header = std.mem.trim(u8, block[i..delim_idx], " \t\r\n");
        const body = block[delim_idx + 1 .. close_brace];

        // Check if this is a parametric mixin definition `.foo(...) { ... }`
        if (isMixinDefinition(header)) {
            if (lp := std.mem.indexOfScalar(u8, header, '(')) {
                const rp = std.mem.lastIndexOfScalar(u8, header, ')') orelse header.len;
                const mname = std.mem.trim(u8, header[0..lp], " \t");
                const mparams = std.mem.trim(u8, header[lp + 1 .. rp], " \t");
                try ctx.addMixin(mname, mparams, body);
            }
        } else if (header.len > 0 and header[0] == '@') {
            // At-rule block (`@media`, `@supports`, `@keyframes`, `@font-face`, etc.)
            const resolved_hdr = try resolveVarsInText(ctx, header);
            defer alloc.free(resolved_hdr);
            if (std.mem.startsWith(u8, resolved_hdr, "@keyframes") or std.mem.startsWith(u8, resolved_hdr, "@-webkit-keyframes") or std.mem.startsWith(u8, resolved_hdr, "@font-face")) {
                const resolved_body = try resolveVarsInText(ctx, body);
                defer alloc.free(resolved_body);
                try nested_out.appendSlice(alloc, resolved_hdr);
                try nested_out.appendSlice(alloc, " {");
                try nested_out.appendSlice(alloc, resolved_body);
                try nested_out.appendSlice(alloc, "}\n");
            } else {
                // Bubble `@media` / `@supports` around current `parent_selector`
                let inner_css: std.ArrayListUnmanaged(u8) = .empty;
                defer inner_css.deinit(alloc);
                try compileBlock(ctx, body, parent_selector, resolved_hdr, &inner_css);
                if (inner_css.items.len > 0) {
                    try nested_out.appendSlice(alloc, resolved_hdr);
                    try nested_out.appendSlice(alloc, " {\n");
                    try nested_out.appendSlice(alloc, inner_css.items);
                    try nested_out.appendSlice(alloc, "}\n");
                }
            }
        } else {
            // Normal or nested selector rule; also register parameterless `.class` as reusable mixin
            if (isSimpleClassSelector(header)) {
                try ctx.addMixin(header, "", body);
            }
            const resolved_sel = try resolveVarsInText(ctx, header);
            defer alloc.free(resolved_sel);
            const combined = try combineSelectors(alloc, parent_selector, resolved_sel);
            defer alloc.free(combined);
            try compileBlock(ctx, body, combined, enclosing_at, &nested_out);
        }

        i = close_brace + 1;
    }

    if (decls.items.len > 0 and parent_selector.len > 0) {
        try out.appendSlice(alloc, parent_selector);
        try out.appendSlice(alloc, " {\n");
        try out.appendSlice(alloc, decls.items);
        try out.appendSlice(alloc, "}\n");
    }
    if (nested_out.items.len > 0) {
        try out.appendSlice(alloc, nested_out.items);
    }
}

fn handleStatement(
    ctx: *LessContext,
    stmt: []const u8,
    decls: *std.ArrayListUnmanaged(u8),
    parent_selector: []const u8,
    enclosing_at: []const u8,
    nested_out: *std.ArrayListUnmanaged(u8),
): anyerror!void {
    const alloc = ctx.allocator;

    // 1. Variable assignment: `@name: value`
    if (stmt.len > 1 and stmt[0] == '@') {
        if (colon := std.mem.indexOfScalar(u8, stmt, ':')) {
            const vname = std.mem.trim(u8, stmt[0..colon], " \t");
            const raw_val = std.mem.trim(u8, stmt[colon + 1 ..], " \t");
            const resolved = try resolveAndEvalValue(ctx, raw_val);
            defer alloc.free(resolved);
            try ctx.setVar(vname, resolved);
            return;
        }
    }

    // 2. Mixin invocation: `.mixin()` or `.mixin(a, b)` or `.mixin`
    if (stmt.len > 1 and (stmt[0] == '.' or stmt[0] == '#')) {
        const lp_opt = std.mem.indexOfScalar(u8, stmt, '(');
        const mname = if (lp := lp_opt) std.mem.trim(u8, stmt[0..lp], " \t") else std.mem.trim(u8, stmt, " \t");
        if (mixin := ctx.findMixin(mname)) {
            const call_args = if (lp := lp_opt) blk: {
                const rp = std.mem.lastIndexOfScalar(u8, stmt, ')') orelse stmt.len;
                break :blk std.mem.trim(u8, stmt[lp + 1 .. rp], " \t");
            } else "";

            // Bind mixin parameters into a scoped snapshot
            const saved_len = ctx.vars.items.len;
            try bindMixinParams(ctx, mixin.params_raw, call_args);
            try compileBlock(ctx, mixin.body, parent_selector, enclosing_at, nested_out);
            // Also extract direct declarations from mixin body into current `decls` if `parent_selector` is active
            if (parent_selector.len > 0) {
                try extractDirectDecls(ctx, mixin.body, decls);
            }
            // Restore added scoped vars
            while (ctx.vars.items.len > saved_len) {
                const popped = ctx.vars.pop().?;
                alloc.free(popped.value);
            }
            return;
        }
    }

    // 3. Regular CSS declaration `prop: value`
    if (colon := std.mem.indexOfScalar(u8, stmt, ':')) {
        const prop = std.mem.trim(u8, stmt[0..colon], " \t");
        const raw_val = std.mem.trim(u8, stmt[colon + 1 ..], " \t");
        const resolved_prop = try resolveVarsInText(ctx, prop);
        defer alloc.free(resolved_prop);
        const resolved_val = try resolveAndEvalValue(ctx, raw_val);
        defer alloc.free(resolved_val);

        try decls.appendSlice(alloc, "  ");
        try decls.appendSlice(alloc, resolved_prop);
        try decls.appendSlice(alloc, ": ");
        try decls.appendSlice(alloc, resolved_val);
        try decls.appendSlice(alloc, ";\n");
    }
}

fn extractDirectDecls(ctx: *LessContext, body: []const u8, decls: *std.ArrayListUnmanaged(u8)): !void {
    const alloc = ctx.allocator;
    let i: usize = 0;
    while (i < body.len) {
        i = skipWs(body, i);
        if (i >= body.len) break;
        const d = scanNextDelimiter(body, i);
        if (d < body.len and body[d] == '{') {
            const cb = findMatchingBrace(body, d) orelse body.len;
            i = if (cb < body.len) cb + 1 else body.len;
            continue;
        }
        const stmt = std.mem.trim(u8, body[i..d], " \t\r\n");
        if (stmt.len > 0 and stmt[0] != '@' and stmt[0] != '.') {
            if (colon := std.mem.indexOfScalar(u8, stmt, ':')) {
                const prop = std.mem.trim(u8, stmt[0..colon], " \t");
                const raw_val = std.mem.trim(u8, stmt[colon + 1 ..], " \t");
                const rval = try resolveAndEvalValue(ctx, raw_val);
                defer alloc.free(rval);
                try decls.appendSlice(alloc, "  ");
                try decls.appendSlice(alloc, prop);
                try decls.appendSlice(alloc, ": ");
                try decls.appendSlice(alloc, rval);
                try decls.appendSlice(alloc, ";\n");
            }
        }
        i = if (d < body.len) d + 1 else body.len;
    }
}

fn bindMixinParams(ctx: *LessContext, params_raw: []const u8, call_args: []const u8): !void {
    if (params_raw.len == 0) return;
    const alloc = ctx.allocator;
    let arg_list: std.ArrayListUnmanaged([]const u8) = .empty;
    defer arg_list.deinit(alloc);

    if (call_args.len > 0) {
        let pos: usize = 0;
        while (pos < call_args.len) {
            const c = std.mem.indexOfScalarPos(u8, call_args, pos, ',') orelse call_args.len;
            try arg_list.append(alloc, std.mem.trim(u8, call_args[pos..c], " \t"));
            pos = if (c < call_args.len) c + 1 else call_args.len;
        }
    }

    let p_idx: usize = 0;
    let pos: usize = 0;
    while (pos < params_raw.len) {
        const c = std.mem.indexOfScalarPos(u8, params_raw, pos, ',') orelse params_raw.len;
        const pspec = std.mem.trim(u8, params_raw[pos..c], " \t");
        if (pspec.len > 0 and pspec[0] == '@') {
            const colon_opt = std.mem.indexOfScalar(u8, pspec, ':');
            const pname = if (col := colon_opt) std.mem.trim(u8, pspec[0..col], " \t") else pspec;
            const def_val = if (col := colon_opt) std.mem.trim(u8, pspec[col + 1 ..], " \t") else "";
            const chosen = if (p_idx < arg_list.items.len and arg_list.items[p_idx].len > 0) arg_list.items[p_idx] else def_val;
            const resolved = try resolveAndEvalValue(ctx, chosen);
            defer alloc.free(resolved);
            try ctx.vars.append(alloc, LessVar{ .name = pname, .value = try alloc.dupe(u8, resolved) });
        }
        p_idx += 1;
        pos = if (c < params_raw.len) c + 1 else params_raw.len;
    }
}

/// Resolve `@{var}` interpolations and `@var` references inside a value or selector string.
pub fn resolveVarsInText(ctx: *const LessContext, text: []const u8): ![]u8 {
    const alloc = ctx.allocator;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '@') {
            if (i + 1 < text.len and text[i + 1] == '{') {
                if (close_b := std.mem.indexOfScalarPos(u8, text, i + 2, '}')) {
                    const inner = text[i + 2 .. close_b];
                    const key = try std.fmt.allocPrint(alloc, "@{s}", .{inner});
                    defer alloc.free(key);
                    if (val := ctx.getVar(key)) {
                        try out.appendSlice(alloc, val);
                        i = close_b + 1;
                        continue;
                    }
                }
            }
            let j = i + 1;
            while (j < text.len and isIdentChar(text[j])) j += 1;
            if (j > i + 1) {
                const key = text[i..j];
                if (val := ctx.getVar(key)) {
                    try out.appendSlice(alloc, val);
                    i = j;
                    continue;
                }
            }
        }
        try out.append(alloc, text[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Resolve variables and evaluate simple binary arithmetic expressions (`10px + 4px`, `20px * 2`, `100% / 2`).
pub fn resolveAndEvalValue(ctx: *const LessContext, raw: []const u8): ![]u8 {
    const resolved = try resolveVarsInText(ctx, raw);
    const trimmed = std.mem.trim(u8, resolved, " \t");
    if (evaluated := evalSimpleMath(ctx.allocator, trimmed)) {
        ctx.allocator.free(resolved);
        return evaluated;
    }
    return resolved;
}

fn evalSimpleMath(alloc: std.mem.Allocator, expr: []const u8): ([]u8)? {
    // Only evaluate simple `<num><unit> <op> <num><unit>` expressions (not `calc(...)` or CSS custom properties).
    if (std.mem.indexOf(u8, expr, "calc(") != null or std.mem.indexOf(u8, expr, "var(") != null) return null;
    const ops: [4][]const u8 = .{ " + ", " - ", " * ", " / " };
    let oi: usize = 0;
    while (oi < ops.len) {
        if (idx := std.mem.indexOf(u8, expr, ops[oi])) {
            const lhs = std.mem.trim(u8, expr[0..idx], " \t()");
            const rhs = std.mem.trim(u8, expr[idx + 3 ..], " \t()");
            const lnum = parseNumUnit(lhs) orelse return null;
            const rnum = parseNumUnit(rhs) orelse return null;
            const res: f64 = switch (oi) {
                0 => lnum.num + rnum.num,
                1 => lnum.num - rnum.num,
                2 => lnum.num * rnum.num,
                3 => if (rnum.num != 0.0) lnum.num / rnum.num else return null,
                else => return null,
            };
            const unit = if (lnum.unit.len > 0) lnum.unit else rnum.unit;
            const int_v: i64 = @intFromFloat(res);
            if (@as(f64, @floatFromInt(int_v)) == res) {
                return std.fmt.allocPrint(alloc, "{d}{s}", .{ int_v, unit }) catch return null;
            }
            return std.fmt.allocPrint(alloc, "{d:.2}{s}", .{ res, unit }) catch return null;
        }
        oi += 1;
    }
    return null;
}

struct NumUnit {
    pub num: f64,
    pub unit: []const u8,
}

fn parseNumUnit(s: []const u8): NumUnit? {
    if (s.len == 0) return null;
    let i: usize = 0;
    if (s[i] == '-' or s[i] == '+') i += 1;
    let has_digit = false;
    while (i < s.len and ((s[i] >= '0' and s[i] <= '9') or s[i] == '.')) {
        if (s[i] >= '0' and s[i] <= '9') has_digit = true;
        i += 1;
    }
    if (!has_digit) return null;
    const num = std.fmt.parseFloat(f64, s[0..i]) catch return null;
    return NumUnit{ .num = num, .unit = s[i..] };
}

/// Combine comma-separated parent and child selectors supporting `&` parent reference substitution.
pub fn combineSelectors(alloc: std.mem.Allocator, parent: []const u8, child: []const u8): ![]u8 {
    if (parent.len == 0) return alloc.dupe(u8, child);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let p_pos: usize = 0;
    let emitted: usize = 0;
    while (p_pos < parent.len) {
        const p_comma = std.mem.indexOfScalarPos(u8, parent, p_pos, ',') orelse parent.len;
        const p_sel = std.mem.trim(u8, parent[p_pos..p_comma], " \t\r\n");

        let c_pos: usize = 0;
        while (c_pos < child.len) {
            const c_comma = std.mem.indexOfScalarPos(u8, child, c_pos, ',') orelse child.len;
            const c_sel = std.mem.trim(u8, child[c_pos..c_comma], " \t\r\n");
            if (p_sel.len > 0 and c_sel.len > 0) {
                if (emitted > 0) try out.appendSlice(alloc, ", ");
                if (std.mem.indexOfScalar(u8, c_sel, '&') != null) {
                    const replaced = try replaceAll(alloc, c_sel, "&", p_sel);
                    defer alloc.free(replaced);
                    try out.appendSlice(alloc, replaced);
                } else {
                    try out.appendSlice(alloc, p_sel);
                    try out.append(alloc, ' ');
                    try out.appendSlice(alloc, c_sel);
                }
                emitted += 1;
            }
            c_pos = if (c_comma < child.len) c_comma + 1 else child.len;
        }
        p_pos = if (p_comma < parent.len) p_comma + 1 else parent.len;
    }
    return out.toOwnedSlice(alloc);
}

/// Compact CSS whitespace for `options.minify = true`.
pub fn minifyCssOutput(alloc: std.mem.Allocator, css: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let in_quote: u8 = 0;
    while (i < css.len) {
        const ch = css[i];
        if (in_quote != 0) {
            try out.append(alloc, ch);
            if (ch == in_quote) in_quote = 0;
            i += 1;
            continue;
        }
        if (ch == '"' or ch == '\'') {
            in_quote = ch;
            try out.append(alloc, ch);
            i += 1;
            continue;
        }
        if (ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n') {
            while (i < css.len and (css[i] == ' ' or css[i] == '\t' or css[i] == '\r' or css[i] == '\n')) i += 1;
            const prev = if (out.items.len > 0) out.items[out.items.len - 1] else 0;
            const next = if (i < css.len) css[i] else 0;
            const drop_ws = prev == 0 or next == 0 or
                prev == '{' or prev == '}' or prev == ';' or prev == ':' or prev == ',' or
                next == '{' or next == '}' or next == ';' or next == ',' or next == ':';
            if (!drop_ws) try out.append(alloc, ' ');
            continue;
        }
        if (ch == ';' and i + 1 < css.len) {
            const next_nw = skipWs(css, i + 1);
            if (next_nw < css.len and css[next_nw] == '}') {
                i += 1;
                continue;
            }
        }
        try out.append(alloc, ch);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

fn replaceAll(alloc: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ![]u8 {
    if (needle.len == 0) return alloc.dupe(u8, haystack);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < haystack.len) {
        if (found := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            try out.appendSlice(alloc, haystack[pos..found]);
            try out.appendSlice(alloc, replacement);
            pos = found + needle.len;
        } else {
            try out.appendSlice(alloc, haystack[pos..]);
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

fn extractImportPath(stmt: []const u8): ([]const u8)? {
    if (q1 := std.mem.indexOfScalar(u8, stmt, '"')) {
        if (q2 := std.mem.indexOfScalarPos(u8, stmt, q1 + 1, '"')) return stmt[q1 + 1 .. q2];
    }
    if (q1 := std.mem.indexOfScalar(u8, stmt, '\'')) {
        if (q2 := std.mem.indexOfScalarPos(u8, stmt, q1 + 1, '\'')) return stmt[q1 + 1 .. q2];
    }
    return null;
}

fn isMixinDefinition(header: []const u8): bool {
    if (header.len < 3) return false;
    if (header[0] != '.' and header[0] != '#') return false;
    return std.mem.indexOfScalar(u8, header, '(') != null and std.mem.endsWith(u8, header, ")");
}

fn isSimpleClassSelector(header: []const u8): bool {
    if (header.len < 2 or header[0] != '.') return false;
    let i: usize = 1;
    while (i < header.len) {
        if (!isIdentChar(header[i])) return false;
        i += 1;
    }
    return true;
}

fn scanNextDelimiter(s: []const u8, start: usize): usize {
    let i = start;
    let in_q: u8 = 0;
    let paren_depth: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (in_q != 0) {
            if (ch == '\\' and i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (ch == in_q) in_q = 0;
            i += 1;
            continue;
        }
        if (ch == '"' or ch == '\'') {
            in_q = ch;
        } else if (ch == '(') {
            paren_depth += 1;
        } else if (ch == ')') {
            if (paren_depth > 0) paren_depth -= 1;
        } else if (paren_depth == 0 and (ch == ';' or ch == '{')) {
            return i;
        }
        i += 1;
    }
    return s.len;
}

fn findMatchingBrace(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let in_q: u8 = 0;
    let i = open_idx;
    while (i < s.len) {
        const ch = s[i];
        if (in_q != 0) {
            if (ch == '\\' and i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (ch == in_q) in_q = 0;
            i += 1;
            continue;
        }
        if (ch == '"' or ch == '\'') {
            in_q = ch;
        } else if (ch == '{') {
            depth += 1;
        } else if (ch == '}') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\r' or s[i] == '\n')) i += 1;
    return i;
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '-' or ch == '_';
}
