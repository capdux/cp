// Lexical scope frames and variable lookup context for the MiniJinja VM.
// Ported from `minijinja@3.1.0/src/vm/context.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { Value, ValueKind, MapEntry, MapData } from "../value/value_core.cp";

/// A single lexical variable binding inside a VM `Frame`.
pub struct LocalBinding {
    name: []const u8 = "",
    name_owned: bool = false,
    val: Value = Value.undefinedVal(),
}

/// A single lexical scope frame pushed by template root, `with`, `for`, `macro`, or `block`.
pub struct Frame {
    locals: ManagedVec<LocalBinding>,
    /// Optional root context map/value attached to this frame.
    context_val: Value? = null,
    /// If true, lookups do not fall through past this frame to outer local frames (used by macros / `without context`).
    isolated: bool = false,
    /// Optional loop index in `LoopStack` associated with this frame.
    loop_idx: usize? = null,

    pub static fn init(isolated: bool): Frame {
        return Frame{
            locals: ManagedVec<LocalBinding>.init(std.heap.page_allocator),
            context_val: null,
            isolated: isolated,
            loop_idx: null,
        };
    }

    /// Sets or updates a local variable in this frame (takes ownership of `val`).
    pub fn setLocal(*_, alloc: std.mem.Allocator, var_name: []const u8, val: Value)! {
        let i: usize = 0;
        while (i < _.locals.items.len) : (i += 1) {
            if (bytesEq(_.locals.items[i].name, var_name)) {
                _.locals.items[i].val.deinit(alloc);
                _.locals.items[i].val = val;
                return;
            }
        }
        if (_.locals.len == 0 && _.locals.buf.len == 0) _.locals.alloc = alloc;
        const dup = unsafe { alloc.dupe(u8, var_name) }?;
        _.locals.push(LocalBinding{
            name: dup,
            name_owned: true,
            val: val,
        }) catch e => {
            unsafe { alloc.free(dup); }
            return e;
        };
    }

    /// Looks up a variable in this frame's locals or attached `context_val`.
    pub fn getLocal(var_name: []const u8): Value? {
        let i: usize = 0;
        while (i < _.locals.items.len) : (i += 1) {
            if (bytesEq(_.locals.items[i].name, var_name)) {
                return _.locals.items[i].val;
            }
        }
        if (ctx := _.context_val) {
            if (ctx.kind_val == ValueKind.Map && ctx.map_ptr != null) {
                unsafe {
                    if (v := ctx.map_ptr.?.getStr(var_name)) {
                        return v;
                    }
                }
            }
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.locals.items.len) : (i += 1) {
            if (_.locals.items[i].name_owned && _.locals.items[i].name.len > 0) {
                unsafe { alloc.free(_.locals.items[i].name); }
            }
            _.locals.items[i].val.deinit(alloc);
        }
        _.locals.deinit();
        if (_.context_val != null) {
            let cv = _.context_val.?;
            cv.deinit(alloc);
            _.context_val = null;
        }
    }
}

/// Manages the lexical frame stack and global variable bindings during template execution.
/// Mirrors `minijinja::vm::context::Context`.
pub struct Context {
    frames: ManagedVec<Frame>,
    globals: ManagedVec<LocalBinding>,
    /// Records whether the most recently popped loop executed zero iterations (`for ... else`).
    last_loop_did_not_iterate: bool = false,

    pub static fn init(): Context {
        return Context{
            frames: ManagedVec<Frame>.init(std.heap.page_allocator),
            globals: ManagedVec<LocalBinding>.init(std.heap.page_allocator),
            last_loop_did_not_iterate: false,
        };
    }

    /// Sets a global variable visible to all frames (cloning or taking ownership).
    pub fn setGlobal(*_, alloc: std.mem.Allocator, var_name: []const u8, val: Value)! {
        let i: usize = 0;
        while (i < _.globals.items.len) : (i += 1) {
            if (bytesEq(_.globals.items[i].name, var_name)) {
                _.globals.items[i].val.deinit(alloc);
                _.globals.items[i].val = val;
                return;
            }
        }
        if (_.globals.len == 0 && _.globals.buf.len == 0) _.globals.alloc = alloc;
        const dup = unsafe { alloc.dupe(u8, var_name) }?;
        _.globals.push(LocalBinding{
            name: dup,
            name_owned: true,
            val: val,
        }) catch e => {
            unsafe { alloc.free(dup); }
            return e;
        };
    }

    /// Pushes a new frame onto the lexical stack.
    pub fn pushFrame(*_, alloc: std.mem.Allocator, frame: Frame)! {
        if (_.frames.len == 0 && _.frames.buf.len == 0) _.frames.alloc = alloc;
        _.frames.push(frame)?;
    }

    /// Pops and frees the top frame.
    pub fn popFrame(*_, alloc: std.mem.Allocator) {
        if (_.frames.items.len > 0) {
            let top = _.frames.pop().?;
            top.deinit(alloc);
        }
    }

    /// Stores a local variable in the current (topmost) frame.
    pub fn store(*_, alloc: std.mem.Allocator, var_name: []const u8, val: Value)! {
        if (_.frames.items.len == 0) {
            _.pushFrame(alloc, Frame.init(false))?;
        }
        const idx = _.frames.items.len - 1;
        _.frames.items[idx].setLocal(alloc, var_name, val)?;
    }

    /// Looks up `var_name` walking from the innermost frame outward (stopping at isolated frames),
    /// and finally checking `globals`. Returns a cloned `Value` or `null` if not found.
    pub fn load(alloc: std.mem.Allocator, var_name: []const u8): Value?! {
        let i = _.frames.items.len;
        while (i > 0) {
            i -= 1;
            if (found := _.frames.items[i].getLocal(var_name)) {
                return found.clone(alloc)?;
            }
            if (_.frames.items[i].isolated) break;
        }
        let g: usize = 0;
        while (g < _.globals.items.len) : (g += 1) {
            if (bytesEq(_.globals.items[g].name, var_name)) {
                return _.globals.items[g].val.clone(alloc)?;
            }
        }
        return null;
    }

    /// Returns the active loop index if inside a loop frame.
    pub fn currentLoopIndex(): usize? {
        let i = _.frames.items.len;
        while (i > 0) {
            i -= 1;
            if (li := _.frames.items[i].loop_idx) return li;
            if (_.frames.items[i].isolated) break;
        }
        return null;
    }

    /// Exports all locals from the topmost frame into a `ValueKind.Map` (used by `{% import %}`).
    pub fn exportCurrentLocals(alloc: std.mem.Allocator): Value! {
        const map = MapData.create(alloc)?;
        errdefer {
            unsafe {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
            }
        }
        if (_.frames.items.len > 0) {
            const top = _.frames.items[_.frames.items.len - 1];
            let i: usize = 0;
            while (i < top.locals.items.len) : (i += 1) {
                const b = top.locals.items[i];
                const cloned = b.val.clone(alloc)?;
                unsafe {
                    map.setStr(alloc, b.name, cloned)?;
                }
            }
        }
        return Value.fromMapPtr(map);
    }

    /// Builds a snapshot `ValueKind.Map` of all visible context variables (for `debug()`).
    pub fn snapshotMap(alloc: std.mem.Allocator): Value! {
        const map = MapData.create(alloc)?;
        errdefer {
            unsafe {
                map.deinit(alloc);
                unsafe { alloc.destroy(map); }
            }
        }
        let g: usize = 0;
        while (g < _.globals.items.len) : (g += 1) {
            const c = _.globals.items[g].val.clone(alloc)?;
            unsafe {
                map.setStr(alloc, _.globals.items[g].name, c)?;
            }
        }
        let f: usize = 0;
        while (f < _.frames.items.len) : (f += 1) {
            if (ctx := _.frames.items[f].context_val) {
                if (ents := ctx.asMapEntries()) {
                    let e: usize = 0;
                    while (e < ents.len) : (e += 1) {
                        if (ks := ents[e].key.asStr()) {
                            const c = ents[e].val.clone(alloc)?;
                            unsafe {
                                map.setStr(alloc, ks, c)?;
                            }
                        }
                    }
                }
            }
            let l: usize = 0;
            while (l < _.frames.items[f].locals.items.len) : (l += 1) {
                const b = _.frames.items[f].locals.items[l];
                const c = b.val.clone(alloc)?;
                unsafe {
                    map.setStr(alloc, b.name, c)?;
                }
            }
        }
        return Value.fromMapPtr(map);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        while (_.frames.items.len > 0) {
            _.popFrame(alloc);
        }
        _.frames.deinit();
        let g: usize = 0;
        while (g < _.globals.items.len) : (g += 1) {
            if (_.globals.items[g].name_owned && _.globals.items[g].name.len > 0) {
                unsafe { alloc.free(_.globals.items[g].name); }
            }
            _.globals.items[g].val.deinit(alloc);
        }
        _.globals.deinit();
    }
}
