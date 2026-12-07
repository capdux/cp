// Source: npm/is-module@1.0.0 (https://github.com/component/is-module, MIT) | Upstream LOC: 11 -> CP LOC: 95 (863.6%)

const std = @import("std");

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isBoundaryChar(c: u8): bool {
    return c == '}' || c == '{' || c == '(' || c == ')' || c == ';' || c == ',' || c == '\n';
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80;
}

fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn skipSpaces(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len && isWs(src[i])) {
        i += 1;
    }
    return i;
}

fn matchesImportStmt(src: []const u8, pos: usize): bool {
    const is_import = std.mem.startsWith(u8, src[pos..], "import");
    const is_module = !is_import && std.mem.startsWith(u8, src[pos..], "module");
    if (!is_import && !is_module) return false;
    const kw_len: usize = 6;
    if (pos + kw_len >= src.len || !isWs(src[pos + kw_len])) return false;

    const after_kw = skipSpaces(src, pos + kw_len);
    if (after_kw >= src.len) return false;

    // `import 'mod'` or `import "mod"`
    if (is_import && (src[after_kw] == '\'' || src[after_kw] == '"')) {
        return true;
    }

    // `(import|module) <binding> from '...'`
    let i = after_kw;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '\'' || c == '(' || c == ')' || c == '\n' || c == ';') {
            return false;
        }
        if (isWs(c)) {
            const j = skipSpaces(src, i);
            if (j + 4 < src.len && std.mem.startsWith(u8, src[j..], "from") && isWs(src[j + 4])) {
                const q = skipSpaces(src, j + 4);
                if (q < src.len && (src[q] == '\'' || src[q] == '"')) {
                    return true;
                }
            }
        }
        i += 1;
    }
    return false;
}

fn matchesExportStmt(src: []const u8, pos: usize): bool {
    if (!std.mem.startsWith(u8, src[pos..], "export")) return false;
    let i = pos + 6;
    if (i >= src.len) return false;

    // `export * from '...'` (ES6AliasRegExp)
    const after_opt_ws = skipSpaces(src, i);
    if (after_opt_ws < src.len && src[after_opt_ws] == '*') {
        const after_star = skipSpaces(src, after_opt_ws + 1);
        if (after_star + 4 < src.len && std.mem.startsWith(u8, src[after_star..], "from")) {
            const q = skipSpaces(src, after_star + 4);
            if (q < src.len && (src[q] == '\'' || src[q] == '"')) {
                return true;
            }
        }
    }

    if (!isWs(src[i])) return false;
    i = skipSpaces(src, i);
    if (i >= src.len) return false;

    const c = src[i];
    return c == '*' || c == '{' || isIdentStart(c);
}

/// Returns `true` if `source` contains ES6 module `import` / `export` syntax.
/// Mirrors `isModule(sauce)` from `is-module@1.0.0`.
pub fn isModule(source: []const u8): bool {
    let i: usize = 0;
    while (i < source.len) {
        if (i == 0 || isBoundaryChar(source[i - 1])) {
            const p = skipSpaces(source, i);
            if (p < source.len) {
                if (matchesImportStmt(source, p) || matchesExportStmt(source, p)) {
                    return true;
                }
            }
        }
        i += 1;
    }
    return false;
}
