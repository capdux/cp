// lib/css/stylo/rule_tree.cp
// Servo Stylo-inspired CascadePriority, CssWideKeyword & Arena Prefix-Sharing RuleTree
// Zero external dependencies, Pure CP

import { ManagedVec } from "cap:col";

pub const UNLAYERED_ORDER: u16 = 0x0FFF;
pub const ROOT_RULE_NODE: u32 = 0;

pub enum CascadeOrigin: u8 {
    UserAgent = 0,
    User = 1,
    Author = 2,
    Animation = 3,
    Transition = 4,
}

pub enum CssWideKeyword: u8 {
    None = 0,
    Initial = 1,
    Inherit = 2,
    Unset = 3,
    Revert = 4,
    RevertLayer = 5,
}

fn rt_isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn rt_trim(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && rt_isSpace(s[start])) : (start += 1) {}
    while (end > start && rt_isSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn rt_eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

pub fn parseCssWideKeyword(val: []const u8): CssWideKeyword {
    const t = rt_trim(val);
    if (t.len == 0) return .None;
    if (rt_eqlIgnoreCase(t, "initial")) return .Initial;
    if (rt_eqlIgnoreCase(t, "inherit")) return .Inherit;
    if (rt_eqlIgnoreCase(t, "unset")) return .Unset;
    if (rt_eqlIgnoreCase(t, "revert")) return .Revert;
    if (rt_eqlIgnoreCase(t, "revert-layer")) return .RevertLayer;
    return .None;
}

/// 64-bit packed cascade priority aligned with CSS Cascade Level 5:
///   [63..60] 4-bit Origin x !important precedence level:
///            0: Normal UA, 1: Normal User, 2: Normal Author, 3: Animation,
///            4: Important Author, 5: Important User, 6: Important UA, 7: Transition
///   [59..48] 12-bit @layer precedence key:
///            Normal: layer_order (0..4094, unlayered = 4095 highest)
///            Important: 4095 - layer_order (unlayered = 0 lowest, earlier layer wins!)
///   [47..24] 24-bit Specificity ((id << 16) | (class << 8) | type)
///   [23..0]  24-bit Source Order
pub struct CascadePriority {
    origin: CascadeOrigin = .Author,
    important: bool = false,
    layer_order: u16 = UNLAYERED_ORDER,
    specificity: u32 = 0,
    source_order: u32 = 0,

    static fn make(
        origin: CascadeOrigin,
        important: bool,
        layer_order: u16,
        specificity: u32,
        source_order: u32,
    ): CascadePriority {
        return CascadePriority{
            origin: origin,
            important: important,
            layer_order: layer_order,
            specificity: specificity,
            source_order: source_order,
        };
    }

    fn originLevel(): u8 {
        if (_.origin == .Transition) return 7;
        if (_.origin == .Animation) return 3;
        if (_.important) {
            if (_.origin == .Author) return 4;
            if (_.origin == .User) return 5;
            return 6;
        } else {
            if (_.origin == .UserAgent) return 0;
            if (_.origin == .User) return 1;
            return 2;
        }
    }

    fn pack(): u64 {
        const level: u64 = @as(u64, _.originLevel()) & 0x0F;
        let clamped_layer: u16 = _.layer_order;
        if (clamped_layer > UNLAYERED_ORDER) {
            clamped_layer = UNLAYERED_ORDER;
        }
        let layer_key: u64 = @as(u64, clamped_layer);
        if (_.important && _.origin != .Animation && _.origin != .Transition) {
            layer_key = @as(u64, UNLAYERED_ORDER - clamped_layer);
        }
        const spec_key: u64 = @as(u64, _.specificity) & 0x00FF_FFFF;
        const order_key: u64 = @as(u64, _.source_order) & 0x00FF_FFFF;
        return (level << 60) | (layer_key << 48) | (spec_key << 24) | order_key;
    }

    fn compare(other: CascadePriority): i8 {
        const a = _.pack();
        const b = other.pack();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
}

pub struct StyleRuleRef {
    rule_id: u32 = 0,
    priority: CascadePriority = CascadePriority{},
    layer_id: u16 = UNLAYERED_ORDER,
    important: bool = false,

    fn eql(other: StyleRuleRef): bool {
        return _.rule_id == other.rule_id &&
            _.layer_id == other.layer_id &&
            _.important == other.important &&
            _.priority.pack() == other.priority.pack();
    }
}

pub struct RuleNode {
    parent: u32 = ROOT_RULE_NODE,
    rule: StyleRuleRef = StyleRuleRef{},
    depth: u16 = 0,
    first_child: u32 = 0,
    next_sibling: u32 = 0,
}

/// Arena-backed prefix-sharing RuleTree (Servo Stylo style).
/// Elements matching the same ordered cascade rule chain share the exact same RuleNode ID.
pub struct RuleTree {
    nodes: ManagedVec<RuleNode>,
    allocator: std.mem.Allocator,

    static fn init(allocator: std.mem.Allocator): RuleTree! {
        let tree = RuleTree{
            nodes: ManagedVec<RuleNode>.init(allocator),
            allocator: allocator,
        };
        tree.nodes.push(RuleNode{
            parent: ROOT_RULE_NODE,
            rule: StyleRuleRef{},
            depth: 0,
            first_child: 0,
            next_sibling: 0,
        }) catch return error.OutOfMemory;
        return tree;
    }

    fn deinit(*_) {
        _.nodes.deinit();
    }

    fn reset(*_) {
        if (_.nodes.items.len > 0) {
            _.nodes.len = 1;
            _.nodes.items = _.nodes.buf[0..1];
            _.nodes.items[0].first_child = 0;
            _.nodes.items[0].next_sibling = 0;
        }
    }

    fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn getNode(node_id: u32): RuleNode {
        const idx: usize = @as(usize, node_id);
        if (idx >= _.nodes.items.len) return RuleNode{};
        return _.nodes.items[idx];
    }

    /// Insert a single rule beneath `parent_id`, reusing an existing child if identical.
    fn insertRule(*_, parent_id: u32, rule: StyleRuleRef): u32! {
        const pidx: usize = @as(usize, parent_id);
        if (pidx >= _.nodes.items.len) return ROOT_RULE_NODE;

        // Scan existing children for prefix sharing
        let cur = _.nodes.items[pidx].first_child;
        while (cur != 0) {
            const cidx: usize = @as(usize, cur);
            if (_.nodes.items[cidx].rule.eql(rule)) {
                return cur;
            }
            cur = _.nodes.items[cidx].next_sibling;
        }

        const new_id: u32 = @intCast(_.nodes.items.len);
        const parent_depth = _.nodes.items[pidx].depth;
        const old_first = _.nodes.items[pidx].first_child;

        _.nodes.push(RuleNode{
            parent: parent_id,
            rule: rule,
            depth: parent_depth + 1,
            first_child: 0,
            next_sibling: old_first,
        }) catch return error.OutOfMemory;

        _.nodes.items[pidx].first_child = new_id;
        return new_id;
    }

    /// Insert an ascending-priority ordered rule chain and return the leaf RuleNode ID.
    fn insertOrderedChain(*_, rules: []const StyleRuleRef): u32! {
        let cur: u32 = ROOT_RULE_NODE;
        let i: usize = 0;
        while (i < rules.len) : (i += 1) {
            cur = _.insertRule(cur, rules[i])?;
        }
        return cur;
    }

    /// Collect the rule chain from root (lowest priority) to `node_id` (highest priority).
    /// Returns the number of rules written into `out`.
    fn collectChain(node_id: u32, out: []StyleRuleRef): usize {
        const idx: usize = @as(usize, node_id);
        if (node_id == ROOT_RULE_NODE || idx >= _.nodes.items.len) return 0;

        const depth: usize = @as(usize, _.nodes.items[idx].depth);
        if (depth == 0) return 0;

        const write_len: usize = if (depth <= out.len) depth else out.len;
        let cur: u32 = node_id;
        let remaining: usize = depth;

        while (cur != ROOT_RULE_NODE && remaining > 0) {
            const cidx: usize = @as(usize, cur);
            remaining -= 1;
            if (remaining < write_len) {
                out[remaining] = _.nodes.items[cidx].rule;
            }
            cur = _.nodes.items[cidx].parent;
        }
        return write_len;
    }
}
