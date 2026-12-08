// Structured UI Message Store, Tool Approval Queue, Conversation Exporters,
// and Multi-Tab Session Snapshot Persistence (ai@7.1.1 UI Layer in pure CP).

import {
    appendEscapedJsonString,
    currentTimeMs,
    fnv1aHash64,
    containsStr,
    startsWith,
    trimWhitespace,
    eqlIgnoreCase,
} from "./util.cp";
const std = @import("std");

// ============================================================================
// Section 1: Core UI Message, Part, Structured Diff & Revision Types
// ============================================================================

pub enum UIRole {
    System, User, Assistant, Tool, Data,
    pub fn toString(): string {
        return switch (_) { .System => "system", .User => "user", .Assistant => "assistant", .Tool => "tool", .Data => "data" };
    }
    pub static fn fromString(s: string): UIRole {
        if (eqlIgnoreCase(s, "system")) { return .System; }
        if (eqlIgnoreCase(s, "assistant")) { return .Assistant; }
        if (eqlIgnoreCase(s, "tool")) { return .Tool; }
        if (eqlIgnoreCase(s, "data")) { return .Data; }
        return .User;
    }
}

pub enum UIPartKind {
    Text, Reasoning, ToolCall, ToolResult, SourceUrl, File, StepStart, Data,
    pub fn toString(): string {
        return switch (_) {
            .Text => "text", .Reasoning => "reasoning", .ToolCall => "tool-call", .ToolResult => "tool-result",
            .SourceUrl => "source-url", .File => "file", .StepStart => "step-start", .Data => "data",
        };
    }
    pub static fn fromString(s: string): UIPartKind {
        if (eqlIgnoreCase(s, "reasoning")) { return .Reasoning; }
        if (eqlIgnoreCase(s, "tool-call")) { return .ToolCall; }
        if (eqlIgnoreCase(s, "tool-result")) { return .ToolResult; }
        if (eqlIgnoreCase(s, "source-url")) { return .SourceUrl; }
        if (eqlIgnoreCase(s, "file")) { return .File; }
        if (eqlIgnoreCase(s, "step-start")) { return .StepStart; }
        if (eqlIgnoreCase(s, "data")) { return .Data; }
        return .Text;
    }
}

pub enum UIToolState {
    InputStreaming, InputAvailable, ApprovalRequested, ApprovalApproved, ApprovalDenied, OutputAvailable, OutputError,
    pub fn toString(): string {
        return switch (_) {
            .InputStreaming => "input-streaming", .InputAvailable => "input-available",
            .ApprovalRequested => "approval-requested", .ApprovalApproved => "approval-approved",
            .ApprovalDenied => "approval-denied", .OutputAvailable => "output-available", .OutputError => "output-error",
        };
    }
    pub static fn fromString(s: string): UIToolState {
        if (eqlIgnoreCase(s, "input-streaming")) { return .InputStreaming; }
        if (eqlIgnoreCase(s, "approval-requested")) { return .ApprovalRequested; }
        if (eqlIgnoreCase(s, "approval-approved")) { return .ApprovalApproved; }
        if (eqlIgnoreCase(s, "approval-denied")) { return .ApprovalDenied; }
        if (eqlIgnoreCase(s, "output-available")) { return .OutputAvailable; }
        if (eqlIgnoreCase(s, "output-error")) { return .OutputError; }
        return .InputAvailable;
    }
}

pub enum UIMessageStatus {
    Optimistic, Streaming, Committed, Error, Aborted, Deleted,
    pub fn toString(): string {
        return switch (_) {
            .Optimistic => "optimistic", .Streaming => "streaming", .Committed => "committed",
            .Error => "error", .Aborted => "aborted", .Deleted => "deleted",
        };
    }
    pub static fn fromString(s: string): UIMessageStatus {
        if (eqlIgnoreCase(s, "optimistic")) { return .Optimistic; }
        if (eqlIgnoreCase(s, "streaming")) { return .Streaming; }
        if (eqlIgnoreCase(s, "error")) { return .Error; }
        if (eqlIgnoreCase(s, "aborted")) { return .Aborted; }
        if (eqlIgnoreCase(s, "deleted")) { return .Deleted; }
        return .Committed;
    }
}

pub struct StoreUIMessagePart {
    part_id: string = "",
    kind: UIPartKind = .Text,
    text: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    tool_state: UIToolState = .InputAvailable,
    input_json: string = "",
    output_json: string = "",
    error_text: string = "",
    media_type: string = "",
    url: string = "",
    title: string = "",
    is_streaming: bool = false,
    step_index: u32 = 0,

    pub static fn textPart(id: string, content: string): StoreUIMessagePart {
        return StoreUIMessagePart{ part_id: id, kind: .Text, text: content };
    }

    pub static fn toolCallPart(id: string, tool_call_id: string, tool_name: string, input_json: string): StoreUIMessagePart {
        return StoreUIMessagePart{ part_id: id, kind: .ToolCall, tool_call_id: tool_call_id, tool_name: tool_name, tool_state: .InputAvailable, input_json: input_json };
    }

    pub fn fingerprint(): u64 {
        let h: u64 = 14695981039346656037;
        h = mixHash(h, fnv1aHash64(_.part_id));
        h = mixHash(h, fnv1aHash64(_.kind.toString()));
        h = mixHash(h, fnv1aHash64(_.text));
        h = mixHash(h, fnv1aHash64(_.tool_call_id));
        h = mixHash(h, fnv1aHash64(_.tool_name));
        h = mixHash(h, fnv1aHash64(_.tool_state.toString()));
        h = mixHash(h, fnv1aHash64(_.input_json));
        h = mixHash(h, fnv1aHash64(_.output_json));
        return h;
    }
}

pub struct UIRevision {
    revision_num: u32 = 0,
    timestamp_ms: i64 = 0,
    reason: string = "",
    previous_text: string = "",
    previous_hash: u64 = 0,
}

pub struct StoreUIMessage {
    id: string = "",
    client_temp_id: string = "",
    role: UIRole = .User,
    status: UIMessageStatus = .Committed,
    parts: std.ArrayListUnmanaged(StoreUIMessagePart) = std.ArrayListUnmanaged(StoreUIMessagePart).empty,
    revisions: std.ArrayListUnmanaged(UIRevision) = std.ArrayListUnmanaged(UIRevision).empty,
    created_at_ms: i64 = 0,
    updated_at_ms: i64 = 0,
    model_id: string = "",
    parent_id: string = "",
    branch_index: u32 = 0,
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    pinned: bool = false,
    bookmarked: bool = false,
    error_message: string = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.parts.deinit(allocator);
        _.revisions.deinit(allocator);
    }

    pub fn primaryText(): string {
        for (p of _.parts.items) {
            if (p.kind == .Text) { return p.text; }
        }
        return "";
    }

    pub fn contentHash(): u64 {
        let h: u64 = fnv1aHash64(_.id);
        h = mixHash(h, fnv1aHash64(_.role.toString()));
        for (p of _.parts.items) {
            h = mixHash(h, p.fingerprint());
        }
        return h;
    }

    pub fn clone(allocator: std.mem.Allocator): !StoreUIMessage {
        let copy = StoreUIMessage{
            id: _.id,
            client_temp_id: _.client_temp_id,
            role: _.role,
            status: _.status,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            model_id: _.model_id,
            parent_id: _.parent_id,
            branch_index: _.branch_index,
            input_tokens: _.input_tokens,
            output_tokens: _.output_tokens,
            pinned: _.pinned,
            bookmarked: _.bookmarked,
            error_message: _.error_message,
        };
        errdefer copy.deinit(allocator);
        try copy.parts.appendSlice(allocator, _.parts.items);
        try copy.revisions.appendSlice(allocator, _.revisions.items);
        return copy;
    }
}

pub enum PartDiffKind {
    Unchanged,
    Added,
    Removed,
    Modified,
}

pub struct PartDiffEntry {
    kind: PartDiffKind = .Unchanged,
    part_id: string = "",
    old_index: usize? = null,
    new_index: usize? = null,
    old_hash: u64 = 0,
    new_hash: u64 = 0,
}

pub struct StructuredPartDiff {
    entries: std.ArrayListUnmanaged(PartDiffEntry) = std.ArrayListUnmanaged(PartDiffEntry).empty,
    added_count: usize = 0,
    removed_count: usize = 0,
    modified_count: usize = 0,
    unchanged_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn hasChanges(): bool {
        return _.added_count > 0 || _.removed_count > 0 || _.modified_count > 0;
    }
}

pub fn diffMessageParts(
    allocator: std.mem.Allocator,
    before: []const StoreUIMessagePart,
    after: []const StoreUIMessagePart
): !StructuredPartDiff {
    let diff = StructuredPartDiff{};
    errdefer diff.deinit(allocator);

    let matched = try allocator.alloc(bool, after.len);
    defer allocator.free(matched);
    let k: usize = 0;
    while (k < matched.len) {
        matched[k] = false;
        k += 1;
    }

    let i: usize = 0;
    while (i < before.len) {
        let bp = before[i];
        let b_hash = bp.fingerprint();
        let found: usize? = null;
        let j: usize = 0;
        while (j < after.len) {
            if (!matched[j] && bp.part_id.len > 0 && std.mem.eql(u8, bp.part_id, after[j].part_id)) {
                found = j;
                break;
            }
            j += 1;
        }
        if (found == null && i < after.len && !matched[i] && bp.kind == after[i].kind) {
            found = i;
        }
        if (aj := found) {
            matched[aj] = true;
            let a_hash = after[aj].fingerprint();
            if (b_hash == a_hash) {
                diff.unchanged_count += 1;
                try diff.entries.append(allocator, PartDiffEntry{
                    kind: .Unchanged,
                    part_id: bp.part_id,
                    old_index: i,
                    new_index: aj,
                    old_hash: b_hash,
                    new_hash: a_hash,
                });
            } else {
                diff.modified_count += 1;
                try diff.entries.append(allocator, PartDiffEntry{
                    kind: .Modified,
                    part_id: after[aj].part_id,
                    old_index: i,
                    new_index: aj,
                    old_hash: b_hash,
                    new_hash: a_hash,
                });
            }
        } else {
            diff.removed_count += 1;
            try diff.entries.append(allocator, PartDiffEntry{
                kind: .Removed,
                part_id: bp.part_id,
                old_index: i,
                old_hash: b_hash,
            });
        }
        i += 1;
    }

    let m: usize = 0;
    while (m < after.len) {
        if (!matched[m]) {
            diff.added_count += 1;
            try diff.entries.append(allocator, PartDiffEntry{
                kind: .Added,
                part_id: after[m].part_id,
                new_index: m,
                new_hash: after[m].fingerprint(),
            });
        }
        m += 1;
    }
    return diff;
}

// ============================================================================
// Section 2: UIMessageStore (Optimistic Tx, Editing, Regeneration, Streaming)
// ============================================================================

pub enum OptimisticTxState {
    Pending,
    Committed,
    RolledBack,
}

pub struct OptimisticTx {
    tx_id: u64 = 0,
    temp_message_id: string = "",
    committed_message_id: string = "",
    inserted_index: usize = 0,
    created_at_ms: i64 = 0,
    state: OptimisticTxState = .Pending,
    error_reason: string = "",
}

pub enum StreamDeltaKind {
    TextDelta,
    ReasoningDelta,
    ToolCallStart,
    ToolInputDelta,
    ToolOutputAvailable,
    ToolOutputError,
    FileAttached,
    StepBoundary,
}

pub struct StreamReconcileDelta {
    kind: StreamDeltaKind = .TextDelta,
    part_id: string = "",
    text_delta: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    input_delta: string = "",
    output_json: string = "",
    error_text: string = "",
    media_type: string = "",
    url: string = "",
    title: string = "",
    step_index: u32 = 0,
}

pub struct ReconcileStats {
    parts_created: usize = 0,
    parts_updated: usize = 0,
    bytes_appended: usize = 0,
    tool_transitions: usize = 0,
}

pub struct RegeneratePlan {
    target_message_id: string = "",
    truncated_count: usize = 0,
    prompt_message_count: usize = 0,
    new_branch_index: u32 = 0,
}

pub struct StoreMetrics {
    total_messages: usize = 0,
    active_messages: usize = 0,
    optimistic_pending: usize = 0,
    streaming_active: usize = 0,
    total_parts: usize = 0,
    total_revisions: usize = 0,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    store_version: u64 = 0,
}

pub struct MessageFilter {
    role_filter: UIRole? = null,
    include_deleted: bool = false,
    only_pinned: bool = false,
    only_bookmarked: bool = false,
    search_query: string = "",
    limit: usize = 0,
    offset: usize = 0,
}

pub struct UIMessageStore {
    allocator: std.mem.Allocator,
    session_id: string = "default-session",
    messages: std.ArrayListUnmanaged(StoreUIMessage) = std.ArrayListUnmanaged(StoreUIMessage).empty,
    transactions: std.ArrayListUnmanaged(OptimisticTx) = std.ArrayListUnmanaged(OptimisticTx).empty,
    owned_strings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    next_tx_id: u64 = 1,
    store_version: u64 = 0,
    max_revisions_per_msg: usize = 32,

    pub static fn init(allocator: std.mem.Allocator, session_id: string): UIMessageStore {
        return UIMessageStore{ allocator: allocator, session_id: session_id };
    }

    pub fn deinit(*_) {
        for (m of _.messages.items) {
            let mut_m = m;
            mut_m.deinit(_.allocator);
        }
        _.messages.deinit(_.allocator);
        _.transactions.deinit(_.allocator);
        for (s of _.owned_strings.items) {
            _.allocator.free(s);
        }
        _.owned_strings.deinit(_.allocator);
    }

    fn allocOwned(*_, text: string): !string {
        let dup = try _.allocator.dupe(u8, text);
        try _.owned_strings.append(_.allocator, dup);
        return dup;
    }

    fn allocConcat(*_, a: string, b: string): !string {
        let buf = try _.allocator.alloc(u8, a.len + b.len);
        @memcpy(buf[0..a.len], a);
        @memcpy(buf[a.len..a.len + b.len], b);
        try _.owned_strings.append(_.allocator, buf);
        return buf;
    }

    pub fn findIndexById(id: string): usize? {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            if (std.mem.eql(u8, _.messages.items[i].id, id) ||
                (_.messages.items[i].client_temp_id.len > 0 && std.mem.eql(u8, _.messages.items[i].client_temp_id, id)))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getMessage(id: string): StoreUIMessage? {
        if (idx := _.findIndexById(id)) {
            return _.messages.items[idx];
        }
        return null;
    }

    pub fn appendCommitted(*_, id: string, role: UIRole, text: string, model_id: string): !usize {
        let now = currentTimeMs();
        let msg = StoreUIMessage{
            id: try _.allocOwned(id),
            role: role,
            status: .Committed,
            created_at_ms: now,
            updated_at_ms: now,
            model_id: try _.allocOwned(model_id),
        };
        errdefer msg.deinit(_.allocator);
        let pid = try _.allocConcat(id, ":p0");
        try msg.parts.append(_.allocator, StoreUIMessagePart.textPart(pid, try _.allocOwned(text)));
        try _.messages.append(_.allocator, msg);
        _.store_version += 1;
        return _.messages.items.len - 1;
    }

    pub fn insertOptimistic(*_, temp_id: string, role: UIRole, text: string, parent_id: string): !u64 {
        let now = currentTimeMs();
        let owned_temp = try _.allocOwned(temp_id);
        let msg = StoreUIMessage{
            id: owned_temp,
            client_temp_id: owned_temp,
            role: role,
            status: .Optimistic,
            created_at_ms: now,
            updated_at_ms: now,
            parent_id: try _.allocOwned(parent_id),
        };
        errdefer msg.deinit(_.allocator);
        let pid = try _.allocConcat(temp_id, ":p0");
        try msg.parts.append(_.allocator, StoreUIMessagePart.textPart(pid, try _.allocOwned(text)));

        let idx = _.messages.items.len;
        try _.messages.append(_.allocator, msg);
        let tx_id = _.next_tx_id;
        _.next_tx_id += 1;
        try _.transactions.append(_.allocator, OptimisticTx{
            tx_id: tx_id,
            temp_message_id: owned_temp,
            inserted_index: idx,
            created_at_ms: now,
            state: .Pending,
        });
        _.store_version += 1;
        return tx_id;
    }

    pub fn commitOptimistic(*_, tx_id: u64, server_message_id: string): !bool {
        let t_idx: usize = 0;
        while (t_idx < _.transactions.items.len) {
            if (_.transactions.items[t_idx].tx_id == tx_id) {
                if (_.transactions.items[t_idx].state != .Pending) { return false; }
                let temp_id = _.transactions.items[t_idx].temp_message_id;
                let committed_id = try _.allocOwned(server_message_id);
                if (m_idx := _.findIndexById(temp_id)) {
                    _.messages.items[m_idx].id = committed_id;
                    _.messages.items[m_idx].status = .Committed;
                    _.messages.items[m_idx].updated_at_ms = currentTimeMs();
                }
                _.transactions.items[t_idx].committed_message_id = committed_id;
                _.transactions.items[t_idx].state = .Committed;
                _.store_version += 1;
                return true;
            }
            t_idx += 1;
        }
        return false;
    }

    pub fn rollbackOptimistic(*_, tx_id: u64, reason: string): !bool {
        let t_idx: usize = 0;
        while (t_idx < _.transactions.items.len) {
            if (_.transactions.items[t_idx].tx_id == tx_id) {
                if (_.transactions.items[t_idx].state != .Pending) { return false; }
                let temp_id = _.transactions.items[t_idx].temp_message_id;
                if (m_idx := _.findIndexById(temp_id)) {
                    let removed = _.messages.orderedRemove(m_idx);
                    let mut_rem = removed;
                    mut_rem.deinit(_.allocator);
                }
                _.transactions.items[t_idx].state = .RolledBack;
                _.transactions.items[t_idx].error_reason = try _.allocOwned(reason);
                _.store_version += 1;
                return true;
            }
            t_idx += 1;
        }
        return false;
    }

    pub fn pendingTxCount(): usize {
        let n: usize = 0;
        for (tx of _.transactions.items) {
            if (tx.state == .Pending) { n += 1; }
        }
        return n;
    }

    pub fn editMessageContent(*_, message_id: string, new_text: string, reason: string): !bool {
        let m_idx_opt = _.findIndexById(message_id);
        if (m_idx_opt == null) { return false; }
        let m_idx = m_idx_opt.?;
        let now = currentTimeMs();
        let prev_text = _.messages.items[m_idx].primaryText();
        let prev_hash = _.messages.items[m_idx].contentHash();
        let rev_num: u32 = @intCast(_.messages.items[m_idx].revisions.items.len + 1);

        if (_.messages.items[m_idx].revisions.items.len >= _.max_revisions_per_msg && _.max_revisions_per_msg > 0) {
            * = _.messages.items[m_idx].revisions.orderedRemove(0);
        }
        try _.messages.items[m_idx].revisions.append(_.allocator, UIRevision{
            revision_num: rev_num,
            timestamp_ms: now,
            reason: try _.allocOwned(reason),
            previous_text: prev_text,
            previous_hash: prev_hash,
        });

        let owned_new = try _.allocOwned(new_text);
        let updated = false;
        let p_idx: usize = 0;
        while (p_idx < _.messages.items[m_idx].parts.items.len) {
            if (_.messages.items[m_idx].parts.items[p_idx].kind == .Text) {
                _.messages.items[m_idx].parts.items[p_idx].text = owned_new;
                updated = true;
                break;
            }
            p_idx += 1;
        }
        if (!updated) {
            let pid = try _.allocConcat(message_id, ":p_edit");
            try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart.textPart(pid, owned_new));
        }
        _.messages.items[m_idx].updated_at_ms = now;
        _.store_version += 1;
        return true;
    }

    pub fn prepareRegeneration(*_, target_message_id: string): !RegeneratePlan {
        let m_idx_opt = _.findIndexById(target_message_id);
        if (m_idx_opt == null) { return error.MessageNotFound; }
        let m_idx = m_idx_opt.?;
        let new_branch: u32 = _.messages.items[m_idx].branch_index + 1;
        let truncate_from = if (_.messages.items[m_idx].role == .Assistant) m_idx else m_idx + 1;
        let truncated: usize = 0;

        while (_.messages.items.len > truncate_from) {
            if (msg := _.messages.pop()) {
                let mut_m = msg;
                mut_m.deinit(_.allocator);
                truncated += 1;
            }
        }
        _.store_version += 1;
        return RegeneratePlan{
            target_message_id: target_message_id,
            truncated_count: truncated,
            prompt_message_count: _.messages.items.len,
            new_branch_index: new_branch,
        };
    }

    pub fn beginStreamMessage(*_, message_id: string, model_id: string, parent_id: string, branch_index: u32): !usize {
        let now = currentTimeMs();
        let msg = StoreUIMessage{
            id: try _.allocOwned(message_id),
            role: .Assistant,
            status: .Streaming,
            created_at_ms: now,
            updated_at_ms: now,
            model_id: try _.allocOwned(model_id),
            parent_id: try _.allocOwned(parent_id),
            branch_index: branch_index,
        };
        try _.messages.append(_.allocator, msg);
        _.store_version += 1;
        return _.messages.items.len - 1;
    }

    pub fn applyStreamDelta(*_, message_id: string, delta: StreamReconcileDelta): !ReconcileStats {
        let stats = ReconcileStats{};
        let m_idx_opt = _.findIndexById(message_id);
        if (m_idx_opt == null) { return error.MessageNotFound; }
        let m_idx = m_idx_opt.?;

        switch (delta.kind) {
            .TextDelta, .ReasoningDelta => {
                let target_kind: UIPartKind = if (delta.kind == .TextDelta) .Text else .Reasoning;
                let suffix = if (delta.kind == .TextDelta) ":text" else ":reasoning";
                if (p_idx := findPartIndex(_.messages.items[m_idx].parts.items, delta.part_id, target_kind)) {
                    let existing = _.messages.items[m_idx].parts.items[p_idx].text;
                    _.messages.items[m_idx].parts.items[p_idx].text = try _.allocConcat(existing, delta.text_delta);
                    _.messages.items[m_idx].parts.items[p_idx].is_streaming = true;
                    stats.parts_updated += 1;
                } else {
                    let pid = if (delta.part_id.len > 0) try _.allocOwned(delta.part_id) else try _.allocConcat(message_id, suffix);
                    try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart{
                        part_id: pid,
                        kind: target_kind,
                        text: try _.allocOwned(delta.text_delta),
                        is_streaming: true,
                        step_index: delta.step_index,
                    });
                    stats.parts_created += 1;
                }
                stats.bytes_appended += delta.text_delta.len;
            },
            .ToolCallStart => {
                let pid = if (delta.part_id.len > 0) try _.allocOwned(delta.part_id) else try _.allocOwned(delta.tool_call_id);
                try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart{
                    part_id: pid,
                    kind: .ToolCall,
                    tool_call_id: try _.allocOwned(delta.tool_call_id),
                    tool_name: try _.allocOwned(delta.tool_name),
                    tool_state: .InputStreaming,
                    input_json: try _.allocOwned(delta.input_delta),
                    is_streaming: true,
                    step_index: delta.step_index,
                });
                stats.parts_created += 1;
                stats.tool_transitions += 1;
            },
            .ToolInputDelta => {
                if (p_idx := findToolPartIndex(_.messages.items[m_idx].parts.items, delta.tool_call_id)) {
                    let existing = _.messages.items[m_idx].parts.items[p_idx].input_json;
                    _.messages.items[m_idx].parts.items[p_idx].input_json = try _.allocConcat(existing, delta.input_delta);
                    stats.parts_updated += 1;
                    stats.bytes_appended += delta.input_delta.len;
                }
            },
            .ToolOutputAvailable => {
                if (p_idx := findToolPartIndex(_.messages.items[m_idx].parts.items, delta.tool_call_id)) {
                    _.messages.items[m_idx].parts.items[p_idx].output_json = try _.allocOwned(delta.output_json);
                    _.messages.items[m_idx].parts.items[p_idx].tool_state = .OutputAvailable;
                    _.messages.items[m_idx].parts.items[p_idx].is_streaming = false;
                    stats.parts_updated += 1;
                    stats.tool_transitions += 1;
                }
            },
            .ToolOutputError => {
                if (p_idx := findToolPartIndex(_.messages.items[m_idx].parts.items, delta.tool_call_id)) {
                    _.messages.items[m_idx].parts.items[p_idx].error_text = try _.allocOwned(delta.error_text);
                    _.messages.items[m_idx].parts.items[p_idx].tool_state = .OutputError;
                    _.messages.items[m_idx].parts.items[p_idx].is_streaming = false;
                    stats.parts_updated += 1;
                    stats.tool_transitions += 1;
                }
            },
            .FileAttached => {
                let pid = if (delta.part_id.len > 0) try _.allocOwned(delta.part_id) else try _.allocConcat(message_id, ":file");
                try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart{
                    part_id: pid,
                    kind: .File,
                    url: try _.allocOwned(delta.url),
                    media_type: try _.allocOwned(delta.media_type),
                    title: try _.allocOwned(delta.title),
                });
                stats.parts_created += 1;
            },
            .StepBoundary => {
                let pid = if (delta.part_id.len > 0) try _.allocOwned(delta.part_id) else try _.allocConcat(message_id, ":step");
                try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart{
                    part_id: pid,
                    kind: .StepStart,
                    step_index: delta.step_index,
                });
                stats.parts_created += 1;
            },
        }
        _.messages.items[m_idx].updated_at_ms = currentTimeMs();
        _.store_version += 1;
        return stats;
    }

    pub fn reconcileStreamParts(*_, message_id: string, incoming: []const StoreUIMessagePart): !StructuredPartDiff {
        let m_idx_opt = _.findIndexById(message_id);
        if (m_idx_opt == null) { return error.MessageNotFound; }
        let m_idx = m_idx_opt.?;
        let diff = try diffMessageParts(_.allocator, _.messages.items[m_idx].parts.items, incoming);
        errdefer diff.deinit(_.allocator);

        _.messages.items[m_idx].parts.clearRetainingCapacity();
        for (p of incoming) {
            try _.messages.items[m_idx].parts.append(_.allocator, StoreUIMessagePart{
                part_id: try _.allocOwned(p.part_id),
                kind: p.kind,
                text: try _.allocOwned(p.text),
                tool_call_id: try _.allocOwned(p.tool_call_id),
                tool_name: try _.allocOwned(p.tool_name),
                tool_state: p.tool_state,
                input_json: try _.allocOwned(p.input_json),
                output_json: try _.allocOwned(p.output_json),
                error_text: try _.allocOwned(p.error_text),
                media_type: try _.allocOwned(p.media_type),
                url: try _.allocOwned(p.url),
                title: try _.allocOwned(p.title),
                is_streaming: p.is_streaming,
                step_index: p.step_index,
            });
        }
        _.messages.items[m_idx].updated_at_ms = currentTimeMs();
        _.store_version += 1;
        return diff;
    }

    pub fn finalizeStreamMessage(*_, message_id: string, input_tokens: u64, output_tokens: u64): bool {
        if (m_idx := _.findIndexById(message_id)) {
            _.messages.items[m_idx].status = .Committed;
            _.messages.items[m_idx].input_tokens = input_tokens;
            _.messages.items[m_idx].output_tokens = output_tokens;
            _.messages.items[m_idx].updated_at_ms = currentTimeMs();
            let i: usize = 0;
            while (i < _.messages.items[m_idx].parts.items.len) {
                _.messages.items[m_idx].parts.items[i].is_streaming = false;
                if (_.messages.items[m_idx].parts.items[i].tool_state == .InputStreaming) {
                    _.messages.items[m_idx].parts.items[i].tool_state = .InputAvailable;
                }
                i += 1;
            }
            _.store_version += 1;
            return true;
        }
        return false;
    }

    pub fn computeMetrics(): StoreMetrics {
        let metrics = StoreMetrics{ total_messages: _.messages.items.len, store_version: _.store_version };
        for (m of _.messages.items) {
            if (m.status != .Deleted) { metrics.active_messages += 1; }
            if (m.status == .Optimistic) { metrics.optimistic_pending += 1; }
            if (m.status == .Streaming) { metrics.streaming_active += 1; }
            metrics.total_parts += m.parts.items.len;
            metrics.total_revisions += m.revisions.items.len;
            metrics.total_input_tokens += m.input_tokens;
            metrics.total_output_tokens += m.output_tokens;
        }
        return metrics;
    }
}

fn findPartIndex(parts: []const StoreUIMessagePart, part_id: string, kind: UIPartKind): usize? {
    if (part_id.len > 0) {
        let i: usize = 0;
        while (i < parts.len) {
            if (std.mem.eql(u8, parts[i].part_id, part_id)) { return i; }
            i += 1;
        }
    }
    let j: usize = parts.len;
    while (j > 0) {
        j -= 1;
        if (parts[j].kind == kind && parts[j].is_streaming) { return j; }
    }
    return null;
}

fn findToolPartIndex(parts: []const StoreUIMessagePart, tool_call_id: string): usize? {
    let i: usize = 0;
    while (i < parts.len) {
        if (parts[i].kind == .ToolCall && std.mem.eql(u8, parts[i].tool_call_id, tool_call_id)) { return i; }
        i += 1;
    }
    return null;
}

// ============================================================================
// Section 3: ToolApprovalQueue (Human-in-the-Loop Tool Execution Governance)
// ============================================================================

pub enum ApprovalStatus {
    Pending, Approved, AutoApproved, Denied, Expired, Cancelled,
    pub fn toString(): string {
        return switch (_) { .Pending => "pending", .Approved => "approved", .AutoApproved => "auto-approved", .Denied => "denied", .Expired => "expired", .Cancelled => "cancelled" };
    }
    pub static fn fromString(s: string): ApprovalStatus {
        if (eqlIgnoreCase(s, "approved")) { return .Approved; }
        if (eqlIgnoreCase(s, "auto-approved")) { return .AutoApproved; }
        if (eqlIgnoreCase(s, "denied")) { return .Denied; }
        if (eqlIgnoreCase(s, "expired")) { return .Expired; }
        if (eqlIgnoreCase(s, "cancelled")) { return .Cancelled; }
        return .Pending;
    }
}

pub enum ApprovalRiskLevel {
    Low, Medium, High, Critical,
    pub fn rank(): u8 {
        return switch (_) { .Low => 0, .Medium => 1, .High => 2, .Critical => 3 };
    }
}

pub struct DiffToolApprovalRequest {
    approval_id: string = "",
    message_id: string = "",
    tool_call_id: string = "",
    tool_name: string = "",
    input_json: string = "{}",
    risk_level: ApprovalRiskLevel = .Medium,
    status: ApprovalStatus = .Pending,
    created_at_ms: i64 = 0,
    expires_at_ms: i64 = 0,
    decided_at_ms: i64 = 0,
    decided_by: string = "",
    reason: string = "",
}

pub struct ApprovalPolicy {
    default_ttl_ms: i64 = 300000,
    auto_approve_low_risk: bool = false,
    allowlisted_tools: []const string = [],
    denylisted_tools: []const string = [],
    max_pending_requests: usize = 64,
}

pub struct BatchApprovalResult {
    requested_count: usize = 0,
    approved_count: usize = 0,
    skipped_count: usize = 0,
    not_found_count: usize = 0,
}

pub struct ApprovalAuditEntry {
    approval_id: string = "",
    tool_name: string = "",
    from_status: ApprovalStatus = .Pending,
    to_status: ApprovalStatus = .Approved,
    actor: string = "",
    reason: string = "",
    timestamp_ms: i64 = 0,
}

pub struct ApprovalQueueStats {
    total: usize = 0,
    pending: usize = 0,
    approved: usize = 0,
    auto_approved: usize = 0,
    denied: usize = 0,
    expired: usize = 0,
    cancelled: usize = 0,
}

pub struct ToolApprovalQueue {
    allocator: std.mem.Allocator,
    policy: ApprovalPolicy = ApprovalPolicy{},
    requests: std.ArrayListUnmanaged(DiffToolApprovalRequest) = std.ArrayListUnmanaged(DiffToolApprovalRequest).empty,
    audit_log: std.ArrayListUnmanaged(ApprovalAuditEntry) = std.ArrayListUnmanaged(ApprovalAuditEntry).empty,

    pub static fn init(allocator: std.mem.Allocator, policy: ApprovalPolicy): ToolApprovalQueue {
        return ToolApprovalQueue{ allocator: allocator, policy: policy };
    }

    pub fn deinit(*_) {
        _.requests.deinit(_.allocator);
        _.audit_log.deinit(_.allocator);
    }

    fn isToolInList(list: []const string, tool_name: string): bool {
        for (item of list) {
            if (std.mem.eql(u8, item, tool_name)) { return true; }
        }
        return false;
    }

    pub fn enqueue(
        *_,
        approval_id: string,
        message_id: string,
        tool_call_id: string,
        tool_name: string,
        input_json: string,
        risk_level: ApprovalRiskLevel,
        now_ms: i64
    ): !ApprovalStatus {
        if (_.countByStatus(.Pending) >= _.policy.max_pending_requests) {
            return error.ApprovalQueueFull;
        }
        let initial_status: ApprovalStatus = .Pending;
        let decided_at: i64 = 0;
        let decided_by: string = "";
        let reason: string = "";

        if (isToolInList(_.policy.denylisted_tools, tool_name)) {
            initial_status = .Denied;
            decided_at = now_ms;
            decided_by = "policy";
            reason = "tool denylisted by policy";
        } else if (isToolInList(_.policy.allowlisted_tools, tool_name) ||
            (_.policy.auto_approve_low_risk && risk_level == .Low))
        {
            initial_status = .AutoApproved;
            decided_at = now_ms;
            decided_by = "policy";
            reason = "auto-approved by policy";
        }

        try _.requests.append(_.allocator, DiffToolApprovalRequest{
            approval_id: approval_id,
            message_id: message_id,
            tool_call_id: tool_call_id,
            tool_name: tool_name,
            input_json: input_json,
            risk_level: risk_level,
            status: initial_status,
            created_at_ms: now_ms,
            expires_at_ms: now_ms + _.policy.default_ttl_ms,
            decided_at_ms: decided_at,
            decided_by: decided_by,
            reason: reason,
        });

        if (initial_status != .Pending) {
            try _.audit_log.append(_.allocator, ApprovalAuditEntry{
                approval_id: approval_id,
                tool_name: tool_name,
                from_status: .Pending,
                to_status: initial_status,
                actor: decided_by,
                reason: reason,
                timestamp_ms: now_ms,
            });
        }
        return initial_status;
    }

    fn decide(*_, approval_id: string, target: ApprovalStatus, actor: string, reason: string, now_ms: i64): !bool {
        let i: usize = 0;
        while (i < _.requests.items.len) {
            if (std.mem.eql(u8, _.requests.items[i].approval_id, approval_id)) {
                if (_.requests.items[i].status != .Pending) { return false; }
                if (target == .Approved && _.requests.items[i].expires_at_ms > 0 && now_ms > _.requests.items[i].expires_at_ms) {
                    _.requests.items[i].status = .Expired;
                    _.requests.items[i].decided_at_ms = now_ms;
                    _.requests.items[i].reason = "expired before approval";
                    return false;
                }
                _.requests.items[i].status = target;
                _.requests.items[i].decided_at_ms = now_ms;
                _.requests.items[i].decided_by = actor;
                _.requests.items[i].reason = reason;
                try _.audit_log.append(_.allocator, ApprovalAuditEntry{
                    approval_id: approval_id,
                    tool_name: _.requests.items[i].tool_name,
                    from_status: .Pending,
                    to_status: target,
                    actor: actor,
                    reason: reason,
                    timestamp_ms: now_ms,
                });
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn approve(*_, approval_id: string, actor: string, reason: string, now_ms: i64): !bool {
        return try _.decide(approval_id, .Approved, actor, reason, now_ms);
    }

    pub fn deny(*_, approval_id: string, actor: string, reason: string, now_ms: i64): !bool {
        return try _.decide(approval_id, .Denied, actor, reason, now_ms);
    }

    pub fn expireStale(*_, now_ms: i64): !usize {
        let expired: usize = 0;
        let i: usize = 0;
        while (i < _.requests.items.len) {
            if (_.requests.items[i].status == .Pending &&
                _.requests.items[i].expires_at_ms > 0 &&
                now_ms >= _.requests.items[i].expires_at_ms)
            {
                _.requests.items[i].status = .Expired;
                _.requests.items[i].decided_at_ms = now_ms;
                _.requests.items[i].decided_by = "timer";
                _.requests.items[i].reason = "approval request timed out";
                try _.audit_log.append(_.allocator, ApprovalAuditEntry{
                    approval_id: _.requests.items[i].approval_id,
                    tool_name: _.requests.items[i].tool_name,
                    from_status: .Pending,
                    to_status: .Expired,
                    actor: "timer",
                    reason: "approval request timed out",
                    timestamp_ms: now_ms,
                });
                expired += 1;
            }
            i += 1;
        }
        return expired;
    }

    pub fn batchApprove(*_, approval_ids: []const string, actor: string, reason: string, now_ms: i64): !BatchApprovalResult {
        let res = BatchApprovalResult{ requested_count: approval_ids.len };
        for (aid of approval_ids) {
            let found = false;
            for (r of _.requests.items) {
                if (std.mem.eql(u8, r.approval_id, aid)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                res.not_found_count += 1;
                continue;
            }
            if (try _.approve(aid, actor, reason, now_ms)) {
                res.approved_count += 1;
            } else {
                res.skipped_count += 1;
            }
        }
        return res;
    }

    pub fn listPending(allocator: std.mem.Allocator): ![]DiffToolApprovalRequest {
        let out = std.ArrayListUnmanaged(DiffToolApprovalRequest).empty;
        errdefer out.deinit(allocator);
        for (req of _.requests.items) {
            if (req.status == .Pending) { try out.append(allocator, req); }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn countByStatus(status: ApprovalStatus): usize {
        let n: usize = 0;
        for (req of _.requests.items) {
            if (req.status == status) { n += 1; }
        }
        return n;
    }

    pub fn stats(): ApprovalQueueStats {
        let st = ApprovalQueueStats{ total: _.requests.items.len };
        for (req of _.requests.items) {
            switch (req.status) {
                .Pending => st.pending += 1,
                .Approved => st.approved += 1,
                .AutoApproved => st.auto_approved += 1,
                .Denied => st.denied += 1,
                .Expired => st.expired += 1,
                .Cancelled => st.cancelled += 1,
            }
        }
        return st;
    }
}

// ============================================================================
// Section 4: Multi-Format Conversation Exporters (Markdown / HTML / Text / JSON)
// ============================================================================

pub enum ExportTheme {
    Light,
    Dark,
}

pub enum ExportFormat {
    Markdown,
    Html,
    PlainText,
    Json,
}

pub struct ExportOptions {
    title: string = "Conversation Export",
    include_system: bool = false,
    include_timestamps: bool = true,
    include_tool_calls: bool = true,
    include_reasoning: bool = true,
    include_metadata: bool = false,
    include_frontmatter: bool = true,
    redact_secrets: bool = true,
    max_tool_output_chars: usize = 4096,
    theme: ExportTheme = .Light,
}

pub fn escapeHtml(allocator: std.mem.Allocator, input: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try appendEscapedHtml(allocator, &out, input);
    return try out.toOwnedSlice(allocator);
}

fn appendEscapedHtml(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), input: string): !void {
    for (ch of input) {
        switch (ch) {
            '&' => try out.appendSlice(allocator, "&amp;"),
            '<' => try out.appendSlice(allocator, "&lt;"),
            '>' => try out.appendSlice(allocator, "&gt;"),
            '"' => try out.appendSlice(allocator, "&quot;"),
            '\'' => try out.appendSlice(allocator, "&#39;"),
            else => try out.append(allocator, ch),
        }
    }
}

pub fn redactSensitiveText(allocator: std.mem.Allocator, input: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        let rest = input[i..];
        if (startsWith(rest, "sk-") && rest.len >= 12) {
            try out.appendSlice(allocator, "sk-[REDACTED]");
            i += 3;
            while (i < input.len && isTokenChar(input[i])) { i += 1; }
            continue;
        }
        if (startsWith(rest, "Bearer ") && rest.len >= 16) {
            try out.appendSlice(allocator, "Bearer [REDACTED]");
            i += 7;
            while (i < input.len && isTokenChar(input[i])) { i += 1; }
            continue;
        }
        if (startsWith(rest, "ghp_") && rest.len >= 16) {
            try out.appendSlice(allocator, "ghp_[REDACTED]");
            i += 4;
            while (i < input.len && isTokenChar(input[i])) { i += 1; }
            continue;
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn isTokenChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
}

fn formatTruncated(allocator: std.mem.Allocator, raw: string, max_len: usize, redact: bool): !string {
    let base = if (redact) try redactSensitiveText(allocator, raw) else try allocator.dupe(u8, raw);
    if (max_len == 0 || base.len <= max_len) { return base; }
    defer allocator.free(base);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, base[0..max_len]);
    try out.appendSlice(allocator, "... [truncated]");
    return try out.toOwnedSlice(allocator);
}

pub fn exportChatToMarkdown(allocator: std.mem.Allocator, messages: []const StoreUIMessage, opts: ExportOptions): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    if (opts.include_frontmatter) {
        let fm = try std.fmt.allocPrint(allocator, "---\ntitle: \"{s}\"\nmessage_count: {d}\n---\n\n", .{ opts.title, messages.len });
        defer allocator.free(fm);
        try out.appendSlice(allocator, fm);
    }
    try out.appendSlice(allocator, "# ");
    try out.appendSlice(allocator, opts.title);
    try out.appendSlice(allocator, "\n\n");

    let msg_num: usize = 0;
    for (m of messages) {
        if (m.status == .Deleted || (m.role == .System && !opts.include_system)) { continue; }
        msg_num += 1;
        let hdr = if (opts.include_timestamps)
            try std.fmt.allocPrint(allocator, "## {d}. {s} (`{s}`, ts={d})\n\n", .{ msg_num, roleDisplayName(m.role), m.id, m.created_at_ms })
        else
            try std.fmt.allocPrint(allocator, "## {d}. {s}\n\n", .{ msg_num, roleDisplayName(m.role) });
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);

        for (p of m.parts.items) {
            switch (p.kind) {
                .Text => {
                    let body = if (opts.redact_secrets) try redactSensitiveText(allocator, p.text) else try allocator.dupe(u8, p.text);
                    defer allocator.free(body);
                    try out.appendSlice(allocator, body);
                    try out.appendSlice(allocator, "\n\n");
                },
                .Reasoning => {
                    if (opts.include_reasoning && p.text.len > 0) {
                        let body = if (opts.redact_secrets) try redactSensitiveText(allocator, p.text) else try allocator.dupe(u8, p.text);
                        defer allocator.free(body);
                        try out.appendSlice(allocator, "<details>\n<summary>Reasoning</summary>\n\n");
                        try out.appendSlice(allocator, body);
                        try out.appendSlice(allocator, "\n\n</details>\n\n");
                    }
                },
                .ToolCall => {
                    if (opts.include_tool_calls) {
                        let th = try std.fmt.allocPrint(allocator, "### Tool: `{s}` (`{s}`)\n\n```json\n", .{ p.tool_name, p.tool_state.toString() });
                        defer allocator.free(th);
                        try out.appendSlice(allocator, th);
                        let inp = try formatTruncated(allocator, p.input_json, opts.max_tool_output_chars, opts.redact_secrets);
                        defer allocator.free(inp);
                        try out.appendSlice(allocator, inp);
                        try out.appendSlice(allocator, "\n```\n\n");
                        if (p.output_json.len > 0) {
                            let outp = try formatTruncated(allocator, p.output_json, opts.max_tool_output_chars, opts.redact_secrets);
                            defer allocator.free(outp);
                            try out.appendSlice(allocator, "**Output:**\n```json\n");
                            try out.appendSlice(allocator, outp);
                            try out.appendSlice(allocator, "\n```\n\n");
                        }
                    }
                },
                .File => {
                    let fl = try std.fmt.allocPrint(allocator, "- Attachment: [{s}]({s}) (`{s}`)\n\n", .{ p.title, p.url, p.media_type });
                    defer allocator.free(fl);
                    try out.appendSlice(allocator, fl);
                },
                else => {},
            }
        }
        try out.appendSlice(allocator, "---\n\n");
    }
    return try out.toOwnedSlice(allocator);
}

pub fn exportChatToHtml(allocator: std.mem.Allocator, messages: []const StoreUIMessage, opts: ExportOptions): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let bg = if (opts.theme == .Dark) "#0f172a" else "#f8fafc";
    let fg = if (opts.theme == .Dark) "#e2e8f0" else "#0f172a";
    let card_bg = if (opts.theme == .Dark) "#1e293b" else "#ffffff";
    let border = if (opts.theme == .Dark) "#334155" else "#e2e8f0";

    try out.appendSlice(allocator, "<!DOCTYPE html>\n<html lang=\"en\">\n<head><meta charset=\"utf-8\"><title>");
    try appendEscapedHtml(allocator, &out, opts.title);
    try out.appendSlice(allocator, "</title><style>");
    let css = try std.fmt.allocPrint(
        allocator,
        "body{{font-family:system-ui,sans-serif;background:{s};color:{s};max-width:860px;margin:2rem auto;padding:0 1rem;}}.msg{{background:{s};border:1px solid {s};border-radius:10px;padding:1rem;margin-bottom:1rem;}}.role{{font-weight:700;font-size:0.75rem;text-transform:uppercase;}}pre{{overflow-x:auto;padding:0.75rem;border-radius:6px;background:rgba(100,116,139,0.12);}}",
        .{ bg, fg, card_bg, border }
    );
    defer allocator.free(css);
    try out.appendSlice(allocator, css);
    try out.appendSlice(allocator, "</style></head><body><h1>");
    try appendEscapedHtml(allocator, &out, opts.title);
    try out.appendSlice(allocator, "</h1>\n");

    for (m of messages) {
        if (m.status == .Deleted || (m.role == .System && !opts.include_system)) { continue; }
        try out.appendSlice(allocator, "<article class=\"msg\"><div class=\"role\">");
        try appendEscapedHtml(allocator, &out, roleDisplayName(m.role));
        if (opts.include_timestamps) {
            let ts = try std.fmt.allocPrint(allocator, " &middot; {d}", .{m.created_at_ms});
            defer allocator.free(ts);
            try out.appendSlice(allocator, ts);
        }
        try out.appendSlice(allocator, "</div>");
        for (p of m.parts.items) {
            switch (p.kind) {
                .Text => {
                    let body = if (opts.redact_secrets) try redactSensitiveText(allocator, p.text) else try allocator.dupe(u8, p.text);
                    defer allocator.free(body);
                    try out.appendSlice(allocator, "<p>");
                    try appendEscapedHtml(allocator, &out, body);
                    try out.appendSlice(allocator, "</p>");
                },
                .Reasoning => {
                    if (opts.include_reasoning && p.text.len > 0) {
                        try out.appendSlice(allocator, "<details><summary>Reasoning</summary><pre>");
                        try appendEscapedHtml(allocator, &out, p.text);
                        try out.appendSlice(allocator, "</pre></details>");
                    }
                },
                .ToolCall => {
                    if (opts.include_tool_calls) {
                        try out.appendSlice(allocator, "<div><strong>Tool: ");
                        try appendEscapedHtml(allocator, &out, p.tool_name);
                        try out.appendSlice(allocator, "</strong><pre>");
                        let inp = try formatTruncated(allocator, p.input_json, opts.max_tool_output_chars, opts.redact_secrets);
                        defer allocator.free(inp);
                        try appendEscapedHtml(allocator, &out, inp);
                        try out.appendSlice(allocator, "</pre></div>");
                    }
                },
                else => {},
            }
        }
        try out.appendSlice(allocator, "</article>\n");
    }
    try out.appendSlice(allocator, "</body></html>\n");
    return try out.toOwnedSlice(allocator);
}

pub fn exportChatToPlainText(allocator: std.mem.Allocator, messages: []const StoreUIMessage, opts: ExportOptions): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "=== ");
    try out.appendSlice(allocator, opts.title);
    try out.appendSlice(allocator, " ===\n\n");

    for (m of messages) {
        if (m.status == .Deleted || (m.role == .System && !opts.include_system)) { continue; }
        try out.appendSlice(allocator, "[");
        try out.appendSlice(allocator, roleDisplayName(m.role));
        if (opts.include_timestamps) {
            let ts = try std.fmt.allocPrint(allocator, " @ {d}", .{m.created_at_ms});
            defer allocator.free(ts);
            try out.appendSlice(allocator, ts);
        }
        try out.appendSlice(allocator, "]\n");
        for (p of m.parts.items) {
            switch (p.kind) {
                .Text => {
                    let body = if (opts.redact_secrets) try redactSensitiveText(allocator, p.text) else try allocator.dupe(u8, p.text);
                    defer allocator.free(body);
                    try out.appendSlice(allocator, body);
                    try out.appendSlice(allocator, "\n");
                },
                .Reasoning => {
                    if (opts.include_reasoning && p.text.len > 0) {
                        try out.appendSlice(allocator, "  (reasoning) ");
                        try out.appendSlice(allocator, p.text);
                        try out.appendSlice(allocator, "\n");
                    }
                },
                .ToolCall => {
                    if (opts.include_tool_calls) {
                        let tl = try std.fmt.allocPrint(allocator, "  [tool:{s} state={s}] {s}\n", .{ p.tool_name, p.tool_state.toString(), p.input_json });
                        defer allocator.free(tl);
                        try out.appendSlice(allocator, tl);
                    }
                },
                else => {},
            }
        }
        try out.appendSlice(allocator, "\n");
    }
    return try out.toOwnedSlice(allocator);
}

pub fn exportChatToJson(allocator: std.mem.Allocator, messages: []const StoreUIMessage, opts: ExportOptions): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"schemaVersion\":1,\"title\":");
    try appendEscapedJsonString(allocator, &out, opts.title);
    try out.appendSlice(allocator, ",\"messages\":[");

    let first_msg = true;
    for (m of messages) {
        if (m.status == .Deleted || (m.role == .System && !opts.include_system)) { continue; }
        if (!first_msg) { try out.append(allocator, ','); }
        first_msg = false;
        try appendMessageJson(allocator, &out, m, opts.redact_secrets);
    }
    try out.appendSlice(allocator, "]}");
    return try out.toOwnedSlice(allocator);
}

fn appendMessageJson(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), m: StoreUIMessage, redact: bool): !void {
    try out.appendSlice(allocator, "{\"id\":");
    try appendEscapedJsonString(allocator, out, m.id);
    try out.appendSlice(allocator, ",\"role\":");
    try appendEscapedJsonString(allocator, out, m.role.toString());
    try out.appendSlice(allocator, ",\"status\":");
    try appendEscapedJsonString(allocator, out, m.status.toString());
    let nums = try std.fmt.allocPrint(
        allocator,
        ",\"createdAtMs\":{d},\"updatedAtMs\":{d},\"inputTokens\":{d},\"outputTokens\":{d}",
        .{ m.created_at_ms, m.updated_at_ms, m.input_tokens, m.output_tokens }
    );
    defer allocator.free(nums);
    try out.appendSlice(allocator, nums);
    try out.appendSlice(allocator, ",\"parts\":[");
    let i: usize = 0;
    while (i < m.parts.items.len) {
        if (i > 0) { try out.append(allocator, ','); }
        let p = m.parts.items[i];
        try out.appendSlice(allocator, "{\"partId\":");
        try appendEscapedJsonString(allocator, out, p.part_id);
        try out.appendSlice(allocator, ",\"kind\":");
        try appendEscapedJsonString(allocator, out, p.kind.toString());
        try out.appendSlice(allocator, ",\"text\":");
        if (redact && p.text.len > 0) {
            let red = try redactSensitiveText(allocator, p.text);
            defer allocator.free(red);
            try appendEscapedJsonString(allocator, out, red);
        } else {
            try appendEscapedJsonString(allocator, out, p.text);
        }
        if (p.kind == .ToolCall || p.tool_call_id.len > 0) {
            try out.appendSlice(allocator, ",\"toolCallId\":");
            try appendEscapedJsonString(allocator, out, p.tool_call_id);
            try out.appendSlice(allocator, ",\"toolName\":");
            try appendEscapedJsonString(allocator, out, p.tool_name);
            try out.appendSlice(allocator, ",\"toolState\":");
            try appendEscapedJsonString(allocator, out, p.tool_state.toString());
            try out.appendSlice(allocator, ",\"inputJson\":");
            try appendEscapedJsonString(allocator, out, p.input_json);
            try out.appendSlice(allocator, ",\"outputJson\":");
            try appendEscapedJsonString(allocator, out, p.output_json);
        }
        try out.append(allocator, '}');
        i += 1;
    }
    try out.appendSlice(allocator, "]}");
}

fn roleDisplayName(role: UIRole): string {
    return switch (role) {
        .System => "System",
        .User => "User",
        .Assistant => "Assistant",
        .Tool => "Tool",
        .Data => "Data",
    };
}

// ============================================================================
// Section 5: Multi-Tab Session Snapshot Serializer / Deserializer & Sync
// ============================================================================

pub const SESSION_SNAPSHOT_SCHEMA_VERSION: u32 = 2;

pub struct SessionTabState {
    tab_id: string = "tab-1",
    draft_input: string = "",
    scroll_offset_px: u32 = 0,
    active_model_id: string = "gpt-4o",
    last_heartbeat_ms: i64 = 0,
    is_focused: bool = true,
}

pub struct SessionSnapshot {
    schema_version: u32 = SESSION_SNAPSHOT_SCHEMA_VERSION,
    session_id: string = "",
    title: string = "",
    store_version: u64 = 0,
    saved_at_ms: i64 = 0,
    tab_state: SessionTabState = SessionTabState{},
    messages: std.ArrayListUnmanaged(StoreUIMessage) = std.ArrayListUnmanaged(StoreUIMessage).empty,
    pending_approvals: std.ArrayListUnmanaged(DiffToolApprovalRequest) = std.ArrayListUnmanaged(DiffToolApprovalRequest).empty,
    checksum: u64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (m of _.messages.items) {
            let mut_m = m;
            mut_m.deinit(allocator);
        }
        _.messages.deinit(allocator);
        _.pending_approvals.deinit(allocator);
    }

    pub fn computeChecksum(): u64 {
        let h: u64 = 14695981039346656037;
        h = mixHash(h, fnv1aHash64(_.session_id));
        h = mixHash(h, fnv1aHash64(_.title));
        h = mixHash(h, _.store_version);
        for (m of _.messages.items) {
            h = mixHash(h, m.contentHash());
        }
        for (req of _.pending_approvals.items) {
            h = mixHash(h, fnv1aHash64(req.approval_id));
            h = mixHash(h, fnv1aHash64(req.status.toString()));
        }
        return h;
    }
}

pub fn captureSessionSnapshot(
    allocator: std.mem.Allocator,
    store: *const UIMessageStore,
    queue: *const ToolApprovalQueue,
    tab_state: SessionTabState,
    title: string
): !SessionSnapshot {
    let snap = SessionSnapshot{
        schema_version: SESSION_SNAPSHOT_SCHEMA_VERSION,
        session_id: store.session_id,
        title: title,
        store_version: store.store_version,
        saved_at_ms: currentTimeMs(),
        tab_state: tab_state,
    };
    errdefer snap.deinit(allocator);
    for (m of store.messages.items) {
        if (m.status != .Deleted) { try snap.messages.append(allocator, try m.clone(allocator)); }
    }
    for (req of queue.requests.items) {
        if (req.status == .Pending) { try snap.pending_approvals.append(allocator, req); }
    }
    snap.checksum = snap.computeChecksum();
    return snap;
}

pub fn serializeSessionSnapshot(allocator: std.mem.Allocator, snap: *const SessionSnapshot): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let checksum = if (snap.checksum != 0) snap.checksum else snap.computeChecksum();
    let header = try std.fmt.allocPrint(
        allocator,
        "CPSNAP|v={d}|ver={d}|ts={d}|chk={x:0>16}\n",
        .{ snap.schema_version, snap.store_version, snap.saved_at_ms, checksum }
    );
    defer allocator.free(header);
    try out.appendSlice(allocator, header);

    try out.appendSlice(allocator, "META|sid=");
    try appendEscapedField(allocator, &out, snap.session_id);
    try out.appendSlice(allocator, "|title=");
    try appendEscapedField(allocator, &out, snap.title);
    try out.appendSlice(allocator, "|tab=");
    try appendEscapedField(allocator, &out, snap.tab_state.tab_id);
    try out.appendSlice(allocator, "|model=");
    try appendEscapedField(allocator, &out, snap.tab_state.active_model_id);
    try out.appendSlice(allocator, "|draft=");
    try appendEscapedField(allocator, &out, snap.tab_state.draft_input);
    let scroll_str = try std.fmt.allocPrint(allocator, "|scroll={d}\n", .{snap.tab_state.scroll_offset_px});
    defer allocator.free(scroll_str);
    try out.appendSlice(allocator, scroll_str);

    for (m of snap.messages.items) {
        try out.appendSlice(allocator, "MSG|id=");
        try appendEscapedField(allocator, &out, m.id);
        try out.appendSlice(allocator, "|role=");
        try out.appendSlice(allocator, m.role.toString());
        try out.appendSlice(allocator, "|status=");
        try out.appendSlice(allocator, m.status.toString());
        let mnums = try std.fmt.allocPrint(
            allocator,
            "|cts={d}|uts={d}|br={d}|in={d}|out={d}|pin={d}\n",
            .{ m.created_at_ms, m.updated_at_ms, m.branch_index, m.input_tokens, m.output_tokens, if (m.pinned) @as(u8, 1) else @as(u8, 0) }
        );
        defer allocator.free(mnums);
        try out.appendSlice(allocator, mnums);

        for (p of m.parts.items) {
            try out.appendSlice(allocator, "PART|pid=");
            try appendEscapedField(allocator, &out, p.part_id);
            try out.appendSlice(allocator, "|kind=");
            try out.appendSlice(allocator, p.kind.toString());
            try out.appendSlice(allocator, "|text=");
            try appendEscapedField(allocator, &out, p.text);
            try out.appendSlice(allocator, "|tcid=");
            try appendEscapedField(allocator, &out, p.tool_call_id);
            try out.appendSlice(allocator, "|tname=");
            try appendEscapedField(allocator, &out, p.tool_name);
            try out.appendSlice(allocator, "|tstate=");
            try out.appendSlice(allocator, p.tool_state.toString());
            try out.appendSlice(allocator, "|in=");
            try appendEscapedField(allocator, &out, p.input_json);
            try out.appendSlice(allocator, "|out=");
            try appendEscapedField(allocator, &out, p.output_json);
            try out.append(allocator, '\n');
        }
    }

    for (req of snap.pending_approvals.items) {
        try out.appendSlice(allocator, "APPR|aid=");
        try appendEscapedField(allocator, &out, req.approval_id);
        try out.appendSlice(allocator, "|mid=");
        try appendEscapedField(allocator, &out, req.message_id);
        try out.appendSlice(allocator, "|tcid=");
        try appendEscapedField(allocator, &out, req.tool_call_id);
        try out.appendSlice(allocator, "|tname=");
        try appendEscapedField(allocator, &out, req.tool_name);
        try out.appendSlice(allocator, "|st=");
        try out.appendSlice(allocator, req.status.toString());
        let exp_str = try std.fmt.allocPrint(allocator, "|exp={d}\n", .{req.expires_at_ms});
        defer allocator.free(exp_str);
        try out.appendSlice(allocator, exp_str);
    }
    return try out.toOwnedSlice(allocator);
}

pub struct DeserializedSnapshot {
    snapshot: SessionSnapshot = SessionSnapshot{},
    owned_strings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,
    checksum_valid: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.snapshot.deinit(allocator);
        for (s of _.owned_strings.items) { allocator.free(s); }
        _.owned_strings.deinit(allocator);
    }
}

pub fn deserializeSessionSnapshot(allocator: std.mem.Allocator, raw: string): !DeserializedSnapshot {
    let result = DeserializedSnapshot{};
    errdefer result.deinit(allocator);
    let line_iter = std.mem.splitScalar(u8, raw, '\n');
    let parsed_header = false;
    let expected_checksum: u64 = 0;

    while (line_opt := line_iter.next()) {
        let line = trimWhitespace(line_opt);
        if (line.len == 0) { continue; }

        if (startsWith(line, "CPSNAP|")) {
            parsed_header = true;
            let fields = std.mem.splitScalar(u8, line[7..], '|');
            while (kv := fields.next()) {
                if (startsWith(kv, "v=")) {
                    result.snapshot.schema_version = std.fmt.parseInt(u32, kv[2..], 10) catch SESSION_SNAPSHOT_SCHEMA_VERSION;
                } else if (startsWith(kv, "ver=")) {
                    result.snapshot.store_version = std.fmt.parseInt(u64, kv[4..], 10) catch 0;
                } else if (startsWith(kv, "ts=")) {
                    result.snapshot.saved_at_ms = std.fmt.parseInt(i64, kv[3..], 10) catch 0;
                } else if (startsWith(kv, "chk=")) {
                    expected_checksum = std.fmt.parseInt(u64, kv[4..], 16) catch 0;
                    result.snapshot.checksum = expected_checksum;
                }
            }
        } else if (startsWith(line, "META|")) {
            let fields = std.mem.splitScalar(u8, line[5..], '|');
            while (kv := fields.next()) {
                if (startsWith(kv, "sid=")) { result.snapshot.session_id = try takeField(allocator, &result.owned_strings, kv[4..]); }
                else if (startsWith(kv, "title=")) { result.snapshot.title = try takeField(allocator, &result.owned_strings, kv[6..]); }
                else if (startsWith(kv, "tab=")) { result.snapshot.tab_state.tab_id = try takeField(allocator, &result.owned_strings, kv[4..]); }
                else if (startsWith(kv, "model=")) { result.snapshot.tab_state.active_model_id = try takeField(allocator, &result.owned_strings, kv[6..]); }
                else if (startsWith(kv, "draft=")) { result.snapshot.tab_state.draft_input = try takeField(allocator, &result.owned_strings, kv[6..]); }
                else if (startsWith(kv, "scroll=")) { result.snapshot.tab_state.scroll_offset_px = std.fmt.parseInt(u32, kv[7..], 10) catch 0; }
            }
        } else if (startsWith(line, "MSG|")) {
            let msg = StoreUIMessage{};
            let fields = std.mem.splitScalar(u8, line[4..], '|');
            while (kv := fields.next()) {
                if (startsWith(kv, "id=")) { msg.id = try takeField(allocator, &result.owned_strings, kv[3..]); }
                else if (startsWith(kv, "role=")) { msg.role = UIRole.fromString(kv[5..]); }
                else if (startsWith(kv, "status=")) { msg.status = UIMessageStatus.fromString(kv[7..]); }
                else if (startsWith(kv, "cts=")) { msg.created_at_ms = std.fmt.parseInt(i64, kv[4..], 10) catch 0; }
                else if (startsWith(kv, "uts=")) { msg.updated_at_ms = std.fmt.parseInt(i64, kv[4..], 10) catch 0; }
                else if (startsWith(kv, "br=")) { msg.branch_index = std.fmt.parseInt(u32, kv[3..], 10) catch 0; }
                else if (startsWith(kv, "in=")) { msg.input_tokens = std.fmt.parseInt(u64, kv[3..], 10) catch 0; }
                else if (startsWith(kv, "out=")) { msg.output_tokens = std.fmt.parseInt(u64, kv[4..], 10) catch 0; }
                else if (startsWith(kv, "pin=")) { msg.pinned = std.mem.eql(u8, kv[4..], "1"); }
            }
            try result.snapshot.messages.append(allocator, msg);
        } else if (startsWith(line, "PART|")) {
            if (result.snapshot.messages.items.len == 0) { continue; }
            let part = StoreUIMessagePart{};
            let fields = std.mem.splitScalar(u8, line[5..], '|');
            while (kv := fields.next()) {
                if (startsWith(kv, "pid=")) { part.part_id = try takeField(allocator, &result.owned_strings, kv[4..]); }
                else if (startsWith(kv, "kind=")) { part.kind = UIPartKind.fromString(kv[5..]); }
                else if (startsWith(kv, "text=")) { part.text = try takeField(allocator, &result.owned_strings, kv[5..]); }
                else if (startsWith(kv, "tcid=")) { part.tool_call_id = try takeField(allocator, &result.owned_strings, kv[5..]); }
                else if (startsWith(kv, "tname=")) { part.tool_name = try takeField(allocator, &result.owned_strings, kv[6..]); }
                else if (startsWith(kv, "tstate=")) { part.tool_state = UIToolState.fromString(kv[7..]); }
                else if (startsWith(kv, "in=")) { part.input_json = try takeField(allocator, &result.owned_strings, kv[3..]); }
                else if (startsWith(kv, "out=")) { part.output_json = try takeField(allocator, &result.owned_strings, kv[4..]); }
            }
            let last_idx = result.snapshot.messages.items.len - 1;
            try result.snapshot.messages.items[last_idx].parts.append(allocator, part);
        } else if (startsWith(line, "APPR|")) {
            let req = DiffToolApprovalRequest{};
            let fields = std.mem.splitScalar(u8, line[5..], '|');
            while (kv := fields.next()) {
                if (startsWith(kv, "aid=")) { req.approval_id = try takeField(allocator, &result.owned_strings, kv[4..]); }
                else if (startsWith(kv, "mid=")) { req.message_id = try takeField(allocator, &result.owned_strings, kv[4..]); }
                else if (startsWith(kv, "tcid=")) { req.tool_call_id = try takeField(allocator, &result.owned_strings, kv[5..]); }
                else if (startsWith(kv, "tname=")) { req.tool_name = try takeField(allocator, &result.owned_strings, kv[6..]); }
                else if (startsWith(kv, "st=")) { req.status = ApprovalStatus.fromString(kv[3..]); }
                else if (startsWith(kv, "exp=")) { req.expires_at_ms = std.fmt.parseInt(i64, kv[4..], 10) catch 0; }
            }
            try result.snapshot.pending_approvals.append(allocator, req);
        }
    }

    if (!parsed_header) { return error.InvalidSnapshotHeader; }
    result.checksum_valid = (expected_checksum == result.snapshot.computeChecksum());
    return result;
}

fn takeField(allocator: std.mem.Allocator, pool: *std.ArrayListUnmanaged([]u8), raw: string): !string {
    let s = try unescapeField(allocator, raw);
    try pool.append(allocator, s);
    return s;
}

// ============================================================================
// Section 6: Low-Level Encoding & Hashing Helpers
// ============================================================================

fn mixHash(h: u64, val: u64): u64 {
    return (h ^ val) *% 1099511628211;
}

fn appendEscapedField(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), input: string): !void {
    for (ch of input) {
        switch (ch) {
            '%' => try out.appendSlice(allocator, "%25"),
            '|' => try out.appendSlice(allocator, "%7C"),
            '\n' => try out.appendSlice(allocator, "%0A"),
            '\r' => try out.appendSlice(allocator, "%0D"),
            '=' => try out.appendSlice(allocator, "%3D"),
            else => try out.append(allocator, ch),
        }
    }
}

fn unescapeField(allocator: std.mem.Allocator, input: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            let hi = uiHexVal(input[i + 1]);
            let lo = uiHexVal(input[i + 2]);
            if (hi != null && lo != null) {
                let byte_val: u8 = (hi.? << 4) | lo.?;
                try out.append(allocator, byte_val);
                i += 3;
                continue;
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn uiHexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}
