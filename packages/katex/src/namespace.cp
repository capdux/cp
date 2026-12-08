// KaTeX Scoped Namespace (for macros & TeX group scoping)
// Ported from src/Namespace.ts
const std = @import("std");
import { MacroDefinition, lookupBuiltinMacro } from "./macros.cp";

pub struct SavedEntry {
    name: []const u8,
    hadPrevious: bool,
    previous: MacroDefinition,
}

pub struct UndoFrame {
    entries: std.ArrayListUnmanaged(SavedEntry) = std.ArrayListUnmanaged(SavedEntry).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }
}

pub struct Namespace {
    allocator: std.mem.Allocator,
    current: std.StringHashMapUnmanaged(MacroDefinition) = std.StringHashMapUnmanaged(MacroDefinition).empty,
    undefStack: std.ArrayListUnmanaged(UndoFrame) = std.ArrayListUnmanaged(UndoFrame).empty,
    useBuiltins: bool = true,

    pub static fn init(allocator: std.mem.Allocator, useBuiltins: bool): Namespace {
        return Namespace{
            allocator: allocator,
            useBuiltins: useBuiltins,
        };
    }

    pub fn deinit(*_) {
        _.current.deinit(_.allocator);
        for (*frame of _.undefStack.items) {
            frame.deinit(_.allocator);
        }
        _.undefStack.deinit(_.allocator);
    }

    /// Start a new nested group, affecting future local `set` calls.
    pub fn beginGroup(*_): !void {
        try _.undefStack.append(_.allocator, UndoFrame{});
    }

    /// End the current nested group, restoring values before the group began.
    pub fn endGroup(*_): !void {
        if (_.undefStack.items.len == 0) {
            return error.UnbalancedNamespace;
        }
        let frame = _.undefStack.pop().?;
        defer frame.deinit(_.allocator);
        // Restore entries in reverse order
        let i = frame.entries.items.len;
        while (i > 0) {
            i -= 1;
            const saved = frame.entries.items[i];
            if (saved.hadPrevious) {
                try _.current.put(_.allocator, saved.name, saved.previous);
            } else {
                * = _.current.remove(saved.name);
            }
        }
    }

    /// End all open groups.
    pub fn endGroups(*_): !void {
        while (_.undefStack.items.len > 0) {
            try _.endGroup();
        }
    }

    /// Detect whether `name` has a definition (in current map or builtins).
    pub fn has(name: []const u8): bool {
        if (_.current.contains(name)) return true;
        if (_.useBuiltins && lookupBuiltinMacro(name) != null) return true;
        return false;
    }

    /// Get the current definition of `name`, or null if undefined.
    pub fn get(name: []const u8): MacroDefinition? {
        if (val := _.current.get(name)) {
            return val;
        }
        if (_.useBuiltins) {
            return lookupBuiltinMacro(name);
        }
        return null;
    }

    /// Set the value of `name`. If `global` is true, updates all undo frames too.
    pub fn set(*_, name: []const u8, value: MacroDefinition?, global: bool): !void {
        if (global) {
            // Remove any undo record for `name` across all open frames
            for (*frame of _.undefStack.items) {
                let idx: usize = 0;
                while (idx < frame.entries.items.len) {
                    if (std.mem.eql(u8, frame.entries.items[idx].name, name)) {
                        * = frame.entries.orderedRemove(idx);
                    } else {
                        idx += 1;
                    }
                }
            }
        } else if (_.undefStack.items.len > 0) {
            const top = &_.undefStack.items[_.undefStack.items.len - 1];
            // Record previous value if not already saved in this frame
            let alreadySaved = false;
            for (e of top.entries.items) {
                if (std.mem.eql(u8, e.name, name)) {
                    alreadySaved = true;
                    break;
                }
            }
            if (!alreadySaved) {
                if (prev := _.current.get(name)) {
                    try top.entries.append(_.allocator, SavedEntry{
                        name: name,
                        hadPrevious: true,
                        previous: prev,
                    });
                } else {
                    try top.entries.append(_.allocator, SavedEntry{
                        name: name,
                        hadPrevious: false,
                        previous: MacroDefinition{},
                    });
                }
            }
        }

        if (v := value) {
            try _.current.put(_.allocator, name, v);
        } else {
            * = _.current.remove(name);
        }
    }

    pub fn groupDepth(): usize {
        return _.undefStack.items.len;
    }
}
