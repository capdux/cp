// Semantic Tokens Builder & Delta Edit Computation
// Ported from vscode-languageserver@11.0.2 (lib/common/semanticTokens.js)

const std = @import("std");
import {
    SemanticTokens,
    SemanticTokensEdit,
    SemanticTokensDelta,
} from "../../vscode-languageserver-protocol/src/index.cp";

pub struct OwnedSemanticTokens {
    resultId: []u8;
    data: []u32;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.resultId); }
        unsafe { _.allocator.free(_.data); }
    }

    pub fn asProtocol(): SemanticTokens {
        return SemanticTokens{
            .resultId = _.resultId,
            .data = _.data,
        };
    }
}

pub struct OwnedSemanticTokensEdit {
    start: u32;
    deleteCount: u32;
    data: []u32;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
    }

    pub fn asProtocol(): SemanticTokensEdit {
        return SemanticTokensEdit{
            .start = _.start,
            .deleteCount = _.deleteCount,
            .data = _.data,
        };
    }
}

pub struct OwnedSemanticTokensDelta {
    resultId: []u8;
    edits: []OwnedSemanticTokensEdit;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.resultId); }
        let i: usize = 0;
        while (i < _.edits.len) : (i += 1) {
            _.edits[i].deinit();
        }
        unsafe { _.allocator.free(_.edits); }
    }
}

pub union(enum) SemanticTokensBuildResult {
    full: OwnedSemanticTokens,
    delta: OwnedSemanticTokensDelta,

    pub fn deinit(*_) {
        switch (_.*) {
            .full => |*f| f.deinit(),
            .delta => |*d| d.deinit(),
        }
    }
}

pub struct SemanticTokensBuilder {
    allocator: std.mem.Allocator;
    id_counter: u64 = 0;
    prev_line: u32 = 0;
    prev_char: u32 = 0;
    data: std.ArrayList(u32);
    prev_result_id: ([]u8)? = null;
    prev_data: ([]u32)? = null;

    pub static fn init(allocator: std.mem.Allocator): SemanticTokensBuilder {
        return SemanticTokensBuilder{
            .allocator = allocator,
            .data = std.ArrayList(u32).empty,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
        if (pid := _.prev_result_id) {
            unsafe { _.allocator.free(pid); }
        }
        if (pdata := _.prev_data) {
            unsafe { _.allocator.free(pdata); }
        }
    }

    pub fn initialize(*_) {
        _.prev_line = 0;
        _.prev_char = 0;
        _.data.clearRetainingCapacity();
    }

    pub fn push(*_, line: u32, char: u32, length: u32, token_type: u32, token_modifiers: u32): void! {
        let push_line = line;
        let push_char = char;
        if (_.data.items.len > 0) {
            push_line -= _.prev_line;
            if (push_line == 0) {
                push_char -= _.prev_char;
            }
        }
        try _.data.append(_.allocator, push_line);
        try _.data.append(_.allocator, push_char);
        try _.data.append(_.allocator, length);
        try _.data.append(_.allocator, token_type);
        try _.data.append(_.allocator, token_modifiers);
        _.prev_line = line;
        _.prev_char = char;
    }

    pub fn pushEncoded(*_, encoded: []const u32): void! {
        let i: usize = 0;
        while (i + 5 <= encoded.len) : (i += 5) {
            try _.push(encoded[i], encoded[i + 1], encoded[i + 2], encoded[i + 3], encoded[i + 4]);
        }
    }

    pub fn tokenCount(): usize {
        return _.data.items.len / 5;
    }

    pub fn previousResult(*_, id: []const u8): void! {
        if (_.prev_result_id != null and std.mem.eql(u8, _.prev_result_id.?, id)) {
            _.initialize();
            return;
        }
        if (pid := _.prev_result_id) {
            unsafe { _.allocator.free(pid); }
            _.prev_result_id = null;
        }
        if (pdata := _.prev_data) {
            unsafe { _.allocator.free(pdata); }
            _.prev_data = null;
        }
        _.initialize();
    }

    fn nextId(*_): ([]u8)! {
        _.id_counter += 1;
        return try std.fmt.allocPrint(_.allocator, "{d}", .{_.id_counter});
    }

    pub fn build(*_): OwnedSemanticTokens! {
        const id = try _.nextId();
        errdefer { unsafe { _.allocator.free(id); } }
        const owned_data = try unsafe { _.allocator.dupe(u32, _.data.items) };
        errdefer { unsafe { _.allocator.free(owned_data); } }

        // Save snapshot for subsequent delta computation
        if (pid := _.prev_result_id) { unsafe { _.allocator.free(pid); } }
        if (pdata := _.prev_data) { unsafe { _.allocator.free(pdata); } }
        _.prev_result_id = try unsafe { _.allocator.dupe(u8, id) };
        _.prev_data = try unsafe { _.allocator.dupe(u32, owned_data) };

        _.initialize();
        return OwnedSemanticTokens{
            .resultId = id,
            .data = owned_data,
            .allocator = _.allocator,
        };
    }

    pub fn canBuildEdits(): bool {
        return _.prev_data != null;
    }

    pub fn buildEdits(*_): SemanticTokensBuildResult! {
        if (_.prev_data == null) {
            return SemanticTokensBuildResult{ .full = try _.build() };
        }
        const prev = _.prev_data.?;
        const curr = _.data.items;
        const prev_len = prev.len;
        const curr_len = curr.len;

        let start_idx: usize = 0;
        while (start_idx < prev_len and start_idx < curr_len and prev[start_idx] == curr[start_idx]) {
            start_idx += 1;
        }

        if (start_idx == prev_len and start_idx == curr_len) {
            // Identical tokens: empty edit list
            const id = try _.nextId();
            errdefer { unsafe { _.allocator.free(id); } }
            const empty_edits = try unsafe { _.allocator.alloc(OwnedSemanticTokensEdit, 0) };
            if (pid := _.prev_result_id) { unsafe { _.allocator.free(pid); } }
            _.prev_result_id = try unsafe { _.allocator.dupe(u8, id) };
            _.initialize();
            return SemanticTokensBuildResult{
                .delta = OwnedSemanticTokensDelta{
                    .resultId = id,
                    .edits = empty_edits,
                    .allocator = _.allocator,
                },
            };
        }

        let end_prev = prev_len;
        let end_curr = curr_len;
        while (end_prev > start_idx and end_curr > start_idx and prev[end_prev - 1] == curr[end_curr - 1]) {
            end_prev -= 1;
            end_curr -= 1;
        }

        const delete_count = (end_prev - start_idx) as u32;
        const insert_slice = curr[start_idx..end_curr];
        const insert_data = try unsafe { _.allocator.dupe(u32, insert_slice) };
        errdefer { unsafe { _.allocator.free(insert_data); } }

        let edits = try unsafe { _.allocator.alloc(OwnedSemanticTokensEdit, 1) };
        errdefer { unsafe { _.allocator.free(edits); } }
        edits[0] = OwnedSemanticTokensEdit{
            .start = start_idx as u32,
            .deleteCount = delete_count,
            .data = insert_data,
            .allocator = _.allocator,
        };

        const id = try _.nextId();
        errdefer { unsafe { _.allocator.free(id); } }

        // Update snapshot to current
        if (pid := _.prev_result_id) { unsafe { _.allocator.free(pid); } }
        if (pdata := _.prev_data) { unsafe { _.allocator.free(pdata); } }
        _.prev_result_id = try unsafe { _.allocator.dupe(u8, id) };
        _.prev_data = try unsafe { _.allocator.dupe(u32, curr) };
        _.initialize();

        return SemanticTokensBuildResult{
            .delta = OwnedSemanticTokensDelta{
                .resultId = id,
                .edits = edits,
                .allocator = _.allocator,
            },
        };
    }
}
