// YAML 1.2 AST recursive-descent loader (block/flow collections, anchors/aliases, directives, multi-doc),
// ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { Mark, YAMLException } from "./mark.cp";
import { YAMLNode, Kind, newScalar, newMapping, newMap, newSeq, newAnchorRef, newIncludeRef } from "./ast.cp";
import { SchemaKind } from "./types.cp";
import {
    LoaderState, LoadOptions, TagPrefixEntry,
    CONTEXT_FLOW_IN, CONTEXT_FLOW_OUT, CONTEXT_BLOCK_IN, CONTEXT_BLOCK_OUT,
    isEol, isWs, isWsOrEol, isFlowIndicator,
} from "./scanner.cp";

fn readDirective(state: *LoaderState): !bool {
    if (state.current() != '%') return false;
    state.position += 1;
    const name_start = state.position;
    while (state.current() != 0 && !isWsOrEol(state.current())) state.position += 1;
    const name = state.input[name_start..state.position];

    while (isWs(state.current())) state.position += 1;
    const arg_start = state.position;
    while (state.current() != 0 && !isEol(state.current()) && state.current() != '#') state.position += 1;
    let arg_end = state.position;
    while (arg_end > arg_start && isWs(state.input[arg_end - 1])) : (arg_end -= 1) {}
    const arg = state.input[arg_start..arg_end];

    if (std.mem.eql(u8, name, "YAML")) {
        if (state.version != null) {
            try state.recordError("duplication of %YAML directive", false);
        }
        state.version = arg;
    } else if (std.mem.eql(u8, name, "TAG")) {
        if (sp := std.mem.indexOfScalar(u8, arg, ' ')) {
            const handle = arg[0..sp];
            let p_start = sp + 1;
            while (p_start < arg.len && isWs(arg[p_start])) : (p_start += 1) {}
            const prefix = arg[p_start..arg.len];
            try state.tag_map.append(state.allocator, TagPrefixEntry{ handle: handle, prefix: prefix });
        } else {
            try state.recordError("ill-formed %TAG directive", false);
        }
    } else {
        try state.recordError("unknown document directive", true);
    }

    if (state.current() == '#') {
        while (state.current() != 0 && !isEol(state.current())) state.position += 1;
    }
    if (isEol(state.current())) state.readLineBreak();
    return true;
}

fn readFlowCollection(state: *LoaderState, node_indent: i64): !((*YAMLNode)?) {
    const open_ch = state.current();
    if (open_ch != '[' && open_ch != '{') return null;

    const is_map = (open_ch == '{');
    const close_ch: u8 = if (is_map) '}' else ']';
    const start_pos = state.position;
    state.position += 1;

    let col = if (is_map) try newMap(state.allocator) else try newSeq(state.allocator);
    errdefer col.destroy();
    col.start_position = i64(start_pos);

    let first = true;
    while (true) {
        * = try state.skipSeparationSpace(true, -1);
        const ch = state.current();
        if (ch == 0) {
            try state.recordError("unexpected end of the stream within a flow collection", false);
            break;
        }
        if (ch == close_ch) {
            state.position += 1;
            col.end_position = i64(state.position);
            return col;
        }
        if (!first) {
            if (ch == ',') {
                state.position += 1;
                * = try state.skipSeparationSpace(true, -1);
                if (state.current() == close_ch) {
                    state.position += 1;
                    col.end_position = i64(state.position);
                    return col;
                }
            } else {
                try state.recordError("expected ',' or closing delimiter in flow collection", false);
                break;
            }
        }
        first = false;

        if (!is_map) {
            // Check for compact flow mapping entry inside flow sequence: [a: 1]
            const item_start = state.position;
            const elem = try composeNode(state, node_indent, CONTEXT_FLOW_IN, false, false);
            * = try state.skipSeparationSpace(true, -1);
            if (state.current() == ':') {
                const nxt = state.peek(1);
                if (nxt == 0 || isWsOrEol(nxt) || isFlowIndicator(nxt)) {
                    state.position += 1;
                    * = try state.skipSeparationSpace(true, -1);
                    const val = try composeNode(state, node_indent, CONTEXT_FLOW_IN, false, false);
                    let key_n = elem orelse try newScalar(state.allocator, "");
                    if (elem == null) {
                        key_n.start_position = i64(item_start);
                        key_n.end_position = i64(item_start);
                    }
                    let single_map = try newMap(state.allocator);
                    single_map.start_position = key_n.start_position;
                    let mp = try newMapping(state.allocator, key_n, val);
                    try single_map.addMapping(mp);
                    single_map.end_position = mp.end_position;
                    try col.addItem(single_map);
                    continue;
                }
            }
            if (e := elem) {
                try col.addItem(e);
            } else {
                let empty_sc = try newScalar(state.allocator, "");
                empty_sc.start_position = i64(item_start);
                empty_sc.end_position = i64(item_start);
                try col.addItem(empty_sc);
            }
        } else {
            // Flow mapping entry
            const entry_start = state.position;
            let explicit_key = false;
            if (state.current() == '?' && (isWsOrEol(state.peek(1)) || isFlowIndicator(state.peek(1)))) {
                explicit_key = true;
                state.position += 1;
                * = try state.skipSeparationSpace(true, -1);
            }
            * = explicit_key;
            const key_opt = try composeNode(state, node_indent, CONTEXT_FLOW_IN, false, false);
            * = try state.skipSeparationSpace(true, -1);

            let val_opt: (*YAMLNode)? = null;
            if (state.current() == ':') {
                state.position += 1;
                * = try state.skipSeparationSpace(true, -1);
                if (state.current() != ',' && state.current() != close_ch && state.current() != 0) {
                    val_opt = try composeNode(state, node_indent, CONTEXT_FLOW_IN, false, false);
                }
            }

            let key_n = key_opt orelse blk: {
                let sc = try newScalar(state.allocator, "");
                sc.start_position = i64(entry_start);
                sc.end_position = i64(entry_start);
                break :blk sc;
            };
            let mp = try newMapping(state.allocator, key_n, val_opt);
            try col.addMapping(mp);
        }
    }

    col.end_position = i64(state.position);
    return col;
}

fn isBlockSeqIndicator(state: &LoaderState): bool {
    if (state.current() != '-') return false;
    const nxt = state.peek(1);
    return nxt == 0 || isWsOrEol(nxt);
}

fn readBlockSequence(state: *LoaderState, node_indent: i64): !((*YAMLNode)?) {
    if (!isBlockSeqIndicator(state)) return null;
    const seq_indent: i64 = i64(state.position - state.line_start);
    if (seq_indent < node_indent) return null;

    let seq = try newSeq(state.allocator);
    errdefer seq.destroy();
    seq.start_position = i64(state.position);

    while (state.position < state.length) {
        if (!isBlockSeqIndicator(state)) break;
        const cur_col: i64 = i64(state.position - state.line_start);
        if (cur_col != seq_indent) break;
        if (state.position == state.line_start && state.testDocumentSeparator()) break;

        state.position += 1; // consume '-'
        const after_dash = state.position;
        const breaks = try state.skipSeparationSpace(true, -1);

        let item: (*YAMLNode)? = null;
        if (breaks == 0) {
            if (state.current() == 0) {
                let sc = try newScalar(state.allocator, "");
                sc.start_position = i64(after_dash);
                sc.end_position = i64(after_dash);
                item = sc;
            } else {
                const item_col: i64 = i64(state.position - state.line_start);
                item = try composeNode(state, item_col, CONTEXT_BLOCK_IN, true, true);
            }
        } else {
            if (state.current() != 0 && state.line_indent > seq_indent && !(state.position == state.line_start && state.testDocumentSeparator())) {
                item = try composeNode(state, seq_indent + 1, CONTEXT_BLOCK_IN, true, true);
            } else if (state.current() != 0 && state.line_indent == seq_indent && isBlockSeqIndicator(state)) {
                let sc = try newScalar(state.allocator, "");
                sc.start_position = i64(after_dash);
                sc.end_position = i64(after_dash);
                item = sc;
            } else {
                let sc = try newScalar(state.allocator, "");
                sc.start_position = i64(after_dash);
                sc.end_position = i64(after_dash);
                item = sc;
            }
        }

        if (it := item) {
            try seq.addItem(it);
            seq.end_position = it.end_position;
        }

        * = try state.skipSeparationSpace(true, -1);
    }

    if (seq.end_position < 0) seq.end_position = i64(state.position);
    return seq;
}

fn checkDuplicateKey(state: *LoaderState, map_node: *YAMLNode, key_node: *YAMLNode): !void {
    if (key_node.kind != .SCALAR) return;
    for (existing of map_node.mappings.items) {
        if (ek := existing.key) {
            if (ek.kind == .SCALAR && std.mem.eql(u8, ek.value, key_node.value)) {
                try state.recordError("duplicate key in mapping", false);
                try map_node.addError(YAMLException.init("duplicate key in mapping", state.makeMark(), false));
                return;
            }
        }
    }
}

fn lookaheadIsBlockMappingKey(state: &LoaderState): bool {
    const ch = state.current();
    if (ch == 0 || ch == '\r' || ch == '\n' || ch == '#') return false;
    if (ch == '?' && (state.peek(1) == 0 || isWsOrEol(state.peek(1)))) return true;
    if (ch == '[' || ch == '{' || ch == '|' || ch == '>') return false;
    if (isBlockSeqIndicator(state)) return false;

    let pos = state.position;
    if (ch == '\'' || ch == '"') {
        const quote = ch;
        pos += 1;
        while (pos < state.length) {
            const c = state.input[pos];
            if (quote == '"' && c == '\\' && pos + 1 < state.length) {
                pos += 2;
                continue;
            }
            if (c == quote) {
                if (quote == '\'' && pos + 1 < state.length && state.input[pos + 1] == '\'') {
                    pos += 2;
                    continue;
                }
                pos += 1;
                break;
            }
            if (isEol(c)) return false;
            pos += 1;
        }
        while (pos < state.length && isWs(state.input[pos])) : (pos += 1) {}
        if (pos < state.length && state.input[pos] == ':') {
            return (pos + 1 == state.length) || isWsOrEol(state.input[pos + 1]);
        }
        return false;
    }

    // Plain key lookahead on current line
    while (pos < state.length) {
        const c = state.input[pos];
        if (isEol(c)) return false;
        if (c == '#' && pos > state.position && isWs(state.input[pos - 1])) return false;
        if (c == ':') {
            if (pos + 1 == state.length || isWsOrEol(state.input[pos + 1])) return true;
        }
        pos += 1;
    }
    return false;
}

fn readBlockMapping(state: *LoaderState, node_indent: i64): !((*YAMLNode)?) {
    if (!lookaheadIsBlockMappingKey(state)) return null;
    const map_indent: i64 = i64(state.position - state.line_start);
    if (map_indent < node_indent) return null;

    let map_node = try newMap(state.allocator);
    errdefer map_node.destroy();
    map_node.start_position = i64(state.position);

    while (state.position < state.length) {
        const cur_col: i64 = i64(state.position - state.line_start);
        if (cur_col != map_indent) break;
        if (state.position == state.line_start && state.testDocumentSeparator()) break;
        if (!lookaheadIsBlockMappingKey(state)) break;

        let key_node: (*YAMLNode)? = null;
        if (state.current() == '?' && (state.peek(1) == 0 || isWsOrEol(state.peek(1)))) {
            state.position += 1;
            * = try state.skipSeparationSpace(true, -1);
            key_node = try composeNode(state, map_indent + 1, CONTEXT_BLOCK_OUT, true, true);
            * = try state.skipSeparationSpace(true, -1);
        } else {
            key_node = try composeNode(state, map_indent, CONTEXT_FLOW_OUT, false, false);
            while (isWs(state.current())) state.position += 1;
        }

        if (key_node == null) break;
        let kn = key_node.?;

        if (state.current() != ':') {
            try state.recordError("expected ':' after mapping key", false);
            kn.destroy();
            break;
        }
        state.position += 1; // consume ':'
        const after_colon = state.position;
        const breaks = try state.skipSeparationSpace(true, -1);

        let val_node: (*YAMLNode)? = null;
        if (breaks == 0) {
            if (state.current() != 0 && !isEol(state.current())) {
                val_node = try composeNode(state, map_indent + 1, CONTEXT_BLOCK_OUT, true, true);
            }
        } else {
            const next_col: i64 = i64(state.position - state.line_start);
            if (state.current() != 0 && !(state.position == state.line_start && state.testDocumentSeparator())) {
                if (next_col > map_indent) {
                    val_node = try composeNode(state, next_col, CONTEXT_BLOCK_OUT, true, true);
                } else if (next_col == map_indent && isBlockSeqIndicator(state)) {
                    // YAML allows block sequence at same indentation as parent mapping key
                    val_node = try readBlockSequence(state, map_indent);
                }
            }
        }

        if (val_node == null) {
            * = after_colon;
        }

        try checkDuplicateKey(state, map_node, kn);
        let mp = try newMapping(state.allocator, kn, val_node);
        try map_node.addMapping(mp);
        map_node.end_position = mp.end_position;

        * = try state.skipSeparationSpace(true, -1);
    }

    if (map_node.mappings.items.len == 0) {
        map_node.destroy();
        return null;
    }
    return map_node;
}

pub fn composeNode(
    state: *LoaderState,
    parent_indent: i64,
    node_context: u8,
    allow_to_seek: bool,
    allow_compact: bool,
): !((*YAMLNode)?) {
    * = allow_compact;
    const within_flow = (node_context == CONTEXT_FLOW_IN || node_context == CONTEXT_FLOW_OUT);

    // Check for alias reference (*anchor)
    if (state.current() == '*') {
        const start_pos = state.position;
        state.position += 1;
        const name_start = state.position;
        while (state.current() != 0 && !isWsOrEol(state.current()) && !isFlowIndicator(state.current())) {
            state.position += 1;
        }
        const alias_name = state.input[name_start..state.position];
        if (alias_name.len == 0) {
            try state.recordError("name of an alias node must contain at least one character", false);
        }
        const target = state.anchor_map.get(alias_name);
        if (target == null) {
            try state.recordError("unidentified alias", false);
        }
        return try newAnchorRef(state.allocator, alias_name, i64(start_pos), i64(state.position), target);
    }

    // Read optional node properties (&anchor and !tag in either order)
    let anchor_id: ([]const u8)? = null;
    let tag_name: ([]const u8)? = null;
    const prop_start = state.position;

    for (p_iter of 0..2) {
        * = p_iter;
        if (state.current() == '&' && anchor_id == null) {
            anchor_id = try state.readAnchorProperty();
            * = try state.skipSeparationSpace(true, -1);
        } else if (state.current() == '!' && tag_name == null) {
            tag_name = try state.readTagProperty();
            * = try state.skipSeparationSpace(true, -1);
        } else {
            break;
        }
    }

    // Special !include tag support (yaml-ast-parser INCLUDE_REF)
    if (tn := tag_name) {
        if (std.mem.eql(u8, tn, "!include")) {
            let inc_node = try state.readPlainScalar(parent_indent, within_flow);
            if (inc_node == null) inc_node = try state.readSingleQuotedScalar(parent_indent);
            if (inc_node == null) inc_node = try state.readDoubleQuotedScalar(parent_indent);
            if (inc := inc_node) {
                let ref_n = try newIncludeRef(state.allocator, inc.value, i64(prop_start), inc.end_position);
                inc.destroy();
                ref_n.tag = tn;
                ref_n.anchor_id = anchor_id;
                if (aid := anchor_id) try state.anchor_map.put(aid, ref_n);
                return ref_n;
            }
        }
    }

    let node: (*YAMLNode)? = null;

    if (allow_to_seek && !within_flow) {
        if (state.current() == '[' || state.current() == '{') {
            node = try readFlowCollection(state, parent_indent);
        } else if (state.current() == '|' || state.current() == '>') {
            node = try state.readBlockScalar(parent_indent);
        } else if (isBlockSeqIndicator(state)) {
            node = try readBlockSequence(state, parent_indent);
        } else if (lookaheadIsBlockMappingKey(state)) {
            node = try readBlockMapping(state, parent_indent);
        }
    } else if (state.current() == '[' || state.current() == '{') {
        node = try readFlowCollection(state, parent_indent);
    }

    if (node == null) {
        if (state.current() == '\'') {
            node = try state.readSingleQuotedScalar(parent_indent);
        } else if (state.current() == '"') {
            node = try state.readDoubleQuotedScalar(parent_indent);
        } else if (!within_flow && (state.current() == '|' || state.current() == '>')) {
            node = try state.readBlockScalar(parent_indent);
        } else {
            node = try state.readPlainScalar(parent_indent, within_flow);
        }
    }

    if (node == null && (anchor_id != null || tag_name != null)) {
        let empty = try newScalar(state.allocator, "");
        empty.start_position = i64(prop_start);
        empty.end_position = i64(state.position);
        node = empty;
    }

    if (n := node) {
        if (anchor_id != null) {
            n.anchor_id = anchor_id;
            try state.anchor_map.put(anchor_id.?, n);
        }
        if (tag_name != null) {
            n.tag = tag_name;
        }
    }
    return node;
}

fn readDocument(state: *LoaderState): !((*YAMLNode)?) {
    state.version = null;
    state.tag_map.clearRetainingCapacity();
    state.anchor_map.clearRetainingCapacity();

    * = try state.skipSeparationSpace(true, -1);
    if (state.position >= state.length) return null;

    // Directives before document start
    while (state.current() == '%') {
        * = try readDirective(state);
        * = try state.skipSeparationSpace(true, -1);
    }

    // Optional '---' document start marker
    if (state.isDocumentStart()) {
        state.position += 3;
        * = try state.skipSeparationSpace(true, -1);
    }

    if (state.position >= state.length || state.isDocumentEnd()) {
        if (state.isDocumentEnd()) {
            state.position += 3;
            * = try state.skipSeparationSpace(true, -1);
        }
        let empty = try newScalar(state.allocator, "");
        empty.start_position = i64(state.position);
        empty.end_position = i64(state.position);
        return empty;
    }

    const root_opt = try composeNode(state, 0, CONTEXT_BLOCK_IN, true, false);
    * = try state.skipSeparationSpace(true, -1);

    if (state.isDocumentEnd()) {
        state.position += 3;
        * = try state.skipSeparationSpace(true, -1);
    }

    if (root := root_opt) {
        for (err_item of state.errors.items) {
            try root.addError(err_item);
        }
        state.errors.clearRetainingCapacity();
        return root;
    }
    return null;
}

pub fn loadAll(allocator: std.mem.Allocator, input: []const u8, opts: LoadOptions): ![]*YAMLNode {
    let state = LoaderState.init(allocator, input, opts);
    defer state.deinit();

    let docs = std.ArrayList(*YAMLNode).empty;
    errdefer {
        for (d of docs.items) d.destroy();
        docs.deinit(allocator);
    }

    while (state.position < state.length) {
        const before = state.position;
        if (doc := try readDocument(&state)) {
            try docs.append(allocator, doc);
        }
        if (state.position == before) break;
    }
    return docs.toOwnedSlice(allocator);
}

pub fn safeLoadAll(allocator: std.mem.Allocator, input: []const u8, opts: LoadOptions): ![]*YAMLNode {
    const safe_opts = LoadOptions{ filename: opts.filename, schema: .DEFAULT_SAFE, strict: opts.strict, legacy: opts.legacy };
    return loadAll(allocator, input, safe_opts);
}

pub fn load(allocator: std.mem.Allocator, input: []const u8, opts: LoadOptions): !((*YAMLNode)?) {
    const docs = try loadAll(allocator, input, opts);
    defer { unsafe { allocator.free(docs); } }
    if (docs.len == 0) return null;
    for (i of 1..docs.len) {
        docs[i].destroy();
    }
    return docs[0];
}

pub fn safeLoad(allocator: std.mem.Allocator, input: []const u8, opts: LoadOptions): !((*YAMLNode)?) {
    const safe_opts = LoadOptions{ filename: opts.filename, schema: .DEFAULT_SAFE, strict: opts.strict, legacy: opts.legacy };
    return load(allocator, input, safe_opts);
}
