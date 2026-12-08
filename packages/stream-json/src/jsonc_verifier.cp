import { isSpace, isDigit, hexVal } from "cap:ascii";
import { TokenName, Token, DEFAULT_MAX_DEPTH, writeJsonEscaped } from "./tokens.cp";
const std = @import("std");

pub struct JsoncVerifierOptions {
    pub allow_trailing_commas: bool = true,
    pub json_streaming: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
}

pub struct JsoncVerifyReport {
    pub valid: bool,
    pub line: usize,
    pub column: usize,
    pub offset: usize,
    pub max_depth_seen: usize,
    pub value_count: usize,
    pub comment_count: usize,
    pub trailing_comma_count: usize,
    pub reason: []const u8 = "",
}

enum JcContainer {
    object,
    array,
}

enum JcState {
    value,
    key1,
    key,
    colon,
    object_stop,
    array_stop,
    done,
    in_string,
    in_escape,
    in_unicode,
    in_num_start,
    in_num_int,
    in_num_frac_start,
    in_num_frac,
    in_num_exp_sign,
    in_num_exp_start,
    in_num_exp,
    in_literal,
    in_slash,
    in_line_comment,
    in_block_comment,
    in_block_comment_star,
}

pub struct JsoncVerifier {
    pub options: JsoncVerifierOptions,
    pub stack: std.ArrayList(JcContainer),
    pub state: JcState = JcState.value,
    pub saved_state: JcState = JcState.value,
    pub is_key: bool = false,
    pub line: usize = 1,
    pub column: usize = 1,
    pub offset: usize = 0,
    pub max_depth_seen: usize = 0,
    pub value_count: usize = 0,
    pub comment_count: usize = 0,
    pub trailing_comma_count: usize = 0,
    pub uni_rem: usize = 0,
    pub last_num_dot: bool = false,
    pub lit_target: []const u8 = "",
    pub lit_pos: usize = 0,

    pub static fn init(opts: JsoncVerifierOptions): JsoncVerifier {
        return JsoncVerifier{
            .options = opts,
            .stack = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
    }

    fn stopState(*_): JcState {
        if (_.stack.items.len == 0) {
            _.value_count += 1;
            return if (_.options.json_streaming) JcState.value else JcState.done;
        }
        return if (_.stack.items[_.stack.items.len - 1] == JcContainer.object) JcState.object_stop else JcState.array_stop;
    }

    fn fail(reason: []const u8): JsoncVerifyReport {
        return JsoncVerifyReport{
            .valid = false,
            .line = _.line,
            .column = _.column,
            .offset = _.offset,
            .max_depth_seen = _.max_depth_seen,
            .value_count = _.value_count,
            .comment_count = _.comment_count,
            .trailing_comma_count = _.trailing_comma_count,
            .reason = reason,
        };
    }

    fn advance(*_, c: u8) {
        _.offset += 1;
        if (c == '\n') {
            _.line += 1;
            _.column = 1;
        } else {
            _.column += 1;
        }
    }

    pub fn write(*_, alloc: std.mem.Allocator, chunk: []const u8): !JsoncVerifyReport? {
        let i: usize = 0;
        while (i < chunk.len) {
            const c = chunk[i];
            switch (_.state) {
                .in_slash => {
                    if (c == '/') {
                        _.comment_count += 1;
                        _.state = JcState.in_line_comment;
                        _.advance(c);
                        i += 1;
                        continue;
                    }
                    if (c == '*') {
                        _.comment_count += 1;
                        _.state = JcState.in_block_comment;
                        _.advance(c);
                        i += 1;
                        continue;
                    }
                    return _.fail("Expected '/' or '*' to start JSONC comment");
                },
                .in_line_comment => {
                    _.advance(c);
                    i += 1;
                    if (c == '\n') _.state = _.saved_state;
                    continue;
                },
                .in_block_comment => {
                    if (c == '*') _.state = JcState.in_block_comment_star;
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_block_comment_star => {
                    if (c == '/') {
                        _.state = _.saved_state;
                    } else if (c != '*') {
                        _.state = JcState.in_block_comment;
                    }
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_string => {
                    if (c == '"') {
                        _.state = if (_.is_key) JcState.colon else _.stopState();
                        _.advance(c);
                        i += 1;
                        continue;
                    }
                    if (c == '\\') {
                        _.state = JcState.in_escape;
                        _.advance(c);
                        i += 1;
                        continue;
                    }
                    if (c < 0x20) return _.fail("Unescaped control character in string");
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_escape => {
                    switch (c) {
                        '"', '\\', '/', 'b', 'f', 'n', 'r', 't' => _.state = JcState.in_string,
                        'u' => { _.uni_rem = 4; _.state = JcState.in_unicode; },
                        else => return _.fail("Invalid escape sequence"),
                    }
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_unicode => {
                    if (hexVal(c) == null) return _.fail("Invalid unicode escape");
                    _.uni_rem -= 1;
                    if (_.uni_rem == 0) _.state = JcState.in_string;
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_num_start => {
                    if (!isDigit(c)) return _.fail("Expected digit after minus sign");
                    _.last_num_dot = false;
                    _.state = if (c == '0') JcState.in_num_frac_start else JcState.in_num_int;
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_num_int => {
                    if (isDigit(c)) { _.advance(c); i += 1; continue; }
                    if (c == '.') { _.last_num_dot = true; _.state = JcState.in_num_frac_start; _.advance(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = JcState.in_num_exp_sign; _.advance(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_num_frac_start => {
                    if (_.last_num_dot) {
                        if (!isDigit(c)) return _.fail("Expected digit after decimal point");
                        _.last_num_dot = false;
                        _.state = JcState.in_num_frac;
                        _.advance(c);
                        i += 1;
                        continue;
                    }
                    if (c == '.') { _.last_num_dot = true; _.advance(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = JcState.in_num_exp_sign; _.advance(c); i += 1; continue; }
                    if (isDigit(c)) return _.fail("Leading zeros not allowed");
                    _.state = _.stopState();
                    continue;
                },
                .in_num_frac => {
                    if (isDigit(c)) { _.advance(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = JcState.in_num_exp_sign; _.advance(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_num_exp_sign => {
                    if (c == '+' or c == '-') { _.state = JcState.in_num_exp_start; _.advance(c); i += 1; continue; }
                    if (isDigit(c)) { _.state = JcState.in_num_exp; _.advance(c); i += 1; continue; }
                    return _.fail("Invalid exponent");
                },
                .in_num_exp_start => {
                    if (!isDigit(c)) return _.fail("Expected exponent digit");
                    _.state = JcState.in_num_exp;
                    _.advance(c);
                    i += 1;
                    continue;
                },
                .in_num_exp => {
                    if (isDigit(c)) { _.advance(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_literal => {
                    if (c != _.lit_target[_.lit_pos]) return _.fail("Invalid literal");
                    _.lit_pos += 1;
                    if (_.lit_pos == _.lit_target.len) _.state = _.stopState();
                    _.advance(c);
                    i += 1;
                    continue;
                },
                else => {},
            }

            if (isSpace(c)) { _.advance(c); i += 1; continue; }
            if (c == '/') {
                _.saved_state = _.state;
                _.state = JcState.in_slash;
                _.advance(c);
                i += 1;
                continue;
            }

            switch (_.state) {
                .value => {
                    if (c == '{') {
                        if (_.stack.items.len >= _.options.max_depth) return _.fail("Max depth exceeded");
                        try _.stack.append(alloc, JcContainer.object);
                        if (_.stack.items.len > _.max_depth_seen) _.max_depth_seen = _.stack.items.len;
                        _.state = JcState.key1;
                    } else if (c == '[') {
                        if (_.stack.items.len >= _.options.max_depth) return _.fail("Max depth exceeded");
                        try _.stack.append(alloc, JcContainer.array);
                        if (_.stack.items.len > _.max_depth_seen) _.max_depth_seen = _.stack.items.len;
                        _.state = JcState.value;
                    } else if (c == ']') {
                        if (_.stack.items.len == 0 or _.stack.items[_.stack.items.len - 1] != JcContainer.array) {
                            return _.fail("Unexpected ']'");
                        }
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else if (c == '"') {
                        _.is_key = false;
                        _.state = JcState.in_string;
                    } else if (c == '-') {
                        _.state = JcState.in_num_start;
                    } else if (isDigit(c)) {
                        _.last_num_dot = false;
                        _.state = if (c == '0') JcState.in_num_frac_start else JcState.in_num_int;
                    } else if (c == 't') {
                        _.lit_target = "true"; _.lit_pos = 1; _.state = JcState.in_literal;
                    } else if (c == 'f') {
                        _.lit_target = "false"; _.lit_pos = 1; _.state = JcState.in_literal;
                    } else if (c == 'n') {
                        _.lit_target = "null"; _.lit_pos = 1; _.state = JcState.in_literal;
                    } else {
                        return _.fail("Unexpected character in JSONC value");
                    }
                    _.advance(c);
                    i += 1;
                },
                .key1 => {
                    if (c == '}') {
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else if (c == '"') {
                        _.is_key = true;
                        _.state = JcState.in_string;
                    } else {
                        return _.fail("Expected key or '}'");
                    }
                    _.advance(c);
                    i += 1;
                },
                .key => {
                    if (c == '}' and _.options.allow_trailing_commas) {
                        _.trailing_comma_count += 1;
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else if (c == '"') {
                        _.is_key = true;
                        _.state = JcState.in_string;
                    } else {
                        return _.fail("Expected object key");
                    }
                    _.advance(c);
                    i += 1;
                },
                .colon => {
                    if (c != ':') return _.fail("Expected ':'");
                    _.state = JcState.value;
                    _.advance(c);
                    i += 1;
                },
                .object_stop => {
                    if (c == ',') _.state = JcState.key
                    else if (c == '}') { * = _.stack.pop(); _.state = _.stopState(); }
                    else return _.fail("Expected ',' or '}'");
                    _.advance(c);
                    i += 1;
                },
                .array_stop => {
                    if (c == ',') {
                        _.state = JcState.value;
                    } else if (c == ']') {
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else {
                        return _.fail("Expected ',' or ']'");
                    }
                    _.advance(c);
                    i += 1;
                },
                .done => return _.fail("Unexpected trailing content"),
                else => return _.fail("Invalid verifier state"),
            }
        }
        return null;
    }

    pub fn end(*_): JsoncVerifyReport {
        if (_.state == JcState.in_line_comment) _.state = _.saved_state;
        if (_.state == JcState.in_block_comment or _.state == JcState.in_block_comment_star) {
            return _.fail("Unterminated block comment");
        }
        if (_.state == JcState.in_num_int or _.state == JcState.in_num_frac or _.state == JcState.in_num_exp or
            (_.state == JcState.in_num_frac_start and !_.last_num_dot))
        {
            _.state = _.stopState();
        }
        if (_.stack.items.len != 0) return _.fail("Unexpected EOF inside container");
        if (_.state != JcState.done and !(_.options.json_streaming and _.state == JcState.value)) {
            return _.fail("Incomplete JSONC value at EOF");
        }
        return JsoncVerifyReport{
            .valid = true,
            .line = _.line,
            .column = _.column,
            .offset = _.offset,
            .max_depth_seen = _.max_depth_seen,
            .value_count = _.value_count,
            .comment_count = _.comment_count,
            .trailing_comma_count = _.trailing_comma_count,
        };
    }
}

pub struct JsoncStringer {
    pub out: std.ArrayList(u8),
    pub indent: usize = 2,
    pub depth: usize = 0,
    pub need_comma: std.ArrayList(bool),
    pub after_key: bool = false,

    pub static fn init(indent: usize): JsoncStringer {
        return JsoncStringer{
            .out = .empty,
            .indent = indent,
            .need_comma = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.out.deinit(alloc);
        _.need_comma.deinit(alloc);
    }

    fn writeNewlineIndent(*_, alloc: std.mem.Allocator): !void {
        if (_.indent == 0) return;
        try _.out.append(alloc, '\n');
        let k: usize = 0;
        while (k < _.depth * _.indent) {
            try _.out.append(alloc, ' ');
            k += 1;
        }
    }

    fn beforeVal(*_, alloc: std.mem.Allocator): !void {
        if (_.after_key) {
            try _.out.appendSlice(alloc, if (_.indent > 0) ": " else ":");
            _.after_key = false;
            return;
        }
        if (_.need_comma.items.len > 0) {
            if (_.need_comma.items[_.need_comma.items.len - 1]) {
                try _.out.append(alloc, ',');
            }
            _.need_comma.items[_.need_comma.items.len - 1] = true;
            try _.writeNewlineIndent(alloc);
        }
    }

    pub fn consume(*_, alloc: std.mem.Allocator, tok: Token): !void {
        switch (tok.name) {
            .comment => {
                try _.out.appendSlice(alloc, "/*");
                try _.out.appendSlice(alloc, tok.value);
                try _.out.appendSlice(alloc, "*/");
                if (_.indent > 0) try _.out.append(alloc, '\n');
            },
            .startObject => {
                try _.beforeVal(alloc);
                try _.out.append(alloc, '{');
                _.depth += 1;
                try _.need_comma.append(alloc, false);
            },
            .endObject => {
                const had = if (_.need_comma.items.len > 0) _.need_comma.pop().? else false;
                if (_.depth > 0) _.depth -= 1;
                if (had) try _.writeNewlineIndent(alloc);
                try _.out.append(alloc, '}');
            },
            .startArray => {
                try _.beforeVal(alloc);
                try _.out.append(alloc, '[');
                _.depth += 1;
                try _.need_comma.append(alloc, false);
            },
            .endArray => {
                const had = if (_.need_comma.items.len > 0) _.need_comma.pop().? else false;
                if (_.depth > 0) _.depth -= 1;
                if (had) try _.writeNewlineIndent(alloc);
                try _.out.append(alloc, ']');
            },
            .keyValue => {
                if (_.need_comma.items.len > 0) {
                    if (_.need_comma.items[_.need_comma.items.len - 1]) try _.out.append(alloc, ',');
                    _.need_comma.items[_.need_comma.items.len - 1] = true;
                    try _.writeNewlineIndent(alloc);
                }
                try writeJsonEscaped(alloc, &_.out, tok.value);
                _.after_key = true;
            },
            .stringValue => {
                try _.beforeVal(alloc);
                try writeJsonEscaped(alloc, &_.out, tok.value);
            },
            .numberValue => {
                try _.beforeVal(alloc);
                try _.out.appendSlice(alloc, tok.value);
            },
            .nullValue => { try _.beforeVal(alloc); try _.out.appendSlice(alloc, "null"); },
            .trueValue => { try _.beforeVal(alloc); try _.out.appendSlice(alloc, "true"); },
            .falseValue => { try _.beforeVal(alloc); try _.out.appendSlice(alloc, "false"); },
            else => {},
        }
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.out.toOwnedSlice(alloc);
    }
}
