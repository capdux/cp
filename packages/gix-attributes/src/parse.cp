// Line-by-line `.gitattributes` parser (1:1 port of `src/parse.rs`).
const std = @import("std");
import { Pattern, PatternMode } from "gix-glob";
import { AttrError, NameRef, StateRef, AssignmentRef } from "./types.cp";

const BLANKS: []const u8 = " \t\r";

/// Detect the byte length of a leading Unicode BOM (UTF-8, UTF-16 LE/BE, UTF-32 LE/BE).
pub fn bomLen(buf: []const u8): usize {
    if (buf.len >= 4) {
        if (buf[0] == 0x00 && buf[1] == 0x00 && buf[2] == 0xFE && buf[3] == 0xFF) return 4;
        if (buf[0] == 0xFF && buf[1] == 0xFE && buf[2] == 0x00 && buf[3] == 0x00) return 4;
    }
    if (buf.len >= 3) {
        if (buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) return 3;
    }
    if (buf.len >= 2) {
        if (buf[0] == 0xFE && buf[1] == 0xFF) return 2;
        if (buf[0] == 0xFF && buf[1] == 0xFE) return 2;
    }
    return 0;
}

/// Validate an attribute name and reject the reserved `builtin_` prefix.
pub fn checkAttr(attr: []const u8): !NameRef {
    const name = NameRef.tryFrom(attr)?;
    if (std.mem.startsWith(u8, name.asStr(), "builtin_")) {
        return AttrError.ReservedBuiltinPrefix;
    }
    return name;
}

/// The kind of attribute entry parsed from a `.gitattributes` line.
pub union(enum) Kind {
    /// A glob pattern to match repository-relative paths against.
    pattern: Pattern,
    /// A `[attr]<macro_name>` macro definition.
    macro: NameRef,
}

/// Iterator over attribute assignments within a single `.gitattributes` line.
pub struct AttrIter {
    input: []const u8,
    pos: usize = 0,

    pub static fn new(input: []const u8): AttrIter {
        return AttrIter{ .input = input, .pos = 0 };
    }

    /// Yield the next `AssignmentRef` or error, or `null` at end of line.
    pub fn next(*_): !AssignmentRef? {
        while (_.pos < _.input.len && isBlank(_.input[_.pos])) {
            _.pos += 1;
        }
        if (_.pos >= _.input.len) return null;
        const start = _.pos;
        while (_.pos < _.input.len && !isBlank(_.input[_.pos])) {
            _.pos += 1;
        }
        const token = _.input[start.._.pos];
        return parseAttrToken(token)?;
    }
}

/// Parse a single whitespace-delimited attribute token (`attr`, `-attr`, `!attr`, `attr=value`).
pub fn parseAttrToken(token: []const u8): !AssignmentRef {
    let attr_part = token;
    let val_opt: ([]const u8)? = null;
    if (eq_pos := std.mem.indexOfScalar(u8, token, '=')) {
        attr_part = token[0..eq_pos];
        val_opt = token[eq_pos + 1..];
    }

    if (attr_part.len > 0 && attr_part[0] == '-') {
        const name = checkAttr(attr_part[1..])?;
        return AssignmentRef.new(name, .unset);
    }
    if (attr_part.len > 0 && attr_part[0] == '!') {
        const name = checkAttr(attr_part[1..])?;
        return AssignmentRef.new(name, .unspecified);
    }
    const name = checkAttr(attr_part)?;
    if (v := val_opt) {
        return AssignmentRef.new(name, StateRef.fromBytes(v));
    }
    return AssignmentRef.new(name, .set);
}

/// A single parsed `.gitattributes` line yielded by `Lines.next()`.
pub struct ParsedLine {
    pub kind: Kind,
    pub attrs: AttrIter,
    pub line_no: usize,
    /// Optional heap-allocated unquoted pattern buffer (freed via `deinit`).
    owned_pattern_buf: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_pattern_buf) {
            alloc.free(buf);
            _.owned_pattern_buf = null;
        }
    }
}

/// Line-by-line iterator over `.gitattributes` bytes.
pub struct Lines {
    data: []const u8,
    pos: usize = 0,
    line_no: usize = 0,

    /// Construct a new line parser, skipping any leading Unicode BOM.
    pub static fn new(bytes: []const u8): Lines {
        const skip = bomLen(bytes);
        return Lines{
            .data = bytes[skip..],
            .pos = 0,
            .line_no = 0,
        };
    }

    /// Yield the next non-blank, non-comment parsed line, or `null` at EOF.
    pub fn next(*_, alloc: std.mem.Allocator): !ParsedLine? {
        while (_.pos < _.data.len) {
            const line_start = _.pos;
            let line_end = _.data.len;
            if (nl := std.mem.indexOfScalarPos(u8, _.data, _.pos, '\n')) {
                line_end = nl;
                _.pos = nl + 1;
            } else {
                _.pos = _.data.len;
            }
            _.line_no += 1;

            let raw = _.data[line_start..line_end];
            if (raw.len > 0 && raw[raw.len - 1] == '\r') {
                raw = raw[0..raw.len - 1];
            }
            const trimmed = skipBlanks(raw);
            if (trimmed.len == 0 || trimmed[0] == '#') {
                continue;
            }
            if (parsed := parseLine(alloc, trimmed, _.line_no)?) {
                return parsed;
            }
        }
        return null;
    }
}

/// Convenience entrypoint matching `gix_attributes::parse(bytes)`.
pub fn parse(bytes: []const u8): Lines {
    return Lines.new(bytes);
}

fn isBlank(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r';
}

fn skipBlanks(line: []const u8): []const u8 {
    let i: usize = 0;
    while (i < line.len && isBlank(line[i])) : (i += 1) {}
    return line[i..];
}

struct UnquoteResult {
    text: []u8,
    consumed: usize,
}

/// Undo Git ANSI-C double-quoted pattern syntax (`"foo\tbar"`).
fn unquoteAnsiC(alloc: std.mem.Allocator, input: []const u8): !UnquoteResult? {
    if (input.len == 0 || input[0] != '"') return null;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 1;
    while (i < input.len) {
        const c = input[i];
        i += 1;
        if (c == '"') {
            return UnquoteResult{
                .text = out.toOwnedSlice(alloc)?,
                .consumed = i,
            };
        }
        if (c == '\\') {
            if (i >= input.len) return AttrError.InvalidQuotedPattern;
            const esc = input[i];
            i += 1;
            switch (esc) {
                'a' => out.append(alloc, 0x07)?,
                'b' => out.append(alloc, 0x08)?,
                'f' => out.append(alloc, 0x0c)?,
                'n' => out.append(alloc, '\n')?,
                'r' => out.append(alloc, '\r')?,
                't' => out.append(alloc, '\t')?,
                'v' => out.append(alloc, 0x0b)?,
                '\\' => out.append(alloc, '\\')?,
                '"' => out.append(alloc, '"')?,
                '0'...'7' => {
                    let val: u16 = @as(u16, esc - '0');
                    let digits: usize = 1;
                    while (digits < 3 && i < input.len && input[i] >= '0' && input[i] <= '7') : (digits += 1) {
                        val = val * 8 + @as(u16, input[i] - '0');
                        i += 1;
                    }
                    if (val > 255) return AttrError.InvalidQuotedPattern;
                    out.append(alloc, @as(u8, @intCast(val)))?;
                },
                else => return AttrError.InvalidQuotedPattern,
            }
        } else {
            out.append(alloc, c)?;
        }
    }
    return AttrError.InvalidQuotedPattern;
}

fn parseLine(alloc: std.mem.Allocator, line: []const u8, line_no: usize): !ParsedLine? {
    if (line.len == 0) return null;

    let pat_slice: []const u8 = undefined;
    let attrs_slice: []const u8 = "";
    let owned_buf: ([]u8)? = null;
    errdefer if (b := owned_buf) alloc.free(b);

    if (line[0] == '"') {
        const uq_opt = unquoteAnsiC(alloc, line) catch null;
        if (uq := uq_opt) {
            owned_buf = uq.text;
            pat_slice = uq.text;
            attrs_slice = line[uq.consumed..];
        } else {
            if (pos := std.mem.indexOfAny(u8, line, BLANKS)) {
                pat_slice = line[0..pos];
                attrs_slice = line[pos..];
            } else {
                pat_slice = line;
                attrs_slice = "";
            }
        }
    } else {
        if (pos := std.mem.indexOfAny(u8, line, BLANKS)) {
            pat_slice = line[0..pos];
            attrs_slice = line[pos..];
        } else {
            pat_slice = line;
            attrs_slice = "";
        }
    }

    const macro_prefix = "[attr]";
    if (std.mem.startsWith(u8, pat_slice, macro_prefix) && pat_slice.len > macro_prefix.len) {
        const macro_name_raw = pat_slice[macro_prefix.len..];
        const macro_name = checkAttr(macro_name_raw) catch return AttrError.InvalidMacroName;
        return ParsedLine{
            .kind = .{ .macro = macro_name },
            .attrs = AttrIter.new(attrs_slice),
            .line_no = line_no,
            .owned_pattern_buf = owned_buf,
        };
    }

    const pat_opt = Pattern.fromBytes(pat_slice);
    const pat = pat_opt orelse {
        if (b := owned_buf) alloc.free(b);
        return null;
    };
    if (pat.mode.contains(PatternMode.NEGATIVE)) {
        return AttrError.NegativePatternNotAllowed;
    }

    return ParsedLine{
        .kind = .{ .pattern = pat },
        .attrs = AttrIter.new(attrs_slice),
        .line_no = line_no,
        .owned_pattern_buf = owned_buf,
    };
}
