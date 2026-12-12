// A SSA-building API that handles incomplete CFGs.
//
// The algorithm is based upon Braun M., Buchwald S., Hack S., Leissa R., Mallon C.,
// Zwinkau A. (2013) Simple and Efficient Construction of Static Single Assignment Form.
// In: Jhala R., De Bosschere K. (eds) Compiler Construction. CC 2013.
// Lecture Notes in Computer Science, vol 7791. Springer, Berlin, Heidelberg.
//
// Ported faithfully from `cranelift-frontend@0.138.1/src/ssa.rs`.

const std = @import("std");
import {
    EntityList,
    EntitySet,
    ListPool,
    PackedOption,
    SecondaryMap,
} from "cranelift-entity";
import { Variable } from "./variable.cp";
import {
    Block,
    BlockArg,
    FuncCursor,
    Function,
    Inst,
    Type,
    Value,
    I64,
    I128,
    F16,
    F32,
    F64,
    F128,
} from "./ir.cp";

// ---------------------------------------------------------------------------
// SideEffects
// ---------------------------------------------------------------------------

/// Side effects of a `useVar` or `sealBlock` method call.
pub struct SideEffects {
    /// When a variable is used but has never been defined before (this happens in the case of
    /// unreachable code), a placeholder `iconst` or `fconst` value is added to the right `Block`.
    /// This field records the `Block`s to which such initialization instructions were added.
    pub instructions_added_to_blocks: std.ArrayListUnmanaged(Block),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): SideEffects {
        return SideEffects {
            instructions_added_to_blocks: std.ArrayListUnmanaged(Block).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.instructions_added_to_blocks.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.instructions_added_to_blocks.clearRetainingCapacity();
    }

    pub fn isEmpty(): bool {
        return _.instructions_added_to_blocks.items.len == 0;
    }

    /// Move accumulated side effects out, leaving `self` empty.
    pub fn take(*_): SideEffects {
        const out = SideEffects {
            instructions_added_to_blocks: _.instructions_added_to_blocks,
            allocator: _.allocator,
        };
        _.instructions_added_to_blocks = std.ArrayListUnmanaged(Block).empty;
        return out;
    }
}

/// Return value of `SSABuilder.useVar`.
pub struct UseVarResult {
    pub value: Value,
    pub side_effects: SideEffects,
}

/// Internal result of `SSABuilder.findVar`.
struct FindVarResult {
    pub value: Value,
    pub from_block: Block,
}

// ---------------------------------------------------------------------------
// Internal Block & State Machine Structures
// ---------------------------------------------------------------------------

struct SSABlockData {
    /// The predecessors of the `Block` recorded as their branch instructions.
    pub predecessors: EntityList(Inst),
    /// A block is sealed if all of its predecessors have been declared.
    pub is_sealed: bool,
    /// List of current `Block` arguments for which an earlier def has not been found yet
    /// (valid while `!is_sealed`).
    pub undef_variables: EntityList(Variable),
    /// If this block is sealed and has exactly one predecessor, this is that predecessor.
    pub single_predecessor: PackedOption(Block),

    pub static fn defaultValue(): SSABlockData {
        return SSABlockData {
            predecessors: EntityList(Inst).new(),
            is_sealed: false,
            undef_variables: EntityList(Variable).new(),
            single_predecessor: PackedOption(Block).none(),
        };
    }
}

enum CallKind: u8 {
    UseVar = 0,
    FinishPredecessorsLookup = 1,
}

/// States for the non-recursive `useVar`/`predecessorsLookup` state machine.
struct Call {
    pub kind: CallKind,
    pub inst: Inst,
    pub sentinel: Value,
    pub dest_block: Block,

    pub static fn useVar(branch: Inst): Call {
        return Call {
            kind: CallKind.UseVar,
            inst: branch,
            sentinel: Value.reservedValue(),
            dest_block: Block.reservedValue(),
        };
    }

    pub static fn finishPredecessorsLookup(sentinel: Value, dest_block: Block): Call {
        return Call {
            kind: CallKind.FinishPredecessorsLookup,
            inst: Inst.reservedValue(),
            sentinel: sentinel,
            dest_block: dest_block,
        };
    }
}

// ---------------------------------------------------------------------------
// Zero-value Initializer Emission
// ---------------------------------------------------------------------------

/// Emit instructions to produce a zero value in the given type.
pub fn emitZero(ty: Type, cur: *FuncCursor): !Value {
    if (ty.eql(I128)) {
        const zero = try cur.iconst(I64, 0);
        return cur.uextend(I128, zero);
    }
    if (ty.isInt()) {
        return cur.iconst(ty, 0);
    }
    if (ty.eql(F16)) {
        return cur.f16const(0);
    }
    if (ty.eql(F32)) {
        return cur.f32const(0);
    }
    if (ty.eql(F64)) {
        return cur.f64const(0);
    }
    if (ty.eql(F128)) {
        const zero_bytes = std.mem.zeroes([16]u8);
        const c = try cur.func.dfg.constants.insert(&zero_bytes);
        return cur.f128const(c);
    }
    if (ty.isVector()) {
        const scalar_ty = ty.laneType();
        if (scalar_ty.isInt()) {
            const byte_len = @as(usize, ty.bytes());
            const buf = std.mem.zeroes([64]u8);
            const slice = buf[0..@min(byte_len, buf.len)];
            const c = try cur.func.dfg.constants.insert(slice);
            return cur.vconst(ty, c);
        }
        if (scalar_ty.eql(F16)) {
            const scalar = try cur.f16const(0);
            return cur.splat(ty, scalar);
        }
        if (scalar_ty.eql(F32)) {
            const scalar = try cur.f32const(0);
            return cur.splat(ty, scalar);
        }
        if (scalar_ty.eql(F64)) {
            const scalar = try cur.f64const(0);
            return cur.splat(ty, scalar);
        }
        if (scalar_ty.eql(F128)) {
            const zero_bytes = std.mem.zeroes([16]u8);
            const c = try cur.func.dfg.constants.insert(&zero_bytes);
            const scalar = try cur.f128const(c);
            return cur.splat(ty, scalar);
        }
        @panic("unimplemented scalar type in emitZero");
    }
    @panic("unimplemented type in emitZero");
}

// ---------------------------------------------------------------------------
// SSABuilder
// ---------------------------------------------------------------------------

/// Structure containing the data relevant to the construction of SSA for a given function.
///
/// Allows defining and using variables on the fly while constructing the CFG, without
/// requiring a separate SSA pass after CFG completion.
pub struct SSABuilder {
    /// For every variable and for every relevant block, the last definition of the variable.
    variables: std.ArrayListUnmanaged(SecondaryMap(Block, PackedOption(Value))),

    /// Variables whose bindings must be tracked for stack maps.
    stack_map_vars: EntitySet(Variable),

    /// SSA values that must be included in stack maps.
    stack_map_values: EntitySet(Value),

    /// Per-block SSA metadata (predecessors, sealed state, pending undef variables).
    ssa_blocks: SecondaryMap(Block, SSABlockData),

    /// Call stack for use in the `useVar`/`predecessorsLookup` state machine.
    calls: std.ArrayListUnmanaged(Call),

    /// Result stack for use in the `useVar`/`predecessorsLookup` state machine.
    results: std.ArrayListUnmanaged(Value),

    /// Side effects accumulated in the `useVar`/`predecessorsLookup` state machine.
    side_effects: SideEffects,

    /// Reused storage for cycle-detection.
    visited: EntitySet(Block),

    /// Storage for pending variable definitions.
    variable_pool: ListPool(Variable),

    /// Storage for predecessor branch instructions.
    inst_pool: ListPool(Inst),

    /// Backing allocator.
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): SSABuilder {
        return SSABuilder {
            variables: std.ArrayListUnmanaged(SecondaryMap(Block, PackedOption(Value))).empty,
            stack_map_vars: EntitySet(Variable).init(allocator),
            stack_map_values: EntitySet(Value).init(allocator),
            ssa_blocks: SecondaryMap(Block, SSABlockData).withDefault(SSABlockData.defaultValue(), allocator),
            calls: std.ArrayListUnmanaged(Call).empty,
            results: std.ArrayListUnmanaged(Value).empty,
            side_effects: SideEffects.init(allocator),
            visited: EntitySet(Block).init(allocator),
            variable_pool: ListPool(Variable).init(allocator),
            inst_pool: ListPool(Inst).init(allocator),
            allocator: allocator,
        };
    }

    pub static fn new(): SSABuilder {
        return SSABuilder.init(std.heap.page_allocator);
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.variables.items.len) {
            _.variables.items[i].deinit();
            i += 1;
        }
        _.variables.deinit(_.allocator);
        _.stack_map_vars.deinit();
        _.stack_map_values.deinit();
        _.ssa_blocks.deinit();
        _.calls.deinit(_.allocator);
        _.results.deinit(_.allocator);
        _.side_effects.deinit();
        _.visited.deinit();
        _.variable_pool.deinit();
        _.inst_pool.deinit();
    }

    /// Clears an `SSABuilder` from all its data, leaving it in a pristine state without
    /// deallocating memory.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.variables.items.len) {
            _.variables.items[i].clear();
            i += 1;
        }
        _.stack_map_vars.clear();
        _.stack_map_values.clear();
        _.ssa_blocks.clear();
        _.variable_pool.clear();
        _.inst_pool.clear();
        _.visited.clear();
        std.debug.assert(_.calls.items.len == 0);
        std.debug.assert(_.results.items.len == 0);
        std.debug.assert(_.side_effects.isEmpty());
    }

    /// Tests whether an `SSABuilder` is in a cleared state.
    pub fn isEmpty(): bool {
        let vars_empty = true;
        let i: usize = 0;
        while (i < _.variables.items.len) {
            if (!_.variables.items[i].isEmpty()) {
                vars_empty = false;
                break;
            }
            i += 1;
        }
        return vars_empty
            and _.stack_map_vars.isEmpty()
            and _.stack_map_values.isEmpty()
            and _.ssa_blocks.isEmpty()
            and _.calls.items.len == 0
            and _.results.items.len == 0
            and _.side_effects.isEmpty();
    }

    /// Ensure `_.variables` has an entry for `v` and return a mutable pointer to its block map.
    fn ensureVarMap(*_, v: Variable): !*SecondaryMap(Block, PackedOption(Value)) {
        const idx = v.index();
        while (_.variables.items.len <= idx) {
            try _.variables.append(
                _.allocator,
                SecondaryMap(Block, PackedOption(Value)).withDefault(PackedOption(Value).none(), _.allocator),
            );
        }
        return &_.variables.items[idx];
    }

    /// Declares a new definition of a variable in a given basic block.
    pub fn defVar(*_, v: Variable, val: Value, block: Block): !void {
        const var_map = try _.ensureVarMap(v);
        try var_map.set(block, PackedOption(Value).some(val));
        try _.recordStackMapBinding(v, val);
    }

    /// Mark `v` as needing its bindings tracked for stack maps.
    pub fn markVarNeedsStackMap(*_, v: Variable): !void {
        const idx = v.index();
        if (idx < _.variables.items.len) {
            const vals = _.variables.items[idx].values();
            let i: usize = 0;
            while (i < vals.len) {
                std.debug.assert(vals[i].isNone());
                i += 1;
            }
        }
        * = try _.stack_map_vars.insert(v);
    }

    /// SSA values that must be included in stack maps.
    pub fn stackMapValues(*_): *const EntitySet(Value) {
        return &_.stack_map_values;
    }

    /// Mutable view of `stackMapValues`.
    pub fn stackMapValuesMut(*_): *EntitySet(Value) {
        return &_.stack_map_values;
    }

    /// Propagate the needs-stack-map bit from `v` to `val`.
    fn recordStackMapBinding(*_, v: Variable, val: Value): !void {
        if (_.stack_map_vars.contains(v)) {
            * = try _.stack_map_values.insert(val);
        }
    }

    /// Declares a use of a variable in a given basic block. Returns the SSA value corresponding
    /// to the current SSA definition of this variable and any side effects.
    ///
    /// If the variable has never been defined in this block or recursively in its predecessors,
    /// this method silently creates a zero initializer with `emitZero`.
    pub fn useVar(*_, func: *Function, v: Variable, ty: Type, block: Block): !UseVarResult {
        std.debug.assert(_.calls.items.len == 0);
        std.debug.assert(_.results.items.len == 0);
        std.debug.assert(_.side_effects.isEmpty());

        try _.useVarNonlocal(func, v, ty, block);
        const value = try _.runStateMachine(func, v, ty);
        const side_effects = _.side_effects.take();
        return UseVarResult {
            value: value,
            side_effects: side_effects,
        };
    }

    /// Resolve the minimal SSA Value of `v` in `block` by traversing predecessors.
    fn useVarNonlocal(*_, func: *Function, v: Variable, ty: Type, start_block: Block): !void {
        // First, try Local Value Numbering (Algorithm 1 in Braun et al.).
        const var_map = try _.ensureVarMap(v);
        if (val := var_map.at(start_block).expand()) {
            try _.results.append(_.allocator, val);
            return;
        }

        // Otherwise, use Global Value Numbering (Algorithm 2 in Braun et al.).
        const found = try _.findVar(func, v, ty, start_block);
        const val = found.value;
        const from_block = found.from_block;

        std.debug.assert(!_.stack_map_vars.contains(v) or _.stack_map_values.contains(val));
        let block = start_block;
        while (!block.eql(from_block)) {
            const vm = try _.ensureVarMap(v);
            std.debug.assert(vm.at(block).isNone());
            try vm.set(block, PackedOption(Value).some(val));
            block = _.ssa_blocks.atRef(block).single_predecessor.unwrap();
        }
    }

    /// Find the most recent definition of `v`, returning both the definition and the
    /// block in which it was found. If none is found along single-predecessor edges,
    /// appends a block parameter and arranges predecessor lookup (or records it as undef
    /// until sealing).
    fn findVar(*_, func: *Function, v: Variable, ty: Type, start_block: Block): !FindVarResult {
        _.visited.clear();
        let block = start_block;
        while (pred := _.ssa_blocks.atRef(block).single_predecessor.expand()) {
            if (!try _.visited.insert(block)) {
                break;
            }
            block = pred;
            const vm = try _.ensureVarMap(v);
            if (val := vm.at(block).expand()) {
                try _.results.append(_.allocator, val);
                return FindVarResult { value: val, from_block: block };
            }
        }

        // Create a new block parameter as sentinel definition.
        const val = try func.dfg.appendBlockParam(block, ty);
        const vm = try _.ensureVarMap(v);
        try vm.set(block, PackedOption(Value).some(val));
        try _.recordStackMapBinding(v, val);

        let bdata = try _.ssa_blocks.atMut(block);
        if (bdata.is_sealed) {
            try _.beginPredecessorsLookup(val, block);
        } else {
            * = try bdata.undef_variables.push(v, &_.variable_pool);
            try _.results.append(_.allocator, val);
        }
        return FindVarResult { value: val, from_block: block };
    }

    /// Declares a new basic block to construct corresponding data for SSA construction.
    pub fn declareBlock(*_, block: Block): !void {
        * = try _.ssa_blocks.atMut(block);
    }

    /// Declares a new predecessor for a `Block` and records the branch instruction
    /// of the predecessor that leads to it.
    pub fn declareBlockPredecessor(*_, block: Block, inst: Inst): !void {
        std.debug.assert(!_.isSealed(block));
        let bdata = try _.ssa_blocks.atMut(block);
        * = try bdata.predecessors.push(inst, &_.inst_pool);
    }

    /// Remove a previously declared Block predecessor by giving a reference to the jump
    /// instruction.
    pub fn removeBlockPredecessor(*_, block: Block, inst: Inst): !void {
        std.debug.assert(!_.isSealed(block));
        let bdata = try _.ssa_blocks.atMut(block);
        let slice = bdata.predecessors.asSlice(&_.inst_pool);
        let found_pos: usize? = null;
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i].eql(inst)) {
                found_pos = i;
                break;
            }
            i += 1;
        }
        const pos = found_pos orelse @panic("the predecessor you are trying to remove is not declared");
        try bdata.predecessors.swapRemove(pos, &_.inst_pool);
    }

    /// Completes the global value numbering for a `Block`, all of its predecessors having been
    /// already declared.
    pub fn sealBlock(*_, block: Block, func: *Function): !SideEffects {
        std.debug.assert(!_.isSealed(block));
        try _.sealOneBlock(block, func);
        return _.side_effects.take();
    }

    /// Completes the global value numbering for all unsealed `Block`s in `func`.
    pub fn sealAllBlocks(*_, func: *Function): !SideEffects {
        const num_blocks = _.ssa_blocks.len();
        let i: usize = 0;
        while (i < num_blocks) {
            const block = Block.new(i);
            try _.sealOneBlock(block, func);
            i += 1;
        }
        return _.side_effects.take();
    }

    /// Helper function for `sealBlock` and `sealAllBlocks`.
    fn sealOneBlock(*_, block: Block, func: *Function): !void {
        let bdata = try _.ssa_blocks.atMut(block);
        if (bdata.is_sealed) {
            return;
        }
        bdata.is_sealed = true;
        let undef_variables = bdata.undef_variables.take();
        let ssa_params = undef_variables.len(&_.variable_pool);

        const preds = _.predecessors(block);
        if (preds.len == 1) {
            const pred = func.layout.instBlock(preds[0]).?;
            let bd = try _.ssa_blocks.atMut(block);
            bd.single_predecessor = PackedOption(Block).some(pred);
        }

        let idx: usize = 0;
        while (idx < ssa_params) {
            let v = undef_variables.get(idx, &_.variable_pool).?;
            const block_params = func.dfg.blockParams(block);
            const val = block_params[block_params.len - (ssa_params - idx)];

            std.debug.assert(_.calls.items.len == 0);
            std.debug.assert(_.results.items.len == 0);
            try _.beginPredecessorsLookup(val, block);
            * = try _.runStateMachine(func, v, func.dfg.valueType(val));
            idx += 1;
        }

        try undef_variables.clear(&_.variable_pool);
    }

    /// Schedule recursive lookup on predecessors for `sentinel` in `dest_block`.
    fn beginPredecessorsLookup(*_, sentinel: Value, dest_block: Block): !void {
        try _.calls.append(_.allocator, Call.finishPredecessorsLookup(sentinel, dest_block));
        let preds = _.ssa_blocks.atRef(dest_block).predecessors.asSlice(&_.inst_pool);
        let i: usize = preds.len;
        while (i > 0) {
            i -= 1;
            try _.calls.append(_.allocator, Call.useVar(preds[i]));
        }
    }

    /// Examine the values from the predecessors and compute a result value, keeping or
    /// removing block parameters as needed.
    fn finishPredecessorsLookup(*_, func: *Function, sentinel: Value, dest_block: Block): !Value {
        const num_predecessors = _.predecessors(dest_block).len;
        const start_idx = _.results.items.len - num_predecessors;

        // Inspect resolved predecessor values ignoring self-references to `sentinel`.
        let unique_val: Value? = null;
        let has_disagreement = false;
        let i: usize = start_idx;
        while (i < _.results.items.len) {
            const resolved = func.dfg.resolveAliases(_.results.items[i]);
            if (!resolved.eql(sentinel)) {
                if (u := unique_val) {
                    if (!u.eql(resolved)) {
                        has_disagreement = true;
                        break;
                    }
                } else {
                    unique_val = resolved;
                }
            }
            i += 1;
        }

        let pred_val: Value? = null;
        if (!has_disagreement) {
            if (u := unique_val) {
                pred_val = u;
            } else {
                // Variable is used but never defined before (e.g. unreachable code).
                // Silently initialize the variable to 0 at the start of `dest_block`.
                if (!func.layout.isBlockInserted(dest_block)) {
                    try func.layout.appendBlock(dest_block);
                }
                try _.side_effects.instructions_added_to_blocks.append(_.side_effects.allocator, dest_block);
                let cur = FuncCursor.new(func);
                * = cur.atFirstInsertionPoint(dest_block);
                const zero = try emitZero(func.dfg.valueType(sentinel), &cur);
                pred_val = zero;
            }
        }

        if (pv := pred_val) {
            // All predecessors agree on a single value (or zero-initialized):
            // remove the redundant block parameter and replace it with an alias.
            _.results.shrinkRetainingCapacity(start_idx);
            try func.dfg.removeBlockParam(sentinel);
            func.dfg.changeToAlias(sentinel, pv);
            return pv;
        }

        // Predecessors disagree: keep the block parameter and append arguments to every
        // predecessor branch instruction targeting `dest_block`.
        let preds = _.ssa_blocks.atRef(dest_block).predecessors.asSlice(&_.inst_pool);
        let p_idx: usize = 0;
        while (p_idx < num_predecessors) {
            const val = _.results.items[start_idx + p_idx];
            const branch = preds[p_idx];
            const dests = func.dfg.instBranchDestinations(branch);
            std.debug.assert(dests.len > 0);
            let d_idx: usize = 0;
            while (d_idx < dests.len) {
                const bc = dests[d_idx];
                if (func.dfg.blockCallBlock(bc).eql(dest_block)) {
                    try func.dfg.blockCallAppendArg(bc, BlockArg.fromValue(val));
                }
                d_idx += 1;
            }
            p_idx += 1;
        }
        _.results.shrinkRetainingCapacity(start_idx);
        return sentinel;
    }

    /// Returns the list of branch `Inst`s declared as predecessors of `block`.
    pub fn predecessors(*_, block: Block): []const Inst {
        return _.ssa_blocks.atRef(block).predecessors.asSlice(&_.inst_pool);
    }

    /// Returns whether the given `Block` has any predecessor.
    pub fn hasAnyPredecessors(*_, block: Block): bool {
        return _.predecessors(block).len > 0;
    }

    /// Returns `true` if and only if `sealBlock` has been called on `block`.
    pub fn isSealed(block: Block): bool {
        return _.ssa_blocks.atRef(block).is_sealed;
    }

    /// Explicit stack state machine avoiding recursion depth limits.
    fn runStateMachine(*_, func: *Function, v: Variable, ty: Type): !Value {
        while (_.calls.items.len > 0) {
            const call = _.calls.pop().?;
            if (call.kind == CallKind.UseVar) {
                const block = func.layout.instBlock(call.inst).?;
                try _.useVarNonlocal(func, v, ty, block);
            } else {
                const val = try _.finishPredecessorsLookup(func, call.sentinel, call.dest_block);
                try _.results.append(_.allocator, val);
            }
        }
        std.debug.assert(_.results.items.len == 1);
        return _.results.pop().?;
    }
}
