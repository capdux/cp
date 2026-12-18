// askama/src/filters_format.cp — indent, filesizeformat, urlencode, urlencode_strict, json, json_pretty filters.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/filters/indent.rs`, `src/filters/humansize.rs`, `src/filters/urlencode.rs`, `src/filters/json.rs`).

import { CpVec } from "cap:collections";
import { appendStr, appendU64, appendI64, appendF64 } from "./error.cp";
import { ValuesStore, ValueKind } from "./values.cp";

// ============================================================================
// indent
// ============================================================================

pub fn indentInto(
    out: *CpVec<u8>,
    s: []const u8,
    prefix: []const u8,
    first: bool,
    blank: bool,
) {
    let line_start: usize = 0;
    let line_idx: usize = 0;
    let i: usize = 0;
    while (i <= s.len) {
        if (i == s.len || s[i] == '\n') {
            const line = s[line_start .. i];
            const is_blank = isBlankLine(line);
            const should_indent = (line_idx > 0 || first) && (!is_blank || blank);
            if (should_indent) {
                appendStr(out, prefix);
            }
            appendStr(out, line);
            if (i < s.len && s[i] == '\n') {
                out.push('\n');
            }
            line_start = i + 1;
            line_idx += 1;
        }
        i += 1;
    }
}

pub fn indentSpacesInto(
    out: *CpVec<u8>,
    s: []const u8,
    width: usize,
    first: bool,
    blank: bool,
) {
    let sp = CpVec<u8>.withCapacity(width);
    let i: usize = 0;
    while (i < width) {
        sp.push(' ');
        i += 1;
    }
    indentInto(out, s, sp.asSlice(), first, blank);
}

pub fn indent(s: []const u8, width: usize, first: bool, blank: bool): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len + width * 4);
    indentSpacesInto(*out, s, width, first, blank);
    return out;
}

pub fn indentWithPrefix(s: []const u8, prefix: []const u8, first: bool, blank: bool): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len + prefix.len * 4);
    indentInto(*out, s, prefix, first, blank);
    return out;
}

fn isBlankLine(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len) {
        const c = line[i];
        if (c != ' ' && c != '\t' && c != '\r') {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// filesizeformat (SI decimal prefixes, mirrors askama::filters::humansize)
// ============================================================================

pub fn filesizeformatInto(out: *CpVec<u8>, bytes: u64, precision: u8) {
    if (bytes < 1000) {
        appendU64(out, bytes);
        appendStr(out, " B");
        return;
    }
    let units: [7][]const u8 = ["kB", "MB", "GB", "TB", "PB", "EB", "ZB"];
    let divisor: f64 = 1000.0;
    let unit_idx: usize = 0;
    let val: f64 = f64(bytes) / divisor;
    while (val >= 1000.0 && unit_idx + 1 < 7) {
        val = val / 1000.0;
        unit_idx += 1;
    }

    let prec: usize = usize(precision);
    if (prec == 0) {
        appendU64(out, u64(val + 0.5));
        out.push(' ');
        appendStr(out, units[unit_idx]);
        return;
    }
    if (prec > 6) {
        prec = 6;
    }
    let scale: f64 = 1.0;
    let p: usize = 0;
    while (p < prec) {
        scale = scale * 10.0;
        p += 1;
    }
    const rounded = u64(val * scale + 0.5);
    const scale_u = u64(scale);
    const int_part = rounded / scale_u;
    const frac_part = rounded % scale_u;

    appendU64(out, int_part);
    if (frac_part > 0) {
        // Format fractional part with leading zeros, trimming trailing zeros
        let fbuf: [8]u8 = [0; 8];
        let tmp = frac_part;
        let idx = prec;
        while (idx > 0) {
            idx -= 1;
            fbuf[idx] = u8((tmp % 10) + 48);
            tmp = tmp / 10;
        }
        let end = prec;
        while (end > 0 && fbuf[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0) {
            out.push('.');
            let j: usize = 0;
            while (j < end) {
                out.push(fbuf[j]);
                j += 1;
            }
        }
    }
    out.push(' ');
    appendStr(out, units[unit_idx]);
}

pub fn filesizeformat(bytes: u64, precision: u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(24);
    filesizeformatInto(*out, bytes, precision);
    return out;
}

// ============================================================================
// urlencode & urlencode_strict (RFC 3986)
// ============================================================================

fn isUrlUnreserved(c: u8): bool {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
        return true;
    }
    return c == '-' || c == '.' || c == '_' || c == '~';
}

pub fn urlencodeInto(out: *CpVec<u8>, s: []const u8, strict: bool) {
    const hex = "0123456789ABCDEF";
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (isUrlUnreserved(c) || (!strict && c == '/')) {
            out.push(c);
        } else {
            out.push('%');
            out.push(hex[usize((c >> 4) & 0x0F)]);
            out.push(hex[usize(c & 0x0F)]);
        }
        i += 1;
    }
}

pub fn urlencode(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    urlencodeInto(*out, s, false);
    return out;
}

pub fn urlencodeStrict(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    urlencodeInto(*out, s, true);
    return out;
}

// ============================================================================
// json & json_pretty (HTML-safe script-tag escaping: <, >, &, ')
// ============================================================================

pub fn writeJsonEscapedStr(out: *CpVec<u8>, s: []const u8, html_safe: bool) {
    out.push('"');
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            appendStr(out, "\\\"");
        } else if (c == '\\') {
            appendStr(out, "\\\\");
        } else if (c == '\n') {
            appendStr(out, "\\n");
        } else if (c == '\r') {
            appendStr(out, "\\r");
        } else if (c == '\t') {
            appendStr(out, "\\t");
        } else if (c == 0x08) {
            appendStr(out, "\\b");
        } else if (c == 0x0C) {
            appendStr(out, "\\f");
        } else if (html_safe && c == '<') {
            appendStr(out, "\\u003c");
        } else if (html_safe && c == '>') {
            appendStr(out, "\\u003e");
        } else if (html_safe && c == '&') {
            appendStr(out, "\\u0026");
        } else if (html_safe && c == '\'') {
            appendStr(out, "\\u0027");
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            appendStr(out, "\\u00");
            out.push(hex[usize((c >> 4) & 0x0F)]);
            out.push(hex[usize(c & 0x0F)]);
        } else {
            out.push(c);
        }
        i += 1;
    }
    out.push('"');
}

fn writeIndentLevel(out: *CpVec<u8>, indent_str: []const u8, depth: usize) {
    let i: usize = 0;
    while (i < depth) {
        appendStr(out, indent_str);
        i += 1;
    }
}

pub fn writeValueJsonInto(
    store: ValuesStore,
    id: usize,
    out: *CpVec<u8>,
    pretty: bool,
    indent_str: []const u8,
    depth: usize,
) {
    const n = store.get(id);
    match (n.kind) {
        ValueKind.Null => appendStr(out, "null"),
        ValueKind.Bool => {
            if (n.bool_val) {
                appendStr(out, "true");
            } else {
                appendStr(out, "false");
            }
        },
        ValueKind.Int => appendI64(out, n.int_val),
        ValueKind.Uint => appendU64(out, n.uint_val),
        ValueKind.Float => appendF64(out, n.float_val),
        ValueKind.Str => writeJsonEscapedStr(out, store.getStr(id), true),
        ValueKind.SafeStr => writeJsonEscapedStr(out, store.getStr(id), true),
        ValueKind.List => {
            if (n.len == 0) {
                appendStr(out, "[]");
                return;
            }
            out.push('[');
            let i: usize = 0;
            while (i < n.len) {
                if (i > 0) {
                    out.push(',');
                }
                if (pretty) {
                    out.push('\n');
                    writeIndentLevel(out, indent_str, depth + 1);
                }
                if (child := store.listGet(id, i)) {
                    writeValueJsonInto(store, child, out, pretty, indent_str, depth + 1);
                }
                i += 1;
            }
            if (pretty) {
                out.push('\n');
                writeIndentLevel(out, indent_str, depth);
            }
            out.push(']');
        },
        ValueKind.Map => {
            if (n.len == 0) {
                appendStr(out, "{}");
                return;
            }
            out.push('{');
            let i: usize = 0;
            while (i < n.len) {
                if (i > 0) {
                    out.push(',');
                }
                if (pretty) {
                    out.push('\n');
                    writeIndentLevel(out, indent_str, depth + 1);
                }
                const k = store.mapEntryKey(id, i);
                writeJsonEscapedStr(out, k, true);
                if (pretty) {
                    appendStr(out, ": ");
                } else {
                    out.push(':');
                }
                if (v := store.mapEntryVal(id, i)) {
                    writeValueJsonInto(store, v, out, pretty, indent_str, depth + 1);
                }
                i += 1;
            }
            if (pretty) {
                out.push('\n');
                writeIndentLevel(out, indent_str, depth);
            }
            out.push('}');
        },
    }
}

pub fn jsonFilter(store: ValuesStore, id: usize): CpVec<u8> {
    let out = CpVec<u8>.new();
    writeValueJsonInto(store, id, *out, false, "", 0);
    return out;
}

pub fn jsonPrettyFilter(store: ValuesStore, id: usize, indent_str: []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
    writeValueJsonInto(store, id, *out, true, indent_str, 0);
    return out;
}
