// Source: Absorbed from /data/dev/bun/src/ini.zig | Synced: 2026-11-21T14:46:04Z (EditorConfig Parser & File Property Resolver)
// Pure-CP zero-allocation .editorconfig parser, section glob matcher, and property resolver.

type Vec16u8 = @Vector(16, u8);

fn makeEcLowerLut(): [u8; 256] {
    @setEvalBranchQuota(20000);
    let lut: [u8; 256] = [0; 256];
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        if (i >= 'A' && i <= 'Z') {
            lut[i] = @as(u8, @intCast(i + 32));
        } else {
            lut[i] = @as(u8, @intCast(i));
        }
    }
    return lut;
}

fn makeEcWsLut(): [u8; 256] {
    @setEvalBranchQuota(20000);
    let lut: [u8; 256] = [0; 256];
    lut[' '] = 1;
    lut['\t'] = 1;
    lut['\r'] = 1;
    lut['\n'] = 1;
    return lut;
}

const EC_LOWER_LUT: [u8; 256] = makeEcLowerLut();
const EC_WS_LUT: [u8; 256] = makeEcWsLut();

fn isWs(b: u8): bool {
    return EC_WS_LUT[@as(usize, b)] != 0;
}

fn trimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isWs(s[start])) start += 1;
    let end: usize = s.len;
    while (end > start && isWs(s[end - 1])) end -= 1;
    return s[start..end];
}

fn toLowerAscii(b: u8): u8 {
    return EC_LOWER_LUT[@as(usize, b)];
}

fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    const v_A: Vec16u8 = @splat('A');
    const v_Z: Vec16u8 = @splat('Z');
    const v_32: Vec16u8 = @splat(32);
    const v_zero: Vec16u8 = @splat(0);
    while (i + 16 <= a.len) {
        const va: Vec16u8 = a[i .. i + 16][0..16].*;
        const vb: Vec16u8 = b[i .. i + 16][0..16].*;
        const la = @select(u8, (va >= v_A) & (va <= v_Z), va + v_32, va);
        const lb = @select(u8, (vb >= v_A) & (vb <= v_Z), vb + v_32, vb);
        const mask: u16 = @bitCast((la ^ lb) <= v_zero);
        if (mask != 0xFFFF) return false;
        i += 16;
    }
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

fn findByteSimd(s: []const u8, start: usize, ch: u8): usize {
    let i = start;
    const v_ch: Vec16u8 = @splat(ch);
    const v_zero: Vec16u8 = @splat(0);
    while (i + 16 <= s.len) {
        const v: Vec16u8 = s[i .. i + 16][0..16].*;
        const mask: u16 = @bitCast((v ^ v_ch) <= v_zero);
        if (mask != 0) {
            return i + @as(usize, @ctz(mask));
        }
        i += 16;
    }
    while (i < s.len && s[i] != ch) {
        i += 1;
    }
    return i;
}

fn findLastByteSimd(s: []const u8, ch: u8): usize? {
    let i = s.len;
    const v_ch: Vec16u8 = @splat(ch);
    const v_zero: Vec16u8 = @splat(0);
    while (i >= 16) {
        i -= 16;
        const v: Vec16u8 = s[i .. i + 16][0..16].*;
        const mask: u16 = @bitCast((v ^ v_ch) <= v_zero);
        if (mask != 0) {
            return i + (15 - @as(usize, @clz(mask)));
        }
    }
    while (i > 0) {
        i -= 1;
        if (s[i] == ch) return i;
    }
    return null;
}

fn parseU32Strict(s: []const u8): u32? {
    if (s.len == 0) return null;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        if (val > 429496729) return null;
        val = val * 10 + @as(u32, c - '0');
        i += 1;
    }
    return val;
}

fn containsSlash(s: []const u8): bool {
    return findByteSimd(s, 0, '/') < s.len;
}

fn basenameOf(path: []const u8): []const u8 {
    if (ls := findLastByteSimd(path, '/')) return path[ls + 1..];
    return path;
}

/// Match a simple glob segment (supports `*`, `**`, `?`, `{a,b,c}` brace alternation).
fn matchSimpleGlob(pat: []const u8, text: []const u8): bool {
    // Expand first top-level `{a,b,c}` alternation if present
    let open_brace: usize? = null;
    let close_brace: usize? = null;
    let bi: usize = 0;
    while (bi < pat.len) {
        if (pat[bi] == '{' && open_brace == null) {
            open_brace = bi;
        } else if (pat[bi] == '}' && open_brace != null) {
            close_brace = bi;
            break;
        }
        bi += 1;
    }
    if (open_brace != null && close_brace != null) {
        const ob = open_brace.?;
        const cb = close_brace.?;
        const prefix = pat[0..ob];
        const suffix = pat[cb + 1..];
        const inner = pat[ob + 1..cb];
        let alt_start: usize = 0;
        let k: usize = 0;
        while (k <= inner.len) {
            if (k == inner.len || inner[k] == ',') {
                const alt = inner[alt_start..k];
                let combined: [256]u8 = [0; 256];
                if (prefix.len + alt.len + suffix.len <= combined.len) {
                    let w: usize = 0;
                    if (prefix.len > 0) {
                        @memcpy(combined[w .. w + prefix.len], prefix);
                        w += prefix.len;
                    }
                    if (alt.len > 0) {
                        @memcpy(combined[w .. w + alt.len], alt);
                        w += alt.len;
                    }
                    if (suffix.len > 0) {
                        @memcpy(combined[w .. w + suffix.len], suffix);
                        w += suffix.len;
                    }
                    if (matchSimpleGlob(combined[0..w], text)) return true;
                }
                alt_start = k + 1;
            }
            k += 1;
        }
        return false;
    }

    // Standard wildcard matching (`**` crosses `/`, `*` does not cross `/`, `?` matches any non-`/`)
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;
    let star_cross_slash = false;

    while (ti < text.len) {
        if (pi + 1 < pat.len && pat[pi] == '*' && pat[pi + 1] == '*') {
            star_pi = pi + 2;
            star_ti = ti;
            star_cross_slash = true;
            pi += 2;
            continue;
        }
        if (pi < pat.len && pat[pi] == '*') {
            star_pi = pi + 1;
            star_ti = ti;
            star_cross_slash = false;
            pi += 1;
            continue;
        }
        if (pi < pat.len && pat[pi] == '?' && text[ti] != '/') {
            pi += 1;
            ti += 1;
            continue;
        }
        if (pi < pat.len && pat[pi] == text[ti]) {
            pi += 1;
            ti += 1;
            continue;
        }
        if (sp := star_pi) {
            if (!star_cross_slash && text[star_ti] == '/') {
                return false;
            }
            star_ti += 1;
            ti = star_ti;
            pi = sp;
            continue;
        }
        return false;
    }

    while (pi < pat.len && pat[pi] == '*') {
        pi += 1;
    }
    return pi == pat.len;
}

/// Match an EditorConfig section pattern against a relative POSIX file path.
export fn matchSectionPattern(pattern: []const u8, rel_path: []const u8): bool {
    let p = pattern;
    if (p.len > 0 && p[0] == '/') p = p[1..];
    let target = rel_path;
    if (target.len > 0 && target[0] == '/') target = target[1..];

    if (!containsSlash(pattern)) {
        return matchSimpleGlob(p, basenameOf(target));
    }
    return matchSimpleGlob(p, target);
}

export enum IndentStyle {
    unset,
    space,
    tab,
}

export enum EndOfLine {
    unset,
    lf,
    crlf,
    cr,
}

export enum Charset {
    unset,
    latin1,
    utf8,
    utf8_bom,
    utf16be,
    utf16le,
}

export struct EditorConfigProps {
    is_root: bool,
    indent_style: IndentStyle,
    indent_size: u32?,
    indent_size_tab: bool,
    tab_width: u32?,
    end_of_line: EndOfLine,
    charset: Charset,
    trim_trailing_whitespace: bool?,
    insert_final_newline: bool?,
    max_line_length: u32?,

    pub static fn empty(): EditorConfigProps {
        return EditorConfigProps {
            is_root: false,
            indent_style: IndentStyle.unset,
            indent_size: null,
            indent_size_tab: false,
            tab_width: null,
            end_of_line: EndOfLine.unset,
            charset: Charset.unset,
            trim_trailing_whitespace: null,
            insert_final_newline: null,
            max_line_length: null,
        };
    }

    /// Resolve effective tab width (falls back to `indent_size` if `tab_width` is unset).
    pub fn effectiveTabWidth(): u32? {
        if (tw := _.tab_width) return tw;
        return _.indent_size;
    }
}

/// Resolve `.editorconfig` properties for `rel_path` (POSIX `/` separators).
/// Later matching sections override earlier ones; `unset` clears a property.
export fn resolveEditorConfig(content: []const u8, rel_path: []const u8): EditorConfigProps {
    let props = EditorConfigProps.empty();
    let in_preamble = true;
    let section_active = false;

    let pos: usize = 0;
    if (content.len >= 3 && content[0] == 0xEF && content[1] == 0xBB && content[2] == 0xBF) {
        pos = 3;
    }

    while (pos < content.len) {
        const line_start = pos;
        pos = findByteSimd(content, pos, '\n');
        let line_end = pos;
        if (pos < content.len && content[pos] == '\n') pos += 1;
        if (line_end > line_start && content[line_end - 1] == '\r') line_end -= 1;

        const line = trimWs(content[line_start..line_end]);
        if (line.len == 0 || line[0] == '#' || line[0] == ';') continue;

        if (line[0] == '[' && line[line.len - 1] == ']') {
            in_preamble = false;
            const sec_pat = trimWs(line[1..line.len - 1]);
            section_active = matchSectionPattern(sec_pat, rel_path);
            continue;
        }

        const ep = findByteSimd(line, 0, '=');
        if (ep >= line.len) continue;
        const key = trimWs(line[0..ep]);
        const val = trimWs(line[ep + 1..]);

        if (in_preamble) {
            if (eqIgnoreCase(key, "root") && eqIgnoreCase(val, "true")) {
                props.is_root = true;
            }
            continue;
        }
        if (!section_active) continue;

        if (eqIgnoreCase(key, "indent_style")) {
            if (eqIgnoreCase(val, "space")) {
                props.indent_style = IndentStyle.space;
            } else if (eqIgnoreCase(val, "tab")) {
                props.indent_style = IndentStyle.tab;
            } else if (eqIgnoreCase(val, "unset")) {
                props.indent_style = IndentStyle.unset;
            }
        } else if (eqIgnoreCase(key, "indent_size")) {
            if (eqIgnoreCase(val, "tab")) {
                props.indent_size = null;
                props.indent_size_tab = true;
            } else if (eqIgnoreCase(val, "unset")) {
                props.indent_size = null;
                props.indent_size_tab = false;
            } else if (n := parseU32Strict(val)) {
                props.indent_size = n;
                props.indent_size_tab = false;
            }
        } else if (eqIgnoreCase(key, "tab_width")) {
            if (eqIgnoreCase(val, "unset")) {
                props.tab_width = null;
            } else if (n := parseU32Strict(val)) {
                props.tab_width = n;
            }
        } else if (eqIgnoreCase(key, "end_of_line")) {
            if (eqIgnoreCase(val, "lf")) {
                props.end_of_line = EndOfLine.lf;
            } else if (eqIgnoreCase(val, "crlf")) {
                props.end_of_line = EndOfLine.crlf;
            } else if (eqIgnoreCase(val, "cr")) {
                props.end_of_line = EndOfLine.cr;
            } else if (eqIgnoreCase(val, "unset")) {
                props.end_of_line = EndOfLine.unset;
            }
        } else if (eqIgnoreCase(key, "charset")) {
            if (eqIgnoreCase(val, "utf-8")) {
                props.charset = Charset.utf8;
            } else if (eqIgnoreCase(val, "utf-8-bom")) {
                props.charset = Charset.utf8_bom;
            } else if (eqIgnoreCase(val, "latin1")) {
                props.charset = Charset.latin1;
            } else if (eqIgnoreCase(val, "utf-16be")) {
                props.charset = Charset.utf16be;
            } else if (eqIgnoreCase(val, "utf-16le")) {
                props.charset = Charset.utf16le;
            } else if (eqIgnoreCase(val, "unset")) {
                props.charset = Charset.unset;
            }
        } else if (eqIgnoreCase(key, "trim_trailing_whitespace")) {
            if (eqIgnoreCase(val, "true")) {
                props.trim_trailing_whitespace = true;
            } else if (eqIgnoreCase(val, "false")) {
                props.trim_trailing_whitespace = false;
            } else if (eqIgnoreCase(val, "unset")) {
                props.trim_trailing_whitespace = null;
            }
        } else if (eqIgnoreCase(key, "insert_final_newline")) {
            if (eqIgnoreCase(val, "true")) {
                props.insert_final_newline = true;
            } else if (eqIgnoreCase(val, "false")) {
                props.insert_final_newline = false;
            } else if (eqIgnoreCase(val, "unset")) {
                props.insert_final_newline = null;
            }
        } else if (eqIgnoreCase(key, "max_line_length")) {
            if (eqIgnoreCase(val, "off") || eqIgnoreCase(val, "unset")) {
                props.max_line_length = null;
            } else if (n := parseU32Strict(val)) {
                props.max_line_length = n;
            }
        }
    }

    return props;
}
