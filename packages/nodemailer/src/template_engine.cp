// packages/nodemailer/src/template_engine.cp
// Mustache-style email template renderer & batch mail-merge engine
// (`{{var}}` HTML-escaped, `{{{var}}}` raw, `{{#if key}}...{{/if}}` blocks).

import { trim } from "cap:ascii";

const std = @import("std");

pub const TemplateVar = struct {
    key: []const u8,
    value: []const u8,
};

pub fn escapeHtmlText(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of input) {
        if (c == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (c == '"') {
            try out.appendSlice(alloc, "&quot;");
        } else if (c == '\'') {
            try out.appendSlice(alloc, "&#39;");
        } else {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn lookupVar(vars: []const TemplateVar, key: []const u8): ([]const u8)? {
    for (v of vars) {
        if (std.mem.eql(u8, v.key, key)) return v.value;
    }
    return null;
}

fn isTruthy(val: ([]const u8)?): bool {
    const v = val orelse return false;
    if (v.len == 0) return false;
    if (std.ascii.eqlIgnoreCase(v, "false") or std.mem.eql(u8, v, "0")) return false;
    return true;
}

/// Render an email template supporting `{{key}}` (escaped if `escape_html`),
/// `{{{key}}}` (raw), and `{{#if key}}...{{/if}}` conditional sections.
pub fn renderEmailTemplate(
    alloc: std.mem.Allocator,
    tmpl: []const u8,
    vars: []const TemplateVar,
    escape_html: bool,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < tmpl.len) {
        // Check triple-brace raw interpolation {{{key}}}
        if (i + 3 <= tmpl.len and std.mem.eql(u8, tmpl[i .. i + 3], "{{{")) {
            if (close := std.mem.indexOfPos(u8, tmpl, i + 3, "}}}")) {
                const key = trim(tmpl[i + 3 .. close]);
                if (val := lookupVar(vars, key)) {
                    try out.appendSlice(alloc, val);
                }
                i = close + 3;
                continue;
            }
        }
        // Check double-brace tag {{...}}
        if (i + 2 <= tmpl.len and tmpl[i] == '{' and tmpl[i + 1] == '{') {
            if (close := std.mem.indexOfPos(u8, tmpl, i + 2, "}}")) {
                const tag = trim(tmpl[i + 2 .. close]);
                if (std.mem.startsWith(u8, tag, "#if ")) {
                    const cond_key = trim(tag["#if ".len..]);
                    const end_marker = "{{/if}}";
                    if (end_pos := std.mem.indexOfPos(u8, tmpl, close + 2, end_marker)) {
                        if (isTruthy(lookupVar(vars, cond_key))) {
                            const inner = try renderEmailTemplate(alloc, tmpl[close + 2 .. end_pos], vars, escape_html);
                            defer { unsafe { alloc.free(inner); } }
                            try out.appendSlice(alloc, inner);
                        }
                        i = end_pos + end_marker.len;
                        continue;
                    }
                } else if (std.mem.startsWith(u8, tag, "#unless ")) {
                    const cond_key = trim(tag["#unless ".len..]);
                    const end_marker = "{{/unless}}";
                    if (end_pos := std.mem.indexOfPos(u8, tmpl, close + 2, end_marker)) {
                        if (!isTruthy(lookupVar(vars, cond_key))) {
                            const inner = try renderEmailTemplate(alloc, tmpl[close + 2 .. end_pos], vars, escape_html);
                            defer { unsafe { alloc.free(inner); } }
                            try out.appendSlice(alloc, inner);
                        }
                        i = end_pos + end_marker.len;
                        continue;
                    }
                } else {
                    if (val := lookupVar(vars, tag)) {
                        if (escape_html) {
                            const esc = try escapeHtmlText(alloc, val);
                            defer { unsafe { alloc.free(esc); } }
                            try out.appendSlice(alloc, esc);
                        } else {
                            try out.appendSlice(alloc, val);
                        }
                    }
                }
                i = close + 2;
                continue;
            }
        }
        try out.append(alloc, tmpl[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub const RenderedEmail = struct {
    recipient: []u8,
    subject: []u8,
    text_body: []u8,
    html_body: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.recipient); }
        unsafe { alloc.free(_.subject); }
        unsafe { alloc.free(_.text_body); }
        unsafe { alloc.free(_.html_body); }
    }
};

pub struct EmailTemplate {
    alloc: std.mem.Allocator,
    subject_tmpl: []u8,
    text_tmpl: []u8,
    html_tmpl: []u8,

    pub static fn init(alloc: std.mem.Allocator, subject: []const u8, text: []const u8, html: []const u8): !EmailTemplate {
        const s = try unsafe { alloc.dupe(u8, subject) };
        errdefer { unsafe { alloc.free(s); } }
        const t = try unsafe { alloc.dupe(u8, text) };
        errdefer { unsafe { alloc.free(t); } }
        const h = try unsafe { alloc.dupe(u8, html) };
        return .{
            alloc: alloc,
            subject_tmpl: s,
            text_tmpl: t,
            html_tmpl: h,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.subject_tmpl); }
        unsafe { _.alloc.free(_.text_tmpl); }
        unsafe { _.alloc.free(_.html_tmpl); }
    }

    pub fn renderFor(recipient: []const u8, vars: []const TemplateVar): !RenderedEmail {
        const r = try unsafe { _.alloc.dupe(u8, recipient) };
        errdefer { unsafe { _.alloc.free(r); } }
        const sub = try renderEmailTemplate(_.alloc, _.subject_tmpl, vars, false);
        errdefer { unsafe { _.alloc.free(sub); } }
        const txt = try renderEmailTemplate(_.alloc, _.text_tmpl, vars, false);
        errdefer { unsafe { _.alloc.free(txt); } }
        const htm = try renderEmailTemplate(_.alloc, _.html_tmpl, vars, true);

        return .{
            recipient: r,
            subject: sub,
            text_body: txt,
            html_body: htm,
        };
    }
}
