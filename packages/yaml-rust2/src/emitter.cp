// YAML 1.2 Serializer (`YamlEmitter`, `EmitError`).
// Ported 1:1 from `yaml-rust2@0.13.2/src/emitter.rs`.

import { isValidLiteralBlockScalar, bytesEq } from "./char_traits.cp";
import { StringArena } from "./scanner_types.cp";
import { YamlKind, YamlDoc, parseBoolScalar, parseIntScalar, parseFloatScalar, isNullScalar } from "./yaml.cp";

/// Discriminant for `EmitError` (`yaml_rust2::EmitError`).
pub enum EmitErrorKind: u8 {
    None = 0,
    FmtError = 1,
    BufferOverflow = 2,
}

/// An error when emitting YAML (`yaml_rust2::emitter::EmitError`).
pub struct EmitError {
    pub kind: EmitErrorKind,
    pub message: string,

    pub static fn none(): EmitError {
        return EmitError { kind: EmitErrorKind.None, message: "" };
    }

    pub static fn fmtError(msg: string): EmitError {
        return EmitError { kind: EmitErrorKind.FmtError, message: msg };
    }

    pub fn isActive(): bool {
        return _.kind != EmitErrorKind.None;
    }
}

/// Checks if a string needs to be quoted when emitted as a YAML scalar (`emitter::need_quotes`).
pub fn needQuotes(s: []const u8): bool {
    if (s.len == 0) {
        return true;
    }
    const first = s[0];
    const last = s[s.len - 1];
    // Leading or trailing spaces require quoting
    if (first == ' ' || first == '\t' || last == ' ' || last == '\t') {
        return true;
    }
    // YAML indicators at start of scalar
    if (first == '&' || first == '*' || first == '?' || first == '|' || first == '-'
        || first == '<' || first == '>' || first == '=' || first == '!' || first == '%'
        || first == '@' || first == '`' || first == '#' || first == ',' || first == '['
        || first == ']' || first == '{' || first == '}' || first == '\'' || first == '"')
    {
        return true;
    }
    // Core schema keywords (null, bool, numbers) must be quoted to stay strings
    if (isNullScalar(s)) {
        return true;
    }
    if (parseBoolScalar(s) != null) {
        return true;
    }
    if (bytesEq(s, "y") || bytesEq(s, "Y") || bytesEq(s, "yes") || bytesEq(s, "Yes") || bytesEq(s, "YES")
        || bytesEq(s, "n") || bytesEq(s, "N") || bytesEq(s, "no") || bytesEq(s, "No") || bytesEq(s, "NO")
        || bytesEq(s, "on") || bytesEq(s, "On") || bytesEq(s, "ON")
        || bytesEq(s, "off") || bytesEq(s, "Off") || bytesEq(s, "OFF"))
    {
        return true;
    }
    if (parseIntScalar(s).ok || parseFloatScalar(s).ok) {
        return true;
    }

    // Check interior characters
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b < 0x20 || b == 0x7F || b == '\n' || b == '\r' || b == '\t') {
            return true;
        }
        if (b == ':' && (i + 1 == s.len || s[i + 1] == ' ')) {
            return true;
        }
        if (b == '#' && i > 0 && s[i - 1] == ' ') {
            return true;
        }
        i += 1;
    }
    return false;
}

/// The YAML 1.2 serializer (`yaml_rust2::YamlEmitter`).
pub struct YamlEmitter {
    pub out: StringArena,
    pub best_indent: usize,
    pub compact_mode: bool,
    pub level: i64,
    pub multiline_strings: bool,
    pub emit_err: EmitError,

    /// Creates a new `YamlEmitter` with default settings (`best_indent = 2`, `compact = true`).
    pub static fn new(): YamlEmitter {
        return YamlEmitter {
            out: StringArena.new(),
            best_indent: 2,
            compact_mode: true,
            level: -1,
            multiline_strings: false,
            emit_err: EmitError.none(),
        };
    }

    /// Sets compact mode (`YamlEmitter::compact`).
    pub fn compact(*_, enable: bool) {
        _.compact_mode = enable;
    }

    /// Sets multiline block-literal string emission (`YamlEmitter::multiline_strings`).
    pub fn multilineStrings(*_, enable: bool) {
        _.multiline_strings = enable;
    }

    /// Sets indentation width in spaces (default 2).
    pub fn setBestIndent(*_, spaces: usize) {
        _.best_indent = spaces;
    }

    /// Returns the emitted YAML output as a read-only byte slice.
    pub fn asStr(): []const u8 {
        return _.out.buf[0.._.out.len];
    }

    /// Returns `true` if an emission error occurred.
    pub fn hasError(): bool {
        return _.emit_err.isActive() || _.out.overflow;
    }

    /// Dumps a single YAML node `root_id` from `doc` prefixed with `---\n` (`YamlEmitter::dump`).
    pub fn dump(*_, doc: YamlDoc, root_id: usize): bool {
        _.out.appendSlice("---\n");
        _.level = -1;
        _.emitNode(doc, root_id);
        return !_.hasError();
    }

    /// Dumps document `doc_idx` (default 0) from `doc`.
    pub fn dumpDoc(*_, doc: YamlDoc, doc_idx: usize): bool {
        const root = doc.docRoot(doc_idx);
        return _.dump(doc, root);
    }

    fn writeIndent(*_, lvl: i64) {
        if (lvl <= 0) {
            return;
        }
        const total = @as(usize, @intCast(lvl)) * _.best_indent;
        let i: usize = 0;
        while (i < total) {
            _.out.pushByte(' ');
            i += 1;
        }
    }

    fn writeI64(*_, v: i64) {
        let val = v;
        if (val == 0) {
            _.out.pushByte('0');
            return;
        }
        let neg = false;
        if (val < 0) {
            neg = true;
            _.out.pushByte('-');
            if (val == -9223372036854775807 - 1) {
                _.out.appendSlice("9223372036854775808");
                return;
            }
            val = -val;
        }
        let digits: [24]u8 = [0; 24];
        let count: usize = 0;
        while (val > 0) {
            const d: u8 = @as(u8, @intCast(val % 10));
            digits[count] = '0' + d;
            count += 1;
            val = @divTrunc(val, 10);
        }
        let i: usize = count;
        while (i > 0) {
            i -= 1;
            _.out.pushByte(digits[i]);
        }
    }

    /// Writes a double-quoted YAML string with full JSON/YAML escape sequences (`emitter::escape_str`).
    pub fn writeEscapedStr(*_, v: []const u8) {
        _.out.pushByte('"');
        let i: usize = 0;
        while (i < v.len) {
            const b = v[i];
            if (b == '"') {
                _.out.appendSlice("\\\"");
            } else if (b == '\\') {
                _.out.appendSlice("\\\\");
            } else if (b == 0x08) {
                _.out.appendSlice("\\b");
            } else if (b == '\t') {
                _.out.appendSlice("\\t");
            } else if (b == '\n') {
                _.out.appendSlice("\\n");
            } else if (b == 0x0C) {
                _.out.appendSlice("\\f");
            } else if (b == '\r') {
                _.out.appendSlice("\\r");
            } else if (b < 0x20 || b == 0x7F) {
                _.out.appendSlice("\\u00");
                const hex_chars: [16]u8 = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'];
                _.out.pushByte(hex_chars[@as(usize, @intCast(b >> 4))]);
                _.out.pushByte(hex_chars[@as(usize, @intCast(b & 0x0F))]);
            } else {
                _.out.pushByte(b);
            }
            i += 1;
        }
        _.out.pushByte('"');
    }

    fn emitString(*_, v: []const u8) {
        if (_.multiline_strings && v.len > 0 && isValidLiteralBlockScalar(v)) {
            let has_nl = false;
            let i: usize = 0;
            while (i < v.len) {
                if (v[i] == '\n') {
                    has_nl = true;
                    break;
                }
                i += 1;
            }
            if (has_nl) {
                if (v[v.len - 1] == '\n') {
                    _.out.appendSlice("|\n");
                } else {
                    _.out.appendSlice("|-\n");
                }
                _.level += 1;
                let line_start: usize = 0;
                let idx: usize = 0;
                while (idx <= v.len) {
                    if (idx == v.len || v[idx] == '\n') {
                        if (idx > line_start) {
                            _.writeIndent(_.level);
                            _.out.appendSlice(v[line_start..idx]);
                        }
                        if (idx < v.len) {
                            _.out.pushByte('\n');
                        }
                        line_start = idx + 1;
                    }
                    idx += 1;
                }
                _.level -= 1;
                return;
            }
        }
        if (needQuotes(v)) {
            _.writeEscapedStr(v);
        } else {
            _.out.appendSlice(v);
        }
    }

    fn emitNode(*_, doc: YamlDoc, node_id: usize) {
        const k = doc.nodeKind(node_id);
        if (k == YamlKind.Array) {
            _.emitArray(doc, node_id);
        } else if (k == YamlKind.Hash) {
            _.emitHash(doc, node_id);
        } else if (k == YamlKind.String) {
            _.emitString(doc.strBytes(node_id));
        } else if (k == YamlKind.Boolean) {
            const b_opt = doc.asBool(node_id);
            if (bv := b_opt) {
                if (bv) {
                    _.out.appendSlice("true");
                } else {
                    _.out.appendSlice("false");
                }
            }
        } else if (k == YamlKind.Integer) {
            const i_opt = doc.asI64(node_id);
            if (iv := i_opt) {
                _.writeI64(iv);
            }
        } else if (k == YamlKind.Real) {
            _.out.appendSlice(doc.strBytes(node_id));
        } else if (k == YamlKind.Null || k == YamlKind.BadValue) {
            _.out.pushByte('~');
        }
    }

    fn emitArray(*_, doc: YamlDoc, arr_id: usize) {
        const count = doc.arrayLen(arr_id);
        if (count == 0) {
            _.out.appendSlice("[]");
            return;
        }
        _.level += 1;
        let idx: usize = 0;
        while (idx < count) {
            if (idx > 0) {
                _.out.pushByte('\n');
                _.writeIndent(_.level);
            }
            _.out.pushByte('-');
            const elem_id = doc.arrayGet(arr_id, idx);
            _.emitVal(doc, true, elem_id);
            idx += 1;
        }
        _.level -= 1;
    }

    fn emitHash(*_, doc: YamlDoc, hash_id: usize) {
        const count = doc.hashLen(hash_id);
        if (count == 0) {
            _.out.appendSlice("{}");
            return;
        }
        _.level += 1;
        let idx: usize = 0;
        while (idx < count) {
            const complex_key = doc.nodeKind(doc.hashKeyAt(hash_id, idx)) == YamlKind.Hash
                || doc.nodeKind(doc.hashKeyAt(hash_id, idx)) == YamlKind.Array;
            if (idx > 0) {
                _.out.pushByte('\n');
                _.writeIndent(_.level);
            }
            const kid = doc.hashKeyAt(hash_id, idx);
            const vid = doc.hashValAt(hash_id, idx);
            if (complex_key) {
                _.out.appendSlice("? ");
                _.emitNode(doc, kid);
                _.out.pushByte('\n');
                _.writeIndent(_.level);
                _.out.pushByte(':');
                _.emitVal(doc, true, vid);
            } else {
                _.emitNode(doc, kid);
                _.out.pushByte(':');
                _.emitVal(doc, false, vid);
            }
            idx += 1;
        }
        _.level -= 1;
    }

    fn emitVal(*_, doc: YamlDoc, common: bool, val_id: usize) {
        const k = doc.nodeKind(val_id);
        const is_nonempty_hash = (k == YamlKind.Hash) && (doc.hashLen(val_id) > 0);
        const is_nonempty_arr = (k == YamlKind.Array) && (doc.arrayLen(val_id) > 0);
        if (is_nonempty_hash || is_nonempty_arr) {
            if (common && _.compact_mode) {
                _.out.pushByte(' ');
            } else {
                _.out.pushByte('\n');
                _.writeIndent(_.level + 1);
            }
            _.emitNode(doc, val_id);
        } else {
            _.out.pushByte(' ');
            _.emitNode(doc, val_id);
        }
    }
}
