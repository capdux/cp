// packages/lalrpop/src/message_formatter.cp
// Ported from lalrpop@0.23.2 `src/message/{mod,builder,horiz,vert,indent,wrap,text,styled}.rs`
// Complete diagnostic pretty-printer & document layout engine:
// - `AnsiStyle` (Plain, Bold, Red, Yellow, Cyan, Green, Dim)
// - `DocKind` & `DocArena` (`Text`, `Horiz`, `Vert`, `Indent`, `Wrap`, `Styled`)
// - `renderDiagnosticSnippet` rendering rustc/LALRPOP-style error messages with line numbers & carets!

import { LalrpopError, Span, FileText, Diagnostic, Severity, ColorConfig, StringBuf } from "./session.cp";

pub enum AnsiStyle {
    Plain,
    Bold,
    Red,
    Yellow,
    Cyan,
    Green,
    Dim,
}

pub fn ansiPrefix(style: AnsiStyle): []const u8 {
    switch (style) {
        AnsiStyle.Plain => return "",
        AnsiStyle.Bold => return "\x1b[1m",
        AnsiStyle.Red => return "\x1b[1;31m",
        AnsiStyle.Yellow => return "\x1b[1;33m",
        AnsiStyle.Cyan => return "\x1b[1;36m",
        AnsiStyle.Green => return "\x1b[1;32m",
        AnsiStyle.Dim => return "\x1b[2m",
    }
}

pub const ANSI_RESET: []const u8 = "\x1b[0m";

pub enum DocKind {
    Text,
    Horiz,
    Vert,
    Indent,
    Wrap,
    Styled,
}

pub struct DocNode {
    kind: DocKind;
    text: []const u8;
    style: AnsiStyle;
    indent_cols: usize;
    wrap_width: usize;
    children: []usize;
}

/// Arena-allocated pretty-printing document builder mirroring `src/message/`.
pub struct DocBuilder {
    nodes: []DocNode;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!DocBuilder {
        let cap: usize = 32;
        let nodes = unsafe { alloc.alloc(DocNode, cap) } catch return LalrpopError.OutOfMemory;
        return DocBuilder { nodes: nodes, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            unsafe { alloc.free(_.nodes[i].children); }
            i += 1;
        }
        unsafe { alloc.free(_.nodes); }
    }

    fn pushNode(*_, alloc: std.mem.Allocator, node: DocNode): LalrpopError!usize {
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(DocNode, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.nodes[i];
                i += 1;
            }
            unsafe { alloc.free(_.nodes); }
            _.nodes = next;
            _.cap *= 2;
        }
        let id = _.len;
        _.nodes[id] = node;
        _.len += 1;
        return id;
    }

    pub fn text(*_, alloc: std.mem.Allocator, s: []const u8): LalrpopError!usize {
        let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Text,
            text: s,
            style: AnsiStyle.Plain,
            indent_cols: 0,
            wrap_width: 0,
            children: empty,
        });
    }

    pub fn styled(*_, alloc: std.mem.Allocator, style: AnsiStyle, child: usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, 1) } catch return LalrpopError.OutOfMemory;
        kids[0] = child;
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Styled,
            text: "",
            style: style,
            indent_cols: 0,
            wrap_width: 0,
            children: kids,
        });
    }

    pub fn indent(*_, alloc: std.mem.Allocator, cols: usize, child: usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, 1) } catch return LalrpopError.OutOfMemory;
        kids[0] = child;
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Indent,
            text: "",
            style: AnsiStyle.Plain,
            indent_cols: cols,
            wrap_width: 0,
            children: kids,
        });
    }

    pub fn horiz(*_, alloc: std.mem.Allocator, children: []const usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, children.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < children.len) {
            kids[i] = children[i];
            i += 1;
        }
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Horiz,
            text: "",
            style: AnsiStyle.Plain,
            indent_cols: 0,
            wrap_width: 0,
            children: kids,
        });
    }

    pub fn vert(*_, alloc: std.mem.Allocator, children: []const usize): LalrpopError!usize {
        let kids = unsafe { alloc.alloc(usize, children.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < children.len) {
            kids[i] = children[i];
            i += 1;
        }
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Vert,
            text: "",
            style: AnsiStyle.Plain,
            indent_cols: 0,
            wrap_width: 0,
            children: kids,
        });
    }

    pub fn wrap(*_, alloc: std.mem.Allocator, width: usize, text_str: []const u8): LalrpopError!usize {
        let empty = unsafe { alloc.alloc(usize, 0) } catch return LalrpopError.OutOfMemory;
        return try _.pushNode(alloc, DocNode {
            kind: DocKind.Wrap,
            text: text_str,
            style: AnsiStyle.Plain,
            indent_cols: 0,
            wrap_width: width,
            children: empty,
        });
    }

    /// Render a `DocNode` tree into an owned UTF-8 string.
    pub fn render(alloc: std.mem.Allocator, root: usize, use_color: bool): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try _.renderNode(alloc, &sb, root, 0, use_color);
        return try sb.toOwnedSlice(alloc);
    }

    fn renderNode(
        alloc: std.mem.Allocator,
        sb: *StringBuf,
        id: usize,
        cur_indent: usize,
        use_color: bool,
    ): LalrpopError!void {
        if (id >= _.len) return;
        let node = _.nodes[id];
        switch (node.kind) {
            DocKind.Text => {
                try sb.pushStr(alloc, node.text);
            },
            DocKind.Styled => {
                if (use_color) {
                    try sb.pushStr(alloc, ansiPrefix(node.style));
                }
                if (node.children.len > 0) {
                    try _.renderNode(alloc, sb, node.children[0], cur_indent, use_color);
                }
                if (use_color) {
                    try sb.pushStr(alloc, ANSI_RESET);
                }
            },
            DocKind.Indent => {
                let next_ind = cur_indent + node.indent_cols;
                let k: usize = 0;
                while (k < node.indent_cols) {
                    try sb.pushByte(alloc, ' ');
                    k += 1;
                }
                if (node.children.len > 0) {
                    try _.renderNode(alloc, sb, node.children[0], next_ind, use_color);
                }
            },
            DocKind.Horiz => {
                let i: usize = 0;
                while (i < node.children.len) {
                    try _.renderNode(alloc, sb, node.children[i], cur_indent, use_color);
                    i += 1;
                }
            },
            DocKind.Vert => {
                let i: usize = 0;
                while (i < node.children.len) {
                    if (i > 0) {
                        try sb.pushByte(alloc, '\n');
                        let k: usize = 0;
                        while (k < cur_indent) {
                            try sb.pushByte(alloc, ' ');
                            k += 1;
                        }
                    }
                    try _.renderNode(alloc, sb, node.children[i], cur_indent, use_color);
                    i += 1;
                }
            },
            DocKind.Wrap => {
                let width = if (node.wrap_width > 10) node.wrap_width else 80;
                let col: usize = cur_indent;
                let i: usize = 0;
                while (i < node.text.len) {
                    // Find next word boundary
                    while (i < node.text.len && node.text[i] == ' ') {
                        i += 1;
                    }
                    let w_start = i;
                    while (i < node.text.len && node.text[i] != ' ' && node.text[i] != '\n') {
                        i += 1;
                    }
                    let word = node.text[w_start..i];
                    if (word.len > 0) {
                        if (col > cur_indent && col + 1 + word.len > width) {
                            try sb.pushByte(alloc, '\n');
                            let k: usize = 0;
                            while (k < cur_indent) {
                                try sb.pushByte(alloc, ' ');
                                k += 1;
                            }
                            col = cur_indent;
                        } else if (col > cur_indent) {
                            try sb.pushByte(alloc, ' ');
                            col += 1;
                        }
                        try sb.pushStr(alloc, word);
                        col += word.len;
                    }
                    if (i < node.text.len && node.text[i] == '\n') {
                        try sb.pushByte(alloc, '\n');
                        let k: usize = 0;
                        while (k < cur_indent) {
                            try sb.pushByte(alloc, ' ');
                            k += 1;
                        }
                        col = cur_indent;
                        i += 1;
                    }
                }
            },
        }
    }
}

/// Format a LALRPOP diagnostic with source file path, line:col, source line, and caret underline.
pub fn renderDiagnosticSnippet(
    alloc: std.mem.Allocator,
    file: *const FileText,
    diag: Diagnostic,
    use_color: bool,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let sev_label: []const u8 = "error";
    let sev_style = AnsiStyle.Red;
    switch (diag.severity) {
        Severity.Error => {
            sev_label = "error";
            sev_style = AnsiStyle.Red;
        },
        Severity.Warning => {
            sev_label = "warning";
            sev_style = AnsiStyle.Yellow;
        },
        Severity.Note => {
            sev_label = "note";
            sev_style = AnsiStyle.Cyan;
        },
        Severity.Help => {
            sev_label = "help";
            sev_style = AnsiStyle.Green;
        },
    }

    if (use_color) try sb.pushStr(alloc, ansiPrefix(sev_style));
    try sb.pushStr(alloc, sev_label);
    if (use_color) try sb.pushStr(alloc, ANSI_RESET);
    try sb.pushStr(alloc, ": ");
    try sb.pushStr(alloc, diag.heading);
    try sb.pushByte(alloc, '\n');

    let lc = file.lineCol(diag.span.start);
    try sb.pushStr(alloc, "  --> ");
    try sb.pushStr(alloc, file.path);
    try sb.pushByte(alloc, ':');
    try sb.pushUsize(alloc, lc.line);
    try sb.pushByte(alloc, ':');
    try sb.pushUsize(alloc, lc.col);
    try sb.pushByte(alloc, '\n');

    let src_line = file.lineSlice(diag.span.start);
    try sb.pushStr(alloc, "   |\n");
    try sb.pushUsize(alloc, lc.line);
    try sb.pushStr(alloc, " | ");
    try sb.pushStr(alloc, src_line);
    try sb.pushByte(alloc, '\n');

    try sb.pushStr(alloc, "   | ");
    let pad = if (lc.col > 0) (lc.col - 1) else 0;
    let i: usize = 0;
    while (i < pad) {
        try sb.pushByte(alloc, ' ');
        i += 1;
    }
    let caret_len = if (diag.span.len() > 0) diag.span.len() else 1;
    if (caret_len > 64) caret_len = 64;
    i = 0;
    while (i < caret_len) {
        try sb.pushByte(alloc, '^');
        i += 1;
    }
    if (diag.detail.len > 0) {
        try sb.pushByte(alloc, ' ');
        try sb.pushStr(alloc, diag.detail);
    }
    try sb.pushByte(alloc, '\n');
    return try sb.toOwnedSlice(alloc);
}
