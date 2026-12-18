// askama/src/filters_extra.cp — Extended escapers (XML/CSV/JS), numeric/text formatters, sorting, and template cache.
// Supplements crates.io/askama@0.16.1 filter & runtime ecosystem.

import { CpVec } from "cap:collections";
import {
    AskamaError,
    AskamaResult,
    ByteBuf,
    strEq,
    appendStr,
    appendU64,
    appendI64,
    isAsciiWhitespace,
} from "./error.cp";
import { ValuesStore } from "./values.cp";
import { Template, TemplateConfig } from "./template_eval.cp";

// ============================================================================
// XML, CSV, and JavaScript Escapers
// ============================================================================

pub fn escapeXmlInto(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '&') {
            appendStr(out, "&amp;");
        } else if (c == '<') {
            appendStr(out, "&lt;");
        } else if (c == '>') {
            appendStr(out, "&gt;");
        } else if (c == '"') {
            appendStr(out, "&quot;");
        } else if (c == '\'') {
            appendStr(out, "&apos;");
        } else {
            out.push(c);
        }
        i += 1;
    }
}

pub fn escapeXml(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    escapeXmlInto(*out, s);
    return out;
}

pub fn escapeCsvInto(out: *CpVec<u8>, s: []const u8) {
    let needs_quotes = false;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needs_quotes = true;
            break;
        }
        i += 1;
    }
    if (!needs_quotes) {
        appendStr(out, s);
        return;
    }
    out.push('"');
    let j: usize = 0;
    while (j < s.len) {
        if (s[j] == '"') {
            out.push('"');
            out.push('"');
        } else {
            out.push(s[j]);
        }
        j += 1;
    }
    out.push('"');
}

pub fn escapeCsv(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len + 2);
    escapeCsvInto(*out, s);
    return out;
}

pub fn escapeJsInto(out: *CpVec<u8>, s: []const u8) {
    const hex = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '\\') {
            appendStr(out, "\\\\");
        } else if (c == '\'') {
            appendStr(out, "\\'");
        } else if (c == '"') {
            appendStr(out, "\\\"");
        } else if (c == '\n') {
            appendStr(out, "\\n");
        } else if (c == '\r') {
            appendStr(out, "\\r");
        } else if (c == '\t') {
            appendStr(out, "\\t");
        } else if (c == '<') {
            appendStr(out, "\\u003c");
        } else if (c == '>') {
            appendStr(out, "\\u003e");
        } else if (c == '&') {
            appendStr(out, "\\u0026");
        } else if (c < 0x20) {
            appendStr(out, "\\x");
            out.push(hex[usize((c >> 4) & 0x0F)]);
            out.push(hex[usize(c & 0x0F)]);
        } else {
            out.push(c);
        }
        i += 1;
    }
}

pub fn escapeJs(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    escapeJsInto(*out, s);
    return out;
}

// ============================================================================
// Numeric Formatting Filters (Hex, Binary, Octal, Thousands Grouping)
// ============================================================================

pub fn formatHex(val: u64, uppercase: bool, prefix: bool): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(20);
    if (prefix) {
        appendStr(*out, "0x");
    }
    if (val == 0) {
        out.push('0');
        return out;
    }
    const digits = if (uppercase) "0123456789ABCDEF" else "0123456789abcdef";
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = digits[usize(v & 0x0F)];
        v = v >> 4;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        out.push(tmp[i]);
    }
    return out;
}

pub fn formatBin(val: u64, prefix: bool): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(66);
    if (prefix) {
        appendStr(*out, "0b");
    }
    if (val == 0) {
        out.push('0');
        return out;
    }
    let tmp: [64]u8 = [0; 64];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = if ((v & 1) != 0) '1' else '0';
        v = v >> 1;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        out.push(tmp[i]);
    }
    return out;
}

pub fn formatOct(val: u64, prefix: bool): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(24);
    if (prefix) {
        appendStr(*out, "0o");
    }
    if (val == 0) {
        out.push('0');
        return out;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = u8((v & 7) + 48);
        v = v >> 3;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        out.push(tmp[i]);
    }
    return out;
}

pub fn formatWithCommas(val: i64, sep: u8): CpVec<u8> {
    let raw = CpVec<u8>.new();
    let neg = val < 0;
    if (neg) {
        if (val == -9223372036854775808) {
            appendStr(*raw, "9223372036854775808");
        } else {
            appendU64(*raw, u64(-val));
        }
    } else {
        appendU64(*raw, u64(val));
    }
    let out = CpVec<u8>.withCapacity(raw.len + raw.len / 3 + 2);
    if (neg) {
        out.push('-');
    }
    const n = raw.len;
    let i: usize = 0;
    while (i < n) {
        if (i > 0 && ((n - i) % 3) == 0) {
            out.push(sep);
        }
        out.push(raw.at(i));
        i += 1;
    }
    return out;
}

// ============================================================================
// Text Layout Filters (wordwrap, slugify, padLeft, padRight, sortStrs)
// ============================================================================

pub fn slugify(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    let prev_dash = true;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c >= 'A' && c <= 'Z') {
            out.push(c + 32);
            prev_dash = false;
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out.push(c);
            prev_dash = false;
        } else if (!prev_dash) {
            out.push('-');
            prev_dash = true;
        }
        i += 1;
    }
    if (out.len > 0 && out.at(out.len - 1) == '-') {
        let trimmed = CpVec<u8>.withCapacity(out.len - 1);
        let j: usize = 0;
        while (j + 1 < out.len) {
            trimmed.push(out.at(j));
            j += 1;
        }
        return trimmed;
    }
    return out;
}

pub fn wordwrap(s: []const u8, width: usize): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    if (width == 0) {
        appendStr(*out, s);
        return out;
    }
    let col: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n') {
            out.push('\n');
            col = 0;
            i += 1;
            continue;
        }
        if (isAsciiWhitespace(s[i])) {
            i += 1;
            continue;
        }
        const word_start = i;
        while (i < s.len && !isAsciiWhitespace(s[i])) {
            i += 1;
        }
        const word = s[word_start .. i];
        if (col > 0 && col + 1 + word.len > width) {
            out.push('\n');
            col = 0;
        } else if (col > 0) {
            out.push(' ');
            col += 1;
        }
        appendStr(*out, word);
        col += word.len;
    }
    return out;
}

pub fn padLeft(s: []const u8, width: usize, pad_char: u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(if (width > s.len) width else s.len);
    if (s.len < width) {
        let rem = width - s.len;
        while (rem > 0) {
            out.push(pad_char);
            rem -= 1;
        }
    }
    appendStr(*out, s);
    return out;
}

pub fn padRight(s: []const u8, width: usize, pad_char: u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(if (width > s.len) width else s.len);
    appendStr(*out, s);
    if (s.len < width) {
        let rem = width - s.len;
        while (rem > 0) {
            out.push(pad_char);
            rem -= 1;
        }
    }
    return out;
}

fn cmpAsciiStr(a: []const u8, b: []const u8): i32 {
    let m = a.len;
    if (b.len < m) {
        m = b.len;
    }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (a[i] > b[i]) {
            return 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

pub fn sortStrs(items: []const []const u8): CpVec<[]const u8> {
    let out = CpVec<[]const u8>.withCapacity(items.len);
    let i: usize = 0;
    while (i < items.len) {
        out.push(items[i]);
        i += 1;
    }
    let k: usize = 1;
    while (k < out.len) {
        const key = out.at(k);
        let j = k;
        while (j > 0 && cmpAsciiStr(out.at(j - 1), key) > 0) {
            out.set(j, out.at(j - 1));
            j -= 1;
        }
        out.set(j, key);
        k += 1;
    }
    return out;
}

// ============================================================================
// TemplateCache — Pre-compiled Template Store
// ============================================================================

pub struct CachedTemplateEntry {
    name: []const u8 = "";
    tpl: Template = Template{};
}

pub struct TemplateCache {
    entries: CpVec<CachedTemplateEntry> = CpVec<CachedTemplateEntry>.new();

    pub static fn new(): TemplateCache {
        return TemplateCache{ entries: CpVec<CachedTemplateEntry>.new() };
    }

    pub fn compileAndInsert(*_, name: []const u8, src: []const u8, cfg: TemplateConfig): AskamaResult<bool> {
        const res = Template.compileWithConfig(src, cfg);
        if (!res.ok) {
            return AskamaResult<bool>.fail(res.err);
        }
        let i: usize = 0;
        while (i < _.entries.len) {
            if (strEq(_.entries.at(i).name, name)) {
                _.entries.set(i, CachedTemplateEntry{ name: name, tpl: res.value });
                return AskamaResult<bool>.success(true);
            }
            i += 1;
        }
        _.entries.push(CachedTemplateEntry{ name: name, tpl: res.value });
        return AskamaResult<bool>.success(true);
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn contains(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (strEq(_.entries.at(i).name, name)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn render(name: []const u8, values: *ValuesStore): AskamaResult<ByteBuf> {
        let i: usize = 0;
        while (i < _.entries.len) {
            const ent = _.entries.at(i);
            if (strEq(ent.name, name)) {
                return ent.tpl.render(values);
            }
            i += 1;
        }
        return AskamaResult<ByteBuf>.fail(AskamaError.keyMissing(name));
    }
}

// ============================================================================
// Fast HTML Tag / Attribute Builder (for programmatic template composition)
// ============================================================================

pub struct HtmlBuilder {
    buf: CpVec<u8> = CpVec<u8>.new();

    pub static fn new(): HtmlBuilder {
        return HtmlBuilder{ buf: CpVec<u8>.new() };
    }

    pub fn pushRaw(*_, raw: []const u8) {
        appendStr(*_.buf, raw);
    }

    pub fn pushText(*_, text: []const u8) {
        escapeXmlInto(*_.buf, text);
    }

    pub fn openTag(*_, tag: []const u8) {
        _.buf.push('<');
        appendStr(*_.buf, tag);
        _.buf.push('>');
    }

    pub fn openTagWithAttr(*_, tag: []const u8, attr: []const u8, val: []const u8) {
        _.buf.push('<');
        appendStr(*_.buf, tag);
        _.buf.push(' ');
        appendStr(*_.buf, attr);
        appendStr(*_.buf, "=\"");
        escapeXmlInto(*_.buf, val);
        appendStr(*_.buf, "\">");
    }

    pub fn closeTag(*_, tag: []const u8) {
        appendStr(*_.buf, "</");
        appendStr(*_.buf, tag);
        _.buf.push('>');
    }

    pub fn element(*_, tag: []const u8, text: []const u8) {
        _.openTag(tag);
        _.pushText(text);
        _.closeTag(tag);
    }

    pub fn asSlice(): []const u8 {
        return _.buf.asSlice();
    }

    pub fn len(): usize {
        return _.buf.len;
    }
}
