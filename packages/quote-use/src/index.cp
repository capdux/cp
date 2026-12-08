// Source: crates.io/quote-use@0.9.0 (https://github.com/ModProg/quote-use, MIT) | Upstream LOC: 144 -> CP LOC: 160 (111.1%)
// Token-stream import qualifier mirroring `quote_use!`, `quote_spanned_use!`, `parse_quote_use!`, and prelude overrides.

const std = @import("std");

/// Prelude mode controlled by `# use no_prelude;` / `# use no_std_prelude;`.
pub enum PreludeMode {
    StdAndCore,
    CoreOnly,
    None,
}

/// Single `# use path::to::Ident [as Alias];` import binding.
pub struct UseImport {
    pub local_name: []const u8,
    pub full_path: []const u8,

    pub static fn init(local_name: []const u8, full_path: []const u8): UseImport {
        return UseImport{ .local_name = local_name, .full_path = full_path };
    }
}

/// Default core/std 2021 prelude entries automatically qualified by `quote_use!`.
pub const CORE_PRELUDE: [8]UseImport = .{
    UseImport.init("Option", "::core::option::Option"),
    UseImport.init("Some", "::core::option::Option::Some"),
    UseImport.init("None", "::core::option::Option::None"),
    UseImport.init("Result", "::core::result::Result"),
    UseImport.init("Ok", "::core::result::Result::Ok"),
    UseImport.init("Err", "::core::result::Result::Err"),
    UseImport.init("Default", "::core::default::Default"),
    UseImport.init("Clone", "::core::clone::Clone"),
};

pub const STD_PRELUDE: [4]UseImport = .{
    UseImport.init("String", "::std::string::String"),
    UseImport.init("Vec", "::std::vec::Vec"),
    UseImport.init("Box", "::std::boxed::Box"),
    UseImport.init("ToString", "::std::string::ToString"),
};

/// Parse a `# use <path> [as <alias>];` line into a `UseImport`.
pub fn parseUseDirective(line: []const u8): UseImport? {
    const t = std.mem.trim(u8, line, " \t\r\n");
    if (!std.mem.startsWith(u8, t, "# use ")) return null;
    let body = std.mem.trim(u8, t[6..], " \t");
    if (body.len > 0 and body[body.len - 1] == ';') body = std.mem.trim(u8, body[0 .. body.len - 1], " \t");
    if (body.len == 0) return null;

    if (as_idx := std.mem.indexOf(u8, body, " as ")) {
        const path_part = std.mem.trim(u8, body[0..as_idx], " \t");
        const alias = std.mem.trim(u8, body[as_idx + 4 ..], " \t");
        return UseImport.init(alias, path_part);
    }
    const local = trailingSegment(body);
    return UseImport.init(local, body);
}

/// Expand a `quote_use!` input block: extracts `# use ...;` directives and qualifies matching identifiers.
pub fn expandQuoteUse(allocator: std.mem.Allocator, input: []const u8, initial_prelude: PreludeMode): ![]u8 {
    let imports: std.ArrayListUnmanaged(UseImport) = .empty;
    defer imports.deinit(allocator);
    let body_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer body_buf.deinit(allocator);

    let mode = initial_prelude;
    let pos: usize = 0;
    while (pos < input.len) {
        const nl = std.mem.indexOfScalarPos(u8, input, pos, '\n') orelse input.len;
        const next_pos = if (nl < input.len) nl + 1 else input.len;
        const line = input[pos..nl];
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (std.mem.eql(u8, trimmed, "# use no_prelude;")) {
            mode = PreludeMode.None;
        } else if (std.mem.eql(u8, trimmed, "# use no_std_prelude;")) {
            mode = PreludeMode.CoreOnly;
        } else if (imp := parseUseDirective(trimmed)) {
            try imports.append(allocator, imp);
        } else {
            try body_buf.appendSlice(allocator, input[pos..next_pos]);
        }
        pos = next_pos;
    }

    return qualifyIdentifiers(allocator, body_buf.items, imports.items, mode);
}

/// Replace bare identifiers in `body` with their qualified paths (user `# use` overrides prelude).
pub fn qualifyIdentifiers(
    allocator: std.mem.Allocator,
    body: []const u8,
    user_imports: []const UseImport,
    prelude: PreludeMode,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < body.len) {
        if (isIdentStart(body[i])) {
            const start = i;
            i += 1;
            while (i < body.len and isIdentCont(body[i])) i += 1;
            const ident = body[start..i];
            const preceded_by_path = start >= 2 and body[start - 1] == ':' and body[start - 2] == ':';
            const preceded_by_dot = start >= 1 and body[start - 1] == '.';
            if (!preceded_by_path and !preceded_by_dot) {
                if (resolved := lookupImport(ident, user_imports, prelude)) {
                    if (!std.mem.startsWith(u8, resolved, "::")) try out.appendSlice(allocator, "::");
                    try out.appendSlice(allocator, resolved);
                    continue;
                }
            }
            try out.appendSlice(allocator, ident);
        } else {
            try out.append(allocator, body[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

fn lookupImport(ident: []const u8, user_imports: []const UseImport, prelude: PreludeMode): ([]const u8)? {
    let i: usize = user_imports.len;
    while (i > 0) {
        i -= 1;
        if (std.mem.eql(u8, user_imports[i].local_name, ident)) return user_imports[i].full_path;
    }
    if (prelude == PreludeMode.None) return null;
    let c: usize = 0;
    while (c < CORE_PRELUDE.len) {
        if (std.mem.eql(u8, CORE_PRELUDE[c].local_name, ident)) return CORE_PRELUDE[c].full_path;
        c += 1;
    }
    if (prelude == PreludeMode.StdAndCore) {
        let s: usize = 0;
        while (s < STD_PRELUDE.len) {
            if (std.mem.eql(u8, STD_PRELUDE[s].local_name, ident)) return STD_PRELUDE[s].full_path;
            s += 1;
        }
    }
    return null;
}

fn trailingSegment(p: []const u8): []const u8 {
    let i = p.len;
    while (i >= 2) {
        if (p[i - 2] == ':' and p[i - 1] == ':') return p[i..];
        i -= 1;
    }
    return p;
}

fn isIdentStart(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or ch == '_';
}

fn isIdentCont(ch: u8): bool {
    return isIdentStart(ch) or (ch >= '0' and ch <= '9');
}
