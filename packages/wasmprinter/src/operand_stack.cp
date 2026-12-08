// Control-flow label tracker and operand stack validator for WAT printing and folded S-expressions.
// Ported from crates.io/wasmprinter@0.264.0 src/operand_stack.rs.

const std = @import("std");

/// Kind of structured WebAssembly control frame.
pub enum ControlKind {
    Function,
    Block,
    Loop,
    If,
    Else,
    Try,
    TryTable,
}

/// Active control frame on the operator printer stack.
pub struct ControlFrame {
    pub kind: ControlKind,
    pub label_id: u32,
    pub arity_params: usize,
    pub arity_results: usize,
    pub stack_height: usize,
    pub is_unreachable: bool,
}

/// Tracks nested block/loop/if labels and approximate operand stack height during instruction printing.
pub struct OperandStack {
    pub allocator: std.mem.Allocator,
    pub frames: std.ArrayListUnmanaged(ControlFrame),
    pub next_label: u32,
    pub current_height: usize,
    pub enabled: bool,

    pub static fn init(allocator: std.mem.Allocator, enabled: bool): OperandStack {
        return OperandStack {
            allocator: allocator,
            frames: std.ArrayListUnmanaged(ControlFrame).empty,
            next_label: 1,
            current_height: 0,
            enabled: enabled,
        };
    }

    pub fn deinit(*_) {
        _.frames.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.frames.clearRetainingCapacity();
        _.next_label = 1;
        _.current_height = 0;
    }

    pub fn depth(): usize {
        return _.frames.items.len;
    }

    /// Push a new structured control frame (`block`, `loop`, `if`, `try`, `function`).
    pub fn pushFrame(*_, kind: ControlKind, params: usize, results: usize): !u32 {
        const lid = _.next_label;
        if (kind != ControlKind.Function) {
            _.next_label += 1;
        }
        try _.frames.append(_.allocator, ControlFrame {
            kind: kind,
            label_id: lid,
            arity_params: params,
            arity_results: results,
            stack_height: _.current_height,
            is_unreachable: false,
        });
        return lid;
    }

    /// Transition an active `If` frame into `Else`.
    pub fn enterElse(*_): bool {
        if (_.frames.items.len == 0) return false;
        let top = &_.frames.items[_.frames.items.len - 1];
        if (top.kind != ControlKind.If) return false;
        top.kind = ControlKind.Else;
        top.is_unreachable = false;
        _.current_height = top.stack_height;
        return true;
    }

    /// Pop the innermost control frame upon encountering `end`.
    pub fn popFrame(*_): ControlFrame? {
        if (_.frames.items.len == 0) return null;
        const f = _.frames.pop().?;
        _.current_height = f.stack_height + f.arity_results;
        return f;
    }

    /// Resolve a relative branch depth `rel_depth` to its target label ID (or `null` if out of range / function).
    pub fn resolveLabel(rel_depth: u32): u32? {
        const d: usize = @intCast(rel_depth);
        if (d >= _.frames.items.len) return null;
        const idx = _.frames.items.len - 1 - d;
        const f = _.frames.items[idx];
        if (f.kind == ControlKind.Function) return null;
        return f.label_id;
    }

    /// Adjust tracked operand stack height by `(pops, pushes)`.
    pub fn applyEffect(*_, pops: usize, pushes: usize) {
        if (!_.enabled) return;
        if (_.current_height >= pops) {
            _.current_height -= pops;
        } else {
            _.current_height = 0;
        }
        _.current_height += pushes;
    }

    pub fn markUnreachable(*_) {
        if (_.frames.items.len > 0) {
            _.frames.items[_.frames.items.len - 1].is_unreachable = true;
        }
    }
}

/// Separator mode between instructions (`Newline` vs `Space` for inline const expressions).
pub enum OperatorSeparator {
    Newline,
    None,
}

/// Shared state passed to operator printers (`wasmprinter::OperatorState`).
pub struct OperatorState {
    pub func_index: u32,
    pub stack: OperandStack,
    pub separator: OperatorSeparator,
    pub print_offsets: bool,

    pub static fn init(allocator: std.mem.Allocator, func_index: u32, print_offsets: bool): OperatorState {
        return OperatorState {
            func_index: func_index,
            stack: OperandStack.init(allocator, true),
            separator: OperatorSeparator.Newline,
            print_offsets: print_offsets,
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit();
    }
}
