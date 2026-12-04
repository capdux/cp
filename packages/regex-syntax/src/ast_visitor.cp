// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Defines an iterative, stack-safe visitor trait and driver for AST traversal.
///
/// Even deeply nested ASTs can be visited without overflowing the call stack.
/// 1:1 port of upstream `regex_syntax::ast::visitor`.

import {
    AST_NONE,
    AstArena,
    AstKind,
    AstNode,
    ClassSetItemKind,
    ClassSetItemNode,
    ClassSetKind,
    ClassSetNode,
} from "./ast_mod.cp";

/// A trait for visiting an abstract syntax tree (AST) in depth-first order.
///
/// The principle aim of this trait is to enable callers to perform case
/// analysis on an abstract syntax tree without necessarily using recursion.
/// In particular, this permits callers to do case analysis with constant stack
/// usage, which can be important since the size of an abstract syntax tree
/// may be proportional to end user input.
pub trait AstVisitor {
    /// This method is called before beginning traversal of the AST.
    fn start(*_);
    /// This method is called on an `AstNode` before descending into its children.
    fn visitPre(*_, arena: AstArena, node_id: u32): bool;
    /// This method is called on an `AstNode` after descending into all of its children.
    fn visitPost(*_, arena: AstArena, node_id: u32): bool;
    /// This method is called between child nodes of an `Alternation`.
    fn visitAlternationIn(*_): bool;
    /// This method is called between child nodes of a `Concat`.
    fn visitConcatIn(*_): bool;
    /// This method is called on every `ClassSetItemNode` before descending into its children.
    fn visitClassSetItemPre(*_, arena: AstArena, item_id: u32): bool;
    /// This method is called on every `ClassSetItemNode` after descending into its children.
    fn visitClassSetItemPost(*_, arena: AstArena, item_id: u32): bool;
    /// This method is called on every `ClassSetNode` binary op before descending into its children.
    fn visitClassSetBinaryOpPre(*_, arena: AstArena, set_id: u32): bool;
    /// This method is called on every `ClassSetNode` binary op after descending into its children.
    fn visitClassSetBinaryOpPost(*_, arena: AstArena, set_id: u32): bool;
    /// This method is called between the left and right child of a `ClassSetNode` binary op.
    fn visitClassSetBinaryOpIn(*_, arena: AstArena, set_id: u32): bool;
}

/// Frame kind for iterative AST traversal.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum AstFrameKind {
    /// Post-visit for a `Repetition`.
    Repetition,
    /// Post-visit for a `Group`.
    Group,
    /// Iteration frame for a `Concat`.
    Concat,
    /// Iteration frame for an `Alternation`.
    Alternation,
}

/// A single stack frame for iterative AST traversal.
@[Copy, Clone, PartialEq, Eq, Debug]
struct AstFrame {
    kind: AstFrameKind,
    node_id: u32,
    child_idx: u32,
}

/// Frame kind for iterative character-class traversal.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum ClassFrameKind {
    /// Iteration frame for a `ClassSetUnion`.
    Union,
    /// Left branch of a `ClassSetBinaryOp`.
    BinaryLHS,
    /// Right branch of a `ClassSetBinaryOp`.
    BinaryRHS,
}

/// A single stack frame for iterative character-class traversal.
@[Copy, Clone, PartialEq, Eq, Debug]
struct ClassFrame {
    kind: ClassFrameKind,
    id: u32,
    child_idx: u32,
}

/// An iterative, constant-call-stack AST visitor driver.
pub struct AstHeapVisitor {
    /// Explicit stack for AST nodes.
    ast_stack: [256]AstFrame,
    ast_len: usize,
    /// Explicit stack for character class set nodes.
    class_stack: [128]ClassFrame,
    class_len: usize,

    /// Creates a new `AstHeapVisitor`.
    pub static fn new(): AstHeapVisitor {
        let af = AstFrame { kind: AstFrameKind.Group, node_id: AST_NONE, child_idx: 0 };
        let cf = ClassFrame { kind: ClassFrameKind.Union, id: AST_NONE, child_idx: 0 };
        return AstHeapVisitor {
            ast_stack: [af; 256],
            ast_len: 0,
            class_stack: [cf; 128],
            class_len: 0,
        };
    }

    fn pushAst(*_, frame: AstFrame) {
        if (_.ast_len < 256) {
            _.ast_stack[_.ast_len] = frame;
            _.ast_len = _.ast_len + 1;
        }
    }

    fn pushClass(*_, frame: ClassFrame) {
        if (_.class_len < 128) {
            _.class_stack[_.class_len] = frame;
            _.class_len = _.class_len + 1;
        }
    }

    /// Walks the character class rooted at `set_id` iteratively, calling `visitor` callbacks.
    /// Returns `false` if any visitor callback returned `false` (early abort).
    pub fn visitClass<V: AstVisitor>(*_, arena: AstArena, root_set_id: u32, visitor: *V): bool {
        if (root_set_id == AST_NONE) {
            return true;
        }
        _.class_len = 0;
        let cur_is_item = false;
        let cur_id = root_set_id;

        while (true) {
            // Descend as far left as possible
            while (true) {
                if (!cur_is_item) {
                    let cs = arena.class_sets[cur_id as usize];
                    if (cs.kind == ClassSetKind.Item) {
                        cur_is_item = true;
                        cur_id = cs.item_id;
                        if (cur_id == AST_NONE) {
                            break;
                        }
                        continue;
                    }
                    // BinaryOp
                    if (!visitor.visitClassSetBinaryOpPre(arena, cur_id)) {
                        return false;
                    }
                    _.pushClass(ClassFrame { kind: ClassFrameKind.BinaryLHS, id: cur_id, child_idx: 0 });
                    cur_is_item = false;
                    cur_id = cs.lhs;
                    if (cur_id == AST_NONE) { break; }
                } else {
                    let item = arena.class_items[cur_id as usize];
                    if (!visitor.visitClassSetItemPre(arena, cur_id)) {
                        return false;
                    }
                    if (item.kind == ClassSetItemKind.Union && item.child_len > 0) {
                        _.pushClass(ClassFrame { kind: ClassFrameKind.Union, id: cur_id, child_idx: 1 });
                        cur_is_item = true;
                        cur_id = arena.class_item_ids[item.child_id as usize];
                        continue;
                    }
                    if (item.kind == ClassSetItemKind.Bracketed && item.child_id != AST_NONE) {
                        _.pushClass(ClassFrame { kind: ClassFrameKind.Union, id: cur_id, child_idx: 0xFFFFFFFF });
                        cur_is_item = false;
                        cur_id = item.child_id;
                        continue;
                    }
                    if (!visitor.visitClassSetItemPost(arena, cur_id)) {
                        return false;
                    }
                    break;
                }
            }

            // Pop frames until we find the next sibling or exhaust the stack
            let resumed = false;
            while (_.class_len > 0) {
                _.class_len = _.class_len - 1;
                let frame = _.class_stack[_.class_len];
                if (frame.kind == ClassFrameKind.BinaryLHS) {
                    if (!visitor.visitClassSetBinaryOpIn(arena, frame.id)) {
                        return false;
                    }
                    _.pushClass(ClassFrame { kind: ClassFrameKind.BinaryRHS, id: frame.id, child_idx: 0 });
                    let cs = arena.class_sets[frame.id as usize];
                    cur_is_item = false;
                    cur_id = cs.rhs;
                    resumed = true;
                    break;
                } else if (frame.kind == ClassFrameKind.BinaryRHS) {
                    if (!visitor.visitClassSetBinaryOpPost(arena, frame.id)) {
                        return false;
                    }
                } else {
                    let item = arena.class_items[frame.id as usize];
                    if (frame.child_idx != 0xFFFFFFFF && frame.child_idx < item.child_len) {
                        let next_child = arena.class_item_ids[(item.child_id + frame.child_idx) as usize];
                        _.pushClass(ClassFrame { kind: ClassFrameKind.Union, id: frame.id, child_idx: frame.child_idx + 1 });
                        cur_is_item = true;
                        cur_id = next_child;
                        resumed = true;
                        break;
                    }
                    if (!visitor.visitClassSetItemPost(arena, frame.id)) {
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

    /// Walks the AST rooted at `root_id` in depth-first order using an explicit heap/stack frame array.
    pub fn visit<V: AstVisitor>(*_, arena: AstArena, root_id: u32, visitor: *V): bool {
        visitor.start();
        if (root_id == AST_NONE) {
            return true;
        }
        _.ast_len = 0;
        let cur = root_id;

        while (true) {
            // Descend
            while (cur != AST_NONE) {
                if (!visitor.visitPre(arena, cur)) {
                    return false;
                }
                let node = arena.nodes[cur as usize];
                if (node.kind == AstKind.Repetition && node.repetition.ast_id != AST_NONE) {
                    _.pushAst(AstFrame { kind: AstFrameKind.Repetition, node_id: cur, child_idx: 0 });
                    cur = node.repetition.ast_id;
                } else if (node.kind == AstKind.Group && node.group.ast_id != AST_NONE) {
                    _.pushAst(AstFrame { kind: AstFrameKind.Group, node_id: cur, child_idx: 0 });
                    cur = node.group.ast_id;
                } else if (node.kind == AstKind.Concat && node.child_len > 0) {
                    _.pushAst(AstFrame { kind: AstFrameKind.Concat, node_id: cur, child_idx: 1 });
                    cur = arena.child_ids[node.child_start as usize];
                } else if (node.kind == AstKind.Alternation && node.child_len > 0) {
                    _.pushAst(AstFrame { kind: AstFrameKind.Alternation, node_id: cur, child_idx: 1 });
                    cur = arena.child_ids[node.child_start as usize];
                } else {
                    if (node.kind == AstKind.ClassBracketed) {
                        if (!_.visitClass(arena, node.class_bracketed.kind_set_id, visitor)) {
                            return false;
                        }
                    }
                    if (!visitor.visitPost(arena, cur)) {
                        return false;
                    }
                    break;
                }
            }

            // Pop and advance siblings
            let resumed = false;
            while (_.ast_len > 0) {
                _.ast_len = _.ast_len - 1;
                let frame = _.ast_stack[_.ast_len];
                let parent = arena.nodes[frame.node_id as usize];
                if (frame.kind == AstFrameKind.Concat && frame.child_idx < parent.child_len) {
                    if (!visitor.visitConcatIn()) {
                        return false;
                    }
                    let next_id = arena.child_ids[(parent.child_start + frame.child_idx) as usize];
                    _.pushAst(AstFrame { kind: AstFrameKind.Concat, node_id: frame.node_id, child_idx: frame.child_idx + 1 });
                    cur = next_id;
                    resumed = true;
                    break;
                } else if (frame.kind == AstFrameKind.Alternation && frame.child_idx < parent.child_len) {
                    if (!visitor.visitAlternationIn()) {
                        return false;
                    }
                    let next_id = arena.child_ids[(parent.child_start + frame.child_idx) as usize];
                    _.pushAst(AstFrame { kind: AstFrameKind.Alternation, node_id: frame.node_id, child_idx: frame.child_idx + 1 });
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
