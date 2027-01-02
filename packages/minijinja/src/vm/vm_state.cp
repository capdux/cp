// Runtime execution `State`, template lookup store, block inheritance stack,
// and auto-escape stack for the MiniJinja VM.
// Ported from `minijinja@3.1.0/src/vm/state.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { AutoEscape, UndefinedBehavior } from "../utils.cp";
import { Value, ValueKind, ObjectKind, MapData } from "../value/value_core.cp";
import { ObjectStore } from "../value/value_object.cp";
import { Instructions } from "../compiler/instructions.cp";
import { FilterRegistry, applyBuiltinFilter } from "../filters_format.cp";
import { TestRegistry, performBuiltinTest } from "../tests.cp";
import { FunctionRegistry, callBuiltinFunction } from "../functions.cp";
import { AutoEscapeCallback, defaultAutoEscapeCallback, DEFAULT_RECURSION_LIMIT } from "../defaults.cp";
import { formatDebugContextAlloc } from "../debug.cp";
import { FuelTracker } from "./vm_fuel.cp";
import { Context, Frame } from "./vm_context.cp";
import { LoopStack } from "./vm_loop.cp";
import { MacroStore } from "./vm_macro.cp";

/// A single compiled template stored in `TemplateStore`.
pub struct CompiledTemplateEntry {
    name: []const u8 = "",
    name_owned: bool = false,
    source: []const u8 = "",
    source_owned: bool = false,
    instrs: Instructions = Instructions.init(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name_owned && _.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.source_owned && _.source.len > 0) unsafe { alloc.free(_.source); }
        _.instrs.deinit(alloc);
    }
}

/// Owns all compiled templates registered in an `Environment` so the VM can resolve
/// `{% extends %}`, `{% include %}`, and `{% import %}` without circular dependencies.
pub struct TemplateStore {
    entries: ManagedVec<CompiledTemplateEntry>,

    pub static fn init(): TemplateStore {
        return TemplateStore{ entries: ManagedVec<CompiledTemplateEntry>.init(std.heap.page_allocator) };
    }

    /// Inserts or replaces a compiled template by name.
    pub fn put(
        *_,
        alloc: std.mem.Allocator,
        tpl_name: []const u8,
        tpl_source: []const u8,
        instrs: Instructions,
    )! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, tpl_name)) {
                _.entries.items[i].deinit(alloc);
                _.entries.items[i] = CompiledTemplateEntry{
                    name: unsafe { alloc.dupe(u8, tpl_name) }?,
                    name_owned: true,
                    source: unsafe { alloc.dupe(u8, tpl_source) }?,
                    source_owned: true,
                    instrs: instrs,
                };
                return;
            }
        }
        if (_.entries.len == 0 && _.entries.buf.len == 0) _.entries.alloc = alloc;
        const n_copy = unsafe { alloc.dupe(u8, tpl_name) }?;
        errdefer { unsafe { alloc.free(n_copy); } }
        const s_copy = unsafe { alloc.dupe(u8, tpl_source) }?;
        errdefer { unsafe { alloc.free(s_copy); } }
        _.entries.push(CompiledTemplateEntry{
            name: n_copy,
            name_owned: true,
            source: s_copy,
            source_owned: true,
            instrs: instrs,
        })?;
    }

    /// Removes a template by name. Returns `true` if found and removed.
    pub fn remove(*_, alloc: std.mem.Allocator, tpl_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, tpl_name)) {
                _.entries.items[i].deinit(alloc);
                let j = i;
                while (j + 1 < _.entries.len) : (j += 1) {
                    _.entries.buf[j] = _.entries.buf[j + 1];
                }
                _.entries.len -= 1;
                _.entries.items = _.entries.buf[0.._.entries.len];
                return true;
            }
        }
        return false;
    }

    /// Finds the index of a template by name.
    pub fn findIndex(tpl_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].name, tpl_name)) return i;
        }
        return null;
    }

    /// Returns a pointer to the compiled `Instructions` for `tpl_name`, or `null`.
    pub static fn getInstructionsPtr(store: *const TemplateStore, tpl_name: []const u8): (*const Instructions)? {
        if (idx := store.findIndex(tpl_name)) {
            return &store.entries.items[idx].instrs;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.clear(alloc);
        _.entries.deinit();
    }
}

/// Ordered inheritance stack for a single named block (`{% block name %}`).
/// Index 0 is the most-derived (child) block; higher indices are parent blocks for `super()`.
pub struct BlockChain {
    name: []const u8 = "",
    /// Stack of `Instructions` pointers from child (0) to oldest ancestor (len - 1).
    layers: ManagedVec<*const Instructions>,
    /// Current active depth during `super()` calls (0 = childmost).
    active_depth: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.layers.deinit();
    }
}

/// Tracks all named blocks across a template inheritance hierarchy (`{% extends %}`).
pub struct BlockTable {
    chains: ManagedVec<BlockChain>,

    pub static fn init(): BlockTable {
        return BlockTable{ chains: ManagedVec<BlockChain>.init(std.heap.page_allocator) };
    }

    /// Registers a block layer at the end of its chain (parent layers are appended after child layers).
    pub fn appendLayer(*_, alloc: std.mem.Allocator, blk_name: []const u8, blk_instrs: *const Instructions)! {
        let i: usize = 0;
        while (i < _.chains.items.len) : (i += 1) {
            if (bytesEq(_.chains.items[i].name, blk_name)) {
                if (_.chains.items[i].layers.len == 0 && _.chains.items[i].layers.buf.len == 0) _.chains.items[i].layers.alloc = alloc;
                _.chains.items[i].layers.push(blk_instrs)?;
                return;
            }
        }
        if (_.chains.len == 0 && _.chains.buf.len == 0) _.chains.alloc = alloc;
        let chain = BlockChain{ name: blk_name, layers: ManagedVec<*const Instructions>.init(alloc), active_depth: 0 };
        chain.layers.push(blk_instrs)?;
        _.chains.push(chain)?;
    }

    /// Registers all blocks from a compiled template `instrs` as parent layers.
    pub fn registerTemplateBlocks(*_, alloc: std.mem.Allocator, instrs: *const Instructions)! {
        let i: usize = 0;
        while (i < instrs.blocks.items.len) : (i += 1) {
            const b_name = instrs.blocks.items[i].name;
            const b_ptr: *const Instructions = &instrs.blocks.items[i].instructions;
            _.appendLayer(alloc, b_name, b_ptr)?;
        }
    }

    /// Finds the chain index for `blk_name`.
    pub fn findChain(blk_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.chains.items.len) : (i += 1) {
            if (bytesEq(_.chains.items[i].name, blk_name)) return i;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.chains.items.len) : (i += 1) {
            _.chains.items[i].deinit(alloc);
        }
        _.chains.deinit();
    }
}

/// Runtime evaluation state passed throughout VM execution.
/// Mirrors `minijinja::vm::state::State`.
pub struct State {
    alloc: std.mem.Allocator,
    template_name: []const u8 = "",
    ctx: Context = Context.init(),
    loops: LoopStack = LoopStack.init(),
    objects: ObjectStore = ObjectStore.init(),
    macros: MacroStore = MacroStore.init(),
    blocks: BlockTable = BlockTable.init(),
    auto_escape_stack: ManagedVec<AutoEscape>,
    fuel: FuelTracker = FuelTracker.unlimited(),
    undef_behavior: UndefinedBehavior = UndefinedBehavior.Lenient,
    recursion_limit: usize = DEFAULT_RECURSION_LIMIT,
    recursion_depth: usize = 0,
    current_block: ([]const u8)? = null,
    /// Non-owning references to the Environment's registries and template store.
    templates: (*const TemplateStore)? = null,
    filters: (*const FilterRegistry)? = null,
    tests: (*const TestRegistry)? = null,
    functions: (*const FunctionRegistry)? = null,
    auto_escape_cb: AutoEscapeCallback = defaultAutoEscapeCallback,

    pub static fn init(
        alloc: std.mem.Allocator,
        tpl_name: []const u8,
        initial_auto_escape: AutoEscape,
        undef_beh: UndefinedBehavior,
        fuel_limit: u64?,
        rec_limit: usize,
    ): State! {
        let st = State{
            alloc: alloc,
            template_name: tpl_name,
            ctx: Context.init(),
            loops: LoopStack.init(),
            objects: ObjectStore.init(),
            macros: MacroStore.init(),
            blocks: BlockTable.init(),
            auto_escape_stack: ManagedVec<AutoEscape>.init(alloc),
            fuel: FuelTracker.fromOpt(fuel_limit),
            undef_behavior: undef_beh,
            recursion_limit: rec_limit,
            recursion_depth: 0,
            current_block: null,
            templates: null,
            filters: null,
            tests: null,
            functions: null,
            auto_escape_cb: defaultAutoEscapeCallback,
        };
        st.auto_escape_stack.push(initial_auto_escape)?;
        return st;
    }

    /// Returns the name of the template currently being rendered.
    pub fn name(): []const u8 {
        return _.template_name;
    }

    /// Returns the currently active `AutoEscape` mode.
    pub fn autoEscape(): AutoEscape {
        if (_.auto_escape_stack.items.len == 0) return AutoEscape.none();
        return _.auto_escape_stack.items[_.auto_escape_stack.items.len - 1];
    }

    pub fn pushAutoEscape(*_, mode: AutoEscape)! {
        _.auto_escape_stack.push(mode)?;
    }

    pub fn popAutoEscape(*_) {
        if (_.auto_escape_stack.items.len > 1) {
            * = _.auto_escape_stack.pop();
        }
    }

    /// Returns the name of the currently executing `{% block %}`, if any.
    pub fn currentBlock(): ([]const u8)? {
        return _.current_block;
    }

    /// Returns `(consumed, remaining)` fuel levels if fuel tracking is enabled.
    pub fn fuelLevels(): ([2]u64)? {
        return _.fuel.levels();
    }

    /// Looks up a variable by name (including special `loop` variable).
    pub fn lookup(*_, var_name: []const u8): Result(Value) {
        if (bytesEq(var_name, "loop")) {
            if (lidx := _.ctx.currentLoopIndex()) {
                return Result(Value){ .Ok = Value.fromObject(ObjectKind.Loop, lidx) };
            }
        }
        const found_opt = _.ctx.load(_.alloc, var_name) catch {
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        if (v := found_opt) {
            return Result(Value){ .Ok = v };
        }
        if (_.undef_behavior == UndefinedBehavior.Chainable) {
            return Result(Value){ .Ok = Value.silentUndefined() };
        }
        return Result(Value){ .Ok = Value.undefinedVal() };
    }

    /// Applies a filter by name (checking custom registry first, then built-in filters).
    pub fn applyFilter(*_, flt_name: []const u8, val: Value, args: []const Value): Result(Value) {
        // Materialize RangeObject if passed into a sequence filter
        if (val.kind_val == ValueKind.Object && val.obj_kind == ObjectKind.Range) {
            const mat = _.objects.toIterableSeq(_.alloc, val.obj_id);
            if (mat.isOk()) {
                let mat_val = mat.unwrap();
                defer mat_val.deinit(_.alloc);
                if (reg := _.filters) {
                    if (res := reg.invoke(_.alloc, flt_name, mat_val, args)) {
                        return res;
                    }
                }
                return applyBuiltinFilter(_.alloc, flt_name, mat_val, args);
            }
        }

        if (reg := _.filters) {
            if (res := reg.invoke(_.alloc, flt_name, val, args)) {
                return res;
            }
        }
        return applyBuiltinFilter(_.alloc, flt_name, val, args);
    }

    /// Performs a test by name (checking custom registry first, then built-in tests).
    pub fn performTest(*_, test_name: []const u8, val: Value, args: []const Value): Result(bool) {
        if (bytesEq(test_name, "filter")) {
            if (args.len > 0) return Result(bool){ .Err = MjError.tooManyArguments("filter test takes no arguments") };
            const s = val.asStr() ?? return Result(bool){ .Ok = false };
            if (reg := _.filters) {
                if (reg.has(s)) return Result(bool){ .Ok = true };
            }
            const res = performBuiltinTest(_.alloc, test_name, val, args);
            if (res.isOk()) return res;
            return Result(bool){ .Ok = false };
        }
        if (reg := _.tests) {
            if (res := reg.invoke(_.alloc, test_name, val, args)) {
                return res;
            }
        }
        return performBuiltinTest(_.alloc, test_name, val, args);
    }

    /// Calls a registered function by name (checking custom functions, then built-ins).
    pub fn callGlobalFunction(*_, fn_name: []const u8, args: []const Value): Result(Value) {
        if (bytesEq(fn_name, "debug")) {
            let snap = _.ctx.snapshotMap(_.alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            defer snap.deinit(_.alloc);
            const dbg_str = formatDebugContextAlloc(_.alloc, _.template_name, snap) catch {
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            return Result(Value){ .Ok = Value.fromStrTake(dbg_str) };
        }
        if (reg := _.functions) {
            if (res := reg.invoke(_.alloc, fn_name, args)) {
                return res;
            }
        }
        return callBuiltinFunction(_.alloc, *_.objects, fn_name, args);
    }

    pub fn enterRecursion(*_): MjError? {
        _.recursion_depth += 1;
        if (_.recursion_depth > _.recursion_limit) {
            return MjError.invalidOperation("recursion limit exceeded during template rendering");
        }
        return null;
    }

    pub fn leaveRecursion(*_) {
        if (_.recursion_depth > 0) _.recursion_depth -= 1;
    }

    pub fn deinit(*_) {
        _.ctx.deinit(_.alloc);
        _.loops.deinit(_.alloc);
        _.objects.deinit(_.alloc);
        _.macros.deinit(_.alloc);
        _.blocks.deinit(_.alloc);
        _.auto_escape_stack.deinit();
    }
}
