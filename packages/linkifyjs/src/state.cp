import { isAlpha, isDigit } from "cap:ascii";
const std = @import("std");

/// Generic deterministic finite-state machine transition entry used by LinkifyJS token/multi-token FSMs.
pub struct Transition {
    label: u32,
    target: usize,
}

pub struct FsmState {
    id: usize,
    accepting: bool = false,
    token_tag: u16 = 0,
    transitions: std.ArrayList(Transition) = .empty,
    default_target: usize? = null,
}

/// Reusable finite-state machine graph supporting prefix/trie compilation (mirroring LinkifyJS `State`).
pub struct FsmGraph {
    alloc: std.mem.Allocator;
    states: std.ArrayList(FsmState) = .empty;

    pub static fn init(alloc: std.mem.Allocator): !FsmGraph {
        let g = FsmGraph{ alloc: alloc };
        * = try g.addState(false, 0);
        return g;
    }

    pub fn addState(*_, accepting: bool, token_tag: u16): !usize {
        const id = _.states.items.len;
        try _.states.append(_.alloc, FsmState{
            id: id,
            accepting: accepting,
            token_tag: token_tag,
        });
        return id;
    }

    pub fn addTransition(*_, from_state: usize, label: u32, to: usize): !void {
        if (from_state >= _.states.items.len) return;
        for (i of 0.._.states.items[from_state].transitions.items.len) {
            if (_.states.items[from_state].transitions.items[i].label == label) {
                _.states.items[from_state].transitions.items[i].target = to;
                return;
            }
        }
        try _.states.items[from_state].transitions.append(_.alloc, Transition{ label: label, target: to });
    }

    pub fn setDefault(*_, from_state: usize, to: usize) {
        if (from_state >= _.states.items.len) return;
        _.states.items[from_state].default_target = to;
    }

    pub fn step(state_id: usize, label: u32): usize? {
        if (state_id >= _.states.items.len) return null;
        const st = _.states.items[state_id];
        for (tr of st.transitions.items) {
            if (tr.label == label) return tr.target;
        }
        return st.default_target;
    }

    pub fn isAccepting(state_id: usize): bool {
        if (state_id >= _.states.items.len) return false;
        return _.states.items[state_id].accepting;
    }

    pub fn tokenTag(state_id: usize): u16 {
        if (state_id >= _.states.items.len) return 0;
        return _.states.items[state_id].token_tag;
    }

    /// Inserts an ASCII lowercase string into the FSM trie starting from state 0.
    pub fn insertWord(*_, word: []const u8, token_tag: u16): !usize {
        let cur: usize = 0;
        for (ch of word) {
            const lo: u32 = u32(if (ch >= 'A' && ch <= 'Z') ch + 32 else ch);
            if (nxt := _.step(cur, lo)) {
                cur = nxt;
            } else {
                const new_id = try _.addState(false, 0);
                try _.addTransition(cur, lo, new_id);
                cur = new_id;
            }
        }
        _.states.items[cur].accepting = true;
        _.states.items[cur].token_tag = token_tag;
        return cur;
    }

    /// Matches an entire ASCII string case-insensitively against the trie.
    pub fn matchExactIgnoreCase(word: []const u8): u16? {
        let cur: usize = 0;
        for (ch of word) {
            const lo: u32 = u32(if (ch >= 'A' && ch <= 'Z') ch + 32 else ch);
            if (nxt := _.step(cur, lo)) {
                cur = nxt;
            } else {
                return null;
            }
        }
        if (_.isAccepting(cur)) return _.tokenTag(cur);
        return null;
    }
}

/// Validates whether a string is a syntactically valid hostname label (RFC 1035).
pub fn isValidHostnameLabel(label: []const u8): bool {
    if (label.len == 0 || label.len > 63) return false;
    if (label[0] == '-' || label[label.len - 1] == '-') return false;
    for (ch of label) {
        if (!(isAlpha(ch) || isDigit(ch) || ch == '-')) return false;
    }
    return true;
}
