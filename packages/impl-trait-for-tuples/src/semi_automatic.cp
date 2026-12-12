// Semi-automatic `for_tuples!` macro parser, placeholder folder, and impl expander mirroring `semi_automatic.rs`.

const std = @import("std");
import {
    ImplTuplesError,
    buildImplGenerics,
    formatTupleSelfType,
    freeOwnedStrings,
    generateTupleElementIdents,
    isIdentChar,
    replaceWholeIdent,
} from "./utils.cp";

pub const TUPLE_TYPES_NO_DEFAULT_TRAIT_BOUND: []const u8 = "tuple_types_no_default_trait_bound";
pub const TUPLE_TYPES_CUSTOM_TRAIT_BOUND: []const u8 = "tuple_types_custom_trait_bound";

/// Supported separators in `#( ... )SEPARATOR*`.
pub enum Separator {
    None,
    Comma,
    Plus,
    Minus,
    Or,
    And,
    Star,
    Slash,

    pub static fn fromByte(b: u8): Separator? {
        return switch (b) {
            ',' => .Comma,
            '+' => .Plus,
            '-' => .Minus,
            '|' => .Or,
            '&' => .And,
            '*' => .Star,
            '/' => .Slash,
            else => null,
        };
    }

    /// Render the separator token; only `,` is kept after the final element (mirrors upstream).
    pub fn toTokenStr(is_last: bool): []const u8 {
        return switch (_) {
            .None => "",
            .Comma => ", ",
            .Plus => if (is_last) "" else " + ",
            .Minus => if (is_last) "" else " - ",
            .Or => if (is_last) "" else " | ",
            .And => if (is_last) "" else " & ",
            .Star => if (is_last) "" else " * ",
            .Slash => if (is_last) "" else " / ",
        };
    }
}

/// Parsed `#( <body_template> )<separator>*` repetition.
pub struct TupleRepetition {
    pub body: []const u8,
    pub separator: Separator,

    /// Parse `#( ... )<sep>*` from `src`.
    pub static fn parse(src: []const u8): !TupleRepetition {
        const t = std.mem.trim(u8, src, " \t\r\n");
        if (t.len < 4 or t[0] != '#' or t[1] != '(') {
            return ImplTuplesError.InvalidForTuplesSyntax;
        }
        let depth: usize = 0;
        let close_pos: usize? = null;
        let i: usize = 1;
        while (i < t.len) {
            if (t[i] == '(') {
                depth += 1;
            } else if (t[i] == ')') {
                if (depth > 0) depth -= 1;
                if (depth == 0) {
                    close_pos = i;
                    break;
                }
            }
            i += 1;
        }
        const cp = close_pos orelse return ImplTuplesError.InvalidForTuplesSyntax;
        const inner = std.mem.trim(u8, t[2..cp], " \t\r\n");
        const tail = std.mem.trim(u8, t[cp + 1 ..], " \t\r\n");
        if (tail.len == 0) return ImplTuplesError.InvalidForTuplesSyntax;

        if (tail.len == 1 and tail[0] == '*') {
            return .{ .body = inner, .separator = .None };
        }
        if (tail.len == 2 and tail[1] == '*') {
            const sep = Separator.fromByte(tail[0]) orelse return ImplTuplesError.UnexpectedSeparator;
            return .{ .body = inner, .separator = sep };
        }
        return ImplTuplesError.InvalidForTuplesSyntax;
    }

    /// Expand this repetition across `tuples`, performing placeholder substitution.
    pub fn expand(
        allocator: std.mem.Allocator,
        placeholder: []const u8,
        tuples: []const []const u8,
        use_self: bool,
        is_stmt: bool,
    ): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < tuples.len) {
            const item = if (is_stmt)
                try replacePlaceholderInStmt(allocator, _.body, placeholder, tuples[i], use_self, i)
            else
                try replaceWholeIdent(allocator, _.body, placeholder, tuples[i]);
            defer allocator.free(item);
            try out.appendSlice(allocator, item);
            const sep_str = _.separator.toTokenStr(i + 1 == tuples.len);
            if (sep_str.len > 0) try out.appendSlice(allocator, sep_str);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Replace placeholder occurrences inside a statement/expression template:
/// 1. `<placeholder>.method(` -> `self.<idx>.method(` (error if `!use_self`)
/// 2. `.<placeholder>` (field access like `arg.Tuple`) -> `.<idx>`
/// 3. Remaining whole-word `<placeholder>` -> `<tuple_ident>` (e.g. `Tuple::test` -> `TupleElement0::test`)
pub fn replacePlaceholderInStmt(
    allocator: std.mem.Allocator,
    stmt: []const u8,
    placeholder: []const u8,
    tuple_ident: []const u8,
    use_self: bool,
    index: usize,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < stmt.len) {
        if (i + placeholder.len <= stmt.len and std.mem.eql(u8, stmt[i .. i + placeholder.len], placeholder)) {
            const left_is_dot = i > 0 and stmt[i - 1] == '.';
            const left_ok = i == 0 or !isIdentChar(stmt[i - 1]);
            const after_idx = i + placeholder.len;
            const right_ok = after_idx == stmt.len or !isIdentChar(stmt[after_idx]);

            if (left_is_dot and right_ok) {
                // `expr.Tuple` -> `expr.<index>`
                const idx_s = try std.fmt.allocPrint(allocator, "{d}", .{index});
                defer allocator.free(idx_s);
                try out.appendSlice(allocator, idx_s);
                i = after_idx;
                continue;
            }

            if (left_ok and right_ok) {
                // Check if followed by `.` (method call on receiver `Tuple.foo(...)`)
                if (after_idx < stmt.len and stmt[after_idx] == '.') {
                    if (!use_self) return ImplTuplesError.NonStaticCallInStaticMethod;
                    const self_s = try std.fmt.allocPrint(allocator, "self.{d}", .{index});
                    defer allocator.free(self_s);
                    try out.appendSlice(allocator, self_s);
                    i = after_idx;
                    continue;
                }
                try out.appendSlice(allocator, tuple_ident);
                i = after_idx;
                continue;
            }
        }
        try out.append(allocator, stmt[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Kind of `for_tuples!(...)` invocation.
pub enum ForTuplesKind {
    ItemType,
    ItemConstSimple,
    ItemConstRefArray,
    StmtParenthesized,
    Stmt,
    Where,
}

/// Parsed `for_tuples!(...)` macro body.
pub struct ForTuplesMacro {
    pub kind: ForTuplesKind,
    pub ident: []const u8,
    pub const_type: []const u8,
    pub repetition: TupleRepetition,

    pub static fn parse(body: []const u8): !ForTuplesMacro {
        const t = std.mem.trim(u8, body, " \t\r\n");
        if (t.len == 0) return ImplTuplesError.InvalidForTuplesSyntax;

        // `type Ident = ( #( ... )* );`
        if (std.mem.startsWith(u8, t, "type ") or std.mem.startsWith(u8, t, "type\t")) {
            const after_kw = std.mem.trimStart(u8, t[4..], " \t\r\n");
            const eq = std.mem.indexOfScalar(u8, after_kw, '=') orelse return ImplTuplesError.InvalidForTuplesSyntax;
            const id = std.mem.trim(u8, after_kw[0..eq], " \t\r\n");
            let rhs = std.mem.trim(u8, after_kw[eq + 1 ..], " \t\r\n");
            if (rhs.len > 0 and rhs[rhs.len - 1] == ';') {
                rhs = std.mem.trim(u8, rhs[0 .. rhs.len - 1], " \t\r\n");
            }
            if (rhs.len < 2 or rhs[0] != '(' or rhs[rhs.len - 1] != ')') {
                return ImplTuplesError.InvalidForTuplesSyntax;
            }
            const rep = try TupleRepetition.parse(rhs[1 .. rhs.len - 1]);
            return .{ .kind = .ItemType, .ident = id, .const_type = "", .repetition = rep };
        }

        // `const IDENT: Ty = #( ... )*;` or `const IDENT: Ty = &[ #( ... )* ];`
        if (std.mem.startsWith(u8, t, "const ") or std.mem.startsWith(u8, t, "const\t")) {
            const after_kw = std.mem.trimStart(u8, t[5..], " \t\r\n");
            const colon = std.mem.indexOfScalar(u8, after_kw, ':') orelse return ImplTuplesError.InvalidForTuplesSyntax;
            const id = std.mem.trim(u8, after_kw[0..colon], " \t\r\n");
            const after_colon = after_kw[colon + 1 ..];
            const eq = std.mem.indexOfScalar(u8, after_colon, '=') orelse return ImplTuplesError.InvalidForTuplesSyntax;
            const cty = std.mem.trim(u8, after_colon[0..eq], " \t\r\n");
            let rhs = std.mem.trim(u8, after_colon[eq + 1 ..], " \t\r\n");
            if (rhs.len > 0 and rhs[rhs.len - 1] == ';') {
                rhs = std.mem.trim(u8, rhs[0 .. rhs.len - 1], " \t\r\n");
            }
            if (std.mem.startsWith(u8, rhs, "&[") and rhs[rhs.len - 1] == ']') {
                const rep = try TupleRepetition.parse(rhs[2 .. rhs.len - 1]);
                return .{ .kind = .ItemConstRefArray, .ident = id, .const_type = cty, .repetition = rep };
            }
            const rep = try TupleRepetition.parse(rhs);
            return .{ .kind = .ItemConstSimple, .ident = id, .const_type = cty, .repetition = rep };
        }

        // `where #( ... )*`
        if (std.mem.startsWith(u8, t, "where ") or std.mem.startsWith(u8, t, "where\t")) {
            const rest = std.mem.trimStart(u8, t[5..], " \t\r\n");
            const rep = try TupleRepetition.parse(rest);
            return .{ .kind = .Where, .ident = "", .const_type = "", .repetition = rep };
        }

        // `( #( ... )* )`
        if (t[0] == '(' and t[t.len - 1] == ')') {
            const rep = try TupleRepetition.parse(t[1 .. t.len - 1]);
            return .{ .kind = .StmtParenthesized, .ident = "", .const_type = "", .repetition = rep };
        }

        // `#( ... )*`
        const rep = try TupleRepetition.parse(t);
        return .{ .kind = .Stmt, .ident = "", .const_type = "", .repetition = rep };
    }

    pub fn expand(
        allocator: std.mem.Allocator,
        placeholder: []const u8,
        tuples: []const []const u8,
        use_self: bool,
    ): ![]u8 {
        return switch (_.kind) {
            .ItemType => {
                const expanded = try _.repetition.expand(allocator, placeholder, tuples, false, false);
                defer allocator.free(expanded);
                return std.fmt.allocPrint(allocator, "type {s} = ({s});", .{ _.ident, expanded });
            },
            .ItemConstSimple => {
                const expanded = try _.repetition.expand(allocator, placeholder, tuples, use_self, true);
                defer allocator.free(expanded);
                return std.fmt.allocPrint(allocator, "const {s}: {s} = {s};", .{ _.ident, _.const_type, expanded });
            },
            .ItemConstRefArray => {
                const expanded = try _.repetition.expand(allocator, placeholder, tuples, use_self, true);
                defer allocator.free(expanded);
                return std.fmt.allocPrint(allocator, "const {s}: {s} = &[{s}];", .{ _.ident, _.const_type, expanded });
            },
            .StmtParenthesized => {
                const expanded = try _.repetition.expand(allocator, placeholder, tuples, use_self, true);
                defer allocator.free(expanded);
                return std.fmt.allocPrint(allocator, "({s})", .{expanded});
            },
            .Stmt => _.repetition.expand(allocator, placeholder, tuples, use_self, true),
            .Where => allocator.dupe(u8, ""),
        };
    }
}

/// Extract `(ref_tuples, placeholder_ident)` from `impl Trait for Tuple` or `impl Trait for &Tuple`.
pub fn extractTuplePlaceholder(self_ty: []const u8): !struct { ref_tuples: bool, ident: []const u8 } {
    const t = std.mem.trim(u8, self_ty, " \t\r\n");
    if (t.len == 0) return ImplTuplesError.InvalidTuplePlaceholder;
    let ref_tuples = false;
    let name = t;
    if (t[0] == '&') {
        ref_tuples = true;
        name = std.mem.trimStart(u8, t[1..], " \t\r\n");
    }
    if (name.len == 0) return ImplTuplesError.InvalidTuplePlaceholder;
    let i: usize = 0;
    while (i < name.len) {
        if (!isIdentChar(name[i])) return ImplTuplesError.InvalidTuplePlaceholder;
        i += 1;
    }
    return .{ .ref_tuples = ref_tuples, .ident = name };
}

/// Expand all inline `for_tuples!(...)` calls inside a method body or expression string.
pub fn expandForTuplesInCode(
    allocator: std.mem.Allocator,
    code: []const u8,
    placeholder: []const u8,
    tuples: []const []const u8,
    use_self: bool,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const needle = "for_tuples!";
    let i: usize = 0;
    while (i < code.len) {
        if (i + needle.len <= code.len and std.mem.eql(u8, code[i .. i + needle.len], needle)) {
            let p = i + needle.len;
            while (p < code.len and (code[p] == ' ' or code[p] == '\t' or code[p] == '\r' or code[p] == '\n')) : (p += 1) {}
            if (p < code.len and code[p] == '(') {
                let depth: usize = 0;
                let close_p: usize? = null;
                let q = p;
                while (q < code.len) {
                    if (code[q] == '(') {
                        depth += 1;
                    } else if (code[q] == ')') {
                        if (depth > 0) depth -= 1;
                        if (depth == 0) {
                            close_p = q;
                            break;
                        }
                    }
                    q += 1;
                }
                const cp = close_p orelse return ImplTuplesError.InvalidForTuplesSyntax;
                const inner = code[p + 1 .. cp];
                const parsed = try ForTuplesMacro.parse(inner);
                if (parsed.kind == .Where) return ImplTuplesError.CustomWhereNotAllowedHere;
                const expanded = try parsed.expand(allocator, placeholder, tuples, use_self);
                defer allocator.free(expanded);
                try out.appendSlice(allocator, expanded);
                i = cp + 1;
                // Consume optional trailing `;` when `for_tuples!(...);` is expanded at statement level
                if (i < code.len and code[i] == ';') i += 1;
                continue;
            }
        }
        try out.append(allocator, code[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub enum SemiImplItemKind {
    ForTuplesMacro,
    Method,
    RawItem,
}

pub struct SemiImplItem {
    pub kind: SemiImplItemKind,
    /// For `ForTuplesMacro`: the inner body of `for_tuples!(...)`.
    /// For `RawItem`: raw Rust item text.
    /// For `Method`: the full signature string (e.g. `fn notify(&self) -> Result<(), ()>`).
    pub text: []const u8,
    /// For `Method`: the method body block contents.
    pub body: []const u8,
    pub has_self: bool,

    pub static fn forTuples(inner: []const u8): SemiImplItem {
        return .{ .kind = .ForTuplesMacro, .text = inner, .body = "", .has_self = false };
    }

    pub static fn method(sig: []const u8, body: []const u8, has_self: bool): SemiImplItem {
        return .{ .kind = .Method, .text = sig, .body = body, .has_self = has_self };
    }

    pub static fn rawItem(decl: []const u8): SemiImplItem {
        return .{ .kind = .RawItem, .text = decl, .body = "", .has_self = false };
    }
}

pub struct SemiImplDef {
    pub is_unsafe: bool,
    pub generics: []const u8,
    pub trait_path: []const u8,
    pub self_ty: []const u8,
    pub where_clause: []const u8,
    pub attrs: []const []const u8,
    pub items: []const SemiImplItem,
}

/// Resolve trait bound override attributes (`#[tuple_types_no_default_trait_bound]` / `#[tuple_types_custom_trait_bound(...)]`).
pub fn resolveTupleTraitBound(def: SemiImplDef): !(([]const u8)?) {
    let custom_bound: ([]const u8)? = null;
    let no_default = false;
    let i: usize = 0;
    while (i < def.attrs.len) {
        const raw = std.mem.trim(u8, def.attrs[i], " \t\r\n");
        if (std.mem.eql(u8, raw, TUPLE_TYPES_NO_DEFAULT_TRAIT_BOUND)) {
            no_default = true;
        } else if (std.mem.startsWith(u8, raw, TUPLE_TYPES_CUSTOM_TRAIT_BOUND)) {
            const rest = std.mem.trimStart(u8, raw[TUPLE_TYPES_CUSTOM_TRAIT_BOUND.len..], " \t\r\n");
            if (rest.len < 2 or rest[0] != '(' or rest[rest.len - 1] != ')') {
                return ImplTuplesError.InvalidCustomTraitBound;
            }
            const inner = std.mem.trim(u8, rest[1 .. rest.len - 1], " \t\r\n");
            if (inner.len == 0) return ImplTuplesError.InvalidCustomTraitBound;
            custom_bound = inner;
        }
        i += 1;
    }
    if (no_default) return null;
    return custom_bound orelse def.trait_path;
}

/// Generate a single semi-automatic tuple implementation for `tuples`.
pub fn generateSemiTupleImpl(
    allocator: std.mem.Allocator,
    def: SemiImplDef,
    placeholder: []const u8,
    tuples: []const []const u8,
    ref_tuples: bool,
): ![]u8 {
    if (def.trait_path.len == 0) return ImplTuplesError.MissingTraitInSemiAuto;

    const bound = try resolveTupleTraitBound(def);
    const impl_generics = try buildImplGenerics(allocator, def.generics, tuples, bound);
    defer allocator.free(impl_generics);

    const self_ty = try formatTupleSelfType(allocator, tuples, ref_tuples);
    defer allocator.free(self_ty);

    let custom_where: TupleRepetition? = null;
    let items_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer items_buf.deinit(allocator);

    let i: usize = 0;
    while (i < def.items.len) {
        const item = def.items[i];
        switch (item.kind) {
            .ForTuplesMacro => {
                const parsed = try ForTuplesMacro.parse(item.text);
                if (parsed.kind == .Where) {
                    if (custom_where != null) return ImplTuplesError.DuplicateCustomWhereClause;
                    custom_where = parsed.repetition;
                } else {
                    const exp = try parsed.expand(allocator, placeholder, tuples, false);
                    defer allocator.free(exp);
                    try items_buf.appendSlice(allocator, "    ");
                    try items_buf.appendSlice(allocator, exp);
                    try items_buf.append(allocator, '\n');
                }
            },
            .Method => {
                const exp_body = try expandForTuplesInCode(allocator, item.body, placeholder, tuples, item.has_self);
                defer allocator.free(exp_body);
                try items_buf.appendSlice(allocator, "    ");
                try items_buf.appendSlice(allocator, item.text);
                try items_buf.appendSlice(allocator, " {\n        ");
                try items_buf.appendSlice(allocator, exp_body);
                try items_buf.appendSlice(allocator, "\n    }\n");
            },
            .RawItem => {
                try items_buf.appendSlice(allocator, "    ");
                try items_buf.appendSlice(allocator, item.text);
                try items_buf.append(allocator, '\n');
            },
        }
        i += 1;
    }

    let where_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer where_buf.deinit(allocator);
    const base_where = std.mem.trim(u8, def.where_clause, " \t\r\n");
    if (base_where.len > 0) {
        try where_buf.append(allocator, ' ');
        try where_buf.appendSlice(allocator, base_where);
    }
    if (cw := custom_where) {
        if (tuples.len > 0) {
            if (where_buf.items.len == 0) {
                try where_buf.appendSlice(allocator, " where ");
            } else {
                try where_buf.appendSlice(allocator, ", ");
            }
            let k: usize = 0;
            while (k < tuples.len) {
                if (k > 0) try where_buf.appendSlice(allocator, ", ");
                const pred = try replaceWholeIdent(allocator, cw.body, placeholder, tuples[k]);
                defer allocator.free(pred);
                try where_buf.appendSlice(allocator, pred);
                k += 1;
            }
        }
    }

    const unsafe_kw = if (def.is_unsafe) "unsafe " else "";
    return std.fmt.allocPrint(
        allocator,
        "#[allow(unused)]\n{s}impl{s} {s} for {s}{s} {{\n{s}}}",
        .{ unsafe_kw, impl_generics, def.trait_path, self_ty, where_buf.items, items_buf.items },
    );
}

/// Semi-automatic mode entry point: expand `SemiImplDef` for tuple lengths `min..=max`.
pub fn semiAutomaticImpl(
    allocator: std.mem.Allocator,
    def: SemiImplDef,
    min_len: usize?,
    max_len: usize,
): ![]u8 {
    const ph = try extractTuplePlaceholder(def.self_ty);
    const idents = try generateTupleElementIdents(allocator, max_len);
    defer freeOwnedStrings(allocator, idents);

    let const_idents: std.ArrayListUnmanaged([]const u8) = .empty;
    defer const_idents.deinit(allocator);
    let k: usize = 0;
    while (k < idents.len) {
        try const_idents.append(allocator, idents[k]);
        k += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const start = min_len orelse 0;
    let n = start;
    while (n <= max_len) {
        const block = try generateSemiTupleImpl(allocator, def, ph.ident, const_idents.items[0..n], ph.ref_tuples);
        defer allocator.free(block);
        if (out.items.len > 0) try out.appendSlice(allocator, "\n\n");
        try out.appendSlice(allocator, block);
        n += 1;
    }
    return out.toOwnedSlice(allocator);
}
