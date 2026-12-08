import { strEq } from "cap:ascii";
import {
    TokenName,
    Token,
    ValueKind,
    ObjectField,
    StreamValue,
    PathPart,
    PathStack,
    DEFAULT_MAX_DEPTH,
} from "./tokens.cp";
import { PathMatcher } from "./filters.cp";
const std = @import("std");

pub struct FlexAssemblerOptions {
    pub number_as_string: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
    pub include_matcher: PathMatcher? = null,
    pub exclude_matcher: PathMatcher? = null,
    pub keep_empty_containers: bool = true,
}

enum FlexFrameKind {
    object,
    array,
}

struct FlexFrame {
    kind: FlexFrameKind,
    obj_fields: std.ArrayList(ObjectField),
    arr_items: std.ArrayList(StreamValue),
    pending_key: ([]const u8)? = null,
    next_index: usize = 0,
    has_path_entry: bool = false,
}

pub struct FlexAssembler {
    pub options: FlexAssemblerOptions,
    pub stack: std.ArrayList(FlexFrame),
    pub path: PathStack,
    pub current: StreamValue? = null,
    pub done: bool = true,
    pub skip_depth: usize? = null,
    pub assembled_count: usize = 0,
    pub skipped_count: usize = 0,

    pub static fn init(opts: FlexAssemblerOptions): FlexAssembler {
        return FlexAssembler{
            .options = opts,
            .stack = .empty,
            .path = PathStack.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stack.deinit(alloc);
        _.path.deinit(alloc);
    }

    pub fn depth(): usize {
        return _.stack.items.len;
    }

    pub fn currentPathString(alloc: std.mem.Allocator, sep: u8): ![]u8 {
        return _.path.formatPath(alloc, sep);
    }

    fn shouldSkipCurrentPath(): bool {
        if (_.options.exclude_matcher != null) {
            if (_.options.exclude_matcher.?.matches(_.path.parts.items)) return true;
        }
        return false;
    }

    fn enterContainerElement(*_, alloc: std.mem.Allocator): !void {
        if (_.stack.items.len == 0) return;
        let top = &_.stack.items[_.stack.items.len - 1];
        if (top.kind == FlexFrameKind.array) {
            try _.path.pushIndex(alloc, top.next_index);
            top.next_index += 1;
            top.has_path_entry = true;
        }
    }

    fn leaveContainerElement(*_) {
        if (_.stack.items.len == 0) return;
        let top = &_.stack.items[_.stack.items.len - 1];
        if (top.has_path_entry) {
            * = _.path.pop();
            top.has_path_entry = false;
        }
        if (top.kind == FlexFrameKind.object) {
            top.pending_key = null;
        }
    }

    fn saveValue(*_, alloc: std.mem.Allocator, val: StreamValue): !void {
        if (_.stack.items.len == 0) {
            _.current = val;
            _.done = true;
            _.assembled_count += 1;
            return;
        }
        let top = &_.stack.items[_.stack.items.len - 1];
        if (top.kind == FlexFrameKind.array) {
            try top.arr_items.append(alloc, val);
        } else {
            const k = top.pending_key orelse "";
            try top.obj_fields.append(alloc, ObjectField{ .key = k, .value = val });
        }
        _.leaveContainerElement();
    }

    pub fn consume(*_, alloc: std.mem.Allocator, tok: Token): !StreamValue? {
        if (_.skip_depth != null) {
            if (tok.name == TokenName.startObject or tok.name == TokenName.startArray) {
                try _.stack.append(alloc, FlexFrame{
                    .kind = if (tok.name == TokenName.startObject) FlexFrameKind.object else FlexFrameKind.array,
                    .obj_fields = .empty,
                    .arr_items = .empty,
                });
            } else if (tok.name == TokenName.endObject or tok.name == TokenName.endArray) {
                const cur_d = _.stack.items.len;
                if (_.stack.items.len > 0) * = _.stack.pop();
                if (cur_d == _.skip_depth.?) {
                    _.skip_depth = null;
                    _.leaveContainerElement();
                }
            }
            return null;
        }

        switch (tok.name) {
            .keyValue => {
                if (_.stack.items.len > 0) {
                    let top = &_.stack.items[_.stack.items.len - 1];
                    if (top.kind == FlexFrameKind.object) {
                        if (top.has_path_entry) * = _.path.pop();
                        top.pending_key = tok.value;
                        try _.path.pushKey(alloc, tok.value);
                        top.has_path_entry = true;
                    }
                }
            },
            .startObject => {
                if (_.stack.items.len >= _.options.max_depth) return error.MaxDepthExceeded;
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    try _.stack.append(alloc, FlexFrame{
                        .kind = FlexFrameKind.object,
                        .obj_fields = .empty,
                        .arr_items = .empty,
                    });
                    _.skip_depth = _.stack.items.len;
                    return null;
                }
                _.done = false;
                try _.stack.append(alloc, FlexFrame{
                    .kind = FlexFrameKind.object,
                    .obj_fields = .empty,
                    .arr_items = .empty,
                });
            },
            .endObject => {
                if (_.stack.items.len == 0) return error.AssemblerStackUnderflow;
                let frame = _.stack.pop().?;
                const fields = try frame.obj_fields.toOwnedSlice(alloc);
                if (fields.len == 0 and !_.options.keep_empty_containers and _.stack.items.len > 0) {
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.obj(fields));
                if (_.done) return _.current;
            },
            .startArray => {
                if (_.stack.items.len >= _.options.max_depth) return error.MaxDepthExceeded;
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    try _.stack.append(alloc, FlexFrame{
                        .kind = FlexFrameKind.array,
                        .obj_fields = .empty,
                        .arr_items = .empty,
                    });
                    _.skip_depth = _.stack.items.len;
                    return null;
                }
                _.done = false;
                try _.stack.append(alloc, FlexFrame{
                    .kind = FlexFrameKind.array,
                    .obj_fields = .empty,
                    .arr_items = .empty,
                });
            },
            .endArray => {
                if (_.stack.items.len == 0) return error.AssemblerStackUnderflow;
                let frame = _.stack.pop().?;
                const items = try frame.arr_items.toOwnedSlice(alloc);
                if (items.len == 0 and !_.options.keep_empty_containers and _.stack.items.len > 0) {
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.arr(items));
                if (_.done) return _.current;
            },
            .stringValue => {
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.str(tok.value));
                if (_.done) return _.current;
            },
            .numberValue => {
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    _.leaveContainerElement();
                    return null;
                }
                if (_.options.number_as_string) {
                    try _.saveValue(alloc, StreamValue.str(tok.value));
                } else {
                    const num = std.fmt.parseFloat(f64, tok.value) catch 0.0;
                    try _.saveValue(alloc, StreamValue.number(num));
                }
                if (_.done) return _.current;
            },
            .nullValue => {
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.nullVal());
                if (_.done) return _.current;
            },
            .trueValue => {
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.boolean(true));
                if (_.done) return _.current;
            },
            .falseValue => {
                try _.enterContainerElement(alloc);
                if (_.shouldSkipCurrentPath()) {
                    _.skipped_count += 1;
                    _.leaveContainerElement();
                    return null;
                }
                try _.saveValue(alloc, StreamValue.boolean(false));
                if (_.done) return _.current;
            },
            else => {},
        }
        return null;
    }

    pub fn consumeAll(*_, alloc: std.mem.Allocator, tokens: []const Token): ![]StreamValue {
        let out: std.ArrayList(StreamValue) = .empty;
        for (tok of tokens) {
            const v = try _.consume(alloc, tok);
            if (v != null) try out.append(alloc, v.?);
        }
        return out.toOwnedSlice(alloc);
    }
}

pub struct TokenEventCounts {
    pub start_object: usize = 0,
    pub end_object: usize = 0,
    pub start_array: usize = 0,
    pub end_array: usize = 0,
    pub key_value: usize = 0,
    pub string_value: usize = 0,
    pub number_value: usize = 0,
    pub null_value: usize = 0,
    pub true_value: usize = 0,
    pub false_value: usize = 0,
    pub comment_value: usize = 0,
}

pub struct TokenEmitter {
    pub counts: TokenEventCounts = TokenEventCounts{},
    pub emitted_keys: std.ArrayList([]const u8),

    pub static fn init(): TokenEmitter {
        return TokenEmitter{
            .emitted_keys = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.emitted_keys.deinit(alloc);
    }

    pub fn emit(*_, alloc: std.mem.Allocator, tok: Token): !void {
        switch (tok.name) {
            .startObject => _.counts.start_object += 1,
            .endObject => _.counts.end_object += 1,
            .startArray => _.counts.start_array += 1,
            .endArray => _.counts.end_array += 1,
            .keyValue => {
                _.counts.key_value += 1;
                try _.emitted_keys.append(alloc, tok.value);
            },
            .stringValue => _.counts.string_value += 1,
            .numberValue => _.counts.number_value += 1,
            .nullValue => _.counts.null_value += 1,
            .trueValue => _.counts.true_value += 1,
            .falseValue => _.counts.false_value += 1,
            .comment => _.counts.comment_value += 1,
            else => {},
        }
    }

    pub fn emitAll(*_, alloc: std.mem.Allocator, tokens: []const Token): !void {
        for (t of tokens) try _.emit(alloc, t);
    }
}
