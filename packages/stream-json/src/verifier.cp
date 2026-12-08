import { isSpace, isDigit, hexVal } from "cap:ascii";
import { DEFAULT_MAX_DEPTH } from "./tokens.cp";
const std = @import("std");

pub struct VerifierOptions {
    pub json_streaming: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
}

pub struct VerifyReport {
    pub valid: bool,
    pub line: usize,
    pub column: usize,
    pub offset: usize,
    pub max_depth_seen: usize,
    pub value_count: usize,
    pub reason: []const u8 = "",
}

enum VContainer {
    object,
    array,
}

enum VState {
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
}

pub struct Verifier {
    pub options: VerifierOptions,
    pub stack: std.ArrayList(VContainer),
    pub state: VState = VState.value,
    pub is_key: bool = false,
    pub line: usize = 1,
    pub column: usize = 1,
    pub offset: usize = 0,
    pub max_depth_seen: usize = 0,
    pub value_count: usize = 0,
    pub uni_rem: usize = 0,
    pub last_num_dot: bool = false,
    pub lit_target: []const u8 = "",
    pub lit_pos: usize = 0,

    pub static fn init(opts: VerifierOptions): Verifier {
        return Verifier{
            .options = opts,
            .stack = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
    }

    fn stopState(*_): VState {
        if (_.stack.items.len == 0) {
            _.value_count += 1;
            return if (_.options.json_streaming) VState.value else VState.done;
        }
        return if (_.stack.items[_.stack.items.len - 1] == VContainer.object) VState.object_stop else VState.array_stop;
    }

    fn fail(reason: []const u8): VerifyReport {
        return VerifyReport{
            .valid = false,
            .line = _.line,
            .column = _.column,
            .offset = _.offset,
            .max_depth_seen = _.max_depth_seen,
            .value_count = _.value_count,
            .reason = reason,
        };
    }

    fn advancePos(*_, c: u8) {
        _.offset += 1;
        if (c == '\n') {
            _.line += 1;
            _.column = 1;
        } else {
            _.column += 1;
        }
    }

    pub fn write(*_, alloc: std.mem.Allocator, chunk: []const u8): !VerifyReport? {
        let i: usize = 0;
        while (i < chunk.len) {
            const c = chunk[i];
            switch (_.state) {
                .in_string => {
                    if (c == '"') {
                        _.state = if (_.is_key) VState.colon else _.stopState();
                        _.advancePos(c);
                        i += 1;
                        continue;
                    }
                    if (c == '\\') {
                        _.state = VState.in_escape;
                        _.advancePos(c);
                        i += 1;
                        continue;
                    }
                    if (c < 0x20) return _.fail("Unescaped control character in string");
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                .in_escape => {
                    switch (c) {
                        '"', '\\', '/', 'b', 'f', 'n', 'r', 't' => _.state = VState.in_string,
                        'u' => { _.uni_rem = 4; _.state = VState.in_unicode; },
                        else => return _.fail("Invalid escape sequence"),
                    }
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                .in_unicode => {
                    if (hexVal(c) == null) return _.fail("Invalid hex digit in unicode escape");
                    _.uni_rem -= 1;
                    if (_.uni_rem == 0) _.state = VState.in_string;
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                .in_num_start => {
                    if (!isDigit(c)) return _.fail("Expected digit after minus sign");
                    _.last_num_dot = false;
                    _.state = if (c == '0') VState.in_num_frac_start else VState.in_num_int;
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                .in_num_int => {
                    if (isDigit(c)) { _.advancePos(c); i += 1; continue; }
                    if (c == '.') { _.last_num_dot = true; _.state = VState.in_num_frac_start; _.advancePos(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = VState.in_num_exp_sign; _.advancePos(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_num_frac_start => {
                    if (_.last_num_dot) {
                        if (!isDigit(c)) return _.fail("Expected digit after decimal point");
                        _.last_num_dot = false;
                        _.state = VState.in_num_frac;
                        _.advancePos(c);
                        i += 1;
                        continue;
                    }
                    if (c == '.') { _.last_num_dot = true; _.advancePos(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = VState.in_num_exp_sign; _.advancePos(c); i += 1; continue; }
                    if (isDigit(c)) return _.fail("Leading zeros are not allowed in JSON numbers");
                    _.state = _.stopState();
                    continue;
                },
                .in_num_frac => {
                    if (isDigit(c)) { _.advancePos(c); i += 1; continue; }
                    if (c == 'e' or c == 'E') { _.state = VState.in_num_exp_sign; _.advancePos(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_num_exp_sign => {
                    if (c == '+' or c == '-') { _.state = VState.in_num_exp_start; _.advancePos(c); i += 1; continue; }
                    if (isDigit(c)) { _.state = VState.in_num_exp; _.advancePos(c); i += 1; continue; }
                    return _.fail("Invalid number exponent");
                },
                .in_num_exp_start => {
                    if (!isDigit(c)) return _.fail("Expected exponent digit");
                    _.state = VState.in_num_exp;
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                .in_num_exp => {
                    if (isDigit(c)) { _.advancePos(c); i += 1; continue; }
                    _.state = _.stopState();
                    continue;
                },
                .in_literal => {
                    if (c != _.lit_target[_.lit_pos]) return _.fail("Invalid literal token");
                    _.lit_pos += 1;
                    if (_.lit_pos == _.lit_target.len) _.state = _.stopState();
                    _.advancePos(c);
                    i += 1;
                    continue;
                },
                else => {},
            }

            if (isSpace(c)) { _.advancePos(c); i += 1; continue; }

            switch (_.state) {
                .value => {
                    if (c == '{') {
                        if (_.stack.items.len >= _.options.max_depth) return _.fail("Maximum nesting depth exceeded");
                        try _.stack.append(alloc, VContainer.object);
                        if (_.stack.items.len > _.max_depth_seen) _.max_depth_seen = _.stack.items.len;
                        _.state = VState.key1;
                    } else if (c == '[') {
                        if (_.stack.items.len >= _.options.max_depth) return _.fail("Maximum nesting depth exceeded");
                        try _.stack.append(alloc, VContainer.array);
                        if (_.stack.items.len > _.max_depth_seen) _.max_depth_seen = _.stack.items.len;
                        _.state = VState.value;
                    } else if (c == ']') {
                        if (_.stack.items.len == 0 or _.stack.items[_.stack.items.len - 1] != VContainer.array) {
                            return _.fail("Unexpected ']'");
                        }
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else if (c == '"') {
                        _.is_key = false;
                        _.state = VState.in_string;
                    } else if (c == '-') {
                        _.state = VState.in_num_start;
                    } else if (isDigit(c)) {
                        _.last_num_dot = false;
                        _.state = if (c == '0') VState.in_num_frac_start else VState.in_num_int;
                    } else if (c == 't') {
                        _.lit_target = "true"; _.lit_pos = 1; _.state = VState.in_literal;
                    } else if (c == 'f') {
                        _.lit_target = "false"; _.lit_pos = 1; _.state = VState.in_literal;
                    } else if (c == 'n') {
                        _.lit_target = "null"; _.lit_pos = 1; _.state = VState.in_literal;
                    } else {
                        return _.fail("Unexpected character where JSON value expected");
                    }
                    _.advancePos(c);
                    i += 1;
                },
                .key1 => {
                    if (c == '}') {
                        * = _.stack.pop();
                        _.state = _.stopState();
                    } else if (c == '"') {
                        _.is_key = true;
                        _.state = VState.in_string;
                    } else {
                        return _.fail("Expected object key or '}'");
                    }
                    _.advancePos(c);
                    i += 1;
                },
                .key => {
                    if (c != '"') return _.fail("Expected object key string");
                    _.is_key = true;
                    _.state = VState.in_string;
                    _.advancePos(c);
                    i += 1;
                },
                .colon => {
                    if (c != ':') return _.fail("Expected ':' after object key");
                    _.state = VState.value;
                    _.advancePos(c);
                    i += 1;
                },
                .object_stop => {
                    if (c == ',') _.state = VState.key
                    else if (c == '}') { * = _.stack.pop(); _.state = _.stopState(); }
                    else return _.fail("Expected ',' or '}' in object");
                    _.advancePos(c);
                    i += 1;
                },
                .array_stop => {
                    if (c == ',') _.state = VState.value
                    else if (c == ']') { * = _.stack.pop(); _.state = _.stopState(); }
                    else return _.fail("Expected ',' or ']' in array");
                    _.advancePos(c);
                    i += 1;
                },
                .done => return _.fail("Unexpected trailing data after JSON value"),
                else => return _.fail("Unexpected verifier state"),
            }
        }
        return null;
    }

    pub fn end(*_): VerifyReport {
        if (_.state == VState.in_num_int or _.state == VState.in_num_frac or _.state == VState.in_num_exp or
            (_.state == VState.in_num_frac_start and !_.last_num_dot))
        {
            _.state = _.stopState();
        }
        if (_.stack.items.len != 0) return _.fail("Unexpected end of input inside container");
        if (_.state != VState.done and !(_.options.json_streaming and _.state == VState.value)) {
            return _.fail("Incomplete JSON value at end of input");
        }
        return VerifyReport{
            .valid = true,
            .line = _.line,
            .column = _.column,
            .offset = _.offset,
            .max_depth_seen = _.max_depth_seen,
            .value_count = _.value_count,
        };
    }
}
