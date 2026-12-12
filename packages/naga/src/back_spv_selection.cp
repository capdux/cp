// Structured control flow emission for SPIR-V: Selection, MergeTuple, LoopContext,
// conditional builders, switch builders, and bounded loop builders.
// Ported from `naga-31.0.1/src/back/spv/selection.rs` and control-flow parts of `block.rs`.

const std = @import("std");
import {
    Word,
    SelectionControl,
    LoopControl,
    Op,
} from "./back_spv_defs.cp";
import {
    Instruction,
    SpvBlock,
    SpvFunction,
} from "./back_spv_instruction.cp";
import {
    IdGenerator,
} from "./back_spv_helpers.cp";

/// A `(value_id, block_id)` pair passed to `OpPhi` at a selection merge block.
/// Mirrors `naga::back::spv::selection::MergeTuple`.
pub struct MergeTuple {
    value_id: Word,
    block_id: Word,

    static fn init(value_id: Word, block_id: Word): MergeTuple {
        return MergeTuple{
            value_id: value_id,
            block_id: block_id,
        };
    }

    fn asPair(): [2]Word {
        return [_.value_id, _.block_id];
    }
}

/// Active loop targets tracked while emitting a loop body or continuing block.
/// Mirrors `naga::back::spv::LoopContext`.
pub struct LoopContext {
    /// Label ID of the loop's continuing block (target of `Statement.Continue`).
    continuing_id: Word? = null,
    /// Label ID of the loop's or switch's merge block (target of `Statement.Break`).
    break_id: Word? = null,

    pub const NONE: LoopContext = LoopContext{
        continuing_id: null,
        break_id: null,
    };

    static fn forLoop(continuing_id: Word, break_id: Word): LoopContext {
        return LoopContext{
            continuing_id: continuing_id,
            break_id: break_id,
        };
    }

    static fn forSwitch(outer_continuing_id: Word?, break_id: Word): LoopContext {
        return LoopContext{
            continuing_id: outer_continuing_id,
            break_id: break_id,
        };
    }

    fn hasBreak(): bool {
        return _.break_id != null;
    }

    fn hasContinue(): bool {
        return _.continuing_id != null;
    }
}

/// Helper for emitting structured multi-condition SPIR-V selection constructs that
/// short-circuit to a common merge block and produce a merged `OpPhi` value.
/// Used heavily by bounds-checked indexing, image loads/stores, and ray query guards.
/// Mirrors `naga::back::spv::selection::Selection`.
pub struct Selection {
    /// True if at least one conditional guard has been emitted.
    has_selection: bool = false,
    /// Label ID of the final merge block (allocated lazily on first `ifTrue`).
    merge_label_id: Word = 0,
    /// Value/block pairs that reach the merge block.
    merge_tuples: std.ArrayListUnmanaged(MergeTuple) = std.ArrayListUnmanaged(MergeTuple).empty,

    static fn init(): Selection {
        return Selection{
            has_selection: false,
            merge_label_id: 0,
            merge_tuples: std.ArrayListUnmanaged(MergeTuple).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.merge_tuples.deinit(allocator);
    }

    /// Emits a structured guard: if `condition_id` is true, execution continues in a
    /// freshly started block; if false, execution branches directly to the merge block
    /// carrying `fallback_value_id` (if non-zero) for `OpPhi`.
    ///
    /// Mirrors `Selection::if_true` in upstream Naga.
    fn ifTrue(
        *_,
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        condition_id: Word,
        fallback_value_id: Word?,
    ): void! {
        if (!_.has_selection) {
            _.has_selection = true;
            _.merge_label_id = id_gen.next();
        }

        const true_label_id = id_gen.next();
        const origin_label_id = current_block.label_id;

        if (fv := fallback_value_id) {
            try _.merge_tuples.append(allocator, MergeTuple.init(fv, origin_label_id));
        }

        // Emit OpSelectionMerge + OpBranchConditional into the current block
        try current_block.push(
            allocator,
            try Instruction.selectionMerge(allocator, _.merge_label_id, SelectionControl.NONE),
        );
        const branch_inst = try Instruction.branchConditional(
            allocator,
            condition_id,
            true_label_id,
            _.merge_label_id,
        );
        try func.consume(allocator, current_block, branch_inst);

        // Start the true-branch continuation block
        current_block.* = SpvBlock.init(true_label_id);
    }

    /// Completes the selection construct. If `ifTrue` was never called, returns `true_value_id`
    /// directly without emitting any merge block or `OpPhi`.
    /// Otherwise, branches from `current_block` to `merge_label_id`, starts the merge block,
    /// and if `result_type_id` is non-null, emits an `OpPhi` merging all incoming values.
    fn finish(
        *_,
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        result_type_id: Word?,
        true_value_id: Word?,
    ): Word?! {
        if (!_.has_selection) {
            return true_value_id;
        }

        const final_true_block_id = current_block.label_id;
        if (tv := true_value_id) {
            try _.merge_tuples.append(allocator, MergeTuple.init(tv, final_true_block_id));
        }

        const branch_merge = try Instruction.branch(allocator, _.merge_label_id);
        try func.consume(allocator, current_block, branch_merge);
        current_block.* = SpvBlock.init(_.merge_label_id);

        if (res_ty := result_type_id) {
            if (_.merge_tuples.items.len > 0) {
                const phi_id = id_gen.next();
                let pairs = std.ArrayListUnmanaged([2]Word).empty;
                defer pairs.deinit(allocator);
                for (mt of _.merge_tuples.items) {
                    try pairs.append(allocator, mt.asPair());
                }
                try current_block.push(
                    allocator,
                    try Instruction.phi(allocator, res_ty, phi_id, pairs.items),
                );
                return phi_id;
            }
        }
        return null;
    }

    /// Completes a void selection (no `OpPhi` result value), branching to the merge block.
    fn finishVoid(
        *_,
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
    ): void! {
        if (!_.has_selection) {
            return;
        }
        const branch_merge = try Instruction.branch(allocator, _.merge_label_id);
        try func.consume(allocator, current_block, branch_merge);
        current_block.* = SpvBlock.init(_.merge_label_id);
    }
}

/// Helper for emitting structured `if / else` selection blocks (`OpSelectionMerge` + `OpBranchConditional`).
pub struct IfSelection {
    merge_label_id: Word,
    accept_label_id: Word,
    reject_label_id: Word,
    has_reject: bool,

    static fn begin(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        condition_id: Word,
        has_reject: bool,
    ): IfSelection! {
        const merge_id = id_gen.next();
        const accept_id = id_gen.next();
        const reject_id = if (has_reject) id_gen.next() else merge_id;

        try current_block.push(
            allocator,
            try Instruction.selectionMerge(allocator, merge_id, SelectionControl.NONE),
        );
        const branch_inst = try Instruction.branchConditional(
            allocator,
            condition_id,
            accept_id,
            reject_id,
        );
        try func.consume(allocator, current_block, branch_inst);

        current_block.* = SpvBlock.init(accept_id);

        return IfSelection{
            merge_label_id: merge_id,
            accept_label_id: accept_id,
            reject_label_id: reject_id,
            has_reject: has_reject,
        };
    }

    /// Transitions from the `accept` branch to the `reject` branch (or directly to merge if no reject).
    fn enterReject(
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
    ): void! {
        const branch_merge = try Instruction.branch(allocator, _.merge_label_id);
        try func.consume(allocator, current_block, branch_merge);
        if (_.has_reject) {
            current_block.* = SpvBlock.init(_.reject_label_id);
        } else {
            current_block.* = SpvBlock.init(_.merge_label_id);
        }
    }

    /// Closes the `reject` branch (if present) and starts the merge block.
    fn finish(
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
    ): void! {
        if (_.has_reject) {
            const branch_merge = try Instruction.branch(allocator, _.merge_label_id);
            try func.consume(allocator, current_block, branch_merge);
            current_block.* = SpvBlock.init(_.merge_label_id);
        }
    }
}

/// Entry describing a single switch case label & selector literal.
pub struct SwitchCaseTarget {
    /// Case literal value (`null` for `default`).
    selector_word: Word? = null,
    /// Label ID of the basic block for this case.
    label_id: Word = 0,
    /// True if this case falls through into the next case.
    fall_through: bool = false,
}

/// Helper for emitting structured `OpSwitch` selection constructs with fallthrough support.
pub struct SwitchBuilder {
    merge_label_id: Word,
    default_label_id: Word,
    targets: std.ArrayListUnmanaged(SwitchCaseTarget) = std.ArrayListUnmanaged(SwitchCaseTarget).empty,

    static fn init(id_gen: *IdGenerator): SwitchBuilder {
        return SwitchBuilder{
            merge_label_id: id_gen.next(),
            default_label_id: 0,
            targets: std.ArrayListUnmanaged(SwitchCaseTarget).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.targets.deinit(allocator);
    }

    fn addCase(
        *_,
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        selector_word: Word?,
        fall_through: bool,
    ): Word! {
        const lbl = id_gen.next();
        if (selector_word == null) {
            _.default_label_id = lbl;
        }
        try _.targets.append(allocator, SwitchCaseTarget{
            selector_word: selector_word,
            label_id: lbl,
            fall_through: fall_through,
        });
        return lbl;
    }

    /// Emits `OpSelectionMerge` and `OpSwitch` into `current_block`, consuming it.
    fn emitSwitchHeader(
        *_,
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        selector_id: Word,
    ): void! {
        const default_lbl = if (_.default_label_id != 0) _.default_label_id else _.merge_label_id;
        let switch_words = std.ArrayListUnmanaged(Word).empty;
        defer switch_words.deinit(allocator);

        for (t of _.targets.items) {
            if (sw := t.selector_word) {
                try switch_words.append(allocator, sw);
                try switch_words.append(allocator, t.label_id);
            }
        }

        try current_block.push(
            allocator,
            try Instruction.selectionMerge(allocator, _.merge_label_id, SelectionControl.NONE),
        );
        const switch_inst = try Instruction.switchInst(
            allocator,
            selector_id,
            default_lbl,
            switch_words.items,
        );
        try func.consume(allocator, current_block, switch_inst);
    }

    /// Terminates a case block either by falling through to the next case's label or branching to merge.
    fn finishCase(
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        case_index: usize,
    ): void! {
        const target = _.targets.items[case_index];
        const next_label: Word = if (target.fall_through && case_index + 1 < _.targets.items.len)
            _.targets.items[case_index + 1].label_id
        else
            _.merge_label_id;
        const term = try Instruction.branch(allocator, next_label);
        try func.consume(allocator, current_block, term);
    }

    /// Starts the switch's merge block.
    fn enterMerge(current_block: *SpvBlock) {
        current_block.* = SpvBlock.init(_.merge_label_id);
    }
}

/// Optional loop bounding state injected when `Options.force_loop_bounding` is enabled.
/// Prevents driver TDR / infinite loops by decrementing a 64-bit counter (two u32s) each iteration.
pub struct LoopBoundState {
    enabled: bool = false,
    u32_type_id: Word = 0,
    bool_type_id: Word = 0,
    zero_u32_id: Word = 0,
    one_u32_id: Word = 0,
    max_u32_id: Word = 0,
    /// Pre-header block label where initial counters are defined.
    pre_header_id: Word = 0,
    /// Phi IDs for low and high 32-bit counter words at the loop header.
    phi_low_id: Word = 0,
    phi_high_id: Word = 0,
    /// Next-iteration counter IDs computed at the end of the continuing block.
    next_low_id: Word = 0,
    next_high_id: Word = 0,
}

/// Helper for emitting structured SPIR-V loops (`OpLoopMerge`, header, body, continuing, merge).
pub struct LoopBuilder {
    header_label_id: Word,
    body_label_id: Word,
    continuing_label_id: Word,
    merge_label_id: Word,
    pre_header_label_id: Word,
    bound: LoopBoundState = LoopBoundState{},

    static fn begin(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        bound_state: LoopBoundState,
    ): LoopBuilder! {
        const pre_header_id = current_block.label_id;
        const header_id = id_gen.next();
        const body_id = id_gen.next();
        const continuing_id = id_gen.next();
        const merge_id = id_gen.next();

        // Branch from pre-header into loop header
        const branch_header = try Instruction.branch(allocator, header_id);
        try func.consume(allocator, current_block, branch_header);

        // Emit loop header block
        current_block.* = SpvBlock.init(header_id);

        let b = LoopBoundState{
            enabled: bound_state.enabled,
            u32_type_id: bound_state.u32_type_id,
            bool_type_id: bound_state.bool_type_id,
            zero_u32_id: bound_state.zero_u32_id,
            one_u32_id: bound_state.one_u32_id,
            max_u32_id: bound_state.max_u32_id,
            pre_header_id: bound_state.pre_header_id,
            phi_low_id: bound_state.phi_low_id,
            phi_high_id: bound_state.phi_high_id,
            next_low_id: bound_state.next_low_id,
            next_high_id: bound_state.next_high_id,
        };
        if (b.enabled) {
            b.pre_header_id = pre_header_id;
            b.phi_low_id = id_gen.next();
            b.phi_high_id = id_gen.next();
            b.next_low_id = id_gen.next();
            b.next_high_id = id_gen.next();

            const low_pairs: [2][2]Word = [
                [b.max_u32_id, pre_header_id],
                [b.next_low_id, continuing_id],
            ];
            const high_pairs: [2][2]Word = [
                [b.max_u32_id, pre_header_id],
                [b.next_high_id, continuing_id],
            ];
            try current_block.push(
                allocator,
                try Instruction.phi(allocator, b.u32_type_id, b.phi_low_id, &low_pairs),
            );
            try current_block.push(
                allocator,
                try Instruction.phi(allocator, b.u32_type_id, b.phi_high_id, &high_pairs),
            );

            // Check if (phi_low == 0 && phi_high == 0) -> exit loop
            const low_zero_id = id_gen.next();
            const high_zero_id = id_gen.next();
            const both_zero_id = id_gen.next();
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .IEqual, b.bool_type_id, low_zero_id, b.phi_low_id, b.zero_u32_id),
            );
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .IEqual, b.bool_type_id, high_zero_id, b.phi_high_id, b.zero_u32_id),
            );
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .LogicalAnd, b.bool_type_id, both_zero_id, low_zero_id, high_zero_id),
            );
            try current_block.push(
                allocator,
                try Instruction.loopMerge(allocator, merge_id, continuing_id, LoopControl.NONE),
            );
            const branch_cond = try Instruction.branchConditional(allocator, both_zero_id, merge_id, body_id);
            try func.consume(allocator, current_block, branch_cond);
        } else {
            try current_block.push(
                allocator,
                try Instruction.loopMerge(allocator, merge_id, continuing_id, LoopControl.NONE),
            );
            const branch_body = try Instruction.branch(allocator, body_id);
            try func.consume(allocator, current_block, branch_body);
        }

        // Start loop body block
        current_block.* = SpvBlock.init(body_id);

        return LoopBuilder{
            header_label_id: header_id,
            body_label_id: body_id,
            continuing_label_id: continuing_id,
            merge_label_id: merge_id,
            pre_header_label_id: pre_header_id,
            bound: b,
        };
    }

    fn loopContext(): LoopContext {
        return LoopContext.forLoop(_.continuing_label_id, _.merge_label_id);
    }

    /// Transitions from the end of the loop body to the continuing block.
    fn enterContinuing(
        allocator: std.mem.Allocator,
        func: *SpvFunction,
        current_block: *SpvBlock,
    ): void! {
        const branch_cont = try Instruction.branch(allocator, _.continuing_label_id);
        try func.consume(allocator, current_block, branch_cont);
        current_block.* = SpvBlock.init(_.continuing_label_id);
    }

    /// Closes the continuing block (with optional `break_if_cond_id` and loop bound decrement)
    /// and starts the loop merge block.
    fn finish(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        func: *SpvFunction,
        current_block: *SpvBlock,
        break_if_cond_id: Word?,
    ): void! {
        if (_.bound.enabled) {
            const b = _.bound;
            const low_is_zero_id = id_gen.next();
            const borrow_id = id_gen.next();
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .IEqual, b.bool_type_id, low_is_zero_id, b.phi_low_id, b.zero_u32_id),
            );
            try current_block.push(
                allocator,
                try Instruction.select(allocator, b.u32_type_id, borrow_id, low_is_zero_id, b.one_u32_id, b.zero_u32_id),
            );
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .ISub, b.u32_type_id, b.next_low_id, b.phi_low_id, b.one_u32_id),
            );
            try current_block.push(
                allocator,
                try Instruction.binary(allocator, .ISub, b.u32_type_id, b.next_high_id, b.phi_high_id, borrow_id),
            );
        }

        if (cond_id := break_if_cond_id) {
            const branch_cond = try Instruction.branchConditional(
                allocator,
                cond_id,
                _.merge_label_id,
                _.header_label_id,
            );
            try func.consume(allocator, current_block, branch_cond);
        } else {
            const back_edge = try Instruction.branch(allocator, _.header_label_id);
            try func.consume(allocator, current_block, back_edge);
        }

        current_block.* = SpvBlock.init(_.merge_label_id);
    }
}
