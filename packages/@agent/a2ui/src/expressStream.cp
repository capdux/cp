// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — conformance/agent/express/{decompiler,response_parser,response_streaming,prompt_generator}.yaml
// @agent/a2ui/expressStream — Pure-CP, Zero-FFI, Strict-RAII A2UI Express DSL Decompiler,
// <a2ui> Response Parser & Incremental Statement Streamer, and System Prompt Generator.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const EXPRESS_BASIC_V1_CATALOG_ID: []const u8 = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
pub const EXPRESS_OPEN_TAG: []const u8 = "<a2ui>";
pub const EXPRESS_CLOSE_TAG: []const u8 = "</a2ui>";

pub err ExpressStreamError {
    OutOfMemory,
    ParseError,
    ValidationError,
    CatalogError,
}

// ============================================================================
// 1. Internal Helpers: Safe String Ops, Identifier Rules & Lightweight JSON Scanner
// ============================================================================

fn esCopyStr(alloc: std.mem.Allocator, s: []const u8): ExpressStreamError!OwnedStr {
    return OwnedStr.fromSlice(alloc, s) catch return ExpressStreamError.OutOfMemory;
}

fn esAppend(out: *OwnedStr, s: []const u8): ExpressStreamError!void {
    out.appendSlice(s) catch return ExpressStreamError.OutOfMemory;
}

fn esAppendByte(out: *OwnedStr, b: u8): ExpressStreamError!void {
    out.appendByte(b) catch return ExpressStreamError.OutOfMemory;
}

fn esIsWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn esTrim(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && esIsWs(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && esIsWs(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn esIsV1OrNewer(ver: []const u8): bool {
    if (ver.len == 0) return true;
    let s = ver;
    if (s[0] == 'v' || s[0] == 'V') {
        s = s[1..];
    }
    if (s.len == 0) return true;
    if (s[0] == '0') return false;
    return true;
}

pub fn expressIsReservedWord(name: []const u8): bool {
    return std.mem.eql(u8, name, "true") ||
        std.mem.eql(u8, name, "false") ||
        std.mem.eql(u8, name, "null") ||
        std.mem.eql(u8, name, "_");
}

fn esIsIdentStartByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b >= 0x80;
}

fn esIsIdentContByte(b: u8): bool {
    return esIsIdentStartByte(b) || (b >= '0' && b <= '9');
}

/// Checks UAX #31-compatible Express identifier syntax (ASCII + UTF-8 multibyte letters, excluding reserved tokens).
pub fn expressIsValidIdentifier(name: []const u8): bool {
    if (name.len == 0) return false;
    if (expressIsReservedWord(name)) return false;
    if (!esIsIdentStartByte(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        if (!esIsIdentContByte(name[i])) return false;
    }
    return true;
}

/// Checks if a component ID is a valid UAX #31 identifier shape (reserved words are UAX #31 valid, just derived as `_word`).
pub fn expressIsUax31Shape(name: []const u8): bool {
    if (name.len == 0) return false;
    if (!esIsIdentStartByte(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        if (!esIsIdentContByte(name[i])) return false;
    }
    return true;
}

/// Derives a valid Express variable identifier from a reserved word or pre-v1.0 arbitrary ID.
pub fn expressDeriveIdentifier(alloc: std.mem.Allocator, raw_id: []const u8): ExpressStreamError!OwnedStr {
    if (raw_id.len == 0) {
        return esCopyStr(alloc, "_comp");
    }
    let out = OwnedStr.init(alloc);
    if (expressIsReservedWord(raw_id)) {
        esAppendByte(&out, '_')?;
        esAppend(&out, raw_id)?;
    } else {
        if (!esIsIdentStartByte(raw_id[0])) {
            esAppendByte(&out, '_')?;
        }
        let i: usize = 0;
        while (i < raw_id.len) : (i += 1) {
            const b = raw_id[i];
            if (esIsIdentContByte(b)) {
                esAppendByte(&out, b)?;
            } else {
                esAppendByte(&out, '_')?;
            }
        }
        if (expressIsReservedWord(out.asSlice())) {
            let prefixed = OwnedStr.init(alloc);
            esAppendByte(&prefixed, '_')?;
            esAppend(&prefixed, out.asSlice())?;
            return move prefixed;
        }
    }
    return move out;
}

/// Formats a string value as an Express literal (`r"..."`, `r"""..."""`, `"..."`, or `"""..."""`).
pub fn expressFormatStringLiteral(alloc: std.mem.Allocator, raw_str: []const u8): ExpressStreamError!OwnedStr {
    let out = OwnedStr.init(alloc);
    let has_newline = false;
    let has_backslash = false;
    let has_quote = false;
    let has_triple_quote = false;
    let i: usize = 0;
    while (i < raw_str.len) : (i += 1) {
        const c = raw_str[i];
        if (c == '\n' || c == '\r') has_newline = true;
        if (c == '\\') has_backslash = true;
        if (c == '"') {
            has_quote = true;
            if (i + 2 < raw_str.len && raw_str[i + 1] == '"' && raw_str[i + 2] == '"') {
                has_triple_quote = true;
            }
        }
    }
    const ends_with_quote = raw_str.len > 0 && raw_str[raw_str.len - 1] == '"';
    const ends_with_bs = raw_str.len > 0 && raw_str[raw_str.len - 1] == '\\';

    if (has_newline) {
        if (!has_triple_quote && !ends_with_quote) {
            esAppend(&out, "r\"\"\"")?;
            esAppend(&out, raw_str)?;
            esAppend(&out, "\"\"\"")?;
        } else {
            // Fallback: escaped triple-quoted string
            esAppend(&out, "\"\"\"")?;
            let j: usize = 0;
            while (j < raw_str.len) : (j += 1) {
                const c = raw_str[j];
                if (c == '\\') {
                    esAppend(&out, "\\\\")?;
                } else if (c == '"') {
                    const next_is_quote = (j + 1 < raw_str.len && raw_str[j + 1] == '"');
                    const at_end = (j + 1 == raw_str.len);
                    if (next_is_quote || at_end) {
                        esAppend(&out, "\\\"")?;
                    } else {
                        esAppendByte(&out, '"')?;
                    }
                } else {
                    esAppendByte(&out, c)?;
                }
            }
            esAppend(&out, "\"\"\"")?;
        }
    } else if (has_backslash && !has_quote && !ends_with_bs) {
        // Single-line raw string when carrying backslashes without quotes or trailing backslash
        esAppend(&out, "r\"")?;
        esAppend(&out, raw_str)?;
        esAppendByte(&out, '"')?;
    } else {
        // Standard double-quoted string
        esAppendByte(&out, '"')?;
        let k: usize = 0;
        while (k < raw_str.len) : (k += 1) {
            const c = raw_str[k];
            if (c == '\\') {
                esAppend(&out, "\\\\")?;
            } else if (c == '"') {
                esAppend(&out, "\\\"")?;
            } else if (c == '\n') {
                esAppend(&out, "\\n")?;
            } else if (c == '\r') {
                esAppend(&out, "\\r")?;
            } else if (c == '\t') {
                esAppend(&out, "\\t")?;
            } else if (c == 0x08) {
                esAppend(&out, "\\b")?;
            } else if (c == 0x0c) {
                esAppend(&out, "\\f")?;
            } else {
                esAppendByte(&out, c)?;
            }
        }
        esAppendByte(&out, '"')?;
    }
    return move out;
}

/// Formats a JSON number token in ECMAScript Number.prototype.toString notation.
pub fn expressFormatNumber(alloc: std.mem.Allocator, raw_num: []const u8): ExpressStreamError!OwnedStr {
    const trimmed = esTrim(raw_num);
    if (trimmed.len == 0) return esCopyStr(alloc, "0");

    // Preserve exact integers (no '.', 'e', 'E') directly
    let is_plain_int = true;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const c = trimmed[i];
        if (c == '.' || c == 'e' || c == 'E') {
            is_plain_int = false;
            break;
        }
    }
    if (is_plain_int) {
        return esCopyStr(alloc, trimmed);
    }

    // Parse float and format cleanly
    const val = std.fmt.parseFloat(f64, trimmed) catch return esCopyStr(alloc, trimmed);
    if (val == 0.0) return esCopyStr(alloc, "0");

    const abs_v = if (val < 0.0) -val else val;
    let buf: [64]u8 = [0; 64];

    // ECMAScript range for plain decimal: 1e-6 <= |v| < 1e21
    if (abs_v >= 1.0e-6 && abs_v < 1.0e21) {
        // Check if integral double within safe integer range
        const rounded = @floor(val);
        if (rounded == val && abs_v < 9007199254740992.0) {
            const iv: i64 = val as i64;
            const s = std.fmt.bufPrint(&buf, "{d}", .{iv}) catch return esCopyStr(alloc, trimmed);
            return esCopyStr(alloc, s);
        }
        // If input has no exponent, keep trimmed form (strip trailing redundant zeros if any)
        let has_exp = false;
        let k: usize = 0;
        while (k < trimmed.len) : (k += 1) {
            if (trimmed[k] == 'e' || trimmed[k] == 'E') {
                has_exp = true;
                break;
            }
        }
        if (!has_exp) return esCopyStr(alloc, trimmed);
        const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return esCopyStr(alloc, trimmed);
        return esCopyStr(alloc, s);
    }

    // Scientific notation with signed exponent and no leading zeros in exponent
    const raw_sci = std.fmt.bufPrint(&buf, "{e}", .{val}) catch return esCopyStr(alloc, trimmed);
    let out = OwnedStr.init(alloc);
    let e_pos: usize = raw_sci.len;
    let idx: usize = 0;
    while (idx < raw_sci.len) : (idx += 1) {
        if (raw_sci[idx] == 'e' || raw_sci[idx] == 'E') {
            e_pos = idx;
            break;
        }
    }
    if (e_pos >= raw_sci.len) {
        return esCopyStr(alloc, raw_sci);
    }
    // Trim trailing zeros in mantissa fractional part
    let mant = raw_sci[0..e_pos];
    let has_dot = false;
    let mi: usize = 0;
    while (mi < mant.len) : (mi += 1) {
        if (mant[mi] == '.') {
            has_dot = true;
            break;
        }
    }
    if (has_dot) {
        let m_end = mant.len;
        while (m_end > 0 && mant[m_end - 1] == '0') : (m_end -= 1) {}
        if (m_end > 0 && mant[m_end - 1] == '.') m_end -= 1;
        mant = mant[0..m_end];
    }
    esAppend(&out, mant)?;
    esAppendByte(&out, 'e')?;

    let exp_part = raw_sci[e_pos + 1..];
    let sign_char: u8 = '+';
    if (exp_part.len > 0 && (exp_part[0] == '+' || exp_part[0] == '-')) {
        sign_char = exp_part[0];
        exp_part = exp_part[1..];
    }
    esAppendByte(&out, sign_char)?;
    // Strip leading zeros from exponent digits
    let ez: usize = 0;
    while (ez + 1 < exp_part.len && exp_part[ez] == '0') : (ez += 1) {}
    esAppend(&out, exp_part[ez..])?;
    return move out;
}

// --- Lightweight Zero-Copy JSON Scanner ---

struct EsJsonEntry {
    key: OwnedStr,
    val_raw: []const u8,

    ~init() {
        _.key.~init();
    }
}

fn esSkipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len && esIsWs(s[i])) : (i += 1) {}
    return i;
}

fn esFindJsonStringEnd(s: []const u8, start: usize): ExpressStreamError!usize {
    if (start >= s.len || s[start] != '"') return ExpressStreamError.ParseError;
    let i = start + 1;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            if (i >= s.len) return ExpressStreamError.ParseError;
        } else if (c == '"') {
            return i + 1;
        }
    }
    return ExpressStreamError.ParseError;
}

fn esFindJsonValueEnd(s: []const u8, start: usize): ExpressStreamError!usize {
    const i = esSkipWs(s, start);
    if (i >= s.len) return ExpressStreamError.ParseError;
    const c = s[i];
    if (c == '"') return esFindJsonStringEnd(s, i);
    if (c == '{' || c == '[') {
        let depth: usize = 0;
        let pos = i;
        while (pos < s.len) {
            const ch = s[pos];
            if (ch == '"') {
                pos = esFindJsonStringEnd(s, pos)?;
                continue;
            }
            if (ch == '{' || ch == '[') {
                depth += 1;
            } else if (ch == '}' || ch == ']') {
                if (depth == 0) return ExpressStreamError.ParseError;
                depth -= 1;
                if (depth == 0) return pos + 1;
            }
            pos += 1;
        }
        return ExpressStreamError.ParseError;
    }
    let pos = i;
    while (pos < s.len) : (pos += 1) {
        const ch = s[pos];
        if (esIsWs(ch) || ch == ',' || ch == '}' || ch == ']') break;
    }
    if (pos == i) return ExpressStreamError.ParseError;
    return pos;
}

fn esHexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn esUnescapeJsonString(alloc: std.mem.Allocator, quoted: []const u8): ExpressStreamError!OwnedStr {
    const t = esTrim(quoted);
    if (t.len < 2 || t[0] != '"' || t[t.len - 1] != '"') return ExpressStreamError.ParseError;
    const inner = t[1..t.len - 1];
    let out = OwnedStr.init(alloc);
    let i: usize = 0;
    while (i < inner.len) : (i += 1) {
        const c = inner[i];
        if (c != '\\') {
            esAppendByte(&out, c)?;
            continue;
        }
        i += 1;
        if (i >= inner.len) return ExpressStreamError.ParseError;
        const esc = inner[i];
        if (esc == '"') {
            esAppendByte(&out, '"')?;
        } else if (esc == '\\') {
            esAppendByte(&out, '\\')?;
        } else if (esc == '/') {
            esAppendByte(&out, '/')?;
        } else if (esc == 'n') {
            esAppendByte(&out, '\n')?;
        } else if (esc == 'r') {
            esAppendByte(&out, '\r')?;
        } else if (esc == 't') {
            esAppendByte(&out, '\t')?;
        } else if (esc == 'b') {
            esAppendByte(&out, 0x08)?;
        } else if (esc == 'f') {
            esAppendByte(&out, 0x0c)?;
        } else if (esc == 'u' && i + 4 < inner.len) {
            const h0 = esHexVal(inner[i + 1]) ?? return ExpressStreamError.ParseError;
            const h1 = esHexVal(inner[i + 2]) ?? return ExpressStreamError.ParseError;
            const h2 = esHexVal(inner[i + 3]) ?? return ExpressStreamError.ParseError;
            const h3 = esHexVal(inner[i + 4]) ?? return ExpressStreamError.ParseError;
            const cp: u21 = ((h0 << 12) | (h1 << 8) | (h2 << 4) | h3) as u21;
            let ubuf: [4]u8 = [0; 4];
            const n = std.unicode.utf8Encode(cp, &ubuf) catch 0;
            if (n > 0) {
                esAppend(&out, ubuf[0..n])?;
            }
            i += 4;
        } else {
            esAppendByte(&out, esc)?;
        }
    }
    return move out;
}

fn esParseObjectEntries(alloc: std.mem.Allocator, obj_raw: []const u8): ExpressStreamError!ManagedVec<EsJsonEntry> {
    const t = esTrim(obj_raw);
    if (t.len < 2 || t[0] != '{' || t[t.len - 1] != '}') return ExpressStreamError.ParseError;
    let out = ManagedVec<EsJsonEntry>.init(alloc);
    let pos: usize = esSkipWs(t, 1);
    while (pos < t.len - 1) {
        if (t[pos] == '}') break;
        const key_end = esFindJsonStringEnd(t, pos)?;
        let key_str = esUnescapeJsonString(alloc, t[pos..key_end])?;
        pos = esSkipWs(t, key_end);
        if (pos >= t.len || t[pos] != ':') return ExpressStreamError.ParseError;
        pos = esSkipWs(t, pos + 1);
        const val_end = esFindJsonValueEnd(t, pos)?;
        const val_slice = esTrim(t[pos..val_end]);
        out.push(EsJsonEntry{ key: move key_str, val_raw: val_slice }) catch return ExpressStreamError.OutOfMemory;
        pos = esSkipWs(t, val_end);
        if (pos < t.len && t[pos] == ',') {
            pos = esSkipWs(t, pos + 1);
        } else {
            break;
        }
    }
    return move out;
}

fn esParseArrayItems(alloc: std.mem.Allocator, arr_raw: []const u8): ExpressStreamError!ManagedVec<[]const u8> {
    const t = esTrim(arr_raw);
    if (t.len < 2 || t[0] != '[' || t[t.len - 1] != ']') return ExpressStreamError.ParseError;
    let out = ManagedVec<[]const u8>.init(alloc);
    let pos: usize = esSkipWs(t, 1);
    while (pos < t.len - 1) {
        if (t[pos] == ']') break;
        const val_end = esFindJsonValueEnd(t, pos)?;
        out.push(esTrim(t[pos..val_end])) catch return ExpressStreamError.OutOfMemory;
        pos = esSkipWs(t, val_end);
        if (pos < t.len && t[pos] == ',') {
            pos = esSkipWs(t, pos + 1);
        } else {
            break;
        }
    }
    return move out;
}

fn esFindEntryValue(entries: *const ManagedVec<EsJsonEntry>, key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (std.mem.eql(u8, entries.items[i].key.asSlice(), key)) {
            return entries.items[i].val_raw;
        }
    }
    return null;
}

// ============================================================================
// 2. Express Component & Function Signature Schema (Built-in basic/v1)
// ============================================================================

pub struct ExpressParamSpec {
    pub name: OwnedStr,
    pub optional: bool = false,
    pub is_static: bool = false,
    pub is_child_ref: bool = false,
    pub is_child_list: bool = false,
    pub is_action: bool = false,
    pub is_checks: bool = false,
    pub description: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        optional: bool,
        is_static: bool,
        is_child_ref: bool,
        is_child_list: bool,
        is_action: bool,
        description: []const u8,
    ): ExpressStreamError!ExpressParamSpec {
        let n = esCopyStr(alloc, name)?;
        let d = esCopyStr(alloc, description)?;
        return ExpressParamSpec{
            name: move n,
            optional: optional,
            is_static: is_static,
            is_child_ref: is_child_ref,
            is_child_list: is_child_list,
            is_action: is_action,
            is_checks: false,
            description: move d,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.name.~init();
        _.description.~init();
    }
}

pub struct ExpressComponentSignature {
    pub alloc: std.mem.Allocator,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub params: ManagedVec<ExpressParamSpec>,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, description: []const u8): ExpressStreamError!ExpressComponentSignature {
        let n = esCopyStr(alloc, name)?;
        let d = esCopyStr(alloc, description)?;
        return ExpressComponentSignature{
            alloc: alloc,
            name: move n,
            description: move d,
            params: ManagedVec<ExpressParamSpec>.init(alloc),
        };
    }

    pub fn addParam(
        *_,
        name: []const u8,
        optional: bool,
        is_static: bool,
        is_child_ref: bool,
        is_child_list: bool,
        is_action: bool,
        description: []const u8,
    ): ExpressStreamError!void {
        let p = ExpressParamSpec.init(_.alloc, name, optional, is_static, is_child_ref, is_child_list, is_action, description)?;
        _.params.push(move p) catch return ExpressStreamError.OutOfMemory;
    }

    pub fn hasParam(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.params.len) : (i += 1) {
            if (std.mem.eql(u8, _.params.items[i].name.asSlice(), name)) return true;
        }
        return false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.name.~init();
        _.description.~init();
        _.params.~init();
    }
}

pub struct ExpressFunctionSignature {
    pub alloc: std.mem.Allocator,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub agent_callable: bool = false,
    pub params: ManagedVec<ExpressParamSpec>,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        description: []const u8,
        agent_callable: bool,
    ): ExpressStreamError!ExpressFunctionSignature {
        let n = esCopyStr(alloc, name)?;
        let d = esCopyStr(alloc, description)?;
        return ExpressFunctionSignature{
            alloc: alloc,
            name: move n,
            description: move d,
            agent_callable: agent_callable,
            params: ManagedVec<ExpressParamSpec>.init(alloc),
        };
    }

    pub fn addParam(*_, name: []const u8, optional: bool, description: []const u8): ExpressStreamError!void {
        let p = ExpressParamSpec.init(_.alloc, name, optional, false, false, false, false, description)?;
        _.params.push(move p) catch return ExpressStreamError.OutOfMemory;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.name.~init();
        _.description.~init();
        _.params.~init();
    }
}

pub struct ExpressCatalogSchema {
    pub alloc: std.mem.Allocator,
    pub catalog_id: OwnedStr,
    pub protocol_version: OwnedStr,
    pub components: ManagedVec<ExpressComponentSignature>,
    pub functions: ManagedVec<ExpressFunctionSignature>,

    pub static fn init(alloc: std.mem.Allocator, catalog_id: []const u8, protocol_version: []const u8): ExpressStreamError!ExpressCatalogSchema {
        let cid = esCopyStr(alloc, catalog_id)?;
        let pver = esCopyStr(alloc, if (protocol_version.len > 0) protocol_version else "1.0")?;
        return ExpressCatalogSchema{
            alloc: alloc,
            catalog_id: move cid,
            protocol_version: move pver,
            components: ManagedVec<ExpressComponentSignature>.init(alloc),
            functions: ManagedVec<ExpressFunctionSignature>.init(alloc),
        };
    }

    pub fn addComponent(*_, move sig: ExpressComponentSignature): ExpressStreamError!void {
        _.components.push(move sig) catch return ExpressStreamError.OutOfMemory;
    }

    pub fn addFunction(*_, move sig: ExpressFunctionSignature): ExpressStreamError!void {
        _.functions.push(move sig) catch return ExpressStreamError.OutOfMemory;
    }

    pub fn findComponentIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.components.len) : (i += 1) {
            if (std.mem.eql(u8, _.components.items[i].name.asSlice(), name)) {
                return i;
            }
        }
        return null;
    }

    pub fn findFunctionIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.functions.len) : (i += 1) {
            if (std.mem.eql(u8, _.functions.items[i].name.asSlice(), name)) {
                return i;
            }
        }
        return null;
    }

    /// Creates the built-in A2UI `basic/v1` catalog with all 18 standard component positional signatures and 14 functions.
    pub static fn createBasicV1(alloc: std.mem.Allocator): ExpressStreamError!ExpressCatalogSchema {
        let cat = ExpressCatalogSchema.init(alloc, EXPRESS_BASIC_V1_CATALOG_ID, "1.0")?;

        // 1. Text(text, variant?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Text", "Displays text content")?;
            c.addParam("text", false, false, false, false, false, "Text string or binding")?;
            c.addParam("variant", true, true, false, false, false, "Typography variant (h1..h5, body, caption)")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 2. Image(url, description?, fit?, variant?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Image", "Displays an image")?;
            c.addParam("url", false, false, false, false, false, "Image URL")?;
            c.addParam("description", true, false, false, false, false, "Alt text description")?;
            c.addParam("fit", true, true, false, false, false, "Object-fit mode")?;
            c.addParam("variant", true, true, false, false, false, "Image presentation variant")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 3. Icon(name, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Icon", "Displays a named icon")?;
            c.addParam("name", false, false, false, false, false, "Icon name or path")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 4. Video(url, posterUrl?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Video", "Video player")?;
            c.addParam("url", false, false, false, false, false, "Video URL")?;
            c.addParam("posterUrl", true, false, false, false, false, "Poster image URL")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 5. AudioPlayer(url, description?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "AudioPlayer", "Audio player")?;
            c.addParam("url", false, false, false, false, false, "Audio URL")?;
            c.addParam("description", true, false, false, false, false, "Audio description")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 6. Row(children, justify?, align?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Row", "Horizontal flex layout")?;
            c.addParam("children", false, false, false, true, false, "Child component list or _template")?;
            c.addParam("justify", true, true, false, false, false, "Main-axis alignment")?;
            c.addParam("align", true, true, false, false, false, "Cross-axis alignment")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 7. Column(children, justify?, align?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Column", "Vertical flex layout")?;
            c.addParam("children", false, false, false, true, false, "Child component list or _template")?;
            c.addParam("justify", true, true, false, false, false, "Main-axis alignment")?;
            c.addParam("align", true, true, false, false, false, "Cross-axis alignment")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 8. List(children, direction?, align?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "List", "Scrollable list container")?;
            c.addParam("children", false, false, false, true, false, "Child component list or _template")?;
            c.addParam("direction", true, true, false, false, false, "List direction (vertical/horizontal)")?;
            c.addParam("align", true, true, false, false, false, "Cross-axis alignment")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 9. Card(child, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Card", "Elevated card container")?;
            c.addParam("child", false, false, true, false, false, "Single child component")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 10. Tabs(tabs, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Tabs", "Tabbed content container")?;
            c.addParam("tabs", false, false, false, false, false, "List of {title, child} tab items")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 11. Modal(trigger, content, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Modal", "Modal dialog")?;
            c.addParam("trigger", false, false, true, false, false, "Trigger component")?;
            c.addParam("content", false, false, true, false, false, "Modal content component")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 12. Divider(axis?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Divider", "Visual separator line")?;
            c.addParam("axis", true, true, false, false, false, "Divider axis (horizontal/vertical)")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 13. Button(child, action, variant?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Button", "Interactive button")?;
            c.addParam("child", false, false, true, false, false, "Button label child component")?;
            c.addParam("action", false, false, false, false, true, "Event(...) or local function call")?;
            c.addParam("variant", true, true, false, false, false, "Button style variant")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 14. TextField(label, value, placeholder?, variant?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "TextField", "Text input field")?;
            c.addParam("label", false, false, false, false, false, "Field label")?;
            c.addParam("value", false, false, false, false, false, "Bound value path")?;
            c.addParam("placeholder", true, false, false, false, false, "Placeholder text")?;
            c.addParam("variant", true, true, false, false, false, "Input variant")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 15. CheckBox(label, value, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "CheckBox", "Boolean checkbox")?;
            c.addParam("label", false, false, false, false, false, "Checkbox label")?;
            c.addParam("value", false, false, false, false, false, "Bound boolean value")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 16. ChoicePicker(label?, variant?, options, value, displayStyle?, filterable?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "ChoicePicker", "Single or multi choice picker")?;
            c.addParam("label", true, false, false, false, false, "Picker label")?;
            c.addParam("variant", true, true, false, false, false, "Selection mode")?;
            c.addParam("options", false, false, false, false, false, "List of {label, value} options")?;
            c.addParam("value", false, false, false, false, false, "Bound selected value(s)")?;
            c.addParam("displayStyle", true, true, false, false, false, "Display style")?;
            c.addParam("filterable", true, true, false, false, false, "Enable search filter")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 17. Slider(label?, min?, max, value, steps?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "Slider", "Numeric range slider")?;
            c.addParam("label", true, false, false, false, false, "Slider label")?;
            c.addParam("min", true, false, false, false, false, "Minimum value")?;
            c.addParam("max", false, false, false, false, false, "Maximum value")?;
            c.addParam("value", false, false, false, false, false, "Bound numeric value")?;
            c.addParam("steps", true, true, false, false, false, "Step count")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }
        // 18. DateTimeInput(value, enableDate?, enableTime?, min?, max?, label?, weight?)
        {
            let c = ExpressComponentSignature.init(alloc, "DateTimeInput", "Date/time input picker")?;
            c.addParam("value", false, false, false, false, false, "Bound ISO date/time string")?;
            c.addParam("enableDate", true, true, false, false, false, "Enable date selection")?;
            c.addParam("enableTime", true, true, false, false, false, "Enable time selection")?;
            c.addParam("min", true, false, false, false, false, "Minimum date/time")?;
            c.addParam("max", true, false, false, false, false, "Maximum date/time")?;
            c.addParam("label", true, false, false, false, false, "Input label")?;
            c.addParam("weight", true, true, false, false, false, "Flex layout weight")?;
            cat.addComponent(move c)?;
        }

        // Standard basic/v1 functions (14)
        {
            let f = ExpressFunctionSignature.init(alloc, "required", "Checks non-empty value", false)?;
            f.addParam("value", false, "Value to check")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "regex", "Checks regex match", false)?;
            f.addParam("value", false, "String to check")?;
            f.addParam("pattern", false, "Regular expression")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "length", "Checks string/list length", false)?;
            f.addParam("value", false, "Value")?;
            f.addParam("min", true, "Minimum length")?;
            f.addParam("max", true, "Maximum length")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "numeric", "Checks numeric range", false)?;
            f.addParam("value", false, "Number")?;
            f.addParam("min", true, "Minimum value")?;
            f.addParam("max", true, "Maximum value")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "email", "Checks email format", false)?;
            f.addParam("value", false, "Email string")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "formatString", "Interpolates ${/path} placeholders", false)?;
            f.addParam("value", false, "Template string")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "formatNumber", "Formats a number", false)?;
            f.addParam("value", false, "Numeric value")?;
            f.addParam("decimals", true, "Decimal places")?;
            f.addParam("grouping", true, "Use thousands grouping")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "formatCurrency", "Formats currency", false)?;
            f.addParam("value", false, "Amount")?;
            f.addParam("currency", false, "ISO currency code")?;
            f.addParam("decimals", true, "Decimal places")?;
            f.addParam("grouping", true, "Use thousands grouping")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "formatDate", "Formats a date/time", false)?;
            f.addParam("value", false, "ISO date string")?;
            f.addParam("format", false, "Format pattern")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "pluralize", "Selects pluralized string", false)?;
            f.addParam("value", false, "Count")?;
            f.addParam("zero", true, "Zero form")?;
            f.addParam("one", true, "Singular form")?;
            f.addParam("two", true, "Two form")?;
            f.addParam("few", true, "Few form")?;
            f.addParam("many", true, "Many form")?;
            f.addParam("other", false, "Default plural form")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "openUrl", "Opens a URL in browser", false)?;
            f.addParam("url", false, "Target URL")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "and", "Logical AND", false)?;
            f.addParam("values", false, "Boolean list")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "or", "Logical OR", false)?;
            f.addParam("values", false, "Boolean list")?;
            cat.addFunction(move f)?;
        }
        {
            let f = ExpressFunctionSignature.init(alloc, "not", "Logical NOT", false)?;
            f.addParam("value", false, "Boolean value")?;
            cat.addFunction(move f)?;
        }

        return move cat;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.catalog_id.~init();
        _.protocol_version.~init();
        _.components.~init();
        _.functions.~init();
    }
}

// ============================================================================
// 3. A2UI -> Express Decompiler (ExpressDecompiler)
// ============================================================================

pub struct ExpressDecompileOptions {
    pub protocol_version: []const u8 = "1.0",
    pub strict_uax31_ids: bool = true,
    pub emit_surface_line: bool = true,
}

struct EsCatPos {
    cat_idx: usize,
    item_idx: usize,
}

struct EsIdMapping {
    raw_id: OwnedStr,
    var_name: OwnedStr,

    ~init() {
        _.raw_id.~init();
        _.var_name.~init();
    }
}

pub struct ExpressDecompiler {
    pub alloc: std.mem.Allocator,
    pub catalogs: ManagedVec<ExpressCatalogSchema>,

    pub static fn init(alloc: std.mem.Allocator): ExpressDecompiler {
        return ExpressDecompiler{
            alloc: alloc,
            catalogs: ManagedVec<ExpressCatalogSchema>.init(alloc),
        };
    }

    pub static fn initBasicV1(alloc: std.mem.Allocator): ExpressStreamError!ExpressDecompiler {
        let dec_inst = ExpressDecompiler.init(alloc);
        let basic = ExpressCatalogSchema.createBasicV1(alloc)?;
        dec_inst.addCatalog(move basic)?;
        return move dec_inst;
    }

    pub fn addCatalog(*_, move cat: ExpressCatalogSchema): ExpressStreamError!void {
        _.catalogs.push(move cat) catch return ExpressStreamError.OutOfMemory;
    }

    fn countComponentMatches(comp_name: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.catalogs.len) : (i += 1) {
            if (_.catalogs.items[i].findComponentIndex(comp_name) != null) count += 1;
        }
        return count;
    }

    fn countFunctionMatches(fn_name: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.catalogs.len) : (i += 1) {
            if (_.catalogs.items[i].findFunctionIndex(fn_name) != null) count += 1;
        }
        return count;
    }

    fn lookupComponentPos(comp_name: []const u8, catalog_id: []const u8): EsCatPos? {
        if (catalog_id.len > 0) {
            let i: usize = 0;
            while (i < _.catalogs.len) : (i += 1) {
                if (std.mem.eql(u8, _.catalogs.items[i].catalog_id.asSlice(), catalog_id)) {
                    if (idx := _.catalogs.items[i].findComponentIndex(comp_name)) return EsCatPos{ cat_idx: i, item_idx: idx };
                }
            }
        }
        let i: usize = 0;
        while (i < _.catalogs.len) : (i += 1) {
            if (idx := _.catalogs.items[i].findComponentIndex(comp_name)) return EsCatPos{ cat_idx: i, item_idx: idx };
        }
        return null;
    }

    fn lookupFunctionPos(fn_name: []const u8, catalog_id: []const u8): EsCatPos? {
        if (catalog_id.len > 0) {
            let i: usize = 0;
            while (i < _.catalogs.len) : (i += 1) {
                if (std.mem.eql(u8, _.catalogs.items[i].catalog_id.asSlice(), catalog_id)) {
                    if (idx := _.catalogs.items[i].findFunctionIndex(fn_name)) return EsCatPos{ cat_idx: i, item_idx: idx };
                }
            }
        }
        let i: usize = 0;
        while (i < _.catalogs.len) : (i += 1) {
            if (idx := _.catalogs.items[i].findFunctionIndex(fn_name)) return EsCatPos{ cat_idx: i, item_idx: idx };
        }
        return null;
    }

    fn lookupMappedVar(id_map: *const ManagedVec<EsIdMapping>, raw_id: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < id_map.len) : (i += 1) {
            if (std.mem.eql(u8, id_map.items[i].raw_id.asSlice(), raw_id)) {
                return id_map.items[i].var_name.asSlice();
            }
        }
        return null;
    }

    fn formatPathExpr(out: *OwnedStr, path: []const u8): ExpressStreamError!void {
        esAppendByte(out, '$')?;
        esAppend(out, path)?;
    }

    fn formatCallExpr(
        out: *OwnedStr,
        entries: *const ManagedVec<EsJsonEntry>,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
    ): ExpressStreamError!void {
        const call_key = if (is_v1) "@call" else "call";
        const raw_name = esFindEntryValue(entries, call_key) ?? esFindEntryValue(entries, "@call") ?? esFindEntryValue(entries, "call") ?? return ExpressStreamError.ParseError;
        let fn_name = esUnescapeJsonString(_.alloc, raw_name)?;
        const name_s = fn_name.asSlice();

        // System function validation (`@index`)
        const is_sys = name_s.len > 0 && name_s[0] == '@';
        const cid_raw = esFindEntryValue(entries, "catalogId") ?? esFindEntryValue(entries, "@catalogId");
        let cid_str = OwnedStr.init(_.alloc);
        if (cr := cid_raw) {
            cid_str = esUnescapeJsonString(_.alloc, cr)?;
        }
        if (is_sys) {
            if (!is_v1 || !std.mem.eql(u8, name_s, "@index")) {
                return ExpressStreamError.ValidationError;
            }
            if (cid_str.len > 0) {
                return ExpressStreamError.ValidationError;
            }
        }

        esAppend(out, name_s)?;
        esAppendByte(out, '(')?;

        let arg_count: usize = 0;
        if (args_raw := esFindEntryValue(entries, "args")) {
            const at = esTrim(args_raw);
            if (at.len >= 2 && at[0] == '{') {
                let arg_entries = esParseObjectEntries(_.alloc, at)?;
                if (is_sys && std.mem.eql(u8, name_s, "@index")) {
                    // `@index(offset?)`
                    if (off_raw := esFindEntryValue(&arg_entries, "offset")) {
                        _.formatValueExpr(out, off_raw, is_v1, id_map, false, false)?;
                        arg_count += 1;
                    }
                } else if (fpos := _.lookupFunctionPos(name_s, cid_str.asSlice())) {
                    const fsig = &_.catalogs.items[fpos.cat_idx].functions.items[fpos.item_idx];
                    // Find last present positional arg
                    let last_pos: usize = 0;
                    let has_pos = false;
                    let pi: usize = 0;
                    while (pi < fsig.params.len) : (pi += 1) {
                        if (esFindEntryValue(&arg_entries, fsig.params.items[pi].name.asSlice()) != null) {
                            last_pos = pi;
                            has_pos = true;
                        }
                    }
                    if (has_pos) {
                        let k: usize = 0;
                        while (k <= last_pos) : (k += 1) {
                            if (arg_count > 0) esAppend(out, ", ")?;
                            if (vraw := esFindEntryValue(&arg_entries, fsig.params.items[k].name.asSlice())) {
                                _.formatValueExpr(out, vraw, is_v1, id_map, false, false)?;
                            } else {
                                esAppendByte(out, '_')?;
                            }
                            arg_count += 1;
                        }
                    }
                    // Remaining non-signature args as keyword args
                    let ei: usize = 0;
                    while (ei < arg_entries.len) : (ei += 1) {
                        const ek = arg_entries.items[ei].key.asSlice();
                        let in_sig = false;
                        let pj: usize = 0;
                        while (pj < fsig.params.len) : (pj += 1) {
                            if (std.mem.eql(u8, fsig.params.items[pj].name.asSlice(), ek)) {
                                in_sig = true;
                                break;
                            }
                        }
                        if (!in_sig) {
                            if (arg_count > 0) esAppend(out, ", ")?;
                            esAppend(out, ek)?;
                            esAppendByte(out, '=')?;
                            _.formatValueExpr(out, arg_entries.items[ei].val_raw, is_v1, id_map, false, false)?;
                            arg_count += 1;
                        }
                    }
                } else {
                    // Unknown function signature: emit positional for single arg or key=val
                    let ei: usize = 0;
                    while (ei < arg_entries.len) : (ei += 1) {
                        if (arg_count > 0) esAppend(out, ", ")?;
                        if (arg_entries.len == 1) {
                            _.formatValueExpr(out, arg_entries.items[ei].val_raw, is_v1, id_map, false, false)?;
                        } else {
                            esAppend(out, arg_entries.items[ei].key.asSlice())?;
                            esAppendByte(out, '=')?;
                            _.formatValueExpr(out, arg_entries.items[ei].val_raw, is_v1, id_map, false, false)?;
                        }
                        arg_count += 1;
                    }
                }
            }
        }

        if (!is_sys && cid_str.len > 0 && _.countFunctionMatches(name_s) > 1) {
            if (arg_count > 0) esAppend(out, ", ")?;
            esAppend(out, "catalogId=")?;
            let q = expressFormatStringLiteral(_.alloc, cid_str.asSlice())?;
            esAppend(out, q.asSlice())?;
        }

        esAppendByte(out, ')')?;
    }

    fn formatEventExpr(
        out: *OwnedStr,
        event_obj_raw: []const u8,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
    ): ExpressStreamError!void {
        let entries = esParseObjectEntries(_.alloc, event_obj_raw)?;
        const name_raw = esFindEntryValue(&entries, "name") ?? return ExpressStreamError.ParseError;
        let name_str = esUnescapeJsonString(_.alloc, name_raw)?;
        let qname = expressFormatStringLiteral(_.alloc, name_str.asSlice())?;

        esAppend(out, "Event(")?;
        esAppend(out, qname.asSlice())?;

        if (ctx_raw := esFindEntryValue(&entries, "context")) {
            const ct = esTrim(ctx_raw);
            if (!std.mem.eql(u8, ct, "{}") && !std.mem.eql(u8, ct, "null")) {
                esAppend(out, ", ")?;
                _.formatValueExpr(out, ct, is_v1, id_map, false, false)?;
            }
        }
        if (is_v1) {
            if (um_raw := esFindEntryValue(&entries, "userMessage")) {
                esAppend(out, ", userMessage=")?;
                _.formatValueExpr(out, um_raw, is_v1, id_map, false, false)?;
            }
        }
        esAppendByte(out, ')')?;
    }

    fn formatMapLiteral(
        out: *OwnedStr,
        entries: *const ManagedVec<EsJsonEntry>,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
    ): ExpressStreamError!void {
        esAppendByte(out, '{')?;
        let i: usize = 0;
        while (i < entries.len) : (i += 1) {
            if (i > 0) esAppend(out, ", ")?;
            const k = entries.items[i].key.asSlice();
            if (expressIsValidIdentifier(k)) {
                esAppend(out, k)?;
            } else {
                let qk = expressFormatStringLiteral(_.alloc, k)?;
                esAppend(out, qk.asSlice())?;
            }
            esAppend(out, ": ")?;
            const is_act = std.mem.eql(u8, k, "action");
            _.formatValueExpr(out, entries.items[i].val_raw, is_v1, id_map, false, is_act)?;
        }
        esAppendByte(out, '}')?;
    }

    fn formatValueExpr(
        out: *OwnedStr,
        val_raw: []const u8,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
        is_child_ref: bool,
        is_action_slot: bool,
    ): ExpressStreamError!void {
        const t = esTrim(val_raw);
        if (t.len == 0) {
            esAppend(out, "null")?;
            return;
        }
        const c = t[0];
        if (c == '"') {
            let s = esUnescapeJsonString(_.alloc, t)?;
            if (is_child_ref) {
                if (mapped := _.lookupMappedVar(id_map, s.asSlice())) {
                    esAppend(out, mapped)?;
                    return;
                }
                if (expressIsValidIdentifier(s.asSlice())) {
                    esAppend(out, s.asSlice())?;
                    return;
                }
            }
            let lit = expressFormatStringLiteral(_.alloc, s.asSlice())?;
            esAppend(out, lit.asSlice())?;
            return;
        }
        if (c == '[') {
            let items = esParseArrayItems(_.alloc, t)?;
            esAppendByte(out, '[')?;
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                if (i > 0) esAppend(out, ", ")?;
                _.formatValueExpr(out, items.items[i], is_v1, id_map, is_child_ref, false)?;
            }
            esAppendByte(out, ']')?;
            return;
        }
        if (c == '{') {
            let entries = esParseObjectEntries(_.alloc, t)?;
            // 1. Data path binding: single-key `{"@path": "..."}` (or v0.9 `{"path": "..."}`)
            if (entries.len == 1) {
                const k0 = entries.items[0].key.asSlice();
                if (std.mem.eql(u8, k0, "@path") || (!is_v1 && std.mem.eql(u8, k0, "path"))) {
                    if (entries.items[0].val_raw.len > 0 && entries.items[0].val_raw[0] == '"') {
                        let p = esUnescapeJsonString(_.alloc, entries.items[0].val_raw)?;
                        _.formatPathExpr(out, p.asSlice())?;
                        return;
                    }
                }
            }
            // 2. Template: `{"componentId": "...", "path": "..."}` (2 keys)
            if (entries.len == 2) {
                const cid_v = esFindEntryValue(&entries, "componentId");
                const p_v = esFindEntryValue(&entries, "path");
                if (cid_v != null && p_v != null) {
                    const cid_raw = cid_v.?;
                    const path_raw = p_v.?;
                    if (cid_raw.len > 0 && cid_raw[0] == '"' && path_raw.len > 0 && path_raw[0] == '"') {
                        let cid_s = esUnescapeJsonString(_.alloc, cid_raw)?;
                        let path_s = esUnescapeJsonString(_.alloc, path_raw)?;
                        esAppend(out, "_template(")?;
                        _.formatPathExpr(out, path_s.asSlice())?;
                        esAppend(out, ", ")?;
                        if (mv := _.lookupMappedVar(id_map, cid_s.asSlice())) {
                            esAppend(out, mv)?;
                        } else if (expressIsValidIdentifier(cid_s.asSlice())) {
                            esAppend(out, cid_s.asSlice())?;
                        } else {
                            let q = expressFormatStringLiteral(_.alloc, cid_s.asSlice())?;
                            esAppend(out, q.asSlice())?;
                        }
                        esAppendByte(out, ')')?;
                        return;
                    }
                }
            }
            // 3. Action: `{"event": {...}}` or `{"functionCall": {...}}`
            if (entries.len == 1) {
                if (ev_raw := esFindEntryValue(&entries, "event")) {
                    if (ev_raw.len > 0 && ev_raw[0] == '{') {
                        _.formatEventExpr(out, ev_raw, is_v1, id_map)?;
                        return;
                    }
                }
                if (fc_raw := esFindEntryValue(&entries, "functionCall")) {
                    if (fc_raw.len > 0 && fc_raw[0] == '{') {
                        let fc_entries = esParseObjectEntries(_.alloc, fc_raw)?;
                        _.formatCallExpr(out, &fc_entries, is_v1, id_map)?;
                        return;
                    }
                }
            }
            // 4. Function call: `{"@call": ...}` (or v0.9 `{"call": ...}`)
            const has_at_call = esFindEntryValue(&entries, "@call") != null;
            const has_v09_call = !is_v1 && esFindEntryValue(&entries, "call") != null;
            if (has_at_call || has_v09_call) {
                _.formatCallExpr(out, &entries, is_v1, id_map)?;
                return;
            }
            // 5. Plain map literal
            _.formatMapLiteral(out, &entries, is_v1, id_map)?;
            return;
        }
        // Booleans / null / numbers
        if (std.mem.eql(u8, t, "true") || std.mem.eql(u8, t, "false") || std.mem.eql(u8, t, "null")) {
            esAppend(out, t)?;
            return;
        }
        let num = expressFormatNumber(_.alloc, t)?;
        esAppend(out, num.asSlice())?;
    }

    fn formatCheckItem(
        out: *OwnedStr,
        check_obj_raw: []const u8,
        bound_value_path: []const u8,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
    ): ExpressStreamError!void {
        let entries = esParseObjectEntries(_.alloc, check_obj_raw)?;
        const cond_raw = esFindEntryValue(&entries, "condition") ?? return ExpressStreamError.ParseError;
        let cond_entries = esParseObjectEntries(_.alloc, cond_raw)?;
        const call_raw = esFindEntryValue(&cond_entries, "@call") ?? esFindEntryValue(&cond_entries, "call") ?? return ExpressStreamError.ParseError;
        let fn_name = esUnescapeJsonString(_.alloc, call_raw)?;

        let msg_str = OwnedStr.init(_.alloc);
        if (mraw := esFindEntryValue(&entries, "message")) {
            msg_str = esUnescapeJsonString(_.alloc, mraw)?;
        }

        // Check default message pattern: "<CapitalizedFn> check failed"
        let is_default_msg = msg_str.len == 0;
        if (!is_default_msg && fn_name.len > 0) {
            let def_msg = OwnedStr.init(_.alloc);
            const first_c = fn_name.asSlice()[0];
            const upper_c: u8 = if (first_c >= 'a' && first_c <= 'z') first_c - 32 else first_c;
            esAppendByte(&def_msg, upper_c)?;
            esAppend(&def_msg, fn_name.asSlice()[1..])?;
            esAppend(&def_msg, " check failed")?;
            if (std.mem.eql(u8, msg_str.asSlice(), def_msg.asSlice())) {
                is_default_msg = true;
            }
        }

        // Collect extra check args (excluding implicit `value` if it matches component's bound value path)
        let extra_args = ManagedVec<OwnedStr>.init(_.alloc);
        if (args_raw := esFindEntryValue(&cond_entries, "args")) {
            let arg_entries = esParseObjectEntries(_.alloc, args_raw)?;
            let i: usize = 0;
            while (i < arg_entries.len) : (i += 1) {
                const ak = arg_entries.items[i].key.asSlice();
                const av = arg_entries.items[i].val_raw;
                if (std.mem.eql(u8, ak, "value") && bound_value_path.len > 0) {
                    // Compare against bound_value_path
                    let v_expr = OwnedStr.init(_.alloc);
                    _.formatValueExpr(&v_expr, av, is_v1, id_map, false, false)?;
                    if (std.mem.eql(u8, v_expr.asSlice(), bound_value_path)) {
                        continue;
                    }
                    extra_args.push(move v_expr) catch return ExpressStreamError.OutOfMemory;
                } else {
                    let v_expr = OwnedStr.init(_.alloc);
                    _.formatValueExpr(&v_expr, av, is_v1, id_map, false, false)?;
                    extra_args.push(move v_expr) catch return ExpressStreamError.OutOfMemory;
                }
            }
        }

        esAppendByte(out, '?')?;
        esAppend(out, fn_name.asSlice())?;
        if (extra_args.len == 0 && is_default_msg) {
            return;
        }
        esAppendByte(out, '(')?;
        let idx: usize = 0;
        while (idx < extra_args.len) : (idx += 1) {
            if (idx > 0) esAppend(out, ", ")?;
            esAppend(out, extra_args.items[idx].asSlice())?;
        }
        if (!is_default_msg) {
            if (extra_args.len > 0) esAppend(out, ", ")?;
            let qm = expressFormatStringLiteral(_.alloc, msg_str.asSlice())?;
            esAppend(out, qm.asSlice())?;
        }
        esAppendByte(out, ')')?;
    }

    fn emitFlattenedDataModel(
        out: *OwnedStr,
        prefix: []const u8,
        val_raw: []const u8,
        is_v1: bool,
        id_map: *const ManagedVec<EsIdMapping>,
    ): ExpressStreamError!void {
        const t = esTrim(val_raw);
        if (t.len >= 2 && t[0] == '{') {
            let entries = esParseObjectEntries(_.alloc, t)?;
            if (entries.len == 0) {
                esAppend(out, "$")?;
                esAppend(out, if (prefix.len > 0) prefix else "/")?;
                esAppend(out, " = {}\n")?;
                return;
            }
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                let next_path = OwnedStr.init(_.alloc);
                esAppend(&next_path, prefix)?;
                esAppendByte(&next_path, '/')?;
                esAppend(&next_path, entries.items[i].key.asSlice())?;
                _.emitFlattenedDataModel(out, next_path.asSlice(), entries.items[i].val_raw, is_v1, id_map)?;
            }
            return;
        }
        esAppend(out, "$")?;
        esAppend(out, if (prefix.len > 0) prefix else "/")?;
        esAppend(out, " = ")?;
        _.formatValueExpr(out, t, is_v1, id_map, false, false)?;
        esAppendByte(out, '\n')?;
    }

    fn emitComponents(
        out: *OwnedStr,
        comps_arr_raw: []const u8,
        surface_catalog_id: []const u8,
        is_v1: bool,
        strict_uax31: bool,
    ): ExpressStreamError!void {
        let items = esParseArrayItems(_.alloc, comps_arr_raw)?;
        let id_map = ManagedVec<EsIdMapping>.init(_.alloc);

        // First pass: validate & build raw_id -> Express variable name map
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            let entries = esParseObjectEntries(_.alloc, items.items[i])?;
            const id_raw = esFindEntryValue(&entries, "id") ?? return ExpressStreamError.ParseError;
            let raw_id = esUnescapeJsonString(_.alloc, id_raw)?;
            const id_s = raw_id.asSlice();

            if (is_v1 && strict_uax31 && !expressIsUax31Shape(id_s)) {
                return ExpressStreamError.ValidationError;
            }
            let var_name = if (expressIsValidIdentifier(id_s))
                esCopyStr(_.alloc, id_s)?
            else
                expressDeriveIdentifier(_.alloc, id_s)?;

            id_map.push(EsIdMapping{ raw_id: move raw_id, var_name: move var_name }) catch return ExpressStreamError.OutOfMemory;
        }

        // Second pass: emit each component assignment
        let idx: usize = 0;
        while (idx < items.len) : (idx += 1) {
            let entries = esParseObjectEntries(_.alloc, items.items[idx])?;
            const comp_raw = esFindEntryValue(&entries, "component") ?? return ExpressStreamError.ParseError;
            let comp_name = esUnescapeJsonString(_.alloc, comp_raw)?;
            const cname = comp_name.asSlice();

            const raw_id_s = id_map.items[idx].raw_id.asSlice();
            const var_name_s = id_map.items[idx].var_name.asSlice();

            // Determine catalogId mixin
            let comp_cid = OwnedStr.init(_.alloc);
            const has_at_cid = esFindEntryValue(&entries, "@catalogId");
            if (cr := has_at_cid) {
                comp_cid = esUnescapeJsonString(_.alloc, cr)?;
            } else if (surface_catalog_id.len > 0) {
                comp_cid = esCopyStr(_.alloc, surface_catalog_id)?;
            }

            const sig_pos_opt = _.lookupComponentPos(cname, comp_cid.asSlice());
            let schema_has_cid = false;
            let schema_has_meta = false;
            let schema_has_checks = false;
            if (spos := sig_pos_opt) {
                const s = &_.catalogs.items[spos.cat_idx].components.items[spos.item_idx];
                schema_has_cid = s.hasParam("catalogId");
                schema_has_meta = s.hasParam("metadata");
                schema_has_checks = s.hasParam("checks");
            }

            if (comp_cid.len == 0 && !schema_has_cid) {
                if (legacy_cid := esFindEntryValue(&entries, "catalogId")) {
                    comp_cid = esUnescapeJsonString(_.alloc, legacy_cid)?;
                }
            }

            // Capture bound value path for `@checks` shorthand
            let bound_val_path = OwnedStr.init(_.alloc);
            if (vraw := esFindEntryValue(&entries, "value")) {
                _.formatValueExpr(&bound_val_path, vraw, is_v1, &id_map, false, false)?;
            }

            esAppend(out, var_name_s)?;
            esAppend(out, " = ")?;
            esAppend(out, cname)?;
            esAppendByte(out, '(')?;

            let arg_count: usize = 0;
            if (spos := sig_pos_opt) {
                const sig = &_.catalogs.items[spos.cat_idx].components.items[spos.item_idx];
                // Find highest present positional parameter index
                let last_pos: usize = 0;
                let has_pos = false;
                let pi: usize = 0;
                while (pi < sig.params.len) : (pi += 1) {
                    if (esFindEntryValue(&entries, sig.params.items[pi].name.asSlice()) != null) {
                        last_pos = pi;
                        has_pos = true;
                    }
                }
                if (has_pos) {
                    let k: usize = 0;
                    while (k <= last_pos) : (k += 1) {
                        if (arg_count > 0) esAppend(out, ", ")?;
                        const param = &sig.params.items[k];
                        if (vraw := esFindEntryValue(&entries, param.name.asSlice())) {
                            const child_mode = param.is_child_ref || param.is_child_list;
                            _.formatValueExpr(out, vraw, is_v1, &id_map, child_mode, param.is_action)?;
                        } else {
                            esAppendByte(out, '_')?;
                        }
                        arg_count += 1;
                    }
                }
                // Extra non-signature, non-envelope properties as keyword args
                let ei: usize = 0;
                while (ei < entries.len) : (ei += 1) {
                    const ek = entries.items[ei].key.asSlice();
                    if (std.mem.eql(u8, ek, "id") || std.mem.eql(u8, ek, "component")) continue;
                    if (std.mem.eql(u8, ek, "@catalogId") || std.mem.eql(u8, ek, "@metadata") || std.mem.eql(u8, ek, "@checks") || std.mem.eql(u8, ek, "@accessibility")) continue;
                    if (std.mem.eql(u8, ek, "catalogId") && !schema_has_cid) continue;
                    if (std.mem.eql(u8, ek, "metadata") && !schema_has_meta) continue;
                    if (std.mem.eql(u8, ek, "checks") && !schema_has_checks) continue;
                    if (sig.hasParam(ek)) continue;

                    if (arg_count > 0) esAppend(out, ", ")?;
                    esAppend(out, ek)?;
                    esAppendByte(out, '=')?;
                    _.formatValueExpr(out, entries.items[ei].val_raw, is_v1, &id_map, false, false)?;
                    arg_count += 1;
                }
            } else {
                // Fallback when component is not registered in any catalog: emit fields in order
                let ei: usize = 0;
                while (ei < entries.len) : (ei += 1) {
                    const ek = entries.items[ei].key.asSlice();
                    if (std.mem.eql(u8, ek, "id") || std.mem.eql(u8, ek, "component")) continue;
                    if (std.mem.eql(u8, ek, "@catalogId") || std.mem.eql(u8, ek, "@metadata") || std.mem.eql(u8, ek, "@checks") || std.mem.eql(u8, ek, "@accessibility")) continue;
                    if (arg_count > 0) esAppend(out, ", ")?;
                    const child_mode = std.mem.eql(u8, ek, "child") || std.mem.eql(u8, ek, "children");
                    const action_mode = std.mem.eql(u8, ek, "action");
                    _.formatValueExpr(out, entries.items[ei].val_raw, is_v1, &id_map, child_mode, action_mode)?;
                    arg_count += 1;
                }
            }

            // `@checks` (or legacy `checks`)
            const checks_raw_opt = esFindEntryValue(&entries, "@checks") ?? (if (!schema_has_checks) esFindEntryValue(&entries, "checks") else null);
            if (checks_raw := checks_raw_opt) {
                let c_items = esParseArrayItems(_.alloc, checks_raw)?;
                if (c_items.len == 1) {
                    if (arg_count > 0) esAppend(out, ", ")?;
                    _.formatCheckItem(out, c_items.items[0], bound_val_path.asSlice(), is_v1, &id_map)?;
                    arg_count += 1;
                } else if (c_items.len > 1) {
                    if (arg_count > 0) esAppend(out, ", ")?;
                    esAppendByte(out, '[')?;
                    let ci: usize = 0;
                    while (ci < c_items.len) : (ci += 1) {
                        if (ci > 0) esAppend(out, ", ")?;
                        _.formatCheckItem(out, c_items.items[ci], bound_val_path.asSlice(), is_v1, &id_map)?;
                    }
                    esAppendByte(out, ']')?;
                    arg_count += 1;
                }
            }

            // Explicit `id="..."` when variable name differs from raw ID
            if (!std.mem.eql(u8, var_name_s, raw_id_s)) {
                if (arg_count > 0) esAppend(out, ", ")?;
                esAppend(out, "id=")?;
                let qid = expressFormatStringLiteral(_.alloc, raw_id_s)?;
                esAppend(out, qid.asSlice())?;
                arg_count += 1;
            }

            // Disambiguating `catalogId="..."` when multiple catalogs define this component
            if (comp_cid.len > 0 && _.countComponentMatches(cname) > 1) {
                if (arg_count > 0) esAppend(out, ", ")?;
                esAppend(out, "catalogId=")?;
                let qcid = expressFormatStringLiteral(_.alloc, comp_cid.asSlice())?;
                esAppend(out, qcid.asSlice())?;
                arg_count += 1;
            }

            // `@metadata.extensions` -> `extensions={...}`
            const meta_raw_opt = esFindEntryValue(&entries, "@metadata") ?? (if (!schema_has_meta) esFindEntryValue(&entries, "metadata") else null);
            if (meta_raw := meta_raw_opt) {
                let meta_entries = esParseObjectEntries(_.alloc, meta_raw)?;
                if (ext_raw := esFindEntryValue(&meta_entries, "extensions")) {
                    if (arg_count > 0) esAppend(out, ", ")?;
                    esAppend(out, "extensions=")?;
                    _.formatValueExpr(out, ext_raw, is_v1, &id_map, false, false)?;
                    arg_count += 1;
                }
            }

            esAppend(out, ")\n")?;
        }
    }

    /// Decompiles A2UI JSON (single object, JSON array, or JSONL stream) into compact Express DSL.
    pub fn decompileJson(input_json: []const u8, opts: ExpressDecompileOptions): ExpressStreamError!OwnedStr {
        const trimmed = esTrim(input_json);
        if (trimmed.len == 0) return OwnedStr.init(_.alloc);

        // Extract top-level message JSON slices
        let msg_slices = ManagedVec<[]const u8>.init(_.alloc);
        if (trimmed[0] == '[') {
            msg_slices = esParseArrayItems(_.alloc, trimmed)?;
        } else {
            // Single object or JSONL sequence of objects
            let pos: usize = 0;
            while (pos < trimmed.len) {
                pos = esSkipWs(trimmed, pos);
                if (pos >= trimmed.len) break;
                const end = esFindJsonValueEnd(trimmed, pos)?;
                msg_slices.push(esTrim(trimmed[pos..end])) catch return ExpressStreamError.OutOfMemory;
                pos = end;
            }
        }

        let out = OwnedStr.init(_.alloc);
        let active_surface = OwnedStr.init(_.alloc);
        let rpc_counter: usize = 0;
        let empty_id_map = ManagedVec<EsIdMapping>.init(_.alloc);

        let mi: usize = 0;
        while (mi < msg_slices.len) : (mi += 1) {
            let msg_entries = esParseObjectEntries(_.alloc, msg_slices.items[mi])?;
            let is_v1 = esIsV1OrNewer(opts.protocol_version);
            if (ver_raw := esFindEntryValue(&msg_entries, "version")) {
                let vs = esUnescapeJsonString(_.alloc, ver_raw)?;
                is_v1 = esIsV1OrNewer(vs.asSlice());
            }

            if (cs_raw := esFindEntryValue(&msg_entries, "createSurface")) {
                let cs = esParseObjectEntries(_.alloc, cs_raw)?;
                const sid_raw = esFindEntryValue(&cs, "surfaceId") ?? "\"default_surface\"";
                let sid = esUnescapeJsonString(_.alloc, sid_raw)?;
                let cid = OwnedStr.init(_.alloc);
                if (cr := esFindEntryValue(&cs, "catalogId")) {
                    cid = esUnescapeJsonString(_.alloc, cr)?;
                }
                let send_dm = false;
                if (sdm := esFindEntryValue(&cs, "sendDataModel")) {
                    send_dm = std.mem.eql(u8, esTrim(sdm), "true");
                }

                if (opts.emit_surface_line) {
                    esAppend(&out, "surface(")?;
                    let qsid = expressFormatStringLiteral(_.alloc, sid.asSlice())?;
                    esAppend(&out, qsid.asSlice())?;
                    if (send_dm) esAppend(&out, ", sendDataModel=true")?;
                    esAppend(&out, ")\n")?;
                }
                active_surface = esCopyStr(_.alloc, sid.asSlice())?;

                if (dm_raw := esFindEntryValue(&cs, "dataModel")) {
                    _.emitFlattenedDataModel(&out, "", dm_raw, is_v1, &empty_id_map)?;
                }
                if (comps_raw := esFindEntryValue(&cs, "components")) {
                    _.emitComponents(&out, comps_raw, cid.asSlice(), is_v1, opts.strict_uax31_ids)?;
                }
            } else if (uc_raw := esFindEntryValue(&msg_entries, "updateComponents")) {
                let uc = esParseObjectEntries(_.alloc, uc_raw)?;
                const sid_raw = esFindEntryValue(&uc, "surfaceId") ?? "\"default_surface\"";
                let sid = esUnescapeJsonString(_.alloc, sid_raw)?;

                // Check if components contain `id == "root"` -> need `update=true`
                let has_root = false;
                if (comps_raw := esFindEntryValue(&uc, "components")) {
                    let citems = esParseArrayItems(_.alloc, comps_raw)?;
                    let ci: usize = 0;
                    while (ci < citems.len) : (ci += 1) {
                        let ce = esParseObjectEntries(_.alloc, citems.items[ci])?;
                        if (ir := esFindEntryValue(&ce, "id")) {
                            let is = esUnescapeJsonString(_.alloc, ir)?;
                            if (std.mem.eql(u8, is.asSlice(), "root")) {
                                has_root = true;
                                break;
                            }
                        }
                    }
                }

                if (opts.emit_surface_line && (!std.mem.eql(u8, active_surface.asSlice(), sid.asSlice()) || has_root)) {
                    esAppend(&out, "surface(")?;
                    let qsid = expressFormatStringLiteral(_.alloc, sid.asSlice())?;
                    esAppend(&out, qsid.asSlice())?;
                    if (has_root) esAppend(&out, ", update=true")?;
                    esAppend(&out, ")\n")?;
                }
                active_surface = esCopyStr(_.alloc, sid.asSlice())?;

                if (comps_raw := esFindEntryValue(&uc, "components")) {
                    _.emitComponents(&out, comps_raw, "", is_v1, opts.strict_uax31_ids)?;
                }
            } else if (ud_raw := esFindEntryValue(&msg_entries, "updateDataModel")) {
                let ud = esParseObjectEntries(_.alloc, ud_raw)?;
                const sid_raw = esFindEntryValue(&ud, "surfaceId") ?? "\"default_surface\"";
                let sid = esUnescapeJsonString(_.alloc, sid_raw)?;

                const same_surface = std.mem.eql(u8, active_surface.asSlice(), sid.asSlice());
                if (opts.emit_surface_line && !same_surface) {
                    esAppend(&out, "surface(")?;
                    let qsid = expressFormatStringLiteral(_.alloc, sid.asSlice())?;
                    esAppend(&out, qsid.asSlice())?;
                    esAppend(&out, ")\n")?;
                }
                active_surface = esCopyStr(_.alloc, sid.asSlice())?;

                const path_opt = esFindEntryValue(&ud, "path");
                const val_raw = esFindEntryValue(&ud, "value") ?? "null";
                if (pr := path_opt) {
                    let p = esUnescapeJsonString(_.alloc, pr)?;
                    esAppend(&out, "$")?;
                    esAppend(&out, if (p.len > 0) p.asSlice() else "/")?;
                    esAppend(&out, " = ")?;
                    _.formatValueExpr(&out, val_raw, is_v1, &empty_id_map, false, false)?;
                    esAppendByte(&out, '\n')?;
                } else {
                    // No explicit path: flatten nested map into leaf assignments
                    _.emitFlattenedDataModel(&out, "", val_raw, is_v1, &empty_id_map)?;
                }
            } else if (ds_raw := esFindEntryValue(&msg_entries, "deleteSurface")) {
                let ds = esParseObjectEntries(_.alloc, ds_raw)?;
                const sid_raw = esFindEntryValue(&ds, "surfaceId") ?? "\"default_surface\"";
                let sid = esUnescapeJsonString(_.alloc, sid_raw)?;
                esAppend(&out, "deleteSurface(")?;
                let qsid = expressFormatStringLiteral(_.alloc, sid.asSlice())?;
                esAppend(&out, qsid.asSlice())?;
                esAppend(&out, ")\n")?;
                active_surface.clear();
            } else if (crf_raw := esFindEntryValue(&msg_entries, "callRendererFunction")) {
                rpc_counter += 1;
                let crf = esParseObjectEntries(_.alloc, crf_raw)?;
                const cf_raw = esFindEntryValue(&crf, "callFunction") ?? return ExpressStreamError.ParseError;
                let cf = esParseObjectEntries(_.alloc, cf_raw)?;

                let fcid = OwnedStr.init(_.alloc);
                if (fid_raw := esFindEntryValue(&crf, "functionCallId")) {
                    fcid = esUnescapeJsonString(_.alloc, fid_raw)?;
                }

                // Expected default call id: `call_<n>`
                let def_buf: [32]u8 = [0; 32];
                const def_id = std.fmt.bufPrint(&def_buf, "call_{d}", .{rpc_counter}) catch "call_1";
                const need_fcid = fcid.len > 0 && !std.mem.eql(u8, fcid.asSlice(), def_id);

                let call_line = OwnedStr.init(_.alloc);
                _.formatCallExpr(&call_line, &cf, is_v1, &empty_id_map)?;
                if (need_fcid && call_line.len > 0 && call_line.asSlice()[call_line.len - 1] == ')') {
                    // Insert `, functionCallId="..."` before closing `)`
                    const inner_prefix = call_line.asSlice()[0..call_line.len - 1];
                    const has_args = inner_prefix.len > 0 && inner_prefix[inner_prefix.len - 1] != '(';
                    esAppend(&out, inner_prefix)?;
                    if (has_args) esAppend(&out, ", ")?;
                    esAppend(&out, "functionCallId=")?;
                    let qfid = expressFormatStringLiteral(_.alloc, fcid.asSlice())?;
                    esAppend(&out, qfid.asSlice())?;
                    esAppend(&out, ")\n")?;
                } else {
                    esAppend(&out, call_line.asSlice())?;
                    esAppendByte(&out, '\n')?;
                }
            }
        }

        // Trim single trailing newline for clean output
        const res = out.asSlice();
        if (res.len > 0 && res[res.len - 1] == '\n') {
            return esCopyStr(_.alloc, res[0..res.len - 1]);
        }
        return move out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.catalogs.~init();
    }
}

// ============================================================================
// 4. <a2ui> Response Parser & Incremental Statement Streamer
// ============================================================================

pub enum ExpressPartKind: u8 {
    Text = 0,
    ExpressBlock = 1,
    ExpressStatement = 2,
}

pub struct ExpressResponsePart {
    pub kind: ExpressPartKind,
    pub content: OwnedStr,
    pub is_final: bool = true,

    pub static fn init(alloc: std.mem.Allocator, kind: ExpressPartKind, content: []const u8, is_final: bool): ExpressStreamError!ExpressResponsePart {
        let s = esCopyStr(alloc, content)?;
        return ExpressResponsePart{
            kind: kind,
            content: move s,
            is_final: is_final,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.content.~init();
    }
}

/// Wraps an Express DSL block inside `<a2ui>\n...\n</a2ui>`.
pub fn wrapExpressBlock(alloc: std.mem.Allocator, dsl: []const u8): ExpressStreamError!OwnedStr {
    const trimmed = esTrim(dsl);
    if (trimmed.len == 0) return OwnedStr.init(alloc);
    let out = OwnedStr.init(alloc);
    esAppend(&out, "<a2ui>\n")?;
    esAppend(&out, trimmed)?;
    esAppend(&out, "\n</a2ui>")?;
    return move out;
}

/// Serializes an ordered list of text and Express parts back into model response form.
pub fn wrapExpressParts(alloc: std.mem.Allocator, parts: []const ExpressResponsePart): ExpressStreamError!OwnedStr {
    let out = OwnedStr.init(alloc);
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (i > 0) esAppendByte(&out, '\n')?;
        const part = &parts[i];
        if (part.kind == .Text) {
            esAppend(&out, part.content.asSlice())?;
        } else {
            let blk = wrapExpressBlock(alloc, part.content.asSlice())?;
            esAppend(&out, blk.asSlice())?;
        }
    }
    return move out;
}

fn esIsOnlyBackticksAndWs(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!esIsWs(s[i]) && s[i] != '`') return false;
    }
    return true;
}

/// Strips surrounding whitespace, edge inline backticks, and optional inner markdown ``` fences from an Express payload.
fn esCleanExpressPayload(raw: []const u8): []const u8 {
    let s = esTrim(raw);
    // Strip leading/trailing inline backticks
    while (s.len > 0 && s[0] == '`') {
        if (s.len >= 3 && s[0] == '`' && s[1] == '`' && s[2] == '`') break;
        s = esTrim(s[1..]);
    }
    while (s.len > 0 && s[s.len - 1] == '`') {
        if (s.len >= 3 && s[s.len - 1] == '`' && s[s.len - 2] == '`' && s[s.len - 3] == '`') break;
        s = esTrim(s[0..s.len - 1]);
    }
    // Strip markdown code fence inside block (```a2ui ... ```)
    if (s.len >= 3 && s[0] == '`' && s[1] == '`' && s[2] == '`') {
        let nl: usize = 3;
        while (nl < s.len && s[nl] != '\n') : (nl += 1) {}
        if (nl < s.len) {
            s = s[nl + 1..];
        }
    }
    s = esTrim(s);
    if (s.len >= 3 && s[s.len - 1] == '`' && s[s.len - 2] == '`' && s[s.len - 3] == '`') {
        s = esTrim(s[0..s.len - 3]);
    }
    return s;
}

fn esCleanTextSegment(raw: []const u8): []const u8 {
    let s = esTrim(raw);
    if (s.len == 0 || esIsOnlyBackticksAndWs(s)) return "";
    // Strip stray trailing/leading markdown fence line left around a block
    if (std.mem.endsWith(u8, s, "```a2ui")) {
        s = esTrim(s[0..s.len - 7]);
    } else if (std.mem.endsWith(u8, s, "```")) {
        // Only strip if it's an unclosed fence line at the end
        let fence_count: usize = 0;
        let idx: usize = 0;
        while (idx + 2 < s.len) : (idx += 1) {
            if (s[idx] == '`' && s[idx + 1] == '`' && s[idx + 2] == '`') {
                fence_count += 1;
                idx += 2;
            }
        }
        if ((fence_count % 2) == 1) {
            s = esTrim(s[0..s.len - 3]);
        }
    }
    if (esIsOnlyBackticksAndWs(s)) return "";
    return s;
}

/// Finds `<a2ui>` or `<a2ui ...>` starting at or after `from_pos`. Returns `{tag_start, tag_end}` or null.
struct EsTagSpan {
    start: usize,
    end: usize,
}

fn esFindOpenTag(s: []const u8, from_pos: usize): EsTagSpan? {
    let i = from_pos;
    while (i + 6 <= s.len) : (i += 1) {
        if (std.mem.eql(u8, s[i..i + 5], "<a2ui")) {
            const next_c = s[i + 5];
            if (next_c == '>') {
                return EsTagSpan{ start: i, end: i + 6 };
            }
            if (esIsWs(next_c)) {
                let j = i + 6;
                while (j < s.len && s[j] != '>') : (j += 1) {}
                if (j < s.len) {
                    return EsTagSpan{ start: i, end: j + 1 };
                }
            }
        }
    }
    return null;
}

/// String- and comment-aware scan for closing `</a2ui>` inside an Express block starting at `from_pos`.
fn esFindCloseTag(s: []const u8, from_pos: usize): usize? {
    let i = from_pos;
    let in_str = false;
    let is_raw = false;
    let is_triple = false;
    let in_block_comment = false;

    while (i < s.len) {
        if (in_block_comment) {
            if (i + 1 < s.len && s[i] == '*' && s[i + 1] == '/') {
                in_block_comment = false;
                i += 2;
                continue;
            }
            i += 1;
            continue;
        }
        if (in_str) {
            if (is_triple) {
                if (!is_raw && s[i] == '\\') {
                    i += 2;
                    continue;
                }
                if (i + 2 < s.len && s[i] == '"' && s[i + 1] == '"' && s[i + 2] == '"') {
                    in_str = false;
                    is_raw = false;
                    is_triple = false;
                    i += 3;
                    continue;
                }
                i += 1;
                continue;
            } else {
                if (!is_raw && s[i] == '\\') {
                    i += 2;
                    continue;
                }
                if (s[i] == '"') {
                    in_str = false;
                    is_raw = false;
                    i += 1;
                    continue;
                }
                i += 1;
                continue;
            }
        }

        // Check closing tag (also allowed on single-line comment lines)
        if (i + 7 <= s.len && std.mem.eql(u8, s[i..i + 7], "</a2ui>")) {
            return i;
        }
        // Block comment start
        if (i + 1 < s.len && s[i] == '/' && s[i + 1] == '*') {
            in_block_comment = true;
            i += 2;
            continue;
        }
        // Single-line comments (`//`, `--`, `#`): scan to EOL but stop if `</a2ui>` appears on same line
        if ((i + 1 < s.len && ((s[i] == '/' && s[i + 1] == '/') || (s[i] == '-' && s[i + 1] == '-'))) || s[i] == '#') {
            while (i < s.len && s[i] != '\n') {
                if (i + 7 <= s.len && std.mem.eql(u8, s[i..i + 7], "</a2ui>")) {
                    return i;
                }
                i += 1;
            }
            continue;
        }
        // Raw string `r"..."` or `r"""..."""`
        if (s[i] == 'r' && i + 1 < s.len && s[i + 1] == '"') {
            if (i + 3 < s.len && s[i + 2] == '"' && s[i + 3] == '"') {
                in_str = true;
                is_raw = true;
                is_triple = true;
                i += 4;
                continue;
            }
            in_str = true;
            is_raw = true;
            is_triple = false;
            i += 2;
            continue;
        }
        // Standard string `"..."` or `"""..."""`
        if (s[i] == '"') {
            if (i + 2 < s.len && s[i + 1] == '"' && s[i + 2] == '"') {
                in_str = true;
                is_raw = false;
                is_triple = true;
                i += 3;
                continue;
            }
            in_str = true;
            is_raw = false;
            is_triple = false;
            i += 1;
            continue;
        }
        i += 1;
    }
    return null;
}

fn esLineStartsExpressStatement(line: []const u8): bool {
    const t = esTrim(line);
    if (t.len == 0) return false;
    if (std.mem.startsWith(u8, t, "surface(") || std.mem.startsWith(u8, t, "deleteSurface(")) return true;
    if (t[0] == '$') {
        let i: usize = 1;
        while (i < t.len && !esIsWs(t[i]) && t[i] != '=') : (i += 1) {}
        while (i < t.len && esIsWs(t[i])) : (i += 1) {}
        return i < t.len && t[i] == '=';
    }
    if (esIsIdentStartByte(t[0])) {
        let i: usize = 1;
        while (i < t.len && esIsIdentContByte(t[i])) : (i += 1) {}
        const ident = t[0..i];
        if (expressIsReservedWord(ident)) return false;
        while (i < t.len && esIsWs(t[i])) : (i += 1) {}
        return i < t.len && t[i] == '=' && (i + 1 >= t.len || t[i + 1] != '=');
    }
    return false;
}

/// Unwraps a complete model response into ordered `Text` and `ExpressBlock` parts.
/// Supports missing-open-tag recovery (bare or fenced Express payload terminated by `</a2ui>`).
pub fn unwrapExpressBlocks(alloc: std.mem.Allocator, text: []const u8): ExpressStreamError!ManagedVec<ExpressResponsePart> {
    if (esTrim(text).len == 0) return ManagedVec<ExpressResponsePart>.init(alloc);
    let parts = ManagedVec<ExpressResponsePart>.init(alloc);

    let pos: usize = 0;
    let found_open_tag = false;

    while (pos < text.len) {
        if (open_span := esFindOpenTag(text, pos)) {
            found_open_tag = true;
            const before = esCleanTextSegment(text[pos..open_span.start]);
            if (before.len > 0) {
                let tp = ExpressResponsePart.init(alloc, .Text, before, true)?;
                parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
            }
            if (close_pos := esFindCloseTag(text, open_span.end)) {
                const payload = esCleanExpressPayload(text[open_span.end..close_pos]);
                let bp = ExpressResponsePart.init(alloc, .ExpressBlock, payload, true)?;
                parts.push(move bp) catch return ExpressStreamError.OutOfMemory;
                pos = close_pos + 7;
            } else {
                const payload = esCleanExpressPayload(text[open_span.end..]);
                let bp = ExpressResponsePart.init(alloc, .ExpressBlock, payload, false)?;
                parts.push(move bp) catch return ExpressStreamError.OutOfMemory;
                pos = text.len;
            }
        } else {
            break;
        }
    }

    if (found_open_tag) {
        if (pos < text.len) {
            const tail = esCleanTextSegment(text[pos..]);
            if (tail.len > 0) {
                let tp = ExpressResponsePart.init(alloc, .Text, tail, true)?;
                parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
            }
        }
    } else {
        // No `<a2ui>` open tag found: attempt single missing-open-tag recovery if `</a2ui>` exists
        let line_start: usize = 0;
        let payload_start: usize? = null;
        while (line_start < text.len) {
            let line_end = line_start;
            while (line_end < text.len && text[line_end] != '\n') : (line_end += 1) {}
            const line = text[line_start..line_end];
            const tline = esTrim(line);
            if (std.mem.startsWith(u8, tline, "```") || esLineStartsExpressStatement(line)) {
                if (esFindCloseTag(text, line_start) != null) {
                    payload_start = line_start;
                    break;
                }
            }
            line_start = if (line_end < text.len) line_end + 1 else text.len;
        }

        let recovered = false;
        if (ps := payload_start) {
            if (close_pos := esFindCloseTag(text, ps)) {
                recovered = true;
                const before = esCleanTextSegment(text[0..ps]);
                if (before.len > 0) {
                    let tp = ExpressResponsePart.init(alloc, .Text, before, true)?;
                    parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
                }
                const payload = esCleanExpressPayload(text[ps..close_pos]);
                let bp = ExpressResponsePart.init(alloc, .ExpressBlock, payload, true)?;
                parts.push(move bp) catch return ExpressStreamError.OutOfMemory;
                const after = esCleanTextSegment(text[close_pos + 7..]);
                if (after.len > 0) {
                    let tp = ExpressResponsePart.init(alloc, .Text, after, true)?;
                    parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
                }
            }
        }
        if (!recovered) {
            const clean = esTrim(text);
            if (clean.len > 0) {
                let tp = ExpressResponsePart.init(alloc, .Text, clean, true)?;
                parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
            }
        }
    }
    return move parts;
}

/// Returns true if `text` contains an Express block (complete-only when `complete_only` is true).
pub fn hasExpressContent(alloc: std.mem.Allocator, text: []const u8, complete_only: bool): bool {
    let parts = unwrapExpressBlocks(alloc, text) catch return false;
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (parts.items[i].kind == .ExpressBlock) {
            if (!complete_only || parts.items[i].is_final) return true;
        }
    }
    return false;
}

pub struct ExpressResponseParser {
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ExpressResponseParser {
        return ExpressResponseParser{ alloc: alloc };
    }

    pub fn wrap(dsl: []const u8): ExpressStreamError!OwnedStr {
        return wrapExpressBlock(_.alloc, dsl);
    }

    pub fn wrapParts(parts: []const ExpressResponsePart): ExpressStreamError!OwnedStr {
        return wrapExpressParts(_.alloc, parts);
    }

    pub fn unwrap(text: []const u8): ExpressStreamError!ManagedVec<ExpressResponsePart> {
        return unwrapExpressBlocks(_.alloc, text);
    }

    pub fn hasContent(text: []const u8, complete_only: bool): bool {
        return hasExpressContent(_.alloc, text, complete_only);
    }
}

// --- Incremental Streaming Statement Parser ---

/// Computes how many trailing bytes of `s` could be the start of `<a2ui` or a fence/backtick prefix.
fn esPotentialOpenTagTail(s: []const u8): usize {
    const tag = "<a2ui";
    let max_check: usize = if (s.len < tag.len) s.len else tag.len;
    while (max_check > 0) : (max_check -= 1) {
        if (std.mem.eql(u8, s[s.len - max_check..], tag[0..max_check])) {
            return max_check;
        }
    }
    // Also check open `<a2ui ...` without closing `>`
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == '>') break;
        if (s[i] == '<' && i + 5 <= s.len && std.mem.eql(u8, s[i..i + 5], "<a2ui")) {
            return s.len - i;
        }
    }
    return 0;
}

/// Scans `buf` (inside `<a2ui>`) for the end of the first complete Express statement at nesting depth 0.
/// Returns the byte index of the newline terminating the statement, or `null` if incomplete.
fn esFindCompleteStatementEnd(buf: []const u8): usize? {
    let i: usize = 0;
    let paren: usize = 0;
    let bracket: usize = 0;
    let brace: usize = 0;
    let in_str = false;
    let is_raw = false;
    let is_triple = false;
    let in_block_comment = false;
    let in_line_comment = false;
    let has_non_ws = false;

    while (i < buf.len) {
        const c = buf[i];
        if (in_line_comment) {
            if (c == '\n') {
                in_line_comment = false;
                if (has_non_ws && paren == 0 && bracket == 0 && brace == 0) return i;
            }
            i += 1;
            continue;
        }
        if (in_block_comment) {
            if (i + 1 < buf.len && c == '*' && buf[i + 1] == '/') {
                in_block_comment = false;
                i += 2;
                continue;
            }
            i += 1;
            continue;
        }
        if (in_str) {
            if (is_triple) {
                if (!is_raw && c == '\\') {
                    i += 2;
                    continue;
                }
                if (i + 2 < buf.len && c == '"' && buf[i + 1] == '"' && buf[i + 2] == '"') {
                    in_str = false;
                    is_raw = false;
                    is_triple = false;
                    i += 3;
                    continue;
                }
                i += 1;
                continue;
            } else {
                if (!is_raw && c == '\\') {
                    i += 2;
                    continue;
                }
                if (c == '"') {
                    in_str = false;
                    is_raw = false;
                    i += 1;
                    continue;
                }
                i += 1;
                continue;
            }
        }

        if (!esIsWs(c)) has_non_ws = true;

        if (c == '\n') {
            if (has_non_ws && paren == 0 && bracket == 0 && brace == 0) {
                return i;
            }
            i += 1;
            continue;
        }
        if (i + 1 < buf.len && c == '/' && buf[i + 1] == '*') {
            in_block_comment = true;
            i += 2;
            continue;
        }
        if ((i + 1 < buf.len && ((c == '/' && buf[i + 1] == '/') || (c == '-' && buf[i + 1] == '-'))) || c == '#') {
            in_line_comment = true;
            i += 1;
            continue;
        }
        if (c == 'r' && i + 1 < buf.len && buf[i + 1] == '"') {
            if (i + 3 < buf.len && buf[i + 2] == '"' && buf[i + 3] == '"') {
                in_str = true;
                is_raw = true;
                is_triple = true;
                i += 4;
                continue;
            }
            in_str = true;
            is_raw = true;
            is_triple = false;
            i += 2;
            continue;
        }
        if (c == '"') {
            if (i + 2 < buf.len && buf[i + 1] == '"' && buf[i + 2] == '"') {
                in_str = true;
                is_raw = false;
                is_triple = true;
                i += 3;
                continue;
            }
            in_str = true;
            is_raw = false;
            is_triple = false;
            i += 1;
            continue;
        }
        if (c == '(') {
            paren += 1;
        } else if (c == ')' && paren > 0) {
            paren -= 1;
        } else if (c == '[') {
            bracket += 1;
        } else if (c == ']' && bracket > 0) {
            bracket -= 1;
        } else if (c == '{') {
            brace += 1;
        } else if (c == '}' && brace > 0) {
            brace -= 1;
        }
        i += 1;
    }
    return null;
}

/// Incremental streaming parser for LLM output containing interleaved text and `<a2ui>...</a2ui>` Express DSL.
/// Emits `Text` chunks outside blocks and balanced `ExpressStatement` parts line-by-line inside blocks.
pub struct ExpressResponseStream {
    pub alloc: std.mem.Allocator,
    buffer: OwnedStr,
    in_block: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ExpressResponseStream {
        return ExpressResponseStream{
            alloc: alloc,
            buffer: OwnedStr.init(alloc),
            in_block: false,
        };
    }

    pub fn isInBlock(): bool {
        return _.in_block;
    }

    pub fn reset(*_) {
        _.buffer.clear();
        _.in_block = false;
    }

    fn consumePrefix(*_, count: usize): ExpressStreamError!void {
        const s = _.buffer.asSlice();
        if (count >= s.len) {
            _.buffer.clear();
            return;
        }
        let rest = esCopyStr(_.alloc, s[count..])?;
        _.buffer = move rest;
    }

    fn emitStatementsFromSlice(
        *_,
        slice: []const u8,
        out_parts: *ManagedVec<ExpressResponsePart>,
        is_final_flush: bool,
    ): ExpressStreamError!usize {
        let consumed: usize = 0;
        while (consumed < slice.len) {
            const rem = slice[consumed..];
            if (nl_pos := esFindCompleteStatementEnd(rem)) {
                const stmt = esCleanExpressPayload(rem[0..nl_pos]);
                if (stmt.len > 0) {
                    let p = ExpressResponsePart.init(_.alloc, .ExpressStatement, stmt, true)?;
                    out_parts.push(move p) catch return ExpressStreamError.OutOfMemory;
                }
                consumed += nl_pos + 1;
            } else {
                break;
            }
        }
        if (is_final_flush && consumed < slice.len) {
            const tail = esCleanExpressPayload(slice[consumed..]);
            if (tail.len > 0) {
                let p = ExpressResponsePart.init(_.alloc, .ExpressStatement, tail, true)?;
                out_parts.push(move p) catch return ExpressStreamError.OutOfMemory;
            }
            consumed = slice.len;
        }
        return consumed;
    }

    /// Feeds an arbitrary token chunk and appends any newly completed `Text` or `ExpressStatement` parts to `out_parts`.
    pub fn pushChunk(*_, chunk: []const u8, out_parts: *ManagedVec<ExpressResponsePart>): ExpressStreamError!void {
        if (chunk.len > 0) {
            esAppend(&_.buffer, chunk)?;
        }

        while (_.buffer.len > 0) {
            if (!_.in_block) {
                const s = _.buffer.asSlice();
                if (open_span := esFindOpenTag(s, 0)) {
                    const before = esCleanTextSegment(s[0..open_span.start]);
                    if (before.len > 0) {
                        let tp = ExpressResponsePart.init(_.alloc, .Text, before, true)?;
                        out_parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
                    }
                    _.in_block = true;
                    _.consumePrefix(open_span.end)?;
                    continue;
                }

                // Hold back potential `<a2ui` tag prefix, trailing backticks, and trailing whitespace
                const tag_tail = esPotentialOpenTagTail(s);
                let safe_end = s.len - tag_tail;
                while (safe_end > 0 && (esIsWs(s[safe_end - 1]) || s[safe_end - 1] == '`')) : (safe_end -= 1) {}
                if (safe_end > 0) {
                    const text_out = esCleanTextSegment(s[0..safe_end]);
                    if (text_out.len > 0) {
                        let tp = ExpressResponsePart.init(_.alloc, .Text, text_out, true)?;
                        out_parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
                    }
                    _.consumePrefix(safe_end)?;
                }
                break;
            } else {
                const s = _.buffer.asSlice();
                if (close_pos := esFindCloseTag(s, 0)) {
                    * = _.emitStatementsFromSlice(s[0..close_pos], out_parts, true)?;
                    _.in_block = false;
                    _.consumePrefix(close_pos + 7)?;
                    continue;
                }

                // Hold back up to 6 bytes in case `</a2ui>` is split across chunks
                const hold_tail: usize = if (s.len > 6) 6 else s.len;
                const safe_len = s.len - hold_tail;
                if (safe_len > 0) {
                    const consumed = _.emitStatementsFromSlice(s[0..safe_len], out_parts, false)?;
                    if (consumed > 0) {
                        _.consumePrefix(consumed)?;
                        continue;
                    }
                }
                break;
            }
        }
    }

    /// Flushes any remaining buffered text or unterminated Express statements at end-of-stream.
    pub fn finish(*_, out_parts: *ManagedVec<ExpressResponsePart>): ExpressStreamError!void {
        if (_.buffer.len == 0) return;
        const s = _.buffer.asSlice();
        if (!_.in_block) {
            const tail = esCleanTextSegment(s);
            if (tail.len > 0) {
                let tp = ExpressResponsePart.init(_.alloc, .Text, tail, true)?;
                out_parts.push(move tp) catch return ExpressStreamError.OutOfMemory;
            }
        } else {
            const consumed = _.emitStatementsFromSlice(s, out_parts, false)?;
            if (consumed < s.len) {
                const rem = esCleanExpressPayload(s[consumed..]);
                if (rem.len > 0) {
                    let p = ExpressResponsePart.init(_.alloc, .ExpressStatement, rem, false)?;
                    out_parts.push(move p) catch return ExpressStreamError.OutOfMemory;
                }
            }
        }
        _.buffer.clear();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.buffer.~init();
    }
}

// ============================================================================
// 5. Express System Prompt Generator (ExpressPromptGenerator)
// ============================================================================

pub struct ExpressPromptOptions {
    pub protocol_version: []const u8 = "1.0",
    pub allow_create_surface: bool = true,
    pub allow_update_components: bool = true,
    pub allow_update_data_model: bool = true,
    pub allow_delete_surface: bool = true,
}

pub struct ExpressPromptGenerator {
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ExpressPromptGenerator {
        return ExpressPromptGenerator{ alloc: alloc };
    }

    /// Generates a deterministic, model-optimized A2UI Express system prompt snippet
    /// covering `<a2ui>` fencing, grammar rules, system functions (`@index`), positional
    /// component/function signatures, and optional decompiled examples.
    pub static fn generate(
        alloc: std.mem.Allocator,
        catalogs: []const ExpressCatalogSchema,
        opts: ExpressPromptOptions,
        examples_json: []const []const u8,
    ): ExpressStreamError!OwnedStr {
        if (catalogs.len == 0) return ExpressStreamError.CatalogError;

        let is_v1 = esIsV1OrNewer(opts.protocol_version);
        if (catalogs.len > 0 && catalogs[0].protocol_version.len > 0) {
            is_v1 = esIsV1OrNewer(catalogs[0].protocol_version.asSlice());
        }

        let out = OwnedStr.init(alloc);

        // 1. Output Contract & Fencing
        esAppend(&out, "# A2UI Express UI Format\n\n")?;
        esAppend(&out, "When generating a user interface, wrap all A2UI Express statements inside `<a2ui>` and `</a2ui>` tags, or reply in plain text when no user interface is needed.\n\n")?;

        // 2. Grammar & Lifecycle Rules
        esAppend(&out, "## Syntax Rules\n\n")?;
        esAppend(&out, "- Statements are newline-separated: `var_name = ComponentName(arg1, arg2, param=value)`.\n")?;
        esAppend(&out, "- Positional arguments follow the signature order below. Use `_` to skip an optional positional argument before a later argument — never pass `null` as a placeholder.\n")?;
        esAppend(&out, "- Use `_` to skip optional positional arguments before the message (never pass `null`).\n")?;
        esAppend(&out, "- Bind data paths with `$` (absolute `$/path/to/key` or relative `$field`), and use `_template($/items, itemRow)` for dynamic child lists.\n")?;

        if (opts.allow_create_surface) {
            esAppend(&out, "- Target a surface with `surface(\"dashboard-surface-1\")`. Defining the reserved variable 'root' creates a new surface.\n")?;
        }
        if (opts.allow_update_components) {
            esAppend(&out, "- Update an existing surface (including `root`) with `surface(\"dashboard-surface-1\", update=true)`.\n")?;
        } else if (!opts.allow_create_surface && opts.allow_update_data_model) {
            esAppend(&out, "- Target an existing surface with `surface(\"dashboard-surface-1\")` and assign data paths with `$/path = value`.\n")?;
        }
        if (opts.allow_update_data_model) {
            esAppend(&out, "- Populate or update surface data with `$/path/to/key = value`.\n")?;
        }
        if (opts.allow_delete_surface) {
            esAppend(&out, "- Remove a surface with `deleteSurface(\"dashboard-surface-1\")`.\n")?;
        }

        if (is_v1) {
            esAppend(&out, "- Server actions use `Event(\"action_name\", {key: $/val}, userMessage=\"...\")`; local actions call catalog functions directly.\n")?;
        } else {
            esAppend(&out, "- Server actions use `Event(\"action_name\", {key: $/val})`; local actions call catalog functions directly.\n")?;
        }

        esAppend(&out, "- For code or long multi-line text, write a raw triple-quoted string inline as the argument. Nothing inside it is escaped, and it must never contain `\"\"\"` or end with `\"` (use a standard `\"\"\"...\"\"\"` string with `\\\"` and `\\\\` escapes instead):\n")?;
        esAppend(&out, "  snippet = ComponentA(r\"\"\"if (ok) {\n    run();\n  }\"\"\")\n\n")?;

        // 3. System Functions (v1.0+)
        if (is_v1) {
            esAppend(&out, "## System Functions\n\n")?;
            esAppend(&out, "• @index(offset?)\n  - offset: Optional integer offset added to the 0-based template item index.\n\n")?;
        }

        // 4. Active Catalogs: Components & Functions
        let callable_fns = ManagedVec<[]const u8>.init(alloc);
        let ci: usize = 0;
        while (ci < catalogs.len) : (ci += 1) {
            const cat = &catalogs[ci];
            if (catalogs.len > 1) {
                esAppend(&out, "## Catalog: ")?;
                esAppend(&out, cat.catalog_id.asSlice())?;
                esAppend(&out, "\n\n")?;
            } else {
                esAppend(&out, "## Components\n\n")?;
            }

            let i: usize = 0;
            while (i < cat.components.len) : (i += 1) {
                const comp = &cat.components.items[i];
                esAppend(&out, "• ")?;
                esAppend(&out, comp.name.asSlice())?;
                esAppendByte(&out, '(')?;
                let pi: usize = 0;
                while (pi < comp.params.len) : (pi += 1) {
                    if (pi > 0) esAppend(&out, ", ")?;
                    const p = &comp.params.items[pi];
                    esAppend(&out, p.name.asSlice())?;
                    if (p.optional) esAppendByte(&out, '?')?;
                    if (p.is_static) esAppend(&out, " (static)")?;
                }
                esAppend(&out, ")\n")?;
                if (comp.description.len > 0) {
                    esAppend(&out, "  ")?;
                    esAppend(&out, comp.description.asSlice())?;
                    esAppendByte(&out, '\n')?;
                }
            }

            if (cat.functions.len > 0) {
                esAppend(&out, "\n### Functions\n\n")?;
                let fi: usize = 0;
                while (fi < cat.functions.len) : (fi += 1) {
                    const f = &cat.functions.items[fi];
                    if (f.agent_callable) {
                        callable_fns.push(f.name.asSlice()) catch return ExpressStreamError.OutOfMemory;
                    }
                    esAppend(&out, "• ")?;
                    esAppend(&out, f.name.asSlice())?;
                    esAppendByte(&out, '(')?;
                    let pi: usize = 0;
                    while (pi < f.params.len) : (pi += 1) {
                        if (pi > 0) esAppend(&out, ", ")?;
                        esAppend(&out, f.params.items[pi].name.asSlice())?;
                        if (f.params.items[pi].optional) esAppendByte(&out, '?')?;
                    }
                    esAppend(&out, ")\n")?;
                }
            }
            esAppendByte(&out, '\n')?;
        }

        // 5. Agent-Callable Standalone Renderer Functions
        if (is_v1 && callable_fns.len > 0) {
            esAppend(&out, "Standalone renderer function calls may be written on their own line. Only these functions can be called this way: ")?;
            let i: usize = 0;
            while (i < callable_fns.len) : (i += 1) {
                if (i > 0) esAppend(&out, ", ")?;
                esAppendByte(&out, '`')?;
                esAppend(&out, callable_fns.items[i])?;
                esAppendByte(&out, '`')?;
            }
            esAppend(&out, ".\n\n")?;
        }

        // 6. Optional Decompiled Examples (in exact supplied order)
        if (examples_json.len > 0) {
            esAppend(&out, "## Examples\n\n")?;
            let dec_inst = ExpressDecompiler.initBasicV1(alloc)?;
            let dec_opts = ExpressDecompileOptions{
                protocol_version: if (is_v1) "1.0" else "0.9",
                strict_uax31_ids: is_v1,
                emit_surface_line: true,
            };
            let ei: usize = 0;
            while (ei < examples_json.len) : (ei += 1) {
                if (ei > 0) esAppend(&out, "\n\n")?;
                let dsl = dec_inst.decompileJson(examples_json[ei], dec_opts)?;
                let wrapped = wrapExpressBlock(alloc, dsl.asSlice())?;
                esAppend(&out, wrapped.asSlice())?;
            }
            esAppendByte(&out, '\n')?;
        }

        return move out;
    }

    pub fn generateBasicV1(opts: ExpressPromptOptions, examples_json: []const []const u8): ExpressStreamError!OwnedStr {
        let basic = ExpressCatalogSchema.createBasicV1(_.alloc)?;
        let cats = ManagedVec<ExpressCatalogSchema>.init(_.alloc);
        cats.push(move basic) catch return ExpressStreamError.OutOfMemory;
        return ExpressPromptGenerator.generate(_.alloc, cats.items, opts, examples_json);
    }
}
