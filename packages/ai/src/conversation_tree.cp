// Branching Conversation Tree (ChatGPT/Claude-style Edit, Fork, Regenerate, Diff & JSON Persistence)
// (Production-grade 100% pure CP module for ai@7.1.1 migration).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson, stringifyJsonPretty } from "./types.cp";
import {
    CoreMessage,
    MessageRole,
    ContentPart,
    ContentPartKind,
    messageRoleName,
    parseMessageRole,
} from "./prompt.cp";
import {
    currentTimeMs,
    containsStr,
    eqlIgnoreCase,
    toLowerAlloc,
    appendEscapedJsonString,
    estimateTokens,
} from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

// ============================================================================
// Section 1: Node Metadata & ConversationNode
// ============================================================================

pub struct NodeMetadataEntry {
    key: string = "",
    value: string = "",
}

pub struct NodeMetadata {
    entries: std.ArrayListUnmanaged(NodeMetadataEntry) = std.ArrayListUnmanaged(NodeMetadataEntry).empty,

    pub static fn init(): NodeMetadata {
        return NodeMetadata{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: string, value: string): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                _.entries.items[i].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        try _.entries.append(allocator, NodeMetadataEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            value: try unsafe { allocator.dupe(u8, value) },
        });
    }

    pub fn get(key: string): string? {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return e.value;
        }
        return null;
    }

    pub fn has(key: string): bool {
        return _.get(key) != null;
    }

    pub fn remove(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn clone(allocator: std.mem.Allocator): !NodeMetadata {
        let out = NodeMetadata.init();
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            try out.set(allocator, e.key, e.value);
        }
        return out;
    }
}

pub struct ConversationNode {
    id: string = "",
    parent_id: string? = null,
    message: CoreMessage = CoreMessage{},
    children_ids: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    created_at_ms: i64 = 0,
    model_id: string = "",
    branch_label: string = "",
    pinned: bool = false,
    token_count: u64 = 0,
    metadata: NodeMetadata = NodeMetadata.init(),

    pub static fn init(
        id: string,
        parent_id: string?,
        message: CoreMessage,
        model_id: string,
        created_at_ms: i64
    ): ConversationNode {
        return ConversationNode{
            id: id,
            parent_id: parent_id,
            message: message,
            created_at_ms: created_at_ms,
            model_id: model_id,
            token_count: message.estimateTokenCount(),
            metadata: NodeMetadata.init(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.children_ids.deinit(allocator);
        _.metadata.deinit(allocator);
    }

    pub fn childCount(): usize {
        return _.children_ids.items.len;
    }

    pub fn isLeaf(): bool {
        return _.children_ids.items.len == 0;
    }

    pub fn isRoot(): bool {
        return _.parent_id == null;
    }

    pub fn hasChild(child_id: string): bool {
        for (cid of _.children_ids.items) {
            if (strEq(cid, child_id)) return true;
        }
        return false;
    }

    pub fn addChild(*_, allocator: std.mem.Allocator, child_id: string): !void {
        if (_.hasChild(child_id)) return;
        try _.children_ids.append(allocator, child_id);
    }

    pub fn removeChild(*_, child_id: string): bool {
        let i: usize = 0;
        while (i < _.children_ids.items.len) {
            if (strEq(_.children_ids.items[i], child_id)) {
                * = _.children_ids.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

// ============================================================================
// Section 2: Search, Sibling, Diff, Prune & Analytics Types
// ============================================================================

pub struct SiblingInfo {
    node_id: string = "",
    sibling_index: usize = 0,
    total_siblings: usize = 0,
    is_active_branch: bool = false,
    created_at_ms: i64 = 0,
    model_id: string = "",
    preview: string = "",
}

pub struct NodeSearchOptions {
    query: string = "",
    role_filter: MessageRole? = null,
    model_filter: string? = null,
    case_sensitive: bool = false,
    active_path_only: bool = false,
    max_results: usize = 100,
}

pub struct NodeSearchHit {
    node_id: string = "",
    parent_id: string? = null,
    depth: usize = 0,
    role: MessageRole = .User,
    model_id: string = "",
    snippet: string = "",
    on_active_path: bool = false,
}

pub enum BranchDiffKind {
    Common,
    Diverged,
    OnlyInLeft,
    OnlyInRight,
}

pub fn branchDiffKindName(k: BranchDiffKind): string {
    switch (k) {
        .Common => return "common",
        .Diverged => return "diverged",
        .OnlyInLeft => return "only_in_left",
        .OnlyInRight => return "only_in_right",
    }
}

pub struct BranchDiffEntry {
    depth: usize = 0,
    kind: BranchDiffKind = .Common,
    left_node_id: string? = null,
    right_node_id: string? = null,
    left_role: MessageRole? = null,
    right_role: MessageRole? = null,
    left_preview: string = "",
    right_preview: string = "",
}

pub struct BranchDiffResult {
    lca_node_id: string? = null,
    left_tip_id: string = "",
    right_tip_id: string = "",
    common_prefix_len: usize = 0,
    left_unique_count: usize = 0,
    right_unique_count: usize = 0,
    entries: []BranchDiffEntry = [],
}

pub struct PruneResult {
    removed_count: usize = 0,
    new_active_id: string? = null,
}

pub struct TreeStats {
    total_nodes: usize = 0,
    root_count: usize = 0,
    leaf_count: usize = 0,
    branch_point_count: usize = 0,
    max_depth: usize = 0,
    active_path_len: usize = 0,
    total_tokens: u64 = 0,
    active_path_tokens: u64 = 0,
    system_messages: usize = 0,
    user_messages: usize = 0,
    assistant_messages: usize = 0,
    tool_messages: usize = 0,
}

pub struct TreeValidationResult {
    valid: bool = true,
    orphan_count: usize = 0,
    broken_child_refs: usize = 0,
    cycle_detected: bool = false,
    invalid_active_pointer: bool = false,
}

fn makeTextPreview(allocator: std.mem.Allocator, msg: CoreMessage, max_len: usize): !string {
    let full = try msg.extractText(allocator);
    defer { unsafe { allocator.free(full); } }
    if (full.len <= max_len) {
        return try unsafe { allocator.dupe(u8, full) };
    }
    if (max_len <= 3) {
        return try unsafe { allocator.dupe(u8, full[0..max_len]) };
    }
    return try std.fmt.allocPrint(allocator, "{s}...", .{full[0 .. max_len - 3]});
}

fn sliceContainsId(ids: []const string, target: string): bool {
    for (id of ids) {
        if (strEq(id, target)) return true;
    }
    return false;
}

// ============================================================================
// Section 3: ConversationTree Core Implementation
// ============================================================================

pub struct ConversationTree {
    tree_id: string = "tree-0",
    title: string = "",
    root_ids: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    active_node_id: string? = null,
    nodes: std.ArrayListUnmanaged(ConversationNode) = std.ArrayListUnmanaged(ConversationNode).empty,
    next_seq: u64 = 0,
    created_at_ms: i64 = 0,
    updated_at_ms: i64 = 0,

    pub static fn init(tree_id: string, title: string): ConversationTree {
        let now = currentTimeMs();
        return ConversationTree{
            tree_id: if (tree_id.len > 0) tree_id else "tree-0",
            title: title,
            created_at_ms: now,
            updated_at_ms: now,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.deinit(allocator);
        _.root_ids.deinit(allocator);
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.clearRetainingCapacity();
        _.root_ids.clearRetainingCapacity();
        _.active_node_id = null;
        _.updated_at_ms = currentTimeMs();
    }

    fn allocNodeId(*_, allocator: std.mem.Allocator): !string {
        _.next_seq += 1;
        return try std.fmt.allocPrint(allocator, "node-{d}", .{_.next_seq});
    }

    pub fn findNodeIndex(node_id: string): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (strEq(_.nodes.items[i].id, node_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasNode(node_id: string): bool {
        return _.findNodeIndex(node_id) != null;
    }

    pub fn getNode(node_id: string): ConversationNode? {
        if (idx := _.findNodeIndex(node_id)) {
            return _.nodes.items[idx];
        }
        return null;
    }

    pub fn getActiveNode(): ConversationNode? {
        if (aid := _.active_node_id) {
            return _.getNode(aid);
        }
        return null;
    }

    pub fn setNodeMetadata(*_, allocator: std.mem.Allocator, node_id: string, key: string, value: string): !void {
        if (idx := _.findNodeIndex(node_id)) {
            try _.nodes.items[idx].metadata.set(allocator, key, value);
            _.updated_at_ms = currentTimeMs();
            return;
        }
        return error.NodeNotFound;
    }

    pub fn setNodePinned(*_, node_id: string, pinned: bool): !void {
        if (idx := _.findNodeIndex(node_id)) {
            _.nodes.items[idx].pinned = pinned;
            _.updated_at_ms = currentTimeMs();
            return;
        }
        return error.NodeNotFound;
    }

    pub fn setBranchLabel(*_, node_id: string, label: string): !void {
        if (idx := _.findNodeIndex(node_id)) {
            _.nodes.items[idx].branch_label = label;
            _.updated_at_ms = currentTimeMs();
            return;
        }
        return error.NodeNotFound;
    }

    pub fn appendChild(
        *_,
        allocator: std.mem.Allocator,
        parent_id_opt: string?,
        message: CoreMessage,
        model_id: string,
        set_active: bool
    ): !string {
        if (pid := parent_id_opt) {
            if (!_.hasNode(pid)) return error.ParentNodeNotFound;
        }
        let now = currentTimeMs();
        let new_id = try _.allocNodeId(allocator);
        let node = ConversationNode.init(new_id, parent_id_opt, message, model_id, now);
        try _.nodes.append(allocator, node);

        if (pid := parent_id_opt) {
            let p_idx = _.findNodeIndex(pid).?;
            try _.nodes.items[p_idx].addChild(allocator, new_id);
        } else {
            try _.root_ids.append(allocator, new_id);
        }

        if (set_active) {
            _.active_node_id = new_id;
        }
        _.updated_at_ms = now;
        return new_id;
    }

    pub fn appendToActive(
        *_,
        allocator: std.mem.Allocator,
        message: CoreMessage,
        model_id: string
    ): !string {
        return try _.appendChild(allocator, _.active_node_id, message, model_id, true);
    }

    pub fn forkFromNode(
        *_,
        allocator: std.mem.Allocator,
        parent_node_id: string,
        message: CoreMessage,
        model_id: string
    ): !string {
        if (!_.hasNode(parent_node_id)) return error.NodeNotFound;
        return try _.appendChild(allocator, parent_node_id, message, model_id, true);
    }

    pub fn editAndBranch(
        *_,
        allocator: std.mem.Allocator,
        target_node_id: string,
        edited_message: CoreMessage,
        model_id: string
    ): !string {
        let idx = _.findNodeIndex(target_node_id) orelse return error.NodeNotFound;
        let parent_id = _.nodes.items[idx].parent_id;
        let effective_model = if (model_id.len > 0) model_id else _.nodes.items[idx].model_id;
        return try _.appendChild(allocator, parent_id, edited_message, effective_model, true);
    }

    pub fn regenerateNode(
        *_,
        allocator: std.mem.Allocator,
        assistant_node_id: string,
        new_response: CoreMessage,
        model_id: string
    ): !string {
        return try _.editAndBranch(allocator, assistant_node_id, new_response, model_id);
    }

    pub fn switchBranch(*_, target_node_id: string, descend_to_latest_leaf: bool): !string {
        if (!_.hasNode(target_node_id)) return error.NodeNotFound;
        let cur_id = target_node_id;
        if (descend_to_latest_leaf) {
            let guard: usize = 0;
            while (guard <= _.nodes.items.len) {
                let idx = _.findNodeIndex(cur_id) orelse break;
                let children = _.nodes.items[idx].children_ids.items;
                if (children.len == 0) break;
                cur_id = children[children.len - 1];
                guard += 1;
            }
        }
        _.active_node_id = cur_id;
        _.updated_at_ms = currentTimeMs();
        return cur_id;
    }

    pub fn switchToSibling(*_, node_id: string, delta: i32): !string {
        let idx = _.findNodeIndex(node_id) orelse return error.NodeNotFound;
        let parent_id = _.nodes.items[idx].parent_id;

        let sibs: []const string = if (pid := parent_id) blk: {
            let p_idx = _.findNodeIndex(pid) orelse return error.ParentNodeNotFound;
            break :blk _.nodes.items[p_idx].children_ids.items;
        } else _.root_ids.items;

        if (sibs.len == 0) return error.NodeNotFound;
        let cur_pos: usize = 0;
        let i: usize = 0;
        while (i < sibs.len) {
            if (strEq(sibs[i], node_id)) {
                cur_pos = i;
                break;
            }
            i += 1;
        }
        let n_i64: i64 = @intCast(sibs.len);
        let next_i64: i64 = @mod(@as(i64, @intCast(cur_pos)) + @as(i64, delta), n_i64);
        let next_idx: usize = @intCast(next_i64);
        return try _.switchBranch(sibs[next_idx], true);
    }

    // ========================================================================
    // Path Extraction & Message Projection
    // ========================================================================

    pub fn getPathToNode(allocator: std.mem.Allocator, node_id: string): ![]string {
        if (!_.hasNode(node_id)) return error.NodeNotFound;
        let rev = ManagedVec<string>.init(allocator);

        let cur: string? = node_id;
        let guard: usize = 0;
        while (cur != null && guard <= _.nodes.items.len) {
            let cid = cur.?;
            let idx = _.findNodeIndex(cid) orelse break;
            try rev.push(_.nodes.items[idx].id);
            cur = _.nodes.items[idx].parent_id;
            guard += 1;
        }

        let out = try unsafe { allocator.alloc(string, rev.items.len) };
        let i: usize = 0;
        while (i < rev.items.len) {
            out[i] = rev.items[rev.items.len - 1 - i];
            i += 1;
        }
        return out;
    }

    pub fn getActivePath(allocator: std.mem.Allocator): ![]string {
        if (aid := _.active_node_id) {
            return try _.getPathToNode(allocator, aid);
        }
        return [];
    }

    pub fn toCoreMessagesForNode(allocator: std.mem.Allocator, node_id: string): ![]CoreMessage {
        let path = try _.getPathToNode(allocator, node_id);
        defer { unsafe { allocator.free(path); } }
        let out = try unsafe { allocator.alloc(CoreMessage, path.len) };
        let i: usize = 0;
        while (i < path.len) {
            let idx = _.findNodeIndex(path[i]).?;
            out[i] = _.nodes.items[idx].message;
            i += 1;
        }
        return out;
    }

    pub fn toCoreMessages(allocator: std.mem.Allocator): ![]CoreMessage {
        if (aid := _.active_node_id) {
            return try _.toCoreMessagesForNode(allocator, aid);
        }
        return [];
    }

    pub fn toCoreMessagesWithinTokenBudget(
        allocator: std.mem.Allocator,
        max_tokens: u64,
        keep_system: bool
    ): ![]CoreMessage {
        let path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(path); } }
        if (path.len == 0) return [];

        let keep = try unsafe { allocator.alloc(bool, path.len) };
        defer { unsafe { allocator.free(keep); } }
        let i: usize = 0;
        while (i < path.len) {
            keep[i] = false;
            i += 1;
        }

        let budget_used: u64 = 0;
        if (keep_system) {
            let s: usize = 0;
            while (s < path.len) {
                let n = _.nodes.items[_.findNodeIndex(path[s]).?];
                if (n.message.role == .System) {
                    keep[s] = true;
                    budget_used += n.token_count;
                }
                s += 1;
            }
        }

        let rev: usize = path.len;
        while (rev > 0) {
            rev -= 1;
            if (keep[rev]) continue;
            let n = _.nodes.items[_.findNodeIndex(path[rev]).?];
            if (budget_used + n.token_count <= max_tokens || rev == path.len - 1) {
                keep[rev] = true;
                budget_used += n.token_count;
            } else {
                break;
            }
        }

        let out = std.ArrayListUnmanaged(CoreMessage).empty;
        errdefer out.deinit(allocator);
        let k: usize = 0;
        while (k < path.len) {
            if (keep[k]) {
                let n = _.nodes.items[_.findNodeIndex(path[k]).?];
                try out.append(allocator, n.message);
            }
            k += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn getSiblings(allocator: std.mem.Allocator, node_id: string): ![]SiblingInfo {
        let idx = _.findNodeIndex(node_id) orelse return error.NodeNotFound;
        let parent_id = _.nodes.items[idx].parent_id;
        let active_path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(active_path); } }

        let sib_ids: []const string = if (pid := parent_id) blk: {
            let p_idx = _.findNodeIndex(pid) orelse return error.ParentNodeNotFound;
            break :blk _.nodes.items[p_idx].children_ids.items;
        } else _.root_ids.items;

        let out = try unsafe { allocator.alloc(SiblingInfo, sib_ids.len) };
        errdefer { unsafe { allocator.free(out); } }

        let i: usize = 0;
        while (i < sib_ids.len) {
            let s_idx = _.findNodeIndex(sib_ids[i]).?;
            let sn = _.nodes.items[s_idx];
            out[i] = SiblingInfo{
                node_id: sn.id,
                sibling_index: i,
                total_siblings: sib_ids.len,
                is_active_branch: sliceContainsId(active_path, sn.id),
                created_at_ms: sn.created_at_ms,
                model_id: sn.model_id,
                preview: try makeTextPreview(allocator, sn.message, 64),
            };
            i += 1;
        }
        return out;
    }

    pub fn getLeaves(allocator: std.mem.Allocator): ![]string {
        let out = std.ArrayListUnmanaged(string).empty;
        errdefer out.deinit(allocator);
        for (n of _.nodes.items) {
            if (n.isLeaf()) try out.append(allocator, n.id);
        }
        return try out.toOwnedSlice(allocator);
    }

    // ========================================================================
    // Subtree Pruning & Compaction
    // ========================================================================

    fn collectSubtreeIds(allocator: std.mem.Allocator, root_id: string, out: *std.ArrayListUnmanaged(string)): !void {
        if (sliceContainsId(out.items, root_id)) return;
        let idx = _.findNodeIndex(root_id) orelse return;
        try out.append(allocator, _.nodes.items[idx].id);
        let children = _.nodes.items[idx].children_ids.items;
        for (cid of children) {
            try _.collectSubtreeIds(allocator, cid, out);
        }
    }

    pub fn pruneSubtree(*_, allocator: std.mem.Allocator, node_id: string): !PruneResult {
        let target_idx = _.findNodeIndex(node_id) orelse return error.NodeNotFound;
        let parent_id = _.nodes.items[target_idx].parent_id;

        let to_remove = std.ArrayListUnmanaged(string).empty;
        defer to_remove.deinit(allocator);
        try _.collectSubtreeIds(allocator, node_id, &to_remove);

        // Detach from parent or root_ids
        if (pid := parent_id) {
            if (p_idx := _.findNodeIndex(pid)) {
                * = _.nodes.items[p_idx].removeChild(node_id);
            }
        } else {
            let ri: usize = 0;
            while (ri < _.root_ids.items.len) {
                if (strEq(_.root_ids.items[ri], node_id)) {
                    * = _.root_ids.orderedRemove(ri);
                    break;
                }
                ri += 1;
            }
        }

        // Re-anchor active_node_id if it was inside the pruned subtree
        if (aid := _.active_node_id) {
            if (sliceContainsId(to_remove.items, aid)) {
                if (pid := parent_id) {
                    _.active_node_id = pid;
                } else if (_.root_ids.items.len > 0) {
                    _.active_node_id = _.root_ids.items[0];
                } else {
                    _.active_node_id = null;
                }
            }
        }

        // Remove all collected nodes from flat storage
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (sliceContainsId(to_remove.items, _.nodes.items[i].id)) {
                _.nodes.items[i].deinit(allocator);
                * = _.nodes.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }

        _.updated_at_ms = currentTimeMs();
        return PruneResult{
            removed_count: removed,
            new_active_id: _.active_node_id,
        };
    }

    pub fn compactToActivePath(*_, allocator: std.mem.Allocator): !usize {
        let active_path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(active_path); } }

        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (!sliceContainsId(active_path, _.nodes.items[i].id)) {
                _.nodes.items[i].deinit(allocator);
                * = _.nodes.orderedRemove(i);
                removed += 1;
            } else {
                // Prune non-active children references
                let c_idx: usize = 0;
                while (c_idx < _.nodes.items[i].children_ids.items.len) {
                    if (!sliceContainsId(active_path, _.nodes.items[i].children_ids.items[c_idx])) {
                        * = _.nodes.items[i].children_ids.orderedRemove(c_idx);
                    } else {
                        c_idx += 1;
                    }
                }
                i += 1;
            }
        }

        let r_idx: usize = 0;
        while (r_idx < _.root_ids.items.len) {
            if (!sliceContainsId(active_path, _.root_ids.items[r_idx])) {
                * = _.root_ids.orderedRemove(r_idx);
            } else {
                r_idx += 1;
            }
        }

        _.updated_at_ms = currentTimeMs();
        return removed;
    }

    // ========================================================================
    // Search, LCA & Branch Diff
    // ========================================================================

    pub fn getDepth(node_id: string): usize {
        let depth: usize = 0;
        let cur: string? = node_id;
        let guard: usize = 0;
        while (cur != null && guard <= _.nodes.items.len) {
            let idx = _.findNodeIndex(cur.?) orelse break;
            cur = _.nodes.items[idx].parent_id;
            if (cur != null) depth += 1;
            guard += 1;
        }
        return depth;
    }

    pub fn searchNodes(allocator: std.mem.Allocator, opts: NodeSearchOptions): ![]NodeSearchHit {
        let active_path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(active_path); } }

        let query_cmp = if (opts.case_sensitive) try unsafe { allocator.dupe(u8, opts.query) } else try toLowerAlloc(allocator, opts.query);
        defer { unsafe { allocator.free(query_cmp); } }

        let hits = std.ArrayListUnmanaged(NodeSearchHit).empty;
        errdefer hits.deinit(allocator);

        for (n of _.nodes.items) {
            if (hits.items.len >= opts.max_results) break;
            let on_active = sliceContainsId(active_path, n.id);
            if (opts.active_path_only && !on_active) continue;
            if (rf := opts.role_filter) {
                if (n.message.role != rf) continue;
            }
            if (mf := opts.model_filter) {
                if (mf.len > 0 && !eqlIgnoreCase(n.model_id, mf)) continue;
            }

            let text = try n.message.extractText(allocator);
            defer { unsafe { allocator.free(text); } }
            let matched: bool = true;
            if (query_cmp.len > 0) {
                if (opts.case_sensitive) {
                    matched = containsStr(text, query_cmp);
                } else {
                    let lower_text = try toLowerAlloc(allocator, text);
                    defer { unsafe { allocator.free(lower_text); } }
                    matched = containsStr(lower_text, query_cmp);
                }
            }
            if (matched) {
                try hits.append(allocator, NodeSearchHit{
                    node_id: n.id,
                    parent_id: n.parent_id,
                    depth: _.getDepth(n.id),
                    role: n.message.role,
                    model_id: n.model_id,
                    snippet: try makeTextPreview(allocator, n.message, 96),
                    on_active_path: on_active,
                });
            }
        }
        return try hits.toOwnedSlice(allocator);
    }

    pub fn findLowestCommonAncestor(allocator: std.mem.Allocator, left_id: string, right_id: string): !string? {
        let lp = try _.getPathToNode(allocator, left_id);
        defer { unsafe { allocator.free(lp); } }
        let rp = try _.getPathToNode(allocator, right_id);
        defer { unsafe { allocator.free(rp); } }

        let min_len = if (lp.len < rp.len) lp.len else rp.len;
        let lca: string? = null;
        let i: usize = 0;
        while (i < min_len) {
            if (strEq(lp[i], rp[i])) {
                lca = lp[i];
                i += 1;
            } else {
                break;
            }
        }
        return lca;
    }

    pub fn diffBranches(
        allocator: std.mem.Allocator,
        left_node_id: string,
        right_node_id: string
    ): !BranchDiffResult {
        let lp = try _.getPathToNode(allocator, left_node_id);
        defer { unsafe { allocator.free(lp); } }
        let rp = try _.getPathToNode(allocator, right_node_id);
        defer { unsafe { allocator.free(rp); } }

        let max_len = if (lp.len > rp.len) lp.len else rp.len;
        let entries = std.ArrayListUnmanaged(BranchDiffEntry).empty;
        errdefer entries.deinit(allocator);

        let lca: string? = null;
        let common_len: usize = 0;
        let left_uniq: usize = 0;
        let right_uniq: usize = 0;
        let still_common: bool = true;

        let i: usize = 0;
        while (i < max_len) {
            let has_l = i < lp.len;
            let has_r = i < rp.len;

            if (has_l && has_r && still_common && strEq(lp[i], rp[i])) {
                let n = _.nodes.items[_.findNodeIndex(lp[i]).?];
                let prev = try makeTextPreview(allocator, n.message, 64);
                lca = lp[i];
                common_len += 1;
                try entries.append(allocator, BranchDiffEntry{
                    depth: i,
                    kind: .Common,
                    left_node_id: lp[i],
                    right_node_id: rp[i],
                    left_role: n.message.role,
                    right_role: n.message.role,
                    left_preview: prev,
                    right_preview: prev,
                });
            } else {
                still_common = false;
                if (has_l && has_r) {
                    let ln = _.nodes.items[_.findNodeIndex(lp[i]).?];
                    let rn = _.nodes.items[_.findNodeIndex(rp[i]).?];
                    left_uniq += 1;
                    right_uniq += 1;
                    try entries.append(allocator, BranchDiffEntry{
                        depth: i,
                        kind: .Diverged,
                        left_node_id: lp[i],
                        right_node_id: rp[i],
                        left_role: ln.message.role,
                        right_role: rn.message.role,
                        left_preview: try makeTextPreview(allocator, ln.message, 64),
                        right_preview: try makeTextPreview(allocator, rn.message, 64),
                    });
                } else if (has_l) {
                    let ln = _.nodes.items[_.findNodeIndex(lp[i]).?];
                    left_uniq += 1;
                    try entries.append(allocator, BranchDiffEntry{
                        depth: i,
                        kind: .OnlyInLeft,
                        left_node_id: lp[i],
                        right_node_id: null,
                        left_role: ln.message.role,
                        right_role: null,
                        left_preview: try makeTextPreview(allocator, ln.message, 64),
                        right_preview: "",
                    });
                } else if (has_r) {
                    let rn = _.nodes.items[_.findNodeIndex(rp[i]).?];
                    right_uniq += 1;
                    try entries.append(allocator, BranchDiffEntry{
                        depth: i,
                        kind: .OnlyInRight,
                        left_node_id: null,
                        right_node_id: rp[i],
                        left_role: null,
                        right_role: rn.message.role,
                        left_preview: "",
                        right_preview: try makeTextPreview(allocator, rn.message, 64),
                    });
                }
            }
            i += 1;
        }

        return BranchDiffResult{
            lca_node_id: lca,
            left_tip_id: left_node_id,
            right_tip_id: right_node_id,
            common_prefix_len: common_len,
            left_unique_count: left_uniq,
            right_unique_count: right_uniq,
            entries: try entries.toOwnedSlice(allocator),
        };
    }

    // ========================================================================
    // Metrics, Validation & ASCII Tree Rendering
    // ========================================================================

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn maxDepth(): usize {
        if (_.nodes.items.len == 0) return 0;
        let best: usize = 0;
        for (n of _.nodes.items) {
            let d = _.getDepth(n.id) + 1;
            if (d > best) best = d;
        }
        return best;
    }

    pub fn computeStats(allocator: std.mem.Allocator): !TreeStats {
        let stats = TreeStats{
            total_nodes: _.nodes.items.len,
            root_count: _.root_ids.items.len,
            max_depth: _.maxDepth(),
        };
        for (n of _.nodes.items) {
            if (n.isLeaf()) stats.leaf_count += 1;
            if (n.childCount() > 1) stats.branch_point_count += 1;
            stats.total_tokens += n.token_count;
            switch (n.message.role) {
                .System => stats.system_messages += 1,
                .User => stats.user_messages += 1,
                .Assistant => stats.assistant_messages += 1,
                .Tool => stats.tool_messages += 1,
            }
        }
        let active_path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(active_path); } }
        stats.active_path_len = active_path.len;
        for (aid of active_path) {
            if (idx := _.findNodeIndex(aid)) {
                stats.active_path_tokens += _.nodes.items[idx].token_count;
            }
        }
        return stats;
    }

    pub fn validateTree(): TreeValidationResult {
        let res = TreeValidationResult{};
        if (aid := _.active_node_id) {
            if (!_.hasNode(aid)) {
                res.invalid_active_pointer = true;
                res.valid = false;
            }
        }
        for (n of _.nodes.items) {
            if (pid := n.parent_id) {
                if (!_.hasNode(pid)) {
                    res.orphan_count += 1;
                    res.valid = false;
                }
            }
            for (cid of n.children_ids.items) {
                if (!_.hasNode(cid)) {
                    res.broken_child_refs += 1;
                    res.valid = false;
                }
            }
            // Cycle check by walking ancestors
            let cur = n.parent_id;
            let steps: usize = 0;
            while (cur != null) {
                if (strEq(cur.?, n.id) || steps > _.nodes.items.len) {
                    res.cycle_detected = true;
                    res.valid = false;
                    break;
                }
                let p_idx = _.findNodeIndex(cur.?) orelse break;
                cur = _.nodes.items[p_idx].parent_id;
                steps += 1;
            }
        }
        return res;
    }

    fn renderNodeRecursive(
        allocator: std.mem.Allocator,
        buf: *std.ArrayListUnmanaged(u8),
        node_id: string,
        prefix: string,
        is_last: bool,
        active_path: []const string,
        max_preview: usize
    ): !void {
        let idx = _.findNodeIndex(node_id) orelse return;
        let n = _.nodes.items[idx];
        let on_active = sliceContainsId(active_path, n.id);
        let prev = try makeTextPreview(allocator, n.message, max_preview);
        defer { unsafe { allocator.free(prev); } }

        let connector = if (is_last) "`-- " else "|-- ";
        let marker = if (on_active) "*" else " ";
        let line = try std.fmt.allocPrint(
            allocator,
            "{s}{s}[{s}] {s} ({s}): {s}\n",
            .{ prefix, connector, marker, n.id, messageRoleName(n.message.role), prev }
        );
        defer { unsafe { allocator.free(line); } }
        try buf.appendSlice(allocator, line);

        let next_prefix = try std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, if (is_last) "    " else "|   " });
        defer { unsafe { allocator.free(next_prefix); } }

        let i: usize = 0;
        while (i < n.children_ids.items.len) {
            let child_last = (i + 1 == n.children_ids.items.len);
            try _.renderNodeRecursive(allocator, buf, n.children_ids.items[i], next_prefix, child_last, active_path, max_preview);
            i += 1;
        }
    }

    pub fn renderAsciiTree(allocator: std.mem.Allocator, max_preview: usize): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let active_path = try _.getActivePath(allocator);
        defer { unsafe { allocator.free(active_path); } }

        let i: usize = 0;
        while (i < _.root_ids.items.len) {
            let is_last = (i + 1 == _.root_ids.items.len);
            try _.renderNodeRecursive(allocator, &buf, _.root_ids.items[i], "", is_last, active_path, max_preview);
            i += 1;
        }
        return try buf.toOwnedSlice(allocator);
    }

    // ========================================================================
    // Section 4: JSON Serialization (exportJson) & Deserialization (importJson)
    // ========================================================================

    pub fn exportJson(allocator: std.mem.Allocator): !string {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);

        try buf.appendSlice(allocator, "{\"tree_id\":");
        try appendEscapedJsonString(allocator, &buf, _.tree_id);
        try buf.appendSlice(allocator, ",\"title\":");
        try appendEscapedJsonString(allocator, &buf, _.title);
        try buf.appendSlice(allocator, ",\"active_node_id\":");
        if (aid := _.active_node_id) {
            try appendEscapedJsonString(allocator, &buf, aid);
        } else {
            try buf.appendSlice(allocator, "null");
        }
        let header_nums = try std.fmt.allocPrint(
            allocator,
            ",\"next_seq\":{d},\"created_at_ms\":{d},\"updated_at_ms\":{d},\"root_ids\":[",
            .{ _.next_seq, _.created_at_ms, _.updated_at_ms }
        );
        defer { unsafe { allocator.free(header_nums); } }
        try buf.appendSlice(allocator, header_nums);

        let ri: usize = 0;
        while (ri < _.root_ids.items.len) {
            if (ri > 0) try buf.append(allocator, ',');
            try appendEscapedJsonString(allocator, &buf, _.root_ids.items[ri]);
            ri += 1;
        }
        try buf.appendSlice(allocator, "],\"nodes\":[");

        let ni: usize = 0;
        while (ni < _.nodes.items.len) {
            if (ni > 0) try buf.append(allocator, ',');
            let n = _.nodes.items[ni];
            try buf.appendSlice(allocator, "{\"id\":");
            try appendEscapedJsonString(allocator, &buf, n.id);
            try buf.appendSlice(allocator, ",\"parent_id\":");
            if (pid := n.parent_id) {
                try appendEscapedJsonString(allocator, &buf, pid);
            } else {
                try buf.appendSlice(allocator, "null");
            }
            try buf.appendSlice(allocator, ",\"role\":");
            try appendEscapedJsonString(allocator, &buf, messageRoleName(n.message.role));
            let text = try n.message.extractText(allocator);
            defer { unsafe { allocator.free(text); } }
            try buf.appendSlice(allocator, ",\"content\":");
            try appendEscapedJsonString(allocator, &buf, text);
            try buf.appendSlice(allocator, ",\"model_id\":");
            try appendEscapedJsonString(allocator, &buf, n.model_id);
            try buf.appendSlice(allocator, ",\"branch_label\":");
            try appendEscapedJsonString(allocator, &buf, n.branch_label);
            let n_meta = try std.fmt.allocPrint(
                allocator,
                ",\"created_at_ms\":{d},\"pinned\":{s},\"token_count\":{d},\"children_ids\":[",
                .{ n.created_at_ms, if (n.pinned) "true" else "false", n.token_count }
            );
            defer { unsafe { allocator.free(n_meta); } }
            try buf.appendSlice(allocator, n_meta);

            let ci: usize = 0;
            while (ci < n.children_ids.items.len) {
                if (ci > 0) try buf.append(allocator, ',');
                try appendEscapedJsonString(allocator, &buf, n.children_ids.items[ci]);
                ci += 1;
            }
            try buf.appendSlice(allocator, "],\"metadata\":{");
            let mi: usize = 0;
            while (mi < n.metadata.entries.items.len) {
                if (mi > 0) try buf.append(allocator, ',');
                try appendEscapedJsonString(allocator, &buf, n.metadata.entries.items[mi].key);
                try buf.append(allocator, ':');
                try appendEscapedJsonString(allocator, &buf, n.metadata.entries.items[mi].value);
                mi += 1;
            }
            try buf.appendSlice(allocator, "}}");
            ni += 1;
        }
        try buf.appendSlice(allocator, "]}");
        return try buf.toOwnedSlice(allocator);
    }

    pub fn exportJsonPretty(allocator: std.mem.Allocator, indent: usize): !string {
        let compact = try _.exportJson(allocator);
        defer { unsafe { allocator.free(compact); } }
        let parsed = try parseJson(allocator, compact);
        return try stringifyJsonPretty(allocator, parsed, indent);
    }

    pub static fn importJson(allocator: std.mem.Allocator, raw_json: string): !ConversationTree {
        let root_val = try parseJson(allocator, raw_json);
        if (!root_val.isObject()) return error.InvalidConversationTreeJson;

        let tree_id = root_val.getStringField("tree_id") orelse "tree-0";
        let title = root_val.getStringField("title") orelse "";
        let tree = ConversationTree.init(
            try unsafe { allocator.dupe(u8, tree_id) },
            try unsafe { allocator.dupe(u8, title) }
        );
        errdefer tree.deinit(allocator);

        if (ns := root_val.getIntField("next_seq")) {
            if (ns >= 0) tree.next_seq = @intCast(ns);
        }
        if (ct := root_val.getIntField("created_at_ms")) tree.created_at_ms = ct;
        if (ut := root_val.getIntField("updated_at_ms")) tree.updated_at_ms = ut;
        if (aid := root_val.getStringField("active_node_id")) {
            tree.active_node_id = try unsafe { allocator.dupe(u8, aid) };
        }

        if (rids_val := root_val.getField("root_ids")) {
            if (rids := rids_val.asArray()) {
                for (rv of rids) {
                    if (rs := rv.asString()) {
                        try tree.root_ids.append(allocator, try unsafe { allocator.dupe(u8, rs) });
                    }
                }
            }
        }

        if (nodes_val := root_val.getField("nodes")) {
            let nodes_arr = nodes_val.asArray() orelse return error.InvalidConversationTreeJson;
            for (nv of nodes_arr) {
                if (!nv.isObject()) continue;
                let id_raw = nv.getStringField("id") orelse continue;
                let id = try unsafe { allocator.dupe(u8, id_raw) };
                let pid_opt: string? = null;
                if (pid_raw := nv.getStringField("parent_id")) {
                    pid_opt = try unsafe { allocator.dupe(u8, pid_raw) };
                }
                let role_str = nv.getStringField("role") orelse "user";
                let role = parseMessageRole(role_str) orelse .User;
                let content = try unsafe { allocator.dupe(u8, nv.getStringField("content") orelse "") };
                let model_id = try unsafe { allocator.dupe(u8, nv.getStringField("model_id") orelse "") };
                let branch_label = try unsafe { allocator.dupe(u8, nv.getStringField("branch_label") orelse "") };
                let created_ms = nv.getIntField("created_at_ms") orelse currentTimeMs();

                let node = ConversationNode.init(
                    id,
                    pid_opt,
                    CoreMessage{ role: role, content_text: content },
                    model_id,
                    created_ms
                );
                node.branch_label = branch_label;
                node.pinned = nv.getBoolField("pinned") orelse false;
                if (tc := nv.getIntField("token_count")) {
                    if (tc >= 0) node.token_count = @intCast(tc);
                }

                if (cids_val := nv.getField("children_ids")) {
                    if (cids := cids_val.asArray()) {
                        for (cv of cids) {
                            if (cs := cv.asString()) {
                                try node.addChild(allocator, try unsafe { allocator.dupe(u8, cs) });
                            }
                        }
                    }
                }
                if (meta_val := nv.getField("metadata")) {
                    if (entries := meta_val.asObject()) {
                        for (me of entries) {
                            if (mv := me.value.asString()) {
                                try node.metadata.set(allocator, me.key, mv);
                            }
                        }
                    }
                }
                try tree.nodes.append(allocator, node);
            }
        }

        // Reconstruct root_ids if omitted in JSON
        if (tree.root_ids.items.len == 0) {
            for (n of tree.nodes.items) {
                if (n.parent_id == null) {
                    try tree.root_ids.append(allocator, n.id);
                }
            }
        }
        return tree;
    }

    // ========================================================================
    // Section 5: Deep Clone, Branch Grafting, Branch-Point Inspection & Export
    // ========================================================================

    pub fn cloneTree(allocator: std.mem.Allocator): !ConversationTree {
        let copy = ConversationTree{
            tree_id: try unsafe { allocator.dupe(u8, _.tree_id) },
            title: try unsafe { allocator.dupe(u8, _.title) },
            active_node_id: if (_.active_node_id != null) try unsafe { allocator.dupe(u8, _.active_node_id.?) } else null,
            next_seq: _.next_seq,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
        };
        errdefer copy.deinit(allocator);

        for (rid of _.root_ids.items) {
            try copy.root_ids.append(allocator, try unsafe { allocator.dupe(u8, rid) });
        }

        for (n of _.nodes.items) {
            let id_dup = try unsafe { allocator.dupe(u8, n.id) };
            let pid_dup: string? = if (n.parent_id != null) try unsafe { allocator.dupe(u8, n.parent_id.?) } else null;
            let text_dup = try n.message.extractText(allocator);
            let model_dup = try unsafe { allocator.dupe(u8, n.model_id) };
            let label_dup = try unsafe { allocator.dupe(u8, n.branch_label) };

            let cn = ConversationNode.init(
                id_dup,
                pid_dup,
                CoreMessage{ role: n.message.role, content_text: text_dup, parts: n.message.parts },
                model_dup,
                n.created_at_ms
            );
            cn.branch_label = label_dup;
            cn.pinned = n.pinned;
            cn.token_count = n.token_count;
            cn.metadata = try n.metadata.clone(allocator);
            for (cid of n.children_ids.items) {
                try cn.addChild(allocator, try unsafe { allocator.dupe(u8, cid) });
            }
            try copy.nodes.append(allocator, cn);
        }
        return copy;
    }

    pub fn graftActivePathFrom(
        *_,
        allocator: std.mem.Allocator,
        other: *const ConversationTree,
        attach_parent_id: string?
    ): !string? {
        let other_path = try other.getActivePath(allocator);
        defer { unsafe { allocator.free(other_path); } }
        if (other_path.len == 0) return null;

        let cur_parent = attach_parent_id;
        let last_id: string? = null;
        for (oid of other_path) {
            if (onode := other.getNode(oid)) {
                let text = try onode.message.extractText(allocator);
                let msg = CoreMessage{ role: onode.message.role, content_text: text };
                let new_id = try _.appendChild(allocator, cur_parent, msg, onode.model_id, true);
                cur_parent = new_id;
                last_id = new_id;
            }
        }
        return last_id;
    }

    pub fn listBranchPoints(allocator: std.mem.Allocator): ![]BranchPointInfo {
        let out = std.ArrayListUnmanaged(BranchPointInfo).empty;
        errdefer out.deinit(allocator);

        for (n of _.nodes.items) {
            if (n.children_ids.items.len > 1) {
                try out.append(allocator, BranchPointInfo{
                    node_id: n.id,
                    depth: _.getDepth(n.id),
                    role: n.message.role,
                    branch_count: n.children_ids.items.len,
                    preview: try makeTextPreview(allocator, n.message, 64),
                });
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn exportMarkdownTranscript(
        allocator: std.mem.Allocator,
        node_id_opt: string?
    ): !string {
        let path = if (nid := node_id_opt)
            try _.getPathToNode(allocator, nid)
        else
            try _.getActivePath(allocator);
        defer { unsafe { allocator.free(path); } }

        let buf = OwnedBytes.init(allocator);

        let title_str = if (_.title.len > 0) _.title else _.tree_id;
        let header = try std.fmt.allocPrint(allocator, "# {s}\n\n", .{title_str});
        defer { unsafe { allocator.free(header); } }
        try buf.appendSlice(header);

        let turn: usize = 0;
        for (nid of path) {
            turn += 1;
            let idx = _.findNodeIndex(nid) orelse continue;
            let n = _.nodes.items[idx];
            let role_s = messageRoleName(n.message.role);
            let text = try n.message.extractText(allocator);
            defer { unsafe { allocator.free(text); } }

            let heading = if (n.model_id.len > 0)
                try std.fmt.allocPrint(allocator, "## {d}. {s} ({s})\n\n", .{ turn, role_s, n.model_id })
            else
                try std.fmt.allocPrint(allocator, "## {d}. {s}\n\n", .{ turn, role_s });
            defer { unsafe { allocator.free(heading); } }
            try buf.appendSlice(heading);

            try buf.appendSlice(text);
            try buf.appendSlice("\n\n");
        }
        return try buf.toOwnedSlice();
    }
}

pub struct BranchPointInfo {
    node_id: string = "",
    depth: usize = 0,
    role: MessageRole = .User,
    branch_count: usize = 0,
    preview: string = "",
}

pub fn formatBranchDiffReport(
    allocator: std.mem.Allocator,
    diff: BranchDiffResult
): !string {
    let buf = OwnedBytes.init(allocator);

    let lca_str = if (diff.lca_node_id != null) diff.lca_node_id.? else "(none)";
    let head = try std.fmt.allocPrint(
        allocator,
        "Branch Diff: left={s} vs right={s} | LCA={s} | common={d} left_only={d} right_only={d}\n",
        .{
            diff.left_tip_id,
            diff.right_tip_id,
            lca_str,
            diff.common_prefix_len,
            diff.left_unique_count,
            diff.right_unique_count,
        }
    );
    defer { unsafe { allocator.free(head); } }
    try buf.appendSlice(head);

    for (e of diff.entries) {
        let kind_s = branchDiffKindName(e.kind);
        let l_id = if (e.left_node_id != null) e.left_node_id.? else "-";
        let r_id = if (e.right_node_id != null) e.right_node_id.? else "-";
        let line = try std.fmt.allocPrint(
            allocator,
            "  [d={d}] {s}: L({s})=\"{s}\" | R({s})=\"{s}\"\n",
            .{ e.depth, kind_s, l_id, e.left_preview, r_id, e.right_preview }
        );
        defer { unsafe { allocator.free(line); } }
        try buf.appendSlice(line);
    }
    return try buf.toOwnedSlice();
}

