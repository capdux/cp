const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readFileSync, exists } from "cap:fs";
import { startsWith, strEq, trim } from "cap:ascii";
import { ParsedError, StackFrame, FrameType } from "../../youch-core/src/index.cp";

pub const ANSI_RESET: []const u8 = "\x1b[0m";
pub const ANSI_RED: []const u8 = "\x1b[31m";
pub const ANSI_BG_RED: []const u8 = "\x1b[41m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_BLUE: []const u8 = "\x1b[34m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";
pub const ANSI_ITALIC: []const u8 = "\x1b[3m";

pub const DARK_MODE_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\" width=\"15\" height=\"15\" viewBox=\"0 0 24 24\" stroke-width=\"2\" stroke=\"currentColor\" fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path d=\"M0 0h24v24H0z\" stroke=\"none\"/><path d=\"M12 3h.393a7.5 7.5 0 0 0 7.92 12.446A9 9 0 1 1 12 2.992z\"/></svg>";
pub const LIGHT_MODE_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\" width=\"15\" height=\"15\" viewBox=\"0 0 24 24\" stroke-width=\"2\" stroke=\"currentColor\" fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path d=\"M0 0h24v24H0z\" stroke=\"none\"/><circle cx=\"12\" cy=\"12\" r=\"4\"/><path d=\"M3 12h1m8-9v1m8 8h1m-9 8v1M5.6 5.6l.7.7m12.1-.7-.7.7m0 11.4.7.7m-12.1-.7-.7.7\"/></svg>";
pub const ERROR_ICON_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\" width=\"24\" height=\"24\" fill=\"none\"><path stroke=\"currentColor\" stroke-linecap=\"round\" stroke-linejoin=\"round\" stroke-width=\"2\" d=\"M12 7v6m0 4.01.01-.011M12 22c5.523 0 10-4.477 10-10S17.523 2 12 2 2 6.477 2 12s4.477 10 10 10Z\"/></svg>";
pub const HINT_ICON_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\" width=\"24\" height=\"24\" fill=\"none\"><path stroke=\"currentColor\" stroke-linecap=\"round\" stroke-linejoin=\"round\" stroke-width=\"1.5\" d=\"m21 2-1 1M3 2l1 1m17 13-1-1M3 16l1-1m5 3h6m-5 3h4M12 3C8 3 5.952 4.95 6 8c.023 1.487.5 2.5 1.5 3.5S9 13 9 15h6c0-2 .5-2.5 1.5-3.5h0c1-1 1.477-2.013 1.5-3.5.048-3.05-2-5-6-5Z\"/></svg>";
pub const COPY_ICON_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path stroke=\"none\" d=\"M0 0h24v24H0z\" fill=\"none\"/><path d=\"M7 7m0 2.667a2.667 2.667 0 0 1 2.667 -2.667h8.666a2.667 2.667 0 0 1 2.667 2.667v8.666a2.667 2.667 0 0 1 -2.667 2.667h-8.666a2.667 2.667 0 0 1 -2.667 -2.667z\" /><path d=\"M4.012 16.737a2.005 2.005 0 0 1 -1.012 -1.737v-10c0 -1.1 .9 -2 2 -2h10c.75 0 1.158 .385 1.5 1\" /></svg>";
pub const CHEVRON_SVG: []const u8 = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"currentColor\" stroke-linecap=\"round\" stroke-linejoin=\"round\" width=\"24\" height=\"24\" stroke-width=\"2\"><path d=\"M6 9l6 6l6 -6\"></path></svg>";

pub fn htmlEscape(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < value.len) {
        const c = value[i];
        if (c == '&') { try out.appendSlice(allocator, "&amp;"); }
        else if (c == '\\' && i + 1 < value.len && value[i + 1] == '"') { try out.appendSlice(allocator, "&bsol;&quot;"); i += 2; continue; }
        else if (c == '<') { try out.appendSlice(allocator, "&lt;"); }
        else if (c == '>') { try out.appendSlice(allocator, "&gt;"); }
        else { try out.append(allocator, c); }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn htmlAttributeEscape(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of value) {
        if (c == '&') try out.appendSlice(allocator, "&amp;")
        else if (c == '"') try out.appendSlice(allocator, "&quot;")
        else if (c == '\'') try out.appendSlice(allocator, "&#x27;")
        else if (c == '<') try out.appendSlice(allocator, "&lt;")
        else if (c == '>') try out.appendSlice(allocator, "&gt;")
        else try out.append(allocator, c);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn stripHtmlTags(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let in_tag = false;
    for (c of value) {
        if (c == '<') in_tag = true
        else if (c == '>') in_tag = false
        else if (!in_tag) try out.appendByte(c);
    }
    return try out.toOwnedSlice();
}

pub fn stripAnsi(allocator: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < value.len) {
        if (value[i] == 0x1b && i + 1 < value.len && value[i + 1] == '[') {
            i += 2;
            while (i < value.len && !(value[i] >= 0x40 && value[i] <= 0x7e)) i += 1;
            if (i < value.len) i += 1;
            continue;
        }
        try out.appendByte(value[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub struct WordWrapOptions {
    pub width: usize = 80,
    pub indent: []const u8 = "  ",
    pub new_line: []const u8 = "\n",
    pub escape_html: bool = false,
}

pub fn wordWrap(allocator: std.mem.Allocator, value: []const u8, options: WordWrapOptions): ![]u8 {
    if (options.width == 0 || value.len <= options.width) {
        return if (options.escape_html) try htmlEscape(allocator, value) else try unsafe { allocator.dupe(u8, value) };
    }
    let out = OwnedBytes.init(allocator);
    let pos: usize = 0;
    let first = true;
    while (pos < value.len) {
        if (!first) { try out.appendSlice(options.new_line); try out.appendSlice(options.indent); }
        first = false;
        const rem = value.len - pos;
        let take = if (rem > options.width) options.width else rem;
        if (pos + take < value.len) {
            let split = take;
            while (split > 0 && value[pos + split - 1] != ' ' && value[pos + split - 1] != '\t' && value[pos + split - 1] != '\n') split -= 1;
            if (split > 0) take = split;
        }
        let chunk = value[pos .. pos + take];
        if (chunk.len > 0 && chunk[chunk.len - 1] == '\n') chunk = chunk[0 .. chunk.len - 1];
        if (options.escape_html) {
            const esc = try htmlEscape(allocator, chunk);
            defer { unsafe { allocator.free(esc); } }
            try out.appendSlice(esc);
        } else try out.appendSlice(chunk);
        pos += take;
    }
    return try out.toOwnedSlice();
}

pub fn editorUrlTemplate(ide: []const u8): []const u8 {
    if (strEq(ide, "textmate")) return "txmt://open?url=file://%f&line=%l";
    if (strEq(ide, "macvim")) return "mvim://open?url=file://%f&line=%l";
    if (strEq(ide, "emacs")) return "emacs://open?url=file://%f&line=%l";
    if (strEq(ide, "sublime")) return "subl://open?url=file://%f&line=%l";
    if (strEq(ide, "phpstorm")) return "phpstorm://open?file=%f&line=%l";
    if (strEq(ide, "atom")) return "atom://core/open/file?filename=%f&line=%l";
    if (strEq(ide, "vscode")) return "vscode://file/%f:%l";
    return ide;
}

pub fn buildEditorHref(allocator: std.mem.Allocator, ide: []const u8, file_name: []const u8, line_number: usize): ![]u8 {
    const tmpl = editorUrlTemplate(ide);
    let line_buf: [32]u8 = undefined;
    const line_str = std.fmt.bufPrint(&line_buf, "{d}", .{line_number}) catch "1";
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < tmpl.len) {
        if (tmpl[i] == '%' && i + 1 < tmpl.len && tmpl[i + 1] == 'f') { try out.appendSlice(file_name); i += 2; }
        else if (tmpl[i] == '%' && i + 1 < tmpl.len && tmpl[i + 1] == 'l') { try out.appendSlice(line_str); i += 2; }
        else { try out.appendByte(tmpl[i]); i += 1; }
    }
    return try out.toOwnedSlice();
}

pub fn detectLanguage(file_name: []const u8): []const u8 {
    const ext = std.fs.path.extension(file_name);
    if (strEq(ext, ".js") || strEq(ext, ".mjs") || strEq(ext, ".cjs") || strEq(ext, ".jsx")) return "js";
    if (strEq(ext, ".ts") || strEq(ext, ".mts") || strEq(ext, ".cts") || strEq(ext, ".tsx")) return "ts";
    if (strEq(ext, ".json")) return "json";
    if (strEq(ext, ".html") || strEq(ext, ".htm")) return "html";
    if (strEq(ext, ".css")) return "css";
    if (strEq(ext, ".cp") || strEq(ext, ".zig")) return "c";
    if (strEq(ext, ".py")) return "py";
    if (strEq(ext, ".rs")) return "rs";
    if (strEq(ext, ".go")) return "go";
    if (strEq(ext, ".sh")) return "bash";
    if (strEq(ext, ".yaml") || strEq(ext, ".yml")) return "yaml";
    return "plain";
}

pub struct CookiePair { pub name: []const u8, pub value: []const u8 }

pub fn parseCookieHeader(allocator: std.mem.Allocator, raw: []const u8): ![]CookiePair {
    let out: std.ArrayList(CookiePair) = .empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos < raw.len) {
        let end = pos;
        while (end < raw.len && raw[end] != ';') end += 1;
        const part = trim(raw[pos..end]);
        if (eq := std.mem.indexOfScalar(u8, part, '=')) {
            const k = trim(part[0..eq]);
            let v = trim(part[eq + 1 ..]);
            if (v.len >= 2 && v[0] == '"' && v[v.len - 1] == '"') v = v[1 .. v.len - 1];
            if (k.len > 0) try out.append(allocator, CookiePair{ name: k, value: v });
        }
        pos = if (end < raw.len) end + 1 else raw.len;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn relativeFileName(file_path: []const u8, cwd: []const u8): []const u8 {
    if (cwd.len == 0) return file_path;
    if (startsWith(file_path, cwd)) {
        const rest = file_path[cwd.len..];
        return if (rest.len > 0 && rest[0] == '/') rest[1..] else rest;
    }
    return file_path;
}

pub struct BaseComponent {
    pub dev_mode: bool = false,
    pub css_file: ([]const u8)? = null,
    pub script_file: ([]const u8)? = null,
    pub cached_styles: ([]const u8)? = null,
    pub cached_script: ([]const u8)? = null,
    pub owned_styles: bool = false,
    pub owned_script: bool = false,

    pub static fn init(dev_mode: bool): BaseComponent { return BaseComponent{ dev_mode: dev_mode }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_styles) { if (s := _.cached_styles) unsafe { allocator.free(s); } }
        if (_.owned_script) { if (s := _.cached_script) unsafe { allocator.free(s); } }
        _.cached_styles = null; _.cached_script = null; _.owned_styles = false; _.owned_script = false;
    }
    pub fn getStyles(*_, allocator: std.mem.Allocator): !([]const u8)? {
        const path = _.css_file orelse return _.cached_styles;
        if (!_.dev_mode) { if (c := _.cached_styles) return c; }
        if (!exists(path)) return _.cached_styles;
        const dup = try unsafe { allocator.dupe(u8, readFileSync(path)) };
        if (_.owned_styles) { if (old := _.cached_styles) unsafe { allocator.free(old); } }
        _.cached_styles = dup; _.owned_styles = true; return dup;
    }
    pub fn getScript(*_, allocator: std.mem.Allocator): !([]const u8)? {
        const path = _.script_file orelse return _.cached_script;
        if (!_.dev_mode) { if (c := _.cached_script) return c; }
        if (!exists(path)) return _.cached_script;
        const dup = try unsafe { allocator.dupe(u8, readFileSync(path)) };
        if (_.owned_script) { if (old := _.cached_script) unsafe { allocator.free(old); } }
        _.cached_script = dup; _.owned_script = true; return dup;
    }
}

pub struct MetadataRow { pub key: []const u8, pub value: []const u8, pub dump: bool = false }
pub struct MetadataSection {
    pub name: []const u8,
    pub rows: std.ArrayList(MetadataRow) = .empty,
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.rows.deinit(allocator); }
}
pub struct MetadataGroup {
    pub name: []const u8,
    pub sections: std.ArrayList(MetadataSection) = .empty,
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.sections.items.len) _.sections.items[i].deinit(allocator);
        _.sections.deinit(allocator);
    }
}
pub struct Metadata {
    pub groups: std.ArrayList(MetadataGroup) = .empty,
    pub static fn init(): Metadata { return Metadata{ groups: .empty }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.groups.items.len) _.groups.items[i].deinit(allocator);
        _.groups.deinit(allocator);
    }
    pub fn addRow(*_, allocator: std.mem.Allocator, group_name: []const u8, section_name: []const u8, row: MetadataRow): !void {
        let gi: usize = _.groups.items.len;
        for (i of 0.._.groups.items.len) { if (strEq(_.groups.items[i].name, group_name)) { gi = @intCast(i); break; } }
        if (gi == _.groups.items.len) try _.groups.append(allocator, MetadataGroup{ name: group_name, sections: .empty });
        let si: usize = _.groups.items[gi].sections.items.len;
        for (i of 0.._.groups.items[gi].sections.items.len) { if (strEq(_.groups.items[gi].sections.items[i].name, section_name)) { si = @intCast(i); break; } }
        if (si == _.groups.items[gi].sections.items.len) try _.groups.items[gi].sections.append(allocator, MetadataSection{ name: section_name, rows: .empty });
        try _.groups.items[gi].sections.items[si].rows.append(allocator, row);
    }
    pub fn group(*_, allocator: std.mem.Allocator, group_name: []const u8, section_name: []const u8, rows: []const MetadataRow): !void {
        for (r of rows) try _.addRow(allocator, group_name, section_name, r);
    }
    pub fn isEmpty(): bool { return _.groups.items.len == 0; }
}

pub struct RenderProps {
    pub title: []const u8 = "An error has occurred",
    pub ide: []const u8 = "vscode",
    pub cwd: []const u8 = "",
    pub csp_nonce: ([]const u8)? = null,
    pub terminal_width: usize = 80,
    pub display_raw: bool = false,
}

pub fn renderLayoutHTML(allocator: std.mem.Allocator, title: []const u8, body_html: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    const esc_title = try htmlEscape(allocator, title);
    defer { unsafe { allocator.free(esc_title); } }
    try out.appendSlice("<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"UTF-8\" /><meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\" /><title>");
    try out.appendSlice(esc_title);
    try out.appendSlice("</title><!-- STYLES --><!-- GLOBAL SCRIPT --></head><body><div id=\"layout\">");
    try out.appendSlice(body_html);
    try out.appendSlice("</div><!-- SCRIPTS --></body></html>");
    return try out.toOwnedSlice();
}

pub fn renderHeaderHTML(allocator: std.mem.Allocator): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("<header id=\"header\"><div id=\"header-actions\"><div id=\"toggle-theme-container\"><input type=\"checkbox\" id=\"toggle-theme-checkbox\" /><label id=\"toggle-theme-label\" for=\"toggle-theme-checkbox\"><span id=\"light-theme-indicator\" title=\"Light mode\">");
    try out.appendSlice(LIGHT_MODE_SVG);
    try out.appendSlice("</span><span id=\"dark-theme-indicator\" title=\"Dark mode\">");
    try out.appendSlice(DARK_MODE_SVG);
    try out.appendSlice("</span></label></div></div></header>");
    return try out.toOwnedSlice();
}

pub fn buildErrorWithStacktrace(allocator: std.mem.Allocator, err: *const ParsedError, cwd: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice(err.name);
    try out.appendSlice(": ");
    try out.appendSlice(err.message);
    if (hint := err.hint) {
        const clean = try stripHtmlTags(allocator, hint);
        defer { unsafe { allocator.free(clean); } }
        try out.appendSlice("\nHint: ");
        try out.appendSlice(clean);
    }
    if (err.frames.len > 0) {
        try out.appendSlice("\n\nStack trace:");
        let nb: [32]u8 = undefined;
        for (frame of err.frames) {
            const fname = if (f := frame.file_name) relativeFileName(f, cwd) else "<anonymous>";
            try out.appendSlice("\n  at ");
            if (func := frame.function_name) { try out.appendSlice(func); try out.appendByte(' '); }
            try out.appendByte('(');
            try out.appendSlice(fname);
            try out.appendByte(':');
            try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{frame.line_number orelse 0}) catch "0");
            try out.appendByte(':');
            try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{frame.column_number orelse 0}) catch "0");
            try out.appendByte(')');
        }
    }
    return try out.toOwnedSlice();
}

pub fn renderErrorInfoHTML(allocator: std.mem.Allocator, err: *const ParsedError, props: RenderProps): ![]u8 {
    const stack_text = try buildErrorWithStacktrace(allocator, err, props.cwd);
    defer { unsafe { allocator.free(stack_text); } }
    const attr_text = try htmlAttributeEscape(allocator, stack_text);
    defer { unsafe { allocator.free(attr_text); } }
    const esc_name = try htmlEscape(allocator, err.name);
    defer { unsafe { allocator.free(esc_name); } }
    const esc_title = try htmlEscape(allocator, props.title);
    defer { unsafe { allocator.free(esc_title); } }
    const esc_msg = try htmlEscape(allocator, err.message);
    defer { unsafe { allocator.free(esc_msg); } }
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("<section><h4 id=\"error-name\">");
    try out.appendSlice(esc_name);
    try out.appendSlice("</h4><h1 id=\"error-title\">");
    try out.appendSlice(esc_title);
    try out.appendSlice("</h1></section><section><div class=\"card\"><div class=\"card-body\"><h2 id=\"error-message\"><span>");
    try out.appendSlice(ERROR_ICON_SVG);
    try out.appendSlice("</span><span>");
    try out.appendSlice(esc_msg);
    try out.appendSlice("</span><button id=\"copy-error-btn\" data-error-text=\"");
    try out.appendSlice(attr_text);
    try out.appendSlice("\" onclick=\"copyErrorMessage(this)\" title=\"Copy error with stack trace\">");
    try out.appendSlice(COPY_ICON_SVG);
    try out.appendSlice("</button></h2>");
    if (hint := err.hint) {
        try out.appendSlice("<div id=\"error-hint\"><span>");
        try out.appendSlice(HINT_ICON_SVG);
        try out.appendSlice("</span><span>");
        try out.appendSlice(hint);
        try out.appendSlice("</span></div>");
    }
    try out.appendSlice("</div></div></section>");
    return try out.toOwnedSlice();
}

pub fn renderErrorInfoANSI(allocator: std.mem.Allocator, err: *const ParsedError, props: RenderProps): ![]u8 {
    let hdr = OwnedBytes.init(allocator);
    try hdr.appendSlice(err.name);
    try hdr.appendSlice(": ");
    try hdr.appendSlice(err.message);
    const wrapped = try wordWrap(allocator, hdr.items, WordWrapOptions{ width: props.terminal_width });
    defer { unsafe { allocator.free(wrapped); } }
    let out = OwnedBytes.init(allocator);
    try out.appendSlice(ANSI_RED);
    try out.appendSlice("ℹ ");
    try out.appendSlice(wrapped);
    try out.appendSlice(ANSI_RESET);
    if (hint := err.hint) {
        const clean = try stripHtmlTags(allocator, hint);
        defer { unsafe { allocator.free(clean); } }
        const wh = try wordWrap(allocator, clean, WordWrapOptions{ width: props.terminal_width });
        defer { unsafe { allocator.free(wh); } }
        try out.appendSlice("\n\n");
        try out.appendSlice(ANSI_BLUE);
        try out.appendSlice("◉");
        try out.appendSlice(ANSI_RESET);
        try out.appendByte(' ');
        try out.appendSlice(ANSI_DIM);
        try out.appendSlice(ANSI_ITALIC);
        try out.appendSlice(wh);
        try out.appendSlice(ANSI_RESET);
    }
    return try out.toOwnedSlice();
}

pub fn renderStackSourceHTML(allocator: std.mem.Allocator, frame: *const StackFrame): ![]u8 {
    if (frame.frame_type == .native) return try unsafe { allocator.dupe(u8, "") };
    const src = frame.source orelse return try unsafe { allocator.dupe(u8, "") };
    if (src.len == 0) return try unsafe { allocator.dupe(u8, "") };
    const fname = frame.file_name orelse return try unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);
    let nb: [32]u8 = undefined;
    try out.appendSlice("<pre><code class=\"shj-lang-");
    try out.appendSlice(detectLanguage(fname));
    try out.appendSlice("\">");
    if (tl := frame.line_number) {
        for (i of 0..src.len) {
            if (src[i].line_number == tl) {
                try out.appendSlice("<div class=\"highlight-line\" style=\"--highlight-line: ");
                try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{i}) catch "0");
                try out.appendSlice("\"></div>");
                break;
            }
        }
    }
    const start_n = if (src[0].line_number > 0) src[0].line_number - 1 else 0;
    try out.appendSlice("<div class=\"shj-numbers\" style=\"counter-set: line ");
    try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{start_n}) catch "0");
    try out.appendSlice("\">");
    for (i of 0..src.len) { * = i; try out.appendSlice("<div></div>"); }
    try out.appendSlice("</div>");
    for (i of 0..src.len) {
        if (i > 0) try out.appendByte('\n');
        const esc = try htmlEscape(allocator, src[i].chunk);
        defer { unsafe { allocator.free(esc); } }
        try out.appendSlice(esc);
    }
    try out.appendSlice("</code></pre>");
    return try out.toOwnedSlice();
}

pub fn renderStackSourceANSI(allocator: std.mem.Allocator, frame: *const StackFrame): ![]u8 {
    if (frame.frame_type == .native) return try unsafe { allocator.dupe(u8, "") };
    const src = frame.source orelse return try unsafe { allocator.dupe(u8, "") };
    if (src.len == 0 || frame.file_name == null) return try unsafe { allocator.dupe(u8, "") };
    let max_ln: usize = 0;
    for (c of src) { if (c.line_number > max_ln) max_ln = c.line_number; }
    let nb: [32]u8 = undefined;
    const max_s: []const u8 = std.fmt.bufPrint(&nb, "{d}", .{max_ln}) catch "1";
    const cols = max_s.len;
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("\n\n");
    for (i of 0..src.len) {
        if (i > 0) try out.appendByte('\n');
        const ln = src[i].line_number;
        const ln_s = std.fmt.bufPrint(&nb, "{d}", .{ln}) catch "0";
        const pad = if (cols > ln_s.len) cols - ln_s.len else 0;
        const is_target = if (frame.line_number != null) frame.line_number.? == ln else false;
        if (is_target) {
            try out.appendSlice(" ");
            try out.appendSlice(ANSI_BG_RED);
            try out.appendSlice("❯ ");
            for (p of 0..pad) { * = p; try out.appendByte(' '); }
            try out.appendSlice(ln_s);
            try out.appendSlice(" ┃  ");
            const clean = try stripAnsi(allocator, src[i].chunk);
            defer { unsafe { allocator.free(clean); } }
            try out.appendSlice(clean);
            try out.appendSlice(ANSI_RESET);
        } else {
            try out.appendSlice("   ");
            try out.appendSlice(ANSI_DIM);
            for (p of 0..pad) { * = p; try out.appendByte(' '); }
            try out.appendSlice(ln_s);
            try out.appendSlice(" ┃");
            try out.appendSlice(ANSI_RESET);
            try out.appendSlice("  ");
            try out.appendSlice(src[i].chunk);
        }
    }
    try out.appendByte('\n');
    return try out.toOwnedSlice();
}

pub fn getFirstExpandedFrameIndex(frames: []const StackFrame): usize? {
    for (i of 0..frames.len) { if (frames[i].frame_type == .app) return @intCast(i); }
    for (i of 0..frames.len) { if (frames[i].frame_type == .module) return @intCast(i); }
    return null;
}

fn frameTypeName(ft: FrameType?): []const u8 {
    if (t := ft) { return switch (t) { .app => "app", .module => "module", .native => "native" }; }
    return "app";
}

pub fn renderErrorStackHTML(allocator: std.mem.Allocator, err: *const ParsedError, props: RenderProps): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "<section><div class=\"card\"><div class=\"card-heading\"><h3 class=\"card-title\">Stack Trace</h3></div><div class=\"card-body\"><div id=\"stack-frames-wrapper\"><div id=\"stack-frames-formatted\" class=\"visible\"><ul id=\"stack-frames\">");
    const expand_idx = getFirstExpandedFrameIndex(err.frames);
    let nb: [32]u8 = undefined;
    for (i of 0..err.frames.len) {
        const frame = &err.frames[i];
        const is_exp = if (expand_idx != null) expand_idx.? == i else false;
        const has_src = frame.frame_type != .native && frame.source != null;
        const raw_f = frame.file_name orelse "<anonymous>";
        const esc_f = try htmlEscape(allocator, relativeFileName(raw_f, props.cwd));
        defer { unsafe { allocator.free(esc_f); } }
        try out.appendSlice(allocator, "<li class=\"stack-frame stack-frame-");
        try out.appendSlice(allocator, frameTypeName(frame.frame_type));
        if (is_exp) try out.appendSlice(allocator, " expanded");
        try out.appendSlice(allocator, "\"><div class=\"stack-frame-contents\">");
        try out.appendSlice(allocator, if (has_src) "<button class=\"stack-frame-location\"><a" else "<div class=\"stack-frame-location\"><a");
        if (frame.frame_type != .native && props.ide.len > 0) {
            const href = try buildEditorHref(allocator, props.ide, raw_f, frame.line_number orelse 1);
            defer { unsafe { allocator.free(href); } }
            const esc_h = try htmlAttributeEscape(allocator, href);
            defer { unsafe { allocator.free(esc_h); } }
            try out.appendSlice(allocator, " href=\"");
            try out.appendSlice(allocator, esc_h);
            try out.append(allocator, '"');
        }
        try out.appendSlice(allocator, " class=\"stack-frame-filepath\">");
        try out.appendSlice(allocator, esc_f);
        try out.appendSlice(allocator, "</a>");
        if (func := frame.function_name) {
            const esc_fn = try htmlEscape(allocator, func);
            defer { unsafe { allocator.free(esc_fn); } }
            try out.appendSlice(allocator, " <span>in <code>");
            try out.appendSlice(allocator, esc_fn);
            try out.appendSlice(allocator, "</code></span>");
        }
        try out.appendSlice(allocator, " <span>at line <code>");
        try out.appendSlice(allocator, std.fmt.bufPrint(&nb, "{d}", .{frame.line_number orelse 0}) catch "0");
        try out.append(allocator, ':');
        try out.appendSlice(allocator, std.fmt.bufPrint(&nb, "{d}", .{frame.column_number orelse 0}) catch "0");
        try out.appendSlice(allocator, if (has_src) "</code></span></button>" else "</code></span></div>");
        try out.appendSlice(allocator, "<div class=\"stack-frame-extras\">");
        if (frame.frame_type == .app) try out.appendSlice(allocator, "<span class=\"frame-label\">In App</span>");
        if (has_src) { try out.appendSlice(allocator, "<button class=\"stack-frame-toggle-indicator\">"); try out.appendSlice(allocator, CHEVRON_SVG); try out.appendSlice(allocator, "</button>"); }
        try out.appendSlice(allocator, "</div></div><div class=\"stack-frame-source\">");
        const src_html = try renderStackSourceHTML(allocator, frame);
        defer { unsafe { allocator.free(src_html); } }
        try out.appendSlice(allocator, src_html);
        try out.appendSlice(allocator, "</div></li>");
    }
    try out.appendSlice(allocator, "</ul></div><div id=\"stack-frames-raw\"><pre>");
    if (st := err.stack) { const es = try htmlEscape(allocator, st); defer unsafe { allocator.free(es); } try out.appendSlice(allocator, es); }
    try out.appendSlice(allocator, "</pre></div></div></div></div></section>");
    return try out.toOwnedSlice(allocator);
}

pub fn renderErrorStackANSI(allocator: std.mem.Allocator, err: *const ParsedError, props: RenderProps): ![]u8 {
    if (props.display_raw) {
        let ro = OwnedBytes.init(allocator);
        try ro.appendSlice("\n\n");
        try ro.appendSlice(ANSI_RED);
        try ro.appendSlice("[RAW]");
        try ro.appendSlice(ANSI_RESET);
        try ro.appendByte('\n');
        if (st := err.stack) try ro.appendSlice(st);
        return try ro.toOwnedSlice();
    }
    if (err.frames.len == 0) return try unsafe { allocator.dupe(u8, "") };
    const expand_idx = getFirstExpandedFrameIndex(err.frames);
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("\n\n");
    let nb: [32]u8 = undefined;
    for (i of 0..err.frames.len) {
        if (i > 0) try out.appendByte('\n');
        const frame = &err.frames[i];
        const rel = relativeFileName(frame.file_name orelse "<anonymous>", props.cwd);
        const is_exp = if (expand_idx != null) expand_idx.? == i else false;
        if (frame.frame_type == .native && !is_exp) try out.appendSlice(ANSI_DIM);
        try out.appendSlice(" ⁃ ");
        if (func := frame.function_name) { try out.appendSlice("at "); try out.appendSlice(func); try out.appendByte(' '); }
        if (frame.frame_type != .native || is_exp) try out.appendSlice(ANSI_YELLOW);
        try out.appendByte('(');
        try out.appendSlice(rel);
        try out.appendByte(':');
        try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{frame.line_number orelse 0}) catch "0");
        try out.appendByte(':');
        try out.appendSlice(std.fmt.bufPrint(&nb, "{d}", .{frame.column_number orelse 0}) catch "0");
        try out.appendByte(')');
        try out.appendSlice(ANSI_RESET);
        if (is_exp) {
            const snip = try renderStackSourceANSI(allocator, frame);
            defer { unsafe { allocator.free(snip); } }
            try out.appendSlice(snip);
        }
    }
    return try out.toOwnedSlice();
}

pub fn renderErrorCauseHTML(allocator: std.mem.Allocator, err: *const ParsedError): ![]u8 {
    const cause = err.cause orelse return try unsafe { allocator.dupe(u8, "") };
    const esc = try htmlEscape(allocator, cause);
    defer { unsafe { allocator.free(esc); } }
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("<section><div class=\"card\"><div class=\"card-heading\"><h3 class=\"card-title\">Error Cause</h3></div><div class=\"card-body\"><div id=\"error-cause\"><pre>");
    try out.appendSlice(esc);
    try out.appendSlice("</pre></div></div></div></section>");
    return try out.toOwnedSlice();
}

pub fn renderErrorCauseANSI(allocator: std.mem.Allocator, err: *const ParsedError): ![]u8 {
    const cause = err.cause orelse return try unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("\n\n");
    try out.appendSlice(ANSI_RED);
    try out.appendSlice("[CAUSE]");
    try out.appendSlice(ANSI_RESET);
    try out.appendByte('\n');
    try out.appendSlice(cause);
    return try out.toOwnedSlice();
}

pub fn renderErrorMetadataHTML(allocator: std.mem.Allocator, metadata: *const Metadata): ![]u8 {
    if (metadata.isEmpty()) return try unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);
    for (gi of 0..metadata.groups.items.len) {
        if (gi > 0) try out.appendByte('\n');
        const grp = &metadata.groups.items[gi];
        const eg = try htmlEscape(allocator, grp.name);
        defer { unsafe { allocator.free(eg); } }
        try out.appendSlice("<section class=\"metadata-group\"><div class=\"card\"><div class=\"card-heading\"><h3 class=\"card-title\">");
        try out.appendSlice(eg);
        try out.appendSlice("</h3></div><div class=\"card-body\">");
        for (si of 0..grp.sections.items.len) {
            const sec = &grp.sections.items[si];
            const es = try htmlEscape(allocator, sec.name);
            defer { unsafe { allocator.free(es); } }
            try out.appendSlice("<div><h4 class=\"card-subtitle\">");
            try out.appendSlice(es);
            try out.appendSlice("</h4><table class=\"card-table\"><tbody>");
            for (row of sec.rows.items) {
                const ek = try htmlEscape(allocator, row.key);
                defer { unsafe { allocator.free(ek); } }
                const ev = try htmlEscape(allocator, row.value);
                defer { unsafe { allocator.free(ev); } }
                try out.appendSlice("<tr><td class=\"table-key\">");
                try out.appendSlice(ek);
                try out.appendSlice("</td><td class=\"table-value\">");
                if (row.dump) try out.appendSlice("<pre>");
                try out.appendSlice(ev);
                if (row.dump) try out.appendSlice("</pre>");
                try out.appendSlice("</td></tr>");
            }
            try out.appendSlice("</tbody></table></div>");
        }
        try out.appendSlice("</div></div></section>");
    }
    return try out.toOwnedSlice();
}
