// Pathspec parser (short keywords, long keywords, attr specifications)
// 1:1 port of gix-pathspec/src/parse.rs

const std = @import("std");
import {
    Defaults,
    MagicSignature,
    SearchMode,
    AttrState,
    AttrAssignment,
    PathspecError,
} from "./index.cp";
import { Pattern } from "./pattern.cp";

/// Take `input` literally without parsing any magic keywords.
/// Sets `search_mode = SearchMode.Literal` and applies `default_signature`.
pub fn fromLiteral(
    allocator: std.mem.Allocator,
    input: []const u8,
    default_signature: MagicSignature,
) -> PathspecError!Pattern {
    let p = Pattern.initEmpty(allocator);
    p.raw_path.appendSlice(allocator, input) catch {
        p.deinit();
        return PathspecError.OutOfMemory;
    };
    p.signature = default_signature;
    p.search_mode = SearchMode.Literal;
    return p;
}

/// Try to parse a git pathspec pattern from the given `input` bytes.
pub fn parsePattern(
    allocator: std.mem.Allocator,
    input: []const u8,
    defaults: Defaults,
) -> PathspecError!Pattern {
    if (input.len == 0) {
        return PathspecError.EmptyPathspec;
    }
    if (defaults.literal) {
        return fromLiteral(allocator, input, defaults.signature);
    }
    if (std.mem.eql(u8, input, ":")) {
        return Pattern.initNil(allocator);
    }

    let p = Pattern.initEmpty(allocator);
    errdefer p.deinit();
    p.signature = defaults.signature;
    p.search_mode = SearchMode.ShellGlob;

    let cursor: usize = 0;
    if (input[0] == ':') {
        cursor += 1;
        const short_sig = try parseShortKeywords(input, &cursor);
        p.signature.insert(short_sig.bits);
        if (cursor < input.len and input[cursor] == '(') {
            cursor += 1;
            try parseLongKeywords(allocator, input, &p, &cursor);
        }
    }

    if (defaults.search_mode != SearchMode.ShellGlob and p.search_mode == SearchMode.ShellGlob) {
        p.search_mode = defaults.search_mode;
    }

    let path_slice = input[cursor..];
    if (path_slice.len > 0 and path_slice[path_slice.len - 1] == '/') {
        p.signature.insert(MagicSignature.MUST_BE_DIR);
        path_slice = path_slice[0 .. path_slice.len - 1];
    }
    p.raw_path.appendSlice(allocator, path_slice) catch return PathspecError.OutOfMemory;
    return p;
}

fn isUnimplementedShortKeyword(b: u8) -> bool {
    const chars = "\"#%&'-',;<=>@_`~";
    for (c of chars) {
        if (c == b) {
            return true;
        }
    }
    return false;
}

fn parseShortKeywords(input: []const u8, cursor: *usize) -> PathspecError!MagicSignature {
    let signature = MagicSignature.empty();
    while (cursor.* < input.len) {
        const b = input[cursor.*];
        cursor.* += 1;
        if (b == '/') {
            signature.insert(MagicSignature.TOP);
        } else if (b == '^' or b == '!') {
            signature.insert(MagicSignature.EXCLUDE);
        } else if (b == ':') {
            break;
        } else if (isUnimplementedShortKeyword(b)) {
            return PathspecError.UnimplementedShortKeyword;
        } else {
            cursor.* -= 1;
            break;
        }
    }
    return signature;
}

fn parseLongKeywords(
    allocator: std.mem.Allocator,
    input: []const u8,
    p: *Pattern,
    cursor: *usize,
) -> PathspecError!void {
    const end_rel = std.mem.indexOfScalar(u8, input[cursor.*..], ')') orelse return PathspecError.MissingClosingParen;
    const end = cursor.* + end_rel;
    const kw_slice = input[cursor.*..end];
    cursor.* = end + 1;

    if (kw_slice.len == 0) {
        return;
    }

    // Mirrors strcspn_escaped() in Git's pathspec.c
    let i: usize = 0;
    let last: usize = 0;
    while (i < kw_slice.len) {
        if (kw_slice[i] == '\\') {
            i += 2;
            continue;
        }
        if (kw_slice[i] == ',') {
            try applyLongKeyword(allocator, p, kw_slice[last..i]);
            last = i + 1;
        }
        i += 1;
    }
    try applyLongKeyword(allocator, p, kw_slice[last..]);
}

fn applyLongKeyword(
    allocator: std.mem.Allocator,
    p: *Pattern,
    keyword: []const u8,
) -> PathspecError!void {
    // Git skips empty keywords: `:(top,)`, `:(,top)`, `:(top,,icase)`
    if (keyword.len == 0 or std.mem.eql(u8, keyword, "attr")) {
        return;
    }
    if (std.mem.eql(u8, keyword, "top")) {
        p.signature.insert(MagicSignature.TOP);
        return;
    }
    if (std.mem.eql(u8, keyword, "icase")) {
        p.signature.insert(MagicSignature.ICASE);
        return;
    }
    if (std.mem.eql(u8, keyword, "exclude")) {
        p.signature.insert(MagicSignature.EXCLUDE);
        return;
    }
    if (std.mem.eql(u8, keyword, "literal")) {
        if (p.search_mode == SearchMode.PathAwareGlob) {
            return PathspecError.ConflictingLiteralAndGlob;
        }
        p.search_mode = SearchMode.Literal;
        return;
    }
    if (std.mem.eql(u8, keyword, "glob")) {
        if (p.search_mode == SearchMode.Literal) {
            return PathspecError.ConflictingLiteralAndGlob;
        }
        p.search_mode = SearchMode.PathAwareGlob;
        return;
    }
    const attr_prefix = "attr:";
    if (std.mem.startsWith(u8, keyword, attr_prefix)) {
        if (p.attributes.items.len != 0) {
            return PathspecError.DuplicateAttrSpec;
        }
        const parsed_attrs = try parseAttributes(allocator, keyword[attr_prefix.len..]);
        p.attributes = parsed_attrs;
    } else {
        return PathspecError.InvalidKeyword;
    }
}

/// Parses a space-separated `attr:` specification into a list of [`AttrAssignment`].
pub fn parseAttributes(
    allocator: std.mem.Allocator,
    input: []const u8,
) -> PathspecError!std.ArrayList(AttrAssignment) {
    if (input.len == 0) {
        return PathspecError.EmptyAttributeSpec;
    }

    let list: std.ArrayList(AttrAssignment) = .empty;
    errdefer {
        for (a of list.items) {
            let item = a;
            item.deinit(allocator);
        }
        list.deinit(allocator);
    }

    let it = std.mem.splitScalar(u8, input, ' ');
    while (attr := it.next()) {
        if (attr.len == 0) {
            continue;
        }
        let name_slice: []const u8 = attr;
        let state = AttrState { .Set = {} };
        if (attr[0] == '!') {
            name_slice = attr[1..];
            state = AttrState { .Unspecified = {} };
        } else if (attr[0] == '-') {
            name_slice = attr[1..];
            state = AttrState { .Unset = {} };
        } else if (eq_pos := std.mem.indexOfScalar(u8, attr, '=')) {
            name_slice = attr[0..eq_pos];
            const raw_val = attr[eq_pos + 1 ..];
            const unescaped = try unescapeAndCheckAttrValue(allocator, raw_val);
            state = AttrState { .Value = unescaped };
        }

        if (!isValidAttrName(name_slice)) {
            state.deinit(allocator);
            return PathspecError.InvalidAttributeName;
        }
        const name_owned = allocator.dupe(u8, name_slice) catch {
            state.deinit(allocator);
            return PathspecError.OutOfMemory;
        };
        list.append(allocator, AttrAssignment {
            name: name_owned,
            state: state,
        }) catch {
            allocator.free(name_owned);
            state.deinit(allocator);
            return PathspecError.OutOfMemory;
        };
    }

    return list;
}

fn unescapeAndCheckAttrValue(allocator: std.mem.Allocator, value: []const u8) -> PathspecError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let idx: usize = 0;
    while (idx < value.len) : (idx += 1) {
        let b = value[idx];
        if (b == '\\') {
            idx += 1;
            if (idx >= value.len) {
                return PathspecError.TrailingEscapeInAttrValue;
            }
            b = value[idx];
        }
        if (!isValidAttrValue(b)) {
            return PathspecError.InvalidAttributeValue;
        }
        out.append(allocator, b) catch return PathspecError.OutOfMemory;
    }
    return out.toOwnedSlice(allocator) catch return PathspecError.OutOfMemory;
}

/// Returns `true` if `byte` is valid inside a git pathspec attribute value.
pub fn isValidAttrValue(byte: u8) -> bool {
    return std.ascii.isAlphanumeric(byte) or byte == ',' or byte == '-' or byte == '_';
}

fn isValidAttrName(name: []const u8) -> bool {
    if (name.len == 0 or name[0] == '-') {
        return false;
    }
    for (b of name) {
        if (!(std.ascii.isAlphanumeric(b) or b == '-' or b == '_' or b == '.')) {
            return false;
        }
    }
    return true;
}
