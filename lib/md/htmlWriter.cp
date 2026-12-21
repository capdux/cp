// Source: crates.io/pulldown-cmark (https://github.com/pulldown-cmark/pulldown-cmark)
// lib/md/htmlWriter.cp — Streaming pull-parser Event -> HTML renderer (pulldown-cmark/src/html.rs)

import * as std from "std";
import { ManagedVec } from "cap:col";
import * as md_escape from "./escape.cp";
import * as md_strings from "./strings.cp";
import * as md_events from "./events.cp";

const StringWriter = md_escape.StringWriter;
const IoWriter = md_escape.IoWriter;
const FmtWriter = md_escape.FmtWriter;
const WriteStatus = md_escape.WriteStatus;
const CowStr = md_strings.CowStr;
const Event = md_events.Event;
const Tag = md_events.Tag;
const TagEnd = md_events.TagEnd;
const Alignment = md_events.Alignment;
const CodeBlockKind = md_events.CodeBlockKind;
const BlockQuoteKind = md_events.BlockQuoteKind;
const ContainerKind = md_events.ContainerKind;
const LinkType = md_events.LinkType;

/// Feature flag enabling standard HTML push/write convenience entrypoints.
const FEATURE_HTML_WRITER: bool = true;

/// Feature flag enabling GFM alert classes, math spans, and container `<details>` tags.
const FEATURE_HTML_EXTENSIONS: bool = true;

/// Tracks whether the table writer is currently emitting `<thead>` or `<tbody>` cells.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TableState: u8 {
    /// Emitting `<th>` cells inside `<thead>`.
    Head = 0,
    /// Emitting `<td>` cells inside `<tbody>`.
    Body = 1,
}

/// Internal footnote label-to-number assignment entry.
@[derive(Clone, Copy, Debug)]
pub struct FootnoteNumberEntry {
    /// Footnote label identifier.
    pub name: CowStr,
    /// Assigned 1-based footnote display number.
    pub number: usize,
}

/// Event-driven HTML renderer mirroring `pulldown_cmark::html::HtmlWriter`.
///
/// Consumes a slice of `Event`s and writes spec-compliant CommonMark + GFM +
/// extension HTML into a `StringWriter` (or `IoWriter` / `FmtWriter`).
@cfg(FEATURE_HTML_WRITER)
pub struct HtmlWriter {
    /// Input event slice being rendered.
    pub events: []const Event,
    /// Current cursor into `events`.
    pub cursor: usize = 0,
    /// Target string writer.
    pub writer: *StringWriter,
    /// Whether the most recently written byte was `\n`.
    pub end_newline: bool = true,
    /// True while inside a `Tag.MetadataBlock` (suppresses text output).
    pub in_non_writing_block: bool = false,
    /// Current table rendering phase (`Head` vs `Body`).
    pub table_state: TableState = TableState.Head,
    /// Active table column alignments.
    pub table_alignments: []const Alignment = &.{},
    /// Active column index within the current table row.
    pub table_cell_index: usize = 0,
    /// Footnote label-to-number table.
    pub numbers: ManagedVec<FootnoteNumberEntry>,
    /// Allocator used for `numbers`.
    pub allocator: std.mem.Allocator,

    /// Creates a new `HtmlWriter` over `events` targeting `writer`.
    pub static fn init(
        allocator: std.mem.Allocator,
        events: []const Event,
        writer: *StringWriter,
    ): HtmlWriter {
        return HtmlWriter{
            events: events,
            cursor: 0,
            writer: writer,
            end_newline: true,
            in_non_writing_block: false,
            table_state: TableState.Head,
            table_alignments: &.{},
            table_cell_index: 0,
            numbers: ManagedVec<FootnoteNumberEntry>.init(allocator),
            allocator: allocator,
        };
    }

    /// Releases internal state (footnote number map).
    pub fn deinit(*_) {
        _.numbers.deinit();
    }

    /// Pulls the next event from `_.events`, or returns `null` at EOF.
    fn nextEvent(*_): Event? {
        if (_.cursor >= _.events.len) return null;
        const ev = _.events[_.cursor];
        _.cursor += 1;
        return ev;
    }

    /// Writes a newline and marks `end_newline = true`.
    fn writeNewline(*_): WriteStatus {
        _.end_newline = true;
        return _.writer.writeStr("\n");
    }

    /// Writes a raw string slice and updates `end_newline`.
    fn write(*_, s: []const u8): WriteStatus {
        const st = _.writer.writeStr(s);
        if (st != WriteStatus.Ok) return st;
        if (s.len > 0) {
            _.end_newline = s[s.len - 1] == '\n';
        }
        return WriteStatus.Ok;
    }

    /// Looks up or assigns a 1-based display number for footnote `name`.
    fn getOrInsertFootnoteNumber(*_, name: CowStr): usize {
        let i: usize = 0;
        while (i < _.numbers.items.len) {
            if (_.numbers.items[i].name.eql(name)) {
                return _.numbers.items[i].number;
            }
            i += 1;
        }
        const num = _.numbers.items.len + 1;
        _.numbers.push(FootnoteNumberEntry{
            name: name,
            number: num,
        }) catch {};
        return num;
    }

    /// Runs the HTML writer to completion over all remaining events.
    pub fn run(*_): WriteStatus {
        while (ev := _.nextEvent()) {
            switch (ev) {
                .Start => |tag| {
                    const st = _.startTag(tag);
                    if (st != WriteStatus.Ok) return st;
                },
                .End => |tag_end| {
                    const st = _.endTag(tag_end);
                    if (st != WriteStatus.Ok) return st;
                },
                .Text => |text| {
                    if (!_.in_non_writing_block) {
                        const s = text.asStr();
                        const st = md_escape.escapeHtmlBodyText(_.writer, s);
                        if (st != WriteStatus.Ok) return st;
                        if (s.len > 0) {
                            _.end_newline = s[s.len - 1] == '\n';
                        }
                    }
                },
                .Code => |text| {
                    let st = _.write("<code>");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtmlBodyText(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("</code>");
                    if (st != WriteStatus.Ok) return st;
                },
                .InlineMath => |text| {
                    let st = _.write("<span class=\"math math-inline\">");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("</span>");
                    if (st != WriteStatus.Ok) return st;
                },
                .DisplayMath => |text| {
                    let st = _.write("<span class=\"math math-display\">");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("</span>");
                    if (st != WriteStatus.Ok) return st;
                },
                .Html => |html| {
                    const st = _.write(html.asStr());
                    if (st != WriteStatus.Ok) return st;
                },
                .InlineHtml => |html| {
                    const st = _.write(html.asStr());
                    if (st != WriteStatus.Ok) return st;
                },
                .SoftBreak => {
                    const st = _.writeNewline();
                    if (st != WriteStatus.Ok) return st;
                },
                .HardBreak => {
                    const st = _.write("<br />\n");
                    if (st != WriteStatus.Ok) return st;
                },
                .Rule => {
                    const st = if (_.end_newline) _.write("<hr />\n") else _.write("\n<hr />\n");
                    if (st != WriteStatus.Ok) return st;
                },
                .FootnoteReference => |name| {
                    let st = _.write("<sup class=\"footnote-reference\"><a href=\"#");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, name.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("\">");
                    if (st != WriteStatus.Ok) return st;
                    const number = _.getOrInsertFootnoteNumber(name);
                    st = _.writer.writeU64(number as u64);
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("</a></sup>");
                    if (st != WriteStatus.Ok) return st;
                },
                .TaskListMarker => |checked| {
                    const st = if (checked)
                        _.write("<input disabled=\"\" type=\"checkbox\" checked=\"\"/>\n")
                    else
                        _.write("<input disabled=\"\" type=\"checkbox\"/>\n");
                    if (st != WriteStatus.Ok) return st;
                },
            }
        }
        return WriteStatus.Ok;
    }

    /// Writes the opening HTML markup for `tag`.
    fn startTag(*_, tag: Tag): WriteStatus {
        switch (tag) {
            .HtmlBlock => return WriteStatus.Ok,
            .Paragraph => {
                if (_.end_newline) return _.write("<p>");
                return _.write("\n<p>");
            },
            .Heading => |h| {
                let st = if (_.end_newline) _.write("<") else _.write("\n<");
                if (st != WriteStatus.Ok) return st;
                st = _.write(h.level.tagName());
                if (st != WriteStatus.Ok) return st;
                if (id := h.id) {
                    st = _.write(" id=\"");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, id.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("\"");
                    if (st != WriteStatus.Ok) return st;
                }
                if (h.classes.len > 0) {
                    st = _.write(" class=\"");
                    if (st != WriteStatus.Ok) return st;
                    let ci: usize = 0;
                    while (ci < h.classes.len) {
                        if (ci > 0) {
                            st = _.write(" ");
                            if (st != WriteStatus.Ok) return st;
                        }
                        st = md_escape.escapeHtml(_.writer, h.classes[ci].asStr());
                        if (st != WriteStatus.Ok) return st;
                        ci += 1;
                    }
                    st = _.write("\"");
                    if (st != WriteStatus.Ok) return st;
                }
                let ai: usize = 0;
                while (ai < h.attrs.len) {
                    const attr = h.attrs[ai];
                    st = _.write(" ");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, attr.name.asStr());
                    if (st != WriteStatus.Ok) return st;
                    if (val := attr.value) {
                        st = _.write("=\"");
                        if (st != WriteStatus.Ok) return st;
                        st = md_escape.escapeHtml(_.writer, val.asStr());
                        if (st != WriteStatus.Ok) return st;
                        st = _.write("\"");
                        if (st != WriteStatus.Ok) return st;
                    } else {
                        st = _.write("=\"\"");
                        if (st != WriteStatus.Ok) return st;
                    }
                    ai += 1;
                }
                return _.write(">");
            },
            .Table => |alignments| {
                _.table_alignments = alignments;
                return _.write("<table>");
            },
            .TableHead => {
                _.table_state = TableState.Head;
                _.table_cell_index = 0;
                return _.write("<thead><tr>");
            },
            .TableRow => {
                _.table_cell_index = 0;
                return _.write("<tr>");
            },
            .TableCell => {
                let st = if (_.table_state == TableState.Head) _.write("<th") else _.write("<td");
                if (st != WriteStatus.Ok) return st;
                if (_.table_cell_index < _.table_alignments.len) {
                    const align_val = _.table_alignments[_.table_cell_index];
                    if (align_val == Alignment.Left) return _.write(" style=\"text-align: left\">");
                    if (align_val == Alignment.Center) return _.write(" style=\"text-align: center\">");
                    if (align_val == Alignment.Right) return _.write(" style=\"text-align: right\">");
                }
                return _.write(">");
            },
            .BlockQuote => |kind_opt| {
                let st = if (_.end_newline) _.write("<blockquote") else _.write("\n<blockquote");
                if (st != WriteStatus.Ok) return st;
                if (kind := kind_opt) {
                    st = _.write(" class=\"");
                    if (st != WriteStatus.Ok) return st;
                    st = _.write(kind.htmlClass());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("\"");
                    if (st != WriteStatus.Ok) return st;
                }
                return _.write(">\n");
            },
            .CodeBlock => |info| {
                if (!_.end_newline) {
                    const st = _.writeNewline();
                    if (st != WriteStatus.Ok) return st;
                }
                switch (info) {
                    .Indented => return _.write("<pre><code>"),
                    .Fenced => |fence_info| {
                        const raw = fence_info.asStr();
                        const lang = extractFirstWord(raw);
                        if (lang.len == 0) {
                            return _.write("<pre><code>");
                        }
                        let st = _.write("<pre><code class=\"language-");
                        if (st != WriteStatus.Ok) return st;
                        st = md_escape.escapeHtml(_.writer, lang);
                        if (st != WriteStatus.Ok) return st;
                        return _.write("\">");
                    },
                }
            },
            .ContainerBlock => |c| {
                if (!_.end_newline) {
                    const st = _.writeNewline();
                    if (st != WriteStatus.Ok) return st;
                }
                if (c.kind == ContainerKind.Spoiler) {
                    if (c.label.isEmpty()) {
                        return _.write("<details>");
                    }
                    let st = _.write("<details><summary>");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, c.label.asStr());
                    if (st != WriteStatus.Ok) return st;
                    return _.write("</summary>");
                }
                let st = _.write("<div class=\"");
                if (st != WriteStatus.Ok) return st;
                st = md_escape.escapeHtml(_.writer, c.label.asStr());
                if (st != WriteStatus.Ok) return st;
                return _.write("\">");
            },
            .List => |start_opt| {
                if (start := start_opt) {
                    if (start == 1) {
                        return if (_.end_newline) _.write("<ol>\n") else _.write("\n<ol>\n");
                    }
                    let st = if (_.end_newline) _.write("<ol start=\"") else _.write("\n<ol start=\"");
                    if (st != WriteStatus.Ok) return st;
                    st = _.writer.writeU64(start);
                    if (st != WriteStatus.Ok) return st;
                    return _.write("\">\n");
                }
                return if (_.end_newline) _.write("<ul>\n") else _.write("\n<ul>\n");
            },
            .Item => {
                return if (_.end_newline) _.write("<li>") else _.write("\n<li>");
            },
            .DefinitionList => {
                return if (_.end_newline) _.write("<dl>\n") else _.write("\n<dl>\n");
            },
            .DefinitionListTitle => {
                return if (_.end_newline) _.write("<dt>") else _.write("\n<dt>");
            },
            .DefinitionListDefinition => {
                return if (_.end_newline) _.write("<dd>") else _.write("\n<dd>");
            },
            .Subscript => return _.write("<sub>"),
            .Superscript => return _.write("<sup>"),
            .Emphasis => return _.write("<em>"),
            .Strong => return _.write("<strong>"),
            .Strikethrough => return _.write("<del>"),
            .Highlight => return _.write("<mark>"),
            .Link => |link| {
                let st = if (link.link_type == LinkType.Email)
                    _.write("<a href=\"mailto:")
                else
                    _.write("<a href=\"");
                if (st != WriteStatus.Ok) return st;
                st = md_escape.escapeHref(_.writer, link.dest_url.asStr());
                if (st != WriteStatus.Ok) return st;
                if (!link.title.isEmpty()) {
                    st = _.write("\" title=\"");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, link.title.asStr());
                    if (st != WriteStatus.Ok) return st;
                }
                return _.write("\">");
            },
            .Image => |img| {
                let st = _.write("<img src=\"");
                if (st != WriteStatus.Ok) return st;
                st = md_escape.escapeHref(_.writer, img.dest_url.asStr());
                if (st != WriteStatus.Ok) return st;
                st = _.write("\" alt=\"");
                if (st != WriteStatus.Ok) return st;
                st = _.rawText();
                if (st != WriteStatus.Ok) return st;
                if (!img.title.isEmpty()) {
                    st = _.write("\" title=\"");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, img.title.asStr());
                    if (st != WriteStatus.Ok) return st;
                }
                return _.write("\" />");
            },
            .FootnoteDefinition => |name| {
                let st = if (_.end_newline)
                    _.write("<div class=\"footnote-definition\" id=\"")
                else
                    _.write("\n<div class=\"footnote-definition\" id=\"");
                if (st != WriteStatus.Ok) return st;
                st = md_escape.escapeHtml(_.writer, name.asStr());
                if (st != WriteStatus.Ok) return st;
                st = _.write("\"><sup class=\"footnote-definition-label\">");
                if (st != WriteStatus.Ok) return st;
                const number = _.getOrInsertFootnoteNumber(name);
                st = _.writer.writeU64(number as u64);
                if (st != WriteStatus.Ok) return st;
                return _.write("</sup>");
            },
            .MetadataBlock => {
                _.in_non_writing_block = true;
                return WriteStatus.Ok;
            },
        }
    }

    /// Writes the closing HTML markup for `tag`.
    fn endTag(*_, tag: TagEnd): WriteStatus {
        switch (tag) {
            .HtmlBlock => return WriteStatus.Ok,
            .Paragraph => return _.write("</p>\n"),
            .Heading => |level| {
                let st = _.write("</");
                if (st != WriteStatus.Ok) return st;
                st = _.write(level.tagName());
                if (st != WriteStatus.Ok) return st;
                return _.write(">\n");
            },
            .Table => return _.write("</tbody></table>\n"),
            .TableHead => {
                _.table_state = TableState.Body;
                return _.write("</tr></thead><tbody>\n");
            },
            .TableRow => return _.write("</tr>\n"),
            .TableCell => {
                const st = if (_.table_state == TableState.Head) _.write("</th>") else _.write("</td>");
                _.table_cell_index += 1;
                return st;
            },
            .BlockQuote => return _.write("</blockquote>\n"),
            .CodeBlock => return _.write("</code></pre>\n"),
            .ContainerBlock => |kind| {
                if (kind == ContainerKind.Spoiler) return _.write("</details>\n");
                return _.write("</div>\n");
            },
            .List => |ordered| {
                if (ordered) return _.write("</ol>\n");
                return _.write("</ul>\n");
            },
            .Item => return _.write("</li>\n"),
            .DefinitionList => return _.write("</dl>\n"),
            .DefinitionListTitle => return _.write("</dt>\n"),
            .DefinitionListDefinition => return _.write("</dd>\n"),
            .Emphasis => return _.write("</em>"),
            .Superscript => return _.write("</sup>"),
            .Subscript => return _.write("</sub>"),
            .Strong => return _.write("</strong>"),
            .Strikethrough => return _.write("</del>"),
            .Highlight => return _.write("</mark>"),
            .Link => return _.write("</a>"),
            .Image => return WriteStatus.Ok,
            .FootnoteDefinition => return _.write("</div>\n"),
            .MetadataBlock => {
                _.in_non_writing_block = false;
                return WriteStatus.Ok;
            },
        }
    }

    /// Consumes events up to the matching `End` tag, writing attribute-escaped plain text
    /// for image `alt` attributes (mirrors `HtmlWriter::raw_text`).
    fn rawText(*_): WriteStatus {
        let nest: usize = 0;
        while (ev := _.nextEvent()) {
            switch (ev) {
                .Start => {
                    nest += 1;
                },
                .End => {
                    if (nest == 0) break;
                    nest -= 1;
                },
                .Html => {},
                .InlineHtml => |text| {
                    const st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    if (text.len() > 0) {
                        _.end_newline = text.asStr()[text.len() - 1] == '\n';
                    }
                },
                .Code => |text| {
                    const st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    if (text.len() > 0) {
                        _.end_newline = text.asStr()[text.len() - 1] == '\n';
                    }
                },
                .Text => |text| {
                    const st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    if (text.len() > 0) {
                        _.end_newline = text.asStr()[text.len() - 1] == '\n';
                    }
                },
                .InlineMath => |text| {
                    let st = _.write("$");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("$");
                    if (st != WriteStatus.Ok) return st;
                },
                .DisplayMath => |text| {
                    let st = _.write("$$");
                    if (st != WriteStatus.Ok) return st;
                    st = md_escape.escapeHtml(_.writer, text.asStr());
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("$$");
                    if (st != WriteStatus.Ok) return st;
                },
                .SoftBreak, .HardBreak, .Rule => {
                    const st = _.write(" ");
                    if (st != WriteStatus.Ok) return st;
                },
                .FootnoteReference => |name| {
                    const number = _.getOrInsertFootnoteNumber(name);
                    let st = _.write("[");
                    if (st != WriteStatus.Ok) return st;
                    st = _.writer.writeU64(number as u64);
                    if (st != WriteStatus.Ok) return st;
                    st = _.write("]");
                    if (st != WriteStatus.Ok) return st;
                },
                .TaskListMarker => |checked| {
                    const st = if (checked) _.write("[x]") else _.write("[ ]");
                    if (st != WriteStatus.Ok) return st;
                },
            }
        }
        return WriteStatus.Ok;
    }
}

/// Renders an `Event` slice as HTML and appends it to `out` (`pulldown_cmark::html::push_html`).
@cfg(FEATURE_HTML_WRITER)
pub fn pushHtml(allocator: std.mem.Allocator, out: *StringWriter, events: []const Event): WriteStatus {
    let hw = HtmlWriter.init(allocator, events, out);
    defer hw.deinit();
    return hw.run();
}

/// Renders an `Event` slice as HTML into an `IoWriter` (`pulldown_cmark::html::write_html_io`).
@cfg(FEATURE_HTML_WRITER)
pub fn writeHtmlIo(allocator: std.mem.Allocator, out: *IoWriter, events: []const Event): WriteStatus {
    const before = out.inner.len();
    let hw = HtmlWriter.init(allocator, events, &out.inner);
    defer hw.deinit();
    const st = hw.run();
    if (st == WriteStatus.Ok) {
        out.bytes_written += out.inner.len() - before;
    } else {
        out.last_status = st;
    }
    return st;
}

/// Renders an `Event` slice as HTML into a `FmtWriter` (`pulldown_cmark::html::write_html_fmt`).
@cfg(FEATURE_HTML_WRITER)
pub fn writeHtmlFmt(allocator: std.mem.Allocator, out: *FmtWriter, events: []const Event): WriteStatus {
    out.write_calls += 1;
    let hw = HtmlWriter.init(allocator, events, &out.inner);
    defer hw.deinit();
    return hw.run();
}

/// Renders an `Event` slice into a newly allocated HTML byte slice.
@cfg(FEATURE_HTML_EXTENSIONS)
pub fn eventsToHtmlAlloc(allocator: std.mem.Allocator, events: []const Event): ([]u8)! {
    let sw = StringWriter.init(allocator);
    errdefer sw.deinit();
    const st = pushHtml(allocator, &sw, events);
    if (st != WriteStatus.Ok) return error.OutOfMemory;
    return try sw.toOwnedSlice();
}

/// Extracts the first whitespace-delimited token (code language) from a fence info string.
fn extractFirstWord(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ' ' || s[i] == '\t') {
            return s[0..i];
        }
        i += 1;
    }
    return s;
}
