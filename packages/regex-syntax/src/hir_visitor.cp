// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Defines an iterative, stack-safe visitor trait and driver for HIR traversal.
///
/// Permits case analysis over arbitrarily deep `HirArena` trees with constant
/// call-stack usage.
/// 1:1 port of upstream `regex_syntax::hir::visitor`.

import { HIR_NONE, HirArena, HirKind } from "./hir_mod.cp";

/// A trait for visiting a high-level intermediate representation (HIR) in depth-first order.
///
/// Mirrors `regex_syntax::hir::Visitor`.
pub trait HirVisitor {
    /// Called before beginning traversal of the HIR.
    fn start(*_);
    /// Called on an `HirNode` before descending into its children.
    fn visitPre(*_, arena: HirArena, node_id: u32): bool;
    /// Called on an `HirNode` after descending into all of its children.
    fn visitPost(*_, arena: HirArena, node_id: u32): bool;
    /// Called between child nodes of an `Alternation`.
    fn visitAlternationIn(*_): bool;
    /// Called between child nodes of a `Concat`.
    fn visitConcatIn(*_): bool;
}

/// Frame kind for iterative HIR traversal.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum HirFrameKind {
    /// Post-visit frame for `Repetition`.
    Repetition,
    /// Post-visit frame for `Capture`.
    Capture,
    /// Iteration frame for `Concat`.
    Concat,
    /// Iteration frame for `Alternation`.
    Alternation,
}

/// A single stack frame for iterative HIR traversal.
@[Copy, Clone, PartialEq, Eq, Debug]
struct HirFrame {
    kind: HirFrameKind,
    node_id: u32,
    child_idx: u32,
}

/// An iterative, constant-call-stack HIR visitor driver.
pub struct HirHeapVisitor {
    stack: [256]HirFrame,
    stack_len: usize,

    /// Creates a new `HirHeapVisitor`.
    pub static fn new(): HirHeapVisitor {
        let f = HirFrame { kind: HirFrameKind.Capture, node_id: HIR_NONE, child_idx: 0 };
        return HirHeapVisitor { stack: [f; 256], stack_len: 0 };
    }

    fn push(*_, frame: HirFrame) {
        if (_.stack_len < 256) {
            _.stack[_.stack_len] = frame;
            _.stack_len = _.stack_len + 1;
        }
    }

    /// Visits the HIR rooted at `root_id` in depth-first order.
    /// Returns `false` if any visitor callback aborted early.
    pub fn visit<V: HirVisitor>(*_, arena: HirArena, root_id: u32, visitor: *V): bool {
        visitor.start();
        if (root_id == HIR_NONE) {
            return true;
        }
        _.stack_len = 0;
        let cur = root_id;

        while (true) {
            // Descend left spine
            while (cur != HIR_NONE) {
                if (!visitor.visitPre(arena, cur)) {
                    return false;
                }
                let node = arena.nodes[cur as usize];
                if (node.kind == HirKind.Repetition && node.repetition.sub_id != HIR_NONE) {
                    _.push(HirFrame { kind: HirFrameKind.Repetition, node_id: cur, child_idx: 0 });
                    cur = node.repetition.sub_id;
                } else if (node.kind == HirKind.Capture && node.capture.sub_id != HIR_NONE) {
                    _.push(HirFrame { kind: HirFrameKind.Capture, node_id: cur, child_idx: 0 });
                    cur = node.capture.sub_id;
                } else if (node.kind == HirKind.Concat && node.child_len > 0) {
                    _.push(HirFrame { kind: HirFrameKind.Concat, node_id: cur, child_idx: 1 });
                    cur = arena.child_ids[node.child_start as usize];
                } else if (node.kind == HirKind.Alternation && node.child_len > 0) {
                    _.push(HirFrame { kind: HirFrameKind.Alternation, node_id: cur, child_idx: 1 });
                    cur = arena.child_ids[node.child_start as usize];
                } else {
                    if (!visitor.visitPost(arena, cur)) {
                        return false;
                    }
                    break;
                }
            }

            // Unwind frames
            let resumed = false;
            while (_.stack_len > 0) {
                _.stack_len = _.stack_len - 1;
                let frame = _.stack[_.stack_len];
                let parent = arena.nodes[frame.node_id as usize];
                if (frame.kind == HirFrameKind.Concat && frame.child_idx < parent.child_len) {
                    if (!visitor.visitConcatIn()) {
                        return false;
                    }
                    let next_id = arena.child_ids[(parent.child_start + frame.child_idx) as usize];
                    _.push(HirFrame { kind: HirFrameKind.Concat, node_id: frame.node_id, child_idx: frame.child_idx + 1 });
                    cur = next_id;
                    resumed = true;
                    break;
                } else if (frame.kind == HirFrameKind.Alternation && frame.child_idx < parent.child_len) {
                    if (!visitor.visitAlternationIn()) {
                        return false;
                    }
                    let next_id = arena.child_ids[(parent.child_start + frame.child_idx) as usize];
                    _.push(HirFrame { kind: HirFrameKind.Alternation, node_id: frame.node_id, child_idx: frame.child_idx + 1 });
                    cur = next_id;
                    resumed = true;
                    break;
                } else {
                    if (!visitor.visitPost(arena, frame.node_id)) {
                        return false;
                    }
                }
            }
            if (!resumed) {
                break;
            }
        }
        return true;
    }
}
