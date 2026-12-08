// Core Output, OutputLine, and IndentStringCache for js-beautify
const std = @import("std");
import { BaseOptions } from "./options.cp";
import { Token } from "./token.cp";

pub struct IndentStringCache {
    pub cache: std.ArrayList([]u8) = .empty,
    pub indent_size: usize = 4,
    pub indent_string: ([]u8)? = null,
    pub base_string: ([]u8)? = null,

    pub static fn init(allocator: std.mem.Allocator, options: BaseOptions, base_indent_string: []const u8): IndentStringCache! {
        let self_val = IndentStringCache{
            cache: .empty,
            indent_size: options.indent_size,
            indent_string: null,
            base_string: null,
        };
        errdefer self_val.deinit(allocator);

        let indent_buf: std.ArrayList(u8) = .empty;
        errdefer indent_buf.deinit(allocator);
        if (options.indent_with_tabs) {
            try indent_buf.appendSlice(allocator, options.indent_char);
        } else {
            let i: usize = 0;
            while (i < options.indent_size) : (i += 1) {
                try indent_buf.appendSlice(allocator, options.indent_char);
            }
        }
        self_val.indent_string = try indent_buf.toOwnedSlice(allocator);

        let base_buf: std.ArrayList(u8) = .empty;
        errdefer base_buf.deinit(allocator);
        if (options.indent_level > 0) {
            let lvl: usize = 0;
            while (lvl < options.indent_level) : (lvl += 1) {
                try base_buf.appendSlice(allocator, self_val.indent_string ?? "");
            }
        } else if (base_indent_string.len > 0) {
            try base_buf.appendSlice(allocator, base_indent_string);
        }
        self_val.base_string = try base_buf.toOwnedSlice(allocator);

        const empty_entry = try allocator.dupe(u8, "");
        try self_val.cache.append(allocator, empty_entry);

        return self_val;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (entry of _.cache.items) {
            allocator.free(entry);
        }
        _.cache.deinit(allocator);
        if (s := _.indent_string) {
            allocator.free(s);
        }
        if (b := _.base_string) {
            allocator.free(b);
        }
    }

    pub fn getIndentSize(indent: isize, column: usize): usize {
        const base_len: usize = if (b := _.base_string) b.len else 0;
        let result: isize = @intCast(base_len);
        if (indent < 0) {
            result = 0;
        }
        result += indent * @as(isize, @intCast(_.indent_size));
        result += @as(isize, @intCast(column));
        if (result < 0) {
            return 0;
        }
        return @intCast(result);
    }

    pub fn appendIndentString(*_, allocator: std.mem.Allocator, out: *std.ArrayList(u8), indent_level_in: isize, column_in: usize)! {
        let indent_level = indent_level_in;
        let use_base = true;
        if (indent_level < 0) {
            indent_level = 0;
            use_base = false;
        }
        if (use_base) {
            if (b := _.base_string) {
                if (b.len > 0) {
                    try out.appendSlice(allocator, b);
                }
            }
        }
        const total_col: usize = column_in + @as(usize, @intCast(indent_level)) * _.indent_size;
        try _.ensureCache(allocator, total_col);
        try out.appendSlice(allocator, _.cache.items[total_col]);
    }

    pub fn getIndentStringOwned(*_, allocator: std.mem.Allocator, indent_level_in: isize, column_in: usize): ([]u8)! {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try _.appendIndentString(allocator, &buf, indent_level_in, column_in);
        return try buf.toOwnedSlice(allocator);
    }

    fn ensureCache(*_, allocator: std.mem.Allocator, column: usize)! {
        while (column >= _.cache.items.len) {
            try _.addColumn(allocator);
        }
    }

    fn addColumn(*_, allocator: std.mem.Allocator)! {
        let col = _.cache.items.len;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);

        if (_.indent_size > 0 and col >= _.indent_size) {
            const ind = col / _.indent_size;
            col -= ind * _.indent_size;
            let i: usize = 0;
            while (i < ind) : (i += 1) {
                try buf.appendSlice(allocator, _.indent_string ?? "");
            }
        }
        if (col > 0) {
            let j: usize = 0;
            while (j < col) : (j += 1) {
                try buf.append(allocator, ' ');
            }
        }
        const owned = try buf.toOwnedSlice(allocator);
        errdefer allocator.free(owned);
        try _.cache.append(allocator, owned);
    }
}

pub struct OutputLine {
    pub character_count: usize = 0,
    pub indent_count: isize = -1,
    pub alignment_count: usize = 0,
    pub wrap_point_index: usize = 0,
    pub wrap_point_character_count: usize = 0,
    pub wrap_point_indent_count: isize = -1,
    pub wrap_point_alignment_count: usize = 0,
    pub items: std.ArrayList([]const u8) = .empty,

    pub static fn init(): OutputLine {
        return OutputLine{
            items: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    pub fn cloneEmpty(cache: *const IndentStringCache): OutputLine {
        let line = OutputLine.init();
        line.setIndent(cache, _.indent_count, _.alignment_count);
        return line;
    }

    pub fn item(index: isize): ([]const u8)? {
        if (_.items.items.len == 0) {
            return null;
        }
        if (index < 0) {
            const abs_idx: isize = @as(isize, @intCast(_.items.items.len)) + index;
            if (abs_idx < 0) {
                return null;
            }
            const u: usize = @intCast(abs_idx);
            if (u < _.items.items.len) {
                return _.items.items[u];
            }
            return null;
        }
        const u: usize = @intCast(index);
        if (u < _.items.items.len) {
            return _.items.items[u];
        }
        return null;
    }

    pub fn containsSubstring(needle: []const u8): bool {
        let i: isize = @as(isize, @intCast(_.items.items.len)) - 1;
        while (i >= 0) : (i -= 1) {
            const u: usize = @intCast(i);
            if (std.mem.indexOf(u8, _.items.items[u], needle) != null) {
                return true;
            }
        }
        return false;
    }

    pub fn setIndent(*_, cache: *const IndentStringCache, indent: isize, alignment: usize) {
        if (_.isEmpty()) {
            _.indent_count = indent;
            _.alignment_count = alignment;
            _.character_count = cache.getIndentSize(_.indent_count, _.alignment_count);
        }
    }

    pub fn setWrapPoint(*_, wrap_line_length: usize, next_line: *const OutputLine) {
        if (wrap_line_length > 0) {
            _.wrap_point_index = _.items.items.len;
            _.wrap_point_character_count = _.character_count;
            _.wrap_point_indent_count = next_line.indent_count;
            _.wrap_point_alignment_count = next_line.alignment_count;
        }
    }

    pub fn shouldWrap(wrap_line_length: usize, next_line: *const OutputLine): bool {
        return _.wrap_point_index > 0 and
            wrap_line_length > 0 and
            _.character_count > wrap_line_length and
            _.wrap_point_character_count > next_line.character_count;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn last(): ([]const u8)? {
        if (_.items.items.len == 0) {
            return null;
        }
        return _.items.items[_.items.items.len - 1];
    }

    pub fn push(*_, allocator: std.mem.Allocator, s: []const u8)! {
        try _.items.append(allocator, s);
        if (last_nl := std.mem.lastIndexOfScalar(u8, s, '\n')) {
            _.character_count = s.len - last_nl;
        } else {
            _.character_count += s.len;
        }
    }

    pub fn pop(*_): ([]const u8)? {
        if (_.items.items.len == 0) {
            return null;
        }
        const popped = _.items.pop().?;
        if (_.character_count >= popped.len) {
            _.character_count -= popped.len;
        } else {
            _.character_count = 0;
        }
        return popped;
    }

    pub fn removeIndent(*_, indent_size: usize) {
        if (_.indent_count > 0) {
            _.indent_count -= 1;
            if (_.character_count >= indent_size) {
                _.character_count -= indent_size;
            } else {
                _.character_count = 0;
            }
        }
    }

    pub fn removeWrapIndent(*_) {
        if (_.wrap_point_indent_count > 0) {
            _.wrap_point_indent_count -= 1;
        }
    }

    pub fn trim(*_) {
        while (_.items.items.len > 0) {
            const l = _.items.items[_.items.items.len - 1];
            if (std.mem.eql(u8, l, " ")) {
                * = _.items.pop();
                if (_.character_count > 0) {
                    _.character_count -= 1;
                }
            } else {
                break;
            }
        }
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8), cache: *IndentStringCache, indent_empty_lines: bool)! {
        if (_.isEmpty()) {
            if (indent_empty_lines) {
                try cache.appendIndentString(allocator, out, _.indent_count, 0);
            }
        } else {
            try cache.appendIndentString(allocator, out, _.indent_count, _.alignment_count);
            for (part of _.items.items) {
                try out.appendSlice(allocator, part);
            }
        }
    }
}

pub struct Output {
    pub indent_cache: IndentStringCache,
    pub raw: bool = false,
    pub end_with_newline: bool = false,
    pub indent_size: usize = 4,
    pub wrap_line_length: usize = 0,
    pub indent_empty_lines: bool = false,
    pub lines: std.ArrayList(OutputLine) = .empty,
    pub next_line: OutputLine = OutputLine.init(),
    pub space_before_token: bool = false,
    pub non_breaking_space: bool = false,
    pub previous_token_wrapped: bool = false,
    pub owned_chunks: std.ArrayList([]u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, options: BaseOptions, base_indent_string: []const u8): Output! {
        let cache = try IndentStringCache.init(allocator, options, base_indent_string);
        errdefer cache.deinit(allocator);

        let out = Output{
            indent_cache: cache,
            raw: false,
            end_with_newline: options.end_with_newline,
            indent_size: options.indent_size,
            wrap_line_length: options.wrap_line_length,
            indent_empty_lines: options.indent_empty_lines,
            lines: .empty,
            next_line: OutputLine.init(),
            space_before_token: false,
            non_breaking_space: false,
            previous_token_wrapped: false,
            owned_chunks: .empty,
        };
        errdefer out.deinit(allocator);

        try out.addOutputLine(allocator);
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*line of _.lines.items) {
            line.deinit(allocator);
        }
        _.lines.deinit(allocator);
        _.next_line.deinit(allocator);
        for (chunk of _.owned_chunks.items) {
            allocator.free(chunk);
        }
        _.owned_chunks.deinit(allocator);
        _.indent_cache.deinit(allocator);
    }

    pub fn ownSlice(*_, allocator: std.mem.Allocator, slice: []u8): ([]const u8)! {
        try _.owned_chunks.append(allocator, slice);
        return slice;
    }

    pub fn dupeSlice(*_, allocator: std.mem.Allocator, s: []const u8): ([]const u8)! {
        const copy = try allocator.dupe(u8, s);
        errdefer allocator.free(copy);
        try _.owned_chunks.append(allocator, copy);
        return copy;
    }

    pub fn currentLine(*_): *OutputLine {
        return &_.lines.items[_.lines.items.len - 1];
    }

    pub fn previousLine(*_): (*OutputLine)? {
        if (_.lines.items.len < 2) {
            return null;
        }
        return &_.lines.items[_.lines.items.len - 2];
    }

    pub fn addOutputLine(*_, allocator: std.mem.Allocator)! {
        const cloned = _.next_line.cloneEmpty(&_.indent_cache);
        try _.lines.append(allocator, cloned);
    }

    pub fn getLineNumber(): usize {
        return _.lines.items.len;
    }

    pub fn getIndentSize(indent: isize, column: usize): usize {
        return _.indent_cache.getIndentSize(indent, column);
    }

    pub fn isEmpty(): bool {
        return _.lines.items.len <= 1 and _.lines.items[0].isEmpty();
    }

    pub fn justAddedNewline(): bool {
        return _.lines.items[_.lines.items.len - 1].isEmpty();
    }

    pub fn justAddedBlankline(): bool {
        if (_.isEmpty()) {
            return true;
        }
        if (_.lines.items.len < 2) {
            return false;
        }
        return _.lines.items[_.lines.items.len - 1].isEmpty() and _.lines.items[_.lines.items.len - 2].isEmpty();
    }

    pub fn addNewLine(*_, allocator: std.mem.Allocator, force_newline: bool): bool! {
        if (_.isEmpty() or (!force_newline and _.justAddedNewline())) {
            return false;
        }
        if (!_.raw) {
            try _.addOutputLine(allocator);
        }
        return true;
    }

    pub fn setWrapPoint(*_) {
        const cur = _.currentLine();
        cur.setWrapPoint(_.wrap_line_length, &_.next_line);
    }

    pub fn setIndent(*_, indent: isize, alignment: usize): bool {
        _.next_line.setIndent(&_.indent_cache, indent, alignment);
        if (_.lines.items.len > 1) {
            _.currentLine().setIndent(&_.indent_cache, indent, alignment);
            return true;
        }
        _.currentLine().setIndent(&_.indent_cache, 0, 0);
        return false;
    }

    pub fn addRawToken(*_, allocator: std.mem.Allocator, token: Token)! {
        let x: usize = 0;
        while (x < token.newlines) : (x += 1) {
            try _.addOutputLine(allocator);
        }
        const cur = _.currentLine();
        cur.setIndent(&_.indent_cache, -1, 0);
        if (token.whitespace_before.len > 0) {
            try cur.push(allocator, token.whitespace_before);
        }
        if (token.text.len > 0) {
            try cur.push(allocator, token.text);
        }
        _.space_before_token = false;
        _.non_breaking_space = false;
        _.previous_token_wrapped = false;
    }

    pub fn addToken(*_, allocator: std.mem.Allocator, printable_token: []const u8)! {
        try _.addSpaceBeforeToken(allocator);
        try _.currentLine().push(allocator, printable_token);
        _.space_before_token = false;
        _.non_breaking_space = false;
        _.previous_token_wrapped = try _.allowWrap(allocator);
    }

    fn addSpaceBeforeToken(*_, allocator: std.mem.Allocator)! {
        if (_.space_before_token and !_.justAddedNewline()) {
            if (!_.non_breaking_space) {
                _.setWrapPoint();
            }
            try _.currentLine().push(allocator, " ");
        }
    }

    fn allowWrap(*_, allocator: std.mem.Allocator): bool! {
        const cur_idx = _.lines.items.len - 1;
        if (!_.lines.items[cur_idx].shouldWrap(_.wrap_line_length, &_.next_line)) {
            return false;
        }
        const wrap_idx = _.lines.items[cur_idx].wrap_point_index;
        const wrap_char_count = _.lines.items[cur_idx].wrap_point_character_count;
        const wrap_indent = _.lines.items[cur_idx].wrap_point_indent_count;
        const wrap_align = _.lines.items[cur_idx].wrap_point_alignment_count;
        const old_char_count = _.lines.items[cur_idx].character_count;

        * = try _.addNewLine(allocator, false);
        const new_idx = _.lines.items.len - 1;
        _.lines.items[new_idx].setIndent(&_.indent_cache, wrap_indent, wrap_align);

        const old_items = _.lines.items[cur_idx].items.items;
        let i: usize = wrap_idx;
        while (i < old_items.len) : (i += 1) {
            if (i == wrap_idx and std.mem.eql(u8, old_items[i], " ")) {
                continue;
            }
            try _.lines.items[new_idx].items.append(allocator, old_items[i]);
        }

        _.lines.items[cur_idx].items.shrinkRetainingCapacity(wrap_idx);

        let delta: usize = 0;
        if (old_char_count > wrap_char_count) {
            delta = old_char_count - wrap_char_count;
        }
        if (wrap_idx < old_items.len and std.mem.eql(u8, old_items[wrap_idx], " ") and delta > 0) {
            delta -= 1;
        }
        _.lines.items[new_idx].character_count += delta;
        _.lines.items[cur_idx].character_count = wrap_char_count;
        return true;
    }

    pub fn removeIndent(*_, start_index: usize) {
        let idx = start_index;
        while (idx < _.lines.items.len) : (idx += 1) {
            _.lines.items[idx].removeIndent(_.indent_size);
        }
        _.currentLine().removeWrapIndent();
    }

    pub fn trim(*_, allocator: std.mem.Allocator, eat_newlines: bool) {
        _.currentLine().trim();
        while (eat_newlines and _.lines.items.len > 1 and _.currentLine().isEmpty()) {
            let popped = _.lines.pop().?;
            popped.deinit(allocator);
            _.currentLine().trim();
        }
    }

    pub fn ensureEmptyLineAbove(*_, allocator: std.mem.Allocator, starts_with: []const u8, ends_with: []const u8)! {
        if (_.lines.items.len < 2) {
            return;
        }
        let idx: isize = @as(isize, @intCast(_.lines.items.len)) - 2;
        while (idx >= 0) : (idx -= 1) {
            const u: usize = @intCast(idx);
            const line = &_.lines.items[u];
            if (line.isEmpty()) {
                break;
            }
            const first_item = line.item(0) ?? "";
            const last_item = line.item(-1) ?? "";
            const matches_start = starts_with.len > 0 and std.mem.startsWith(u8, first_item, starts_with);
            const matches_end = ends_with.len > 0 and std.mem.eql(u8, last_item, ends_with);
            if (!matches_start and !matches_end) {
                const empty_line = OutputLine.init();
                try _.lines.insert(allocator, u + 1, empty_line);
                break;
            }
        }
    }

    pub fn getCode(*_, allocator: std.mem.Allocator, eol: []const u8): ([]u8)! {
        _.trim(allocator, true);

        if (last_item := _.currentLine().pop()) {
            let trimmed = last_item;
            while (trimmed.len > 0 and trimmed[trimmed.len - 1] == '\n') {
                trimmed = trimmed[0 .. trimmed.len - 1];
            }
            try _.currentLine().push(allocator, trimmed);
        }

        if (_.end_with_newline) {
            try _.addOutputLine(allocator);
        }

        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);

        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            if (i > 0) {
                try buf.append(allocator, '\n');
            }
            try _.lines.items[i].writeTo(allocator, &buf, &_.indent_cache, _.indent_empty_lines);
        }

        if (!std.mem.eql(u8, eol, "\n")) {
            let replaced: std.ArrayList(u8) = .empty;
            errdefer replaced.deinit(allocator);
            for (b of buf.items) {
                if (b == '\n') {
                    try replaced.appendSlice(allocator, eol);
                } else {
                    try replaced.append(allocator, b);
                }
            }
            buf.deinit(allocator);
            return try replaced.toOwnedSlice(allocator);
        }

        return try buf.toOwnedSlice(allocator);
    }
}
