// YAML 1.2 lexical scanner, escape decoder, and scalar readers, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { Mark, YAMLException } from "./mark.cp";
import { YAMLNode, Kind, newScalar } from "./ast.cp";
import { SchemaKind } from "./types.cp";

pub const CONTEXT_FLOW_IN: u8 = 1;
pub const CONTEXT_FLOW_OUT: u8 = 2;
pub const CONTEXT_BLOCK_IN: u8 = 3;
pub const CONTEXT_BLOCK_OUT: u8 = 4;

pub const CHOMPING_CLIP: u8 = 1;
pub const CHOMPING_STRIP: u8 = 2;
pub const CHOMPING_KEEP: u8 = 3;

pub fn isEol(c: u8): bool {
    return c == 0x0A || c == 0x0D;
}

pub fn isWs(c: u8): bool {
    return c == 0x09 || c == 0x20;
}

pub fn isWsOrEol(c: u8): bool {
    return c == 0x09 || c == 0x20 || c == 0x0A || c == 0x0D;
}

pub fn isFlowIndicator(c: u8): bool {
    return c == 0x2C || c == 0x5B || c == 0x5D || c == 0x7B || c == 0x7D;
}

pub fn fromHexCode(c: u8): i32 {
    if (c >= '0' && c <= '9') return i32(c - '0');
    if (c >= 'A' && c <= 'F') return i32(c - 'A' + 10);
    if (c >= 'a' && c <= 'f') return i32(c - 'a' + 10);
    return -1;
}

pub fn escapedHexLen(c: u8): usize {
    if (c == 'x') return 2;
    if (c == 'u') return 4;
    if (c == 'U') return 8;
    return 0;
}

pub fn simpleEscapeCode(c: u8): u21? {
    return switch (c) {
        '0' => 0x00,
        'a' => 0x07,
        'b' => 0x08,
        't', 0x09 => 0x09,
        'n' => 0x0A,
        'v' => 0x0B,
        'f' => 0x0C,
        'r' => 0x0D,
        'e' => 0x1B,
        ' ' => 0x20,
        '"' => 0x22,
        '/' => 0x2F,
        '\\' => 0x5C,
        'N' => 0x85,
        '_' => 0xA0,
        'L' => 0x2028,
        'P' => 0x2029,
        else => null,
    };
}

pub fn appendUtf8Codepoint(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), cp: u21): !void {
    let tmp: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &tmp) catch {
        try buf.append(allocator, '?');
        return;
    };
    try buf.appendSlice(allocator, tmp[0..n]);
}

pub struct LoadOptions {
    filename: []const u8,
    schema: SchemaKind,
    strict: bool,
    legacy: bool,

    pub static fn defaults(): LoadOptions {
        return LoadOptions{
            filename: "",
            schema: .DEFAULT_SAFE,
            strict: false,
            legacy: false,
        };
    }
}

pub struct TagPrefixEntry {
    handle: []const u8,
    prefix: []const u8,
}

pub class LoaderState {
    allocator: std.mem.Allocator,
    input: []const u8,
    filename: []const u8,
    schema: SchemaKind,
    strict: bool,
    legacy: bool,
    length: usize,
    position: usize,
    line: usize,
    line_start: usize,
    line_indent: i64,
    version: ([]const u8)?,
    check_line_breaks: bool,
    tag_map: std.ArrayList(TagPrefixEntry),
    anchor_map: std.StringHashMap(*YAMLNode),
    errors: std.ArrayList(YAMLException),

    pub static fn init(allocator: std.mem.Allocator, input: []const u8, opts: LoadOptions): LoaderState {
        return LoaderState{
            allocator: allocator,
            input: input,
            filename: opts.filename,
            schema: opts.schema,
            strict: opts.strict,
            legacy: opts.legacy,
            length: input.len,
            position: 0,
            line: 0,
            line_start: 0,
            line_indent: 0,
            version: null,
            check_line_breaks: true,
            tag_map: std.ArrayList(TagPrefixEntry).empty,
            anchor_map: std.StringHashMap(*YAMLNode).init(allocator),
            errors: std.ArrayList(YAMLException).empty,
        };
    }

    pub fn deinit(*_) {
        _.tag_map.deinit(_.allocator);
        _.anchor_map.deinit();
        _.errors.deinit(_.allocator);
    }

    pub fn peek(offset: usize): u8 {
        const idx = _.position + offset;
        if (idx >= _.length) return 0;
        return _.input[idx];
    }

    pub fn current(): u8 {
        if (_.position >= _.length) return 0;
        return _.input[_.position];
    }

    pub fn makeMark(): Mark {
        const col = if (_.position >= _.line_start) (_.position - _.line_start) else 0;
        return Mark.init(_.filename, _.input, _.position, _.line, col);
    }

    pub fn recordError(*_, reason: []const u8, is_warning: bool): !void {
        try _.errors.append(_.allocator, YAMLException.init(reason, _.makeMark(), is_warning));
    }

    pub fn readLineBreak(*_) {
        const ch = _.current();
        if (ch == '\r') {
            _.position += 1;
            if (_.current() == '\n') _.position += 1;
            _.line += 1;
            _.line_start = _.position;
        } else if (ch == '\n') {
            _.position += 1;
            _.line += 1;
            _.line_start = _.position;
        }
    }

    pub fn skipSeparationSpace(*_, allow_comments: bool, check_indent: i64): !usize {
        let line_breaks: usize = 0;
        let ch = _.current();
        while (ch != 0) {
            while (isWs(ch)) {
                _.position += 1;
                ch = _.current();
            }
            if (allow_comments && ch == '#') {
                while (ch != 0 && !isEol(ch)) {
                    _.position += 1;
                    ch = _.current();
                }
            }
            if (isEol(ch)) {
                _.readLineBreak();
                ch = _.current();
                line_breaks += 1;
                _.line_indent = 0;
                while (ch == ' ') {
                    _.line_indent += 1;
                    _.position += 1;
                    ch = _.current();
                }
                if (_.line_indent < check_indent && ch != 0 && !isEol(ch) && ch != '#') {
                    // Caller checks line_indent
                }
            } else {
                break;
            }
        }
        return line_breaks;
    }

    pub fn testDocumentSeparator(): bool {
        let pos = _.position;
        if (pos + 3 > _.length) return false;
        const c0 = _.input[pos];
        if ((c0 == '-' || c0 == '.') && _.input[pos + 1] == c0 && _.input[pos + 2] == c0) {
            if (pos + 3 == _.length) return true;
            return isWsOrEol(_.input[pos + 3]);
        }
        return false;
    }

    pub fn isDocumentStart(): bool {
        return _.position + 3 <= _.length &&
            _.input[_.position] == '-' && _.input[_.position + 1] == '-' && _.input[_.position + 2] == '-' &&
            (_.position + 3 == _.length || isWsOrEol(_.input[_.position + 3]));
    }

    pub fn isDocumentEnd(): bool {
        return _.position + 3 <= _.length &&
            _.input[_.position] == '.' && _.input[_.position + 1] == '.' && _.input[_.position + 2] == '.' &&
            (_.position + 3 == _.length || isWsOrEol(_.input[_.position + 3]));
    }

    pub fn writeFoldedLines(buf: *std.ArrayList(u8), count: usize): !void {
        if (count == 1) {
            try buf.append(_.allocator, ' ');
        } else if (count > 1) {
            for (k of 0..(count - 1)) {
                * = k;
                try buf.append(_.allocator, '\n');
            }
        }
    }

    pub fn readPlainScalar(*_, node_indent: i64, within_flow_collection: bool): !((*YAMLNode)?) {
        const start_pos = _.position;
        let ch = _.current();
        if (ch == 0 || isWsOrEol(ch) || isFlowIndicator(ch) ||
            ch == '#' || ch == '&' || ch == '*' || ch == '!' || ch == '|' ||
            ch == '>' || ch == '\'' || ch == '"' || ch == '%' || ch == '@' || ch == '`')
        {
            return null;
        }
        if (ch == '?' || ch == '-') {
            const nxt = _.peek(1);
            if (nxt == 0 || isWsOrEol(nxt) || (within_flow_collection && isFlowIndicator(nxt))) {
                return null;
            }
        }
        if (ch == ':') {
            const nxt = _.peek(1);
            if (nxt == 0 || isWsOrEol(nxt) || (within_flow_collection && isFlowIndicator(nxt))) {
                return null;
            }
        }

        let out = std.ArrayList(u8).empty;
        defer out.deinit(_.allocator);

        let capture_start = _.position;
        let capture_end = _.position;
        let has_pending_content = false;
        let following: usize = 0;

        while (ch != 0) {
            if (ch == ':') {
                const nxt = _.peek(1);
                if (nxt == 0 || isWsOrEol(nxt) || (within_flow_collection && isFlowIndicator(nxt))) {
                    break;
                }
            } else if (ch == '#') {
                if (_.position > start_pos && isWsOrEol(_.input[_.position - 1])) {
                    break;
                }
            } else if ((_.position == _.line_start && _.testDocumentSeparator()) || (within_flow_collection && isFlowIndicator(ch))) {
                break;
            } else if (isEol(ch)) {
                const save_pos = _.position;
                const save_line = _.line;
                const save_line_start = _.line_start;
                const save_indent = _.line_indent;

                const breaks = try _.skipSeparationSpace(false, -1);
                if (_.line_indent >= node_indent && _.current() != 0 && !_.testDocumentSeparator()) {
                    const nxt_ch = _.current();
                    if (nxt_ch == '#' || (within_flow_collection && isFlowIndicator(nxt_ch))) {
                        _.position = save_pos;
                        _.line = save_line;
                        _.line_start = save_line_start;
                        _.line_indent = save_indent;
                        break;
                    }
                    if (has_pending_content) {
                        try out.appendSlice(_.allocator, _.input[capture_start..capture_end]);
                        has_pending_content = false;
                    }
                    try _.writeFoldedLines(&out, breaks);
                    capture_start = _.position;
                    capture_end = _.position;
                    ch = _.current();
                    continue;
                } else {
                    _.position = save_pos;
                    _.line = save_line;
                    _.line_start = save_line_start;
                    _.line_indent = save_indent;
                    break;
                }
            }

            if (!isWs(ch)) {
                if (following > 0) {
                    if (has_pending_content) {
                        try out.appendSlice(_.allocator, _.input[capture_start..capture_end]);
                    }
                    capture_start = _.position - following;
                    following = 0;
                }
                _.position += 1;
                capture_end = _.position;
                has_pending_content = true;
            } else {
                _.position += 1;
                following += 1;
            }
            ch = _.current();
        }

        if (has_pending_content) {
            try out.appendSlice(_.allocator, _.input[capture_start..capture_end]);
        }

        if (capture_end == start_pos && out.items.len == 0) {
            _.position = start_pos;
            return null;
        }
        // Rewind trailing whitespace
        _.position = capture_end;

        let node = try newScalar(_.allocator, out.items);
        node.start_position = i64(start_pos);
        node.end_position = i64(capture_end);
        node.raw_value = _.input[start_pos..capture_end];
        node.plain_scalar = true;
        return node;
    }

    pub fn readSingleQuotedScalar(*_, node_indent: i64): !((*YAMLNode)?) {
        if (_.current() != '\'') return null;
        const start_pos = _.position;
        _.position += 1;

        let out = std.ArrayList(u8).empty;
        defer out.deinit(_.allocator);

        let capture_start = _.position;
        let ch = _.current();
        while (ch != 0) {
            if (ch == '\'') {
                try out.appendSlice(_.allocator, _.input[capture_start.._.position]);
                _.position += 1;
                if (_.current() == '\'') {
                    try out.append(_.allocator, '\'');
                    _.position += 1;
                    capture_start = _.position;
                    ch = _.current();
                    continue;
                }
                let node = try newScalar(_.allocator, out.items);
                node.start_position = i64(start_pos);
                node.end_position = i64(_.position);
                node.raw_value = _.input[start_pos.._.position];
                node.single_quoted = true;
                node.plain_scalar = false;
                return node;
            } else if (isEol(ch)) {
                let trim_end = _.position;
                while (trim_end > capture_start && isWs(_.input[trim_end - 1])) : (trim_end -= 1) {}
                try out.appendSlice(_.allocator, _.input[capture_start..trim_end]);
                const breaks = try _.skipSeparationSpace(false, node_indent);
                try _.writeFoldedLines(&out, breaks);
                capture_start = _.position;
                ch = _.current();
                continue;
            }
            _.position += 1;
            ch = _.current();
        }

        try _.recordError("unexpected end of the stream within a single quoted scalar", false);
        let node = try newScalar(_.allocator, out.items);
        node.start_position = i64(start_pos);
        node.end_position = i64(_.position);
        node.raw_value = _.input[start_pos.._.position];
        node.single_quoted = true;
        node.plain_scalar = false;
        return node;
    }

    pub fn readDoubleQuotedScalar(*_, node_indent: i64): !((*YAMLNode)?) {
        if (_.current() != '"') return null;
        const start_pos = _.position;
        _.position += 1;

        let out = std.ArrayList(u8).empty;
        defer out.deinit(_.allocator);

        let capture_start = _.position;
        let ch = _.current();
        while (ch != 0) {
            if (ch == '"') {
                try out.appendSlice(_.allocator, _.input[capture_start.._.position]);
                _.position += 1;
                let node = try newScalar(_.allocator, out.items);
                node.start_position = i64(start_pos);
                node.end_position = i64(_.position);
                node.raw_value = _.input[start_pos.._.position];
                node.double_quoted = true;
                node.plain_scalar = false;
                return node;
            } else if (ch == '\\') {
                try out.appendSlice(_.allocator, _.input[capture_start.._.position]);
                _.position += 1;
                const esc = _.current();
                if (isEol(esc)) {
                    * = try _.skipSeparationSpace(false, node_indent);
                } else if (cp := simpleEscapeCode(esc)) {
                    try appendUtf8Codepoint(_.allocator, &out, cp);
                    _.position += 1;
                } else {
                    const hex_len = escapedHexLen(esc);
                    if (hex_len > 0) {
                        _.position += 1;
                        let code: u32 = 0;
                        let ok = true;
                        for (k of 0..hex_len) {
                            * = k;
                            const d = fromHexCode(_.current());
                            if (d < 0) {
                                ok = false;
                                break;
                            }
                            code = (code << 4) | u32(d);
                            _.position += 1;
                        }
                        if (ok && code <= 0x10FFFF) {
                            try appendUtf8Codepoint(_.allocator, &out, u21(code));
                        } else {
                            try _.recordError("expected hexadecimal character in escape sequence", false);
                        }
                    } else {
                        try _.recordError("unknown escape sequence", false);
                        if (esc != 0) {
                            try out.append(_.allocator, esc);
                            _.position += 1;
                        }
                    }
                }
                capture_start = _.position;
                ch = _.current();
                continue;
            } else if (isEol(ch)) {
                let trim_end = _.position;
                while (trim_end > capture_start && isWs(_.input[trim_end - 1])) : (trim_end -= 1) {}
                try out.appendSlice(_.allocator, _.input[capture_start..trim_end]);
                const breaks = try _.skipSeparationSpace(false, node_indent);
                try _.writeFoldedLines(&out, breaks);
                capture_start = _.position;
                ch = _.current();
                continue;
            }
            _.position += 1;
            ch = _.current();
        }

        try _.recordError("unexpected end of the stream within a double quoted scalar", false);
        let node = try newScalar(_.allocator, out.items);
        node.start_position = i64(start_pos);
        node.end_position = i64(_.position);
        node.raw_value = _.input[start_pos.._.position];
        node.double_quoted = true;
        node.plain_scalar = false;
        return node;
    }

    pub fn readBlockScalar(*_, node_indent: i64): !((*YAMLNode)?) {
        const ch0 = _.current();
        if (ch0 != '|' && ch0 != '>') return null;
        const start_pos = _.position;
        const folding = (ch0 == '>');
        _.position += 1;

        let chomping: u8 = CHOMPING_CLIP;
        let explicit_indent: i64 = 0;

        // Parse header indicators (chomping + optional indentation digit 1..9)
        for (pass of 0..2) {
            * = pass;
            const c = _.current();
            if (c == '-') {
                chomping = CHOMPING_STRIP;
                _.position += 1;
            } else if (c == '+') {
                chomping = CHOMPING_KEEP;
                _.position += 1;
            } else if (c >= '1' && c <= '9') {
                explicit_indent = i64(c - '0');
                _.position += 1;
            }
        }

        // Skip trailing spaces and optional comment on header line
        while (isWs(_.current())) _.position += 1;
        if (_.current() == '#') {
            while (_.current() != 0 && !isEol(_.current())) _.position += 1;
        }
        if (_.current() != 0 && !isEol(_.current())) {
            try _.recordError("expected a line break after block scalar header", false);
        }
        if (isEol(_.current())) _.readLineBreak();

        let block_indent: i64 = if (explicit_indent > 0) (node_indent + explicit_indent) else -1;
        let out = std.ArrayList(u8).empty;
        defer out.deinit(_.allocator);

        let empty_lines: usize = 0;
        let prev_more_indented = false;
        let has_any_content = false;

        while (_.position < _.length) {
            const line_pos = _.position;
            let spaces: i64 = 0;
            while (_.current() == ' ') {
                spaces += 1;
                _.position += 1;
            }
            const c = _.current();
            if (c == 0 || isEol(c)) {
                empty_lines += 1;
                if (isEol(c)) _.readLineBreak() else break;
                continue;
            }

            if (block_indent < 0) {
                if (spaces > node_indent) {
                    block_indent = spaces;
                } else {
                    _.position = line_pos;
                    break;
                }
            } else if (spaces < block_indent) {
                _.position = line_pos;
                break;
            }

            const extra_spaces: usize = usize(spaces - block_indent);
            const cur_more_indented = extra_spaces > 0 || c == '\t';

            if (has_any_content) {
                if (folding && !prev_more_indented && !cur_more_indented) {
                    if (empty_lines == 0) {
                        try out.append(_.allocator, ' ');
                    } else {
                        for (k of 0..empty_lines) {
                            * = k;
                            try out.append(_.allocator, '\n');
                        }
                    }
                } else {
                    for (k of 0..(empty_lines + 1)) {
                        * = k;
                        try out.append(_.allocator, '\n');
                    }
                }
            } else if (empty_lines > 0) {
                for (k of 0..empty_lines) {
                    * = k;
                    try out.append(_.allocator, '\n');
                }
            }
            empty_lines = 0;

            for (k of 0..extra_spaces) {
                * = k;
                try out.append(_.allocator, ' ');
            }

            const content_start = _.position;
            while (_.current() != 0 && !isEol(_.current())) _.position += 1;
            try out.appendSlice(_.allocator, _.input[content_start.._.position]);
            has_any_content = true;
            prev_more_indented = cur_more_indented;

            if (isEol(_.current())) _.readLineBreak();
        }

        // Apply chomping
        if (chomping == CHOMPING_CLIP) {
            if (has_any_content) try out.append(_.allocator, '\n');
        } else if (chomping == CHOMPING_KEEP) {
            if (has_any_content) try out.append(_.allocator, '\n');
            for (k of 0..empty_lines) {
                * = k;
                try out.append(_.allocator, '\n');
            }
        }

        let node = try newScalar(_.allocator, out.items);
        node.start_position = i64(start_pos);
        node.end_position = i64(_.position);
        node.raw_value = _.input[start_pos.._.position];
        node.plain_scalar = false;
        return node;
    }

    pub fn readAnchorProperty(*_): !(([]const u8)?) {
        if (_.current() != '&') return null;
        _.position += 1;
        const start = _.position;
        while (_.current() != 0 && !isWsOrEol(_.current()) && !isFlowIndicator(_.current())) {
            _.position += 1;
        }
        if (_.position == start) {
            try _.recordError("name of an anchor node must contain at least one character", false);
            return null;
        }
        return _.input[start.._.position];
    }

    pub fn readTagProperty(*_): !(([]const u8)?) {
        if (_.current() != '!') return null;
        const start = _.position;
        _.position += 1;
        if (_.current() == '<') {
            _.position += 1;
            while (_.current() != 0 && _.current() != '>' && !isWsOrEol(_.current())) {
                _.position += 1;
            }
            if (_.current() == '>') _.position += 1;
            return _.input[start.._.position];
        }
        while (_.current() != 0 && !isWsOrEol(_.current()) && !isFlowIndicator(_.current())) {
            _.position += 1;
        }
        return _.input[start.._.position];
    }
}
