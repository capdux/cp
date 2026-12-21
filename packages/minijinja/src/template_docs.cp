// Template documentation comment extractor and Markdown generator for MiniJinja.
// Parses Jinja2 comment annotations (`{# @param name: type - desc #}`, `{# @block name - desc #}`,
// `{# @summary ... #}`) and combines them with AST metadata into structured `TemplateDoc`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import { isSpace } from "cap:ascii";
import { startsWith } from "./utils.cp";
import { SyntaxConfig, startsWithAt } from "./syntax.cp";

/// Documented parameter entry extracted from `{# @param name: type - description #}`.
pub struct ParamDoc {
    name: []u8,
    type_hint: []u8,
    description: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.type_hint); }
        unsafe { alloc.free(_.description); }
    }
}

/// Documented block entry extracted from `{# @block name - description #}`.
pub struct BlockDoc {
    name: []u8,
    description: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.description); }
    }
}

/// Structured documentation extracted from a MiniJinja template's comment annotations.
pub struct TemplateDoc {
    name: []u8,
    summary: []u8,
    params: std.ArrayListUnmanaged(ParamDoc) = .empty,
    blocks: std.ArrayListUnmanaged(BlockDoc) = .empty,

    pub static fn init(alloc: std.mem.Allocator, tpl_name: []const u8): TemplateDoc! {
        return TemplateDoc{
            name: unsafe { alloc.dupe(u8, tpl_name) }?,
            summary: unsafe { alloc.dupe(u8, "") }?,
            params: .empty,
            blocks: .empty,
        };
    }

    /// Formats this `TemplateDoc` as a clean Markdown reference section.
    pub fn toMarkdownAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);

        out.appendSlice("## `")?;
        out.appendSlice(_.name)?;
        out.appendSlice("`\n\n")?;
        if (_.summary.len > 0) {
            out.appendSlice(_.summary)?;
            out.appendSlice("\n\n")?;
        }
        if (_.params.items.len > 0) {
            out.appendSlice("### Parameters\n\n")?;
            let i: usize = 0;
            while (i < _.params.items.len) : (i += 1) {
                const p = _.params.items[i];
                out.appendSlice("- `")?;
                out.appendSlice(p.name)?;
                out.appendByte('`')?;
                if (p.type_hint.len > 0) {
                    out.appendSlice(" (`")?;
                    out.appendSlice(p.type_hint)?;
                    out.appendSlice("`)")?;
                }
                if (p.description.len > 0) {
                    out.appendSlice(": ")?;
                    out.appendSlice(p.description)?;
                }
                out.appendByte('\n')?;
            }
            out.appendByte('\n')?;
        }
        if (_.blocks.items.len > 0) {
            out.appendSlice("### Blocks\n\n")?;
            let i: usize = 0;
            while (i < _.blocks.items.len) : (i += 1) {
                const b = _.blocks.items[i];
                out.appendSlice("- `")?;
                out.appendSlice(b.name)?;
                out.appendByte('`')?;
                if (b.description.len > 0) {
                    out.appendSlice(": ")?;
                    out.appendSlice(b.description)?;
                }
                out.appendByte('\n')?;
            }
        }
        return out.toOwnedSlice();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.summary); }
        let i: usize = 0;
        while (i < _.params.items.len) : (i += 1) _.params.items[i].deinit(alloc);
        _.params.deinit(alloc);
        let j: usize = 0;
        while (j < _.blocks.items.len) : (j += 1) _.blocks.items[j].deinit(alloc);
        _.blocks.deinit(alloc);
    }
}

/// Extracts `@summary`, `@param`, and `@block` doc annotations from template comments.
pub fn extractTemplateDoc(
    alloc: std.mem.Allocator,
    tpl_name: []const u8,
    source: []const u8,
    syntax: SyntaxConfig,
): TemplateDoc! {
    let doc = TemplateDoc.init(alloc, tpl_name)?;
    errdefer doc.deinit(alloc);

    let pos: usize = 0;
    while (pos < source.len) {
        if (!startsWithAt(source, pos, syntax.comment_start)) {
            pos += 1;
            continue;
        }
        pos += syntax.comment_start.len;
        const body_start = pos;
        while (pos < source.len && !startsWithAt(source, pos, syntax.comment_end)) : (pos += 1) {}
        const comment_body = source[body_start..pos];
        if (pos < source.len) pos += syntax.comment_end.len;

        // Parse each line inside the comment block
        let lpos: usize = 0;
        while (lpos < comment_body.len) {
            let lend = lpos;
            while (lend < comment_body.len && comment_body[lend] != '\n') : (lend += 1) {}
            const line = trimWs(comment_body[lpos..lend]);
            if (startsWith(line, "@summary ")) {
                const text = trimWs(line[9..]);
                unsafe { alloc.free(doc.summary); }
                doc.summary = unsafe { alloc.dupe(u8, text) }?;
            } else if (startsWith(line, "@param ")) {
                parseParamLine(alloc, trimWs(line[7..]), *doc)?;
            } else if (startsWith(line, "@block ")) {
                parseBlockLine(alloc, trimWs(line[7..]), *doc)?;
            }
            if (lend >= comment_body.len) break;
            lpos = lend + 1;
        }
    }
    return doc;
}

fn trimWs(s: []const u8): []const u8 {
    let a: usize = 0;
    let b = s.len;
    while (a < b && isSpace(s[a])) : (a += 1) {}
    while (b > a && isSpace(s[b - 1])) : (b -= 1) {}
    return s[a..b];
}

fn parseParamLine(alloc: std.mem.Allocator, rest: []const u8, doc: *TemplateDoc)! {
    // Format: `name: type - description` or `name - description`
    let name_end: usize = 0;
    while (name_end < rest.len && !isSpace(rest[name_end]) && rest[name_end] != ':') : (name_end += 1) {}
    const pname = rest[0..name_end];
    if (pname.len == 0) return;

    let cursor = trimWs(rest[name_end..]);
    let type_hint: []const u8 = "";
    if (cursor.len > 0 && cursor[0] == ':') {
        cursor = trimWs(cursor[1..]);
        let t_end: usize = 0;
        while (t_end < cursor.len && cursor[t_end] != '-') : (t_end += 1) {}
        type_hint = trimWs(cursor[0..t_end]);
        cursor = trimWs(cursor[t_end..]);
    }
    let desc: []const u8 = "";
    if (cursor.len > 0 && cursor[0] == '-') {
        desc = trimWs(cursor[1..]);
    } else if (cursor.len > 0) {
        desc = cursor;
    }

    doc.params.append(alloc, ParamDoc{
        name: unsafe { alloc.dupe(u8, pname) }?,
        type_hint: unsafe { alloc.dupe(u8, type_hint) }?,
        description: unsafe { alloc.dupe(u8, desc) }?,
    })?;
}

fn parseBlockLine(alloc: std.mem.Allocator, rest: []const u8, doc: *TemplateDoc)! {
    let name_end: usize = 0;
    while (name_end < rest.len && !isSpace(rest[name_end]) && rest[name_end] != '-') : (name_end += 1) {}
    const bname = rest[0..name_end];
    if (bname.len == 0) return;
    let cursor = trimWs(rest[name_end..]);
    if (cursor.len > 0 && cursor[0] == '-') {
        cursor = trimWs(cursor[1..]);
    }
    doc.blocks.append(alloc, BlockDoc{
        name: unsafe { alloc.dupe(u8, bname) }?,
        description: unsafe { alloc.dupe(u8, cursor) }?,
    })?;
}
