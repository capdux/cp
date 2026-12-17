// @cap/prompt-kit — Pure-CP prompt template engine, YAML-frontmatter SKILL.md/AGENTS.md
// parser, skill registry with trigger/keyword matching, and prompt-injection-resistant
// XML-delimited context composer.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const PROMPT_KIT_VERSION: []const u8 = "1.0.0";

pub err PromptKitError {
    OutOfMemory,
    MissingVariable,
    UnclosedPlaceholder,
    InvalidTagName,
    EmptySkillName,
}

// ============================================================================
// 0. Internal String & ASCII Helpers
// ============================================================================

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn isAsciiInlineSpace(b: u8): bool {
    return b == ' ' || b == '\t';
}

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiSpace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn trimInlineSpace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiInlineSpace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiInlineSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn unquoteYamlScalar(raw: []const u8): []const u8 {
    const s = trimAscii(raw);
    if (s.len >= 2) {
        const first = s[0];
        const last = s[s.len - 1];
        if ((first == '"' && last == '"') || (first == '\'' && last == '\'')) {
            return s[1 .. s.len - 1];
        }
    }
    return s;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isWordByte(b: u8): bool {
    if (b >= 'a' && b <= 'z') return true;
    if (b >= 'A' && b <= 'Z') return true;
    if (b >= '0' && b <= '9') return true;
    if (b == '_' || b == '-') return true;
    if (b >= 0x80) return true;
    return false;
}

fn containsIgnoreCaseAscii(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) {
        return false;
    }
    if (needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (eqlIgnoreCaseAscii(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn containsWholeWordIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0 || needle.len > haystack.len) {
        return false;
    }
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (eqlIgnoreCaseAscii(haystack[i .. i + needle.len], needle)) {
            const left_ok = (i == 0) || !isWordByte(haystack[i - 1]);
            const right_ok = (i + needle.len == haystack.len) || !isWordByte(haystack[i + needle.len]);
            if (left_ok && right_ok) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

fn isXmlTagStartByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_';
}

fn isXmlTagNameByte(b: u8): bool {
    return isXmlTagStartByte(b) || (b >= '0' && b <= '9') || b == '-' || b == '.' || b == ':';
}

pub fn isValidXmlTagName(tag: []const u8): bool {
    if (tag.len == 0) {
        return false;
    }
    if (!isXmlTagStartByte(tag[0])) {
        return false;
    }
    let i: usize = 1;
    while (i < tag.len) {
        if (!isXmlTagNameByte(tag[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return alloc.dupe(u8, s) catch return PromptKitError.OutOfMemory;
}

fn appendSlice(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.appendSlice(alloc, s) catch return PromptKitError.OutOfMemory;
}

fn appendByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), b: u8): void! {
    out.append(alloc, b) catch return PromptKitError.OutOfMemory;
}

// ============================================================================
// 1. Strict Template Interpolator
// ============================================================================

/// Key-value binding passed to `renderTemplate`.
pub struct TemplateVar {
    name: []const u8 = "",
    value: []const u8 = "",
}

fn findVarValue(vars: []const TemplateVar, name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < vars.len) {
        if (std.mem.eql(u8, vars[i].name, name)) {
            return vars[i].value;
        }
        i += 1;
    }
    return null;
}

fn findClosingBraces(tmpl: []const u8, start: usize): usize? {
    let i: usize = start;
    while (i + 1 < tmpl.len) {
        if (tmpl[i] == '}' && tmpl[i + 1] == '}') {
            return i;
        }
        i += 1;
    }
    return null;
}

fn findPipe(s: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '|') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Renders a prompt template with `{{var_name}}` interpolation.
/// - Trims whitespace inside braces (`{{ var_name }}`).
/// - Supports escaped literal braces: `\{{` -> `{{`.
/// - Supports default fallback syntax: `{{var_name | default_value}}`.
/// - When `strict == true`, missing variables without a default return
///   `PromptKitError.MissingVariable`, and unclosed `{{` returns
///   `PromptKitError.UnclosedPlaceholder`.
/// - When `strict == false`, undefined placeholders without defaults are left intact.
pub fn renderTemplate(
    alloc: std.mem.Allocator,
    tmpl: []const u8,
    vars: []const TemplateVar,
    strict: bool,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < tmpl.len) {
        // Escaped literal braces: `\{{` -> `{{`
        if (i + 2 < tmpl.len && tmpl[i] == '\\' && tmpl[i + 1] == '{' && tmpl[i + 2] == '{') {
            appendSlice(alloc, *out, "{{")?;
            i += 3;
            continue;
        }

        // Placeholder start `{{`
        if (i + 1 < tmpl.len && tmpl[i] == '{' && tmpl[i + 1] == '{') {
            if (close_pos := findClosingBraces(tmpl, i + 2)) {
                const inner = tmpl[i + 2 .. close_pos];
                let var_name: []const u8 = "";
                let default_val: []const u8 = "";
                let has_default = false;

                if (pipe_pos := findPipe(inner)) {
                    var_name = trimAscii(inner[0..pipe_pos]);
                    default_val = trimAscii(inner[pipe_pos + 1 ..]);
                    has_default = true;
                } else {
                    var_name = trimAscii(inner);
                }

                if (val := findVarValue(vars, var_name)) {
                    appendSlice(alloc, *out, val)?;
                } else if (has_default) {
                    appendSlice(alloc, *out, default_val)?;
                } else if (strict) {
                    return PromptKitError.MissingVariable;
                } else {
                    appendSlice(alloc, *out, tmpl[i .. close_pos + 2])?;
                }
                i = close_pos + 2;
                continue;
            } else {
                if (strict) {
                    return PromptKitError.UnclosedPlaceholder;
                }
                appendSlice(alloc, *out, tmpl[i..])?;
                break;
            }
        }

        appendByte(alloc, *out, tmpl[i])?;
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
}

/// Extracts unique placeholder variable names from `tmpl` in first-appearance order.
/// Skips escaped `\{{` sequences and strips default fallback values (`{{k | def}}` -> `"k"`).
/// Returned slice holds zero-copy views into `tmpl`; caller frees the outer slice with `alloc.free`.
pub fn extractPlaceholders(alloc: std.mem.Allocator, tmpl: []const u8): [][]const u8! {
    let names: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer names.deinit(alloc);

    let i: usize = 0;
    while (i < tmpl.len) {
        if (i + 2 < tmpl.len && tmpl[i] == '\\' && tmpl[i + 1] == '{' && tmpl[i + 2] == '{') {
            i += 3;
            continue;
        }
        if (i + 1 < tmpl.len && tmpl[i] == '{' && tmpl[i + 1] == '{') {
            if (close_pos := findClosingBraces(tmpl, i + 2)) {
                const inner = tmpl[i + 2 .. close_pos];
                let var_name: []const u8 = "";
                if (pipe_pos := findPipe(inner)) {
                    var_name = trimAscii(inner[0..pipe_pos]);
                } else {
                    var_name = trimAscii(inner);
                }

                if (var_name.len > 0) {
                    let exists = false;
                    let k: usize = 0;
                    while (k < names.items.len) {
                        if (std.mem.eql(u8, names.items[k], var_name)) {
                            exists = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!exists) {
                        names.append(alloc, var_name) catch return PromptKitError.OutOfMemory;
                    }
                }
                i = close_pos + 2;
                continue;
            } else {
                break;
            }
        }
        i += 1;
    }

    return names.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
}

// ============================================================================
// 2. YAML-Frontmatter SKILL.md / AGENTS.md Parser & SkillRegistry
// ============================================================================

/// Non-owning read-only view of a `SkillDoc`.
pub struct SkillView {
    has_frontmatter: bool = false,
    name: []const u8 = "",
    description: []const u8 = "",
    version: []const u8 = "",
    model: []const u8 = "",
    max_tokens: u32 = 0,
    tag_count: usize = 0,
    trigger_count: usize = 0,
    body: []const u8 = "",
}

/// Owned parsed representation of a `SKILL.md` or `AGENTS.md` document.
/// Deterministically frees all owned buffers via `~init()` / `deinit()`.
pub struct SkillDoc {
    alloc: std.mem.Allocator,
    active: bool = true,
    has_frontmatter: bool = false,
    name: []u8,
    description: []u8,
    version: []u8,
    model: []u8,
    max_tokens: u32 = 0,
    tags: std.ArrayListUnmanaged([]u8) = .empty,
    triggers: std.ArrayListUnmanaged([]u8) = .empty,
    body: []u8,

    ~init() {
        if (_.active) {
            _.alloc.free(_.name);
            _.alloc.free(_.description);
            _.alloc.free(_.version);
            _.alloc.free(_.model);
            _.alloc.free(_.body);
            let i: usize = 0;
            while (i < _.tags.items.len) {
                _.alloc.free(_.tags.items[i]);
                i += 1;
            }
            _.tags.deinit(_.alloc);
            let j: usize = 0;
            while (j < _.triggers.items.len) {
                _.alloc.free(_.triggers.items[j]);
                j += 1;
            }
            _.triggers.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn tagCount(): usize {
        return _.tags.items.len;
    }

    pub fn tagAt(idx: usize): []const u8 {
        if (idx >= _.tags.items.len) {
            return "";
        }
        return _.tags.items[idx];
    }

    pub fn triggerCount(): usize {
        return _.triggers.items.len;
    }

    pub fn triggerAt(idx: usize): []const u8 {
        if (idx >= _.triggers.items.len) {
            return "";
        }
        return _.triggers.items[idx];
    }

    pub fn view(): SkillView {
        return SkillView {
            has_frontmatter: _.has_frontmatter,
            name: _.name,
            description: _.description,
            version: _.version,
            model: _.model,
            max_tokens: _.max_tokens,
            tag_count: _.tags.items.len,
            trigger_count: _.triggers.items.len,
            body: _.body,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): SkillDoc! {
        let copy = SkillDoc {
            alloc: alloc,
            active: true,
            has_frontmatter: _.has_frontmatter,
            name: dupeBytes(alloc, _.name)?,
            description: dupeBytes(alloc, _.description)?,
            version: dupeBytes(alloc, _.version)?,
            model: dupeBytes(alloc, _.model)?,
            max_tokens: _.max_tokens,
            tags: .empty,
            triggers: .empty,
            body: dupeBytes(alloc, _.body)?,
        };
        errdefer copy.deinit();

        let i: usize = 0;
        while (i < _.tags.items.len) {
            const dup = dupeBytes(alloc, _.tags.items[i])?;
            copy.tags.append(alloc, dup) catch {
                alloc.free(dup);
                return PromptKitError.OutOfMemory;
            };
            i += 1;
        }

        let j: usize = 0;
        while (j < _.triggers.items.len) {
            const dup = dupeBytes(alloc, _.triggers.items[j])?;
            copy.triggers.append(alloc, dup) catch {
                alloc.free(dup);
                return PromptKitError.OutOfMemory;
            };
            j += 1;
        }

        return copy;
    }
}

enum ActiveYamlList {
    None,
    Tags,
    Triggers,
}

fn appendListItem(
    alloc: std.mem.Allocator,
    list: *std.ArrayListUnmanaged([]u8),
    raw_item: []const u8,
): void! {
    const cleaned = unquoteYamlScalar(raw_item);
    if (cleaned.len == 0) {
        return;
    }
    const dup = dupeBytes(alloc, cleaned)?;
    list.append(alloc, dup) catch {
        alloc.free(dup);
        return PromptKitError.OutOfMemory;
    };
}

fn appendInlineOrCsvList(
    alloc: std.mem.Allocator,
    list: *std.ArrayListUnmanaged([]u8),
    raw_val: []const u8,
): void! {
    let s = trimAscii(raw_val);
    if (s.len >= 2 && s[0] == '[' && s[s.len - 1] == ']') {
        s = s[1 .. s.len - 1];
    }
    if (s.len == 0) {
        return;
    }

    let start: usize = 0;
    let i: usize = 0;
    let in_quote: u8 = 0;
    while (i <= s.len) {
        const at_end = (i == s.len);
        const ch: u8 = if (at_end) ',' else s[i];
        if (!at_end && (ch == '"' || ch == '\'')) {
            if (in_quote == 0) {
                in_quote = ch;
            } else if (in_quote == ch) {
                in_quote = 0;
            }
        } else if (at_end || (ch == ',' && in_quote == 0)) {
            appendListItem(alloc, list, s[start..i])?;
            start = i + 1;
        }
        i += 1;
    }
}

fn stripLeadingBom(s: []const u8): []const u8 {
    if (s.len >= 3 && s[0] == 0xEF && s[1] == 0xBB && s[2] == 0xBF) {
        return s[3..];
    }
    return s;
}

fn nextLineEnd(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && s[i] != '\n') {
        i += 1;
    }
    return i;
}

fn lineWithoutCr(s: []const u8, start: usize, end: usize): []const u8 {
    if (end > start && s[end - 1] == '\r') {
        return s[start .. end - 1];
    }
    return s[start..end];
}

fn replaceOwnedString(alloc: std.mem.Allocator, old: []u8, val: []const u8): []u8! {
    const dup = dupeBytes(alloc, val)?;
    alloc.free(old);
    return dup;
}

fn parseU32Safe(s: []const u8): u32 {
    const cleaned = unquoteYamlScalar(s);
    if (cleaned.len == 0) {
        return 0;
    }
    return std.fmt.parseInt(u32, cleaned, 10) catch 0;
}

/// Parses a `SKILL.md` / `AGENTS.md` document with optional `---\n...\n---` YAML frontmatter.
/// Supports scalar fields (`name`, `description`, `version`, `model`, `max_tokens`) and
/// list fields (`tags`, `triggers`) in YAML block-list, inline `[a, b]`, or CSV `a, b` syntax.
/// Gracefully handles missing or malformed frontmatter without failing.
pub fn parseSkillMarkdown(alloc: std.mem.Allocator, md: []const u8): SkillDoc! {
    const src = stripLeadingBom(md);

    let doc = SkillDoc {
        alloc: alloc,
        active: true,
        has_frontmatter: false,
        name: dupeBytes(alloc, "")?,
        description: dupeBytes(alloc, "")?,
        version: dupeBytes(alloc, "")?,
        model: dupeBytes(alloc, "")?,
        max_tokens: 0,
        tags: .empty,
        triggers: .empty,
        body: dupeBytes(alloc, "")?,
    };
    errdefer doc.deinit();

    // Check if document starts with `---` delimiter line
    const first_end = nextLineEnd(src, 0);
    const first_line = trimInlineSpace(lineWithoutCr(src, 0, first_end));
    if (!std.mem.eql(u8, first_line, "---")) {
        doc.body = replaceOwnedString(alloc, doc.body, src)?;
        return doc;
    }

    // Scan for closing `---` or `...` delimiter line
    let pos: usize = if (first_end < src.len) first_end + 1 else src.len;
    const fm_start = pos;
    let fm_end: usize? = null;
    let body_start: usize = src.len;

    while (pos < src.len) {
        const line_end = nextLineEnd(src, pos);
        const line = trimInlineSpace(lineWithoutCr(src, pos, line_end));
        if (std.mem.eql(u8, line, "---") || std.mem.eql(u8, line, "...")) {
            fm_end = pos;
            body_start = if (line_end < src.len) line_end + 1 else src.len;
            break;
        }
        pos = if (line_end < src.len) line_end + 1 else src.len;
    }

    // Malformed / unclosed frontmatter -> fallback gracefully to full markdown body
    if (fm_end == null) {
        doc.body = replaceOwnedString(alloc, doc.body, src)?;
        return doc;
    }

    doc.has_frontmatter = true;
    const fm_slice = src[fm_start..fm_end.?];

    // Trim a single leading newline on body if present
    let body_slice = src[body_start..];
    if (body_slice.len >= 2 && body_slice[0] == '\r' && body_slice[1] == '\n') {
        body_slice = body_slice[2..];
    } else if (body_slice.len >= 1 && body_slice[0] == '\n') {
        body_slice = body_slice[1..];
    }
    doc.body = replaceOwnedString(alloc, doc.body, body_slice)?;

    // Parse YAML frontmatter lines
    let active_list = ActiveYamlList.None;
    let fpos: usize = 0;
    while (fpos < fm_slice.len) {
        const lend = nextLineEnd(fm_slice, fpos);
        const raw_line = lineWithoutCr(fm_slice, fpos, lend);
        fpos = if (lend < fm_slice.len) lend + 1 else fm_slice.len;

        const trimmed = trimInlineSpace(raw_line);
        if (trimmed.len == 0 || trimmed[0] == '#') {
            continue;
        }

        // YAML block list item: `- value`
        if (trimmed.len >= 2 && trimmed[0] == '-' && isAsciiInlineSpace(trimmed[1])) {
            const item_val = trimInlineSpace(trimmed[2..]);
            if (active_list == ActiveYamlList.Tags) {
                appendListItem(alloc, *doc.tags, item_val)?;
            } else if (active_list == ActiveYamlList.Triggers) {
                appendListItem(alloc, *doc.triggers, item_val)?;
            }
            continue;
        }

        // Key-value pair: `key: value`
        let colon_pos: usize? = null;
        let ci: usize = 0;
        while (ci < trimmed.len) {
            if (trimmed[ci] == ':') {
                colon_pos = ci;
                break;
            }
            ci += 1;
        }
        if (colon_pos == null) {
            active_list = ActiveYamlList.None;
            continue;
        }

        const key = trimInlineSpace(trimmed[0..colon_pos.?]);
        const val = trimInlineSpace(trimmed[colon_pos.? + 1 ..]);

        if (eqlIgnoreCaseAscii(key, "name")) {
            active_list = ActiveYamlList.None;
            doc.name = replaceOwnedString(alloc, doc.name, unquoteYamlScalar(val))?;
        } else if (eqlIgnoreCaseAscii(key, "description")) {
            active_list = ActiveYamlList.None;
            doc.description = replaceOwnedString(alloc, doc.description, unquoteYamlScalar(val))?;
        } else if (eqlIgnoreCaseAscii(key, "version")) {
            active_list = ActiveYamlList.None;
            doc.version = replaceOwnedString(alloc, doc.version, unquoteYamlScalar(val))?;
        } else if (eqlIgnoreCaseAscii(key, "model")) {
            active_list = ActiveYamlList.None;
            doc.model = replaceOwnedString(alloc, doc.model, unquoteYamlScalar(val))?;
        } else if (eqlIgnoreCaseAscii(key, "max_tokens")) {
            active_list = ActiveYamlList.None;
            doc.max_tokens = parseU32Safe(val);
        } else if (eqlIgnoreCaseAscii(key, "tags")) {
            if (val.len == 0) {
                active_list = ActiveYamlList.Tags;
            } else {
                active_list = ActiveYamlList.None;
                appendInlineOrCsvList(alloc, *doc.tags, val)?;
            }
        } else if (eqlIgnoreCaseAscii(key, "triggers")) {
            if (val.len == 0) {
                active_list = ActiveYamlList.Triggers;
            } else {
                active_list = ActiveYamlList.None;
                appendInlineOrCsvList(alloc, *doc.triggers, val)?;
            }
        } else {
            active_list = ActiveYamlList.None;
        }
    }

    return doc;
}

/// Ranked skill match returned by `SkillRegistry.matchSkills`.
/// `name` and `description` borrow from the owning `SkillRegistry`.
pub struct SkillMatch {
    index: usize = 0,
    name: []const u8 = "",
    description: []const u8 = "",
    score: f64 = 0.0,
    matched_triggers: usize = 0,
    matched_keywords: usize = 0,
}

struct QueryTokens {
    slices: std.ArrayListUnmanaged([]const u8) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.slices.deinit(alloc);
    }

    fn extract(*_, alloc: std.mem.Allocator, query: []const u8): void! {
        let i: usize = 0;
        while (i < query.len) {
            while (i < query.len && !isWordByte(query[i])) {
                i += 1;
            }
            if (i >= query.len) {
                break;
            }
            const start = i;
            while (i < query.len && isWordByte(query[i])) {
                i += 1;
            }
            const tok = query[start..i];
            if (tok.len < 2) {
                continue;
            }
            // Deduplicate case-insensitively
            let seen = false;
            let k: usize = 0;
            while (k < _.slices.items.len) {
                if (eqlIgnoreCaseAscii(_.slices.items[k], tok)) {
                    seen = true;
                    break;
                }
                k += 1;
            }
            if (!seen) {
                _.slices.append(alloc, tok) catch return PromptKitError.OutOfMemory;
            }
        }
    }
}

/// Registry holding multiple parsed `SkillDoc` entries with trigger/keyword matching
/// and deterministic `~init()` / `deinit()` RAII.
pub struct SkillRegistry {
    alloc: std.mem.Allocator,
    skills: std.ArrayListUnmanaged(SkillDoc) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SkillRegistry {
        return SkillRegistry {
            alloc: alloc,
            skills: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.skills.items.len) {
                _.skills.items[i].deinit();
                i += 1;
            }
            _.skills.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn count(): usize {
        return _.skills.items.len;
    }

    /// Parses a `SKILL.md` / `AGENTS.md` string and registers it, returning its index.
    pub fn registerMarkdown(*_, md: []const u8): usize! {
        let doc = parseSkillMarkdown(_.alloc, md)?;
        errdefer doc.deinit();
        const idx = _.skills.items.len;
        _.skills.append(_.alloc, move doc) catch return PromptKitError.OutOfMemory;
        return idx;
    }

    /// Clones an existing `SkillDoc` into the registry, returning its index.
    pub fn registerDoc(*_, src_doc: SkillDoc): usize! {
        let copy = src_doc.clone(_.alloc)?;
        errdefer copy.deinit();
        const idx = _.skills.items.len;
        _.skills.append(_.alloc, move copy) catch return PromptKitError.OutOfMemory;
        return idx;
    }

    /// Returns a read-only view of the skill at `idx`, or `null` if out of bounds.
    pub fn getView(idx: usize): SkillView? {
        if (idx >= _.skills.items.len) {
            return null;
        }
        return _.skills.items[idx].view();
    }

    /// Looks up a registered skill by exact or case-insensitive name.
    pub fn findByName(name: []const u8): SkillView? {
        let i: usize = 0;
        while (i < _.skills.items.len) {
            if (eqlIgnoreCaseAscii(_.skills.items[i].name, name)) {
                return _.skills.items[i].view();
            }
            i += 1;
        }
        return null;
    }

    /// Matches and ranks registered skills against `user_query` using triggers, tags,
    /// skill name, description, and body keywords.
    /// Caller owns the returned slice and must free it with `alloc.free(matches)`.
    pub fn matchSkills(
        alloc: std.mem.Allocator,
        user_query: []const u8,
        max_results: usize,
    ): []SkillMatch! {
        let results: std.ArrayListUnmanaged(SkillMatch) = .empty;
        errdefer results.deinit(alloc);

        const q = trimAscii(user_query);
        if (q.len == 0 || _.skills.items.len == 0) {
            return results.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
        }

        let tokens = QueryTokens {};
        defer tokens.deinit(alloc);
        tokens.extract(alloc, q)?;

        let i: usize = 0;
        while (i < _.skills.items.len) {
            const skill = _.skills.items[i];
            let score: f64 = 0.0;
            let matched_triggers: usize = 0;
            let matched_keywords: usize = 0;

            // 1. Trigger phrases (highest priority)
            let ti: usize = 0;
            while (ti < skill.triggers.items.len) {
                const trig = skill.triggers.items[ti];
                if (trig.len > 0) {
                    if (containsWholeWordIgnoreCase(q, trig)) {
                        score += 15.0;
                        matched_triggers += 1;
                    } else if (containsIgnoreCaseAscii(q, trig)) {
                        score += 10.0;
                        matched_triggers += 1;
                    }
                }
                ti += 1;
            }

            // 2. Skill name direct match
            if (skill.name.len > 0 && containsWholeWordIgnoreCase(q, skill.name)) {
                score += 6.0;
                matched_keywords += 1;
            }

            // 3. Tag matching
            let gi: usize = 0;
            while (gi < skill.tags.items.len) {
                const tag = skill.tags.items[gi];
                if (tag.len > 0 && containsWholeWordIgnoreCase(q, tag)) {
                    score += 4.0;
                    matched_keywords += 1;
                }
                gi += 1;
            }

            // 4. Token overlap against name, description, and body
            let ki: usize = 0;
            while (ki < tokens.slices.items.len) {
                const tok = tokens.slices.items[ki];
                let hit_token = false;
                if (skill.name.len > 0 && containsIgnoreCaseAscii(skill.name, tok)) {
                    score += 2.5;
                    hit_token = true;
                }
                if (skill.description.len > 0 && containsWholeWordIgnoreCase(skill.description, tok)) {
                    score += 2.0;
                    hit_token = true;
                }
                if (skill.body.len > 0 && containsWholeWordIgnoreCase(skill.body, tok)) {
                    score += 0.5;
                    hit_token = true;
                }
                if (hit_token) {
                    matched_keywords += 1;
                }
                ki += 1;
            }

            if (score > 0.0) {
                results.append(alloc, SkillMatch {
                    index: i,
                    name: skill.name,
                    description: skill.description,
                    score: score,
                    matched_triggers: matched_triggers,
                    matched_keywords: matched_keywords,
                }) catch return PromptKitError.OutOfMemory;
            }

            i += 1;
        }

        // Deterministic insertion sort: score desc, matched_triggers desc, index asc
        let a: usize = 1;
        while (a < results.items.len) {
            const key_item = results.items[a];
            let b: usize = a;
            while (b > 0) {
                const prev = results.items[b - 1];
                const should_swap = (key_item.score > prev.score) ||
                    (key_item.score == prev.score && key_item.matched_triggers > prev.matched_triggers) ||
                    (key_item.score == prev.score && key_item.matched_triggers == prev.matched_triggers && key_item.index < prev.index);
                if (!should_swap) {
                    break;
                }
                results.items[b] = prev;
                b -= 1;
            }
            results.items[b] = key_item;
            a += 1;
        }

        if (max_results > 0 && results.items.len > max_results) {
            results.items.len = max_results;
        }

        return results.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
    }
}

// ============================================================================
// 3. Prompt-Injection-Safe XML Delimiter Wrapper & PromptComposer
// ============================================================================

/// Checks whether `content[pos..]` starts a closing tag matching `</tag>` (case-insensitive,
/// allowing optional whitespace after `</` and before `>`). Returns the index of `>` if matched.
fn matchClosingTagEnd(content: []const u8, pos: usize, tag: []const u8): usize? {
    if (pos + 2 >= content.len) {
        return null;
    }
    if (content[pos] != '<' || content[pos + 1] != '/') {
        return null;
    }
    let p = pos + 2;
    while (p < content.len && isAsciiSpace(content[p])) {
        p += 1;
    }
    if (p + tag.len > content.len) {
        return null;
    }
    if (!eqlIgnoreCaseAscii(content[p .. p + tag.len], tag)) {
        return null;
    }
    p += tag.len;
    // Must end the tag name (not a longer tag like `</tag_extra>`)
    if (p < content.len && isXmlTagNameByte(content[p])) {
        return null;
    }
    while (p < content.len && isAsciiSpace(content[p])) {
        p += 1;
    }
    if (p < content.len && content[p] == '>') {
        return p;
    }
    return null;
}

/// Wraps untrusted user/web/file content in `<tag>...</tag>` while neutralizing embedded
/// closing tags (`</tag>` -> `&lt;/tag&gt;`, case-insensitive and whitespace-tolerant)
/// so untrusted data cannot break out of prompt boundaries.
pub fn wrapUntrustedBlock(
    alloc: std.mem.Allocator,
    tag: []const u8,
    content: []const u8,
): []u8! {
    if (!isValidXmlTagName(tag)) {
        return PromptKitError.InvalidTagName;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    appendByte(alloc, *out, '<')?;
    appendSlice(alloc, *out, tag)?;
    appendByte(alloc, *out, '>')?;

    let i: usize = 0;
    while (i < content.len) {
        if (content[i] == '<') {
            if (close_gt := matchClosingTagEnd(content, i, tag)) {
                appendSlice(alloc, *out, "&lt;")?;
                appendSlice(alloc, *out, content[i + 1 .. close_gt])?;
                appendSlice(alloc, *out, "&gt;")?;
                i = close_gt + 1;
                continue;
            }
        }
        appendByte(alloc, *out, content[i])?;
        i += 1;
    }

    appendSlice(alloc, *out, "</")?;
    appendSlice(alloc, *out, tag)?;
    appendByte(alloc, *out, '>')?;

    return out.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
}

struct ComposerSkill {
    name: []u8,
    body: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        alloc.free(_.body);
    }
}

struct FewShotExample {
    input: []u8,
    output: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.input);
        alloc.free(_.output);
    }
}

/// Ordered prompt builder composing:
/// 1. System prompt
/// 2. Matched skills (`<skills><skill name="...">...</skill></skills>`)
/// 3. Few-shot examples (`<examples><example><input>...</input><output>...</output></example></examples>`)
/// 4. Wrapped untrusted context blocks (`wrapUntrustedBlock`)
/// 5. Final user instruction (optional)
/// Deterministically frees all owned buffers via `~init()` / `deinit()`.
pub struct PromptComposer {
    alloc: std.mem.Allocator,
    active: bool = true,
    system_prompt: []u8,
    user_prompt: []u8,
    skills: std.ArrayListUnmanaged(ComposerSkill) = .empty,
    examples: std.ArrayListUnmanaged(FewShotExample) = .empty,
    untrusted_blocks: std.ArrayListUnmanaged([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): PromptComposer! {
        const sys = dupeBytes(alloc, "")?;
        errdefer alloc.free(sys);
        const usr = dupeBytes(alloc, "")?;
        return PromptComposer {
            alloc: alloc,
            active: true,
            system_prompt: sys,
            user_prompt: usr,
            skills: .empty,
            examples: .empty,
            untrusted_blocks: .empty,
        };
    }

    ~init() {
        if (_.active) {
            _.alloc.free(_.system_prompt);
            _.alloc.free(_.user_prompt);
            let i: usize = 0;
            while (i < _.skills.items.len) {
                _.skills.items[i].deinit(_.alloc);
                i += 1;
            }
            _.skills.deinit(_.alloc);
            let j: usize = 0;
            while (j < _.examples.items.len) {
                _.examples.items[j].deinit(_.alloc);
                j += 1;
            }
            _.examples.deinit(_.alloc);
            let k: usize = 0;
            while (k < _.untrusted_blocks.items.len) {
                _.alloc.free(_.untrusted_blocks.items[k]);
                k += 1;
            }
            _.untrusted_blocks.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn setSystem(*_, text: []const u8): void! {
        _.system_prompt = replaceOwnedString(_.alloc, _.system_prompt, text)?;
    }

    pub fn setUserPrompt(*_, text: []const u8): void! {
        _.user_prompt = replaceOwnedString(_.alloc, _.user_prompt, text)?;
    }

    pub fn addSkill(*_, name: []const u8, body: []const u8): void! {
        const n = dupeBytes(_.alloc, name)?;
        errdefer _.alloc.free(n);
        const b = dupeBytes(_.alloc, body)?;
        errdefer _.alloc.free(b);
        _.skills.append(_.alloc, ComposerSkill {
            name: n,
            body: b,
        }) catch return PromptKitError.OutOfMemory;
    }

    /// Queries `registry` for the top `max_results` matching skills and appends them.
    /// Returns the number of matched skills added.
    pub fn addMatchedSkills(
        *_,
        registry: SkillRegistry,
        user_query: []const u8,
        max_results: usize,
    ): usize! {
        const matches = registry.matchSkills(_.alloc, user_query, max_results)?;
        defer _.alloc.free(matches);

        let added: usize = 0;
        let i: usize = 0;
        while (i < matches.len) {
            if (sv := registry.getView(matches[i].index)) {
                _.addSkill(sv.name, sv.body)?;
                added += 1;
            }
            i += 1;
        }
        return added;
    }

    pub fn addExample(*_, input: []const u8, output: []const u8): void! {
        const inp = dupeBytes(_.alloc, input)?;
        errdefer _.alloc.free(inp);
        const out = dupeBytes(_.alloc, output)?;
        errdefer _.alloc.free(out);
        _.examples.append(_.alloc, FewShotExample {
            input: inp,
            output: out,
        }) catch return PromptKitError.OutOfMemory;
    }

    /// Sanitizes and wraps untrusted content via `wrapUntrustedBlock` and appends it.
    pub fn addUntrustedBlock(*_, tag: []const u8, content: []const u8): void! {
        const wrapped = wrapUntrustedBlock(_.alloc, tag, content)?;
        _.untrusted_blocks.append(_.alloc, wrapped) catch {
            _.alloc.free(wrapped);
            return PromptKitError.OutOfMemory;
        };
    }

    pub fn skillCount(): usize {
        return _.skills.items.len;
    }

    pub fn exampleCount(): usize {
        return _.examples.items.len;
    }

    pub fn untrustedBlockCount(): usize {
        return _.untrusted_blocks.items.len;
    }

    /// Builds the final composed prompt string in strict section order:
    /// system -> skills -> few-shot examples -> wrapped untrusted context blocks -> user prompt.
    pub fn build(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let has_section = false;

        // 1. System prompt
        if (_.system_prompt.len > 0) {
            appendSlice(alloc, *out, _.system_prompt)?;
            has_section = true;
        }

        // 2. Matched skills
        if (_.skills.items.len > 0) {
            if (has_section) {
                appendSlice(alloc, *out, "\n\n")?;
            }
            appendSlice(alloc, *out, "<skills>\n")?;
            let i: usize = 0;
            while (i < _.skills.items.len) {
                const sk = _.skills.items[i];
                appendSlice(alloc, *out, "<skill name=\"")?;
                // Escape quotes in skill name attribute
                let ni: usize = 0;
                while (ni < sk.name.len) {
                    if (sk.name[ni] == '"') {
                        appendSlice(alloc, *out, "&quot;")?;
                    } else {
                        appendByte(alloc, *out, sk.name[ni])?;
                    }
                    ni += 1;
                }
                appendSlice(alloc, *out, "\">\n")?;
                appendSlice(alloc, *out, sk.body)?;
                if (sk.body.len > 0 && sk.body[sk.body.len - 1] != '\n') {
                    appendByte(alloc, *out, '\n')?;
                }
                appendSlice(alloc, *out, "</skill>\n")?;
                i += 1;
            }
            appendSlice(alloc, *out, "</skills>")?;
            has_section = true;
        }

        // 3. Few-shot examples
        if (_.examples.items.len > 0) {
            if (has_section) {
                appendSlice(alloc, *out, "\n\n")?;
            }
            appendSlice(alloc, *out, "<examples>\n")?;
            let j: usize = 0;
            while (j < _.examples.items.len) {
                const ex = _.examples.items[j];
                const wrapped_in = wrapUntrustedBlock(alloc, "input", ex.input)?;
                defer alloc.free(wrapped_in);
                const wrapped_out = wrapUntrustedBlock(alloc, "output", ex.output)?;
                defer alloc.free(wrapped_out);

                appendSlice(alloc, *out, "<example>\n")?;
                appendSlice(alloc, *out, wrapped_in)?;
                appendByte(alloc, *out, '\n')?;
                appendSlice(alloc, *out, wrapped_out)?;
                appendSlice(alloc, *out, "\n</example>\n")?;
                j += 1;
            }
            appendSlice(alloc, *out, "</examples>")?;
            has_section = true;
        }

        // 4. Wrapped untrusted context blocks
        let k: usize = 0;
        while (k < _.untrusted_blocks.items.len) {
            if (has_section) {
                appendSlice(alloc, *out, "\n\n")?;
            }
            appendSlice(alloc, *out, _.untrusted_blocks.items[k])?;
            has_section = true;
            k += 1;
        }

        // 5. Optional user prompt
        if (_.user_prompt.len > 0) {
            if (has_section) {
                appendSlice(alloc, *out, "\n\n")?;
            }
            appendSlice(alloc, *out, _.user_prompt)?;
        }

        return out.toOwnedSlice(alloc) catch return PromptKitError.OutOfMemory;
    }
}
