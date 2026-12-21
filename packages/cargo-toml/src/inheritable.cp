// Workspace-inheritable field wrapper (1:1 port of crates.io/cargo_toml@1.0.1 src/inheritable.rs)

const std = @import("std");
import { TomlValue } from "cap:toml";
import { CargoTomlError } from "./error.cp";

/// State discriminant for an `Inheritable<T>` field.
pub enum InheritableState {
    Set,
    Inherited,
}

/// Placeholder for a property that may be missing from its package and needs
/// to be copied from a `Workspace` (`{ workspace = true }`).
pub struct Inheritable<T> {
    state: InheritableState = .Inherited,
    value: T? = null,

    pub static fn setVal(val: T): Inheritable<T> {
        return Inheritable<T> { state: .Set, value: val };
    }

    pub static fn inherited(): Inheritable<T> {
        return Inheritable<T> { state: .Inherited, value: null };
    }

    pub static fn fromOption(opt: T?): Inheritable<T> {
        if (v := opt) return Inheritable<T>.setVal(v);
        return Inheritable<T>.inherited();
    }

    pub fn isSet(): bool {
        return _.state == .Set && _.value != null;
    }

    pub fn isInherited(): bool {
        return _.state == .Inherited;
    }

    pub fn get(): !T {
        if (_.state == .Set) {
            if (v := _.value) return v;
        }
        return CargoTomlError.InheritedUnknownValue;
    }

    pub fn getPtr(*_): !*T {
        if (_.state == .Set && _.value != null) return &_.value.?;
        return CargoTomlError.InheritedUnknownValue;
    }

    pub fn asOption(): T? {
        if (_.state == .Set) return _.value;
        return null;
    }

    pub fn set(*_, val: T) {
        _.state = .Set;
        _.value = val;
    }

    pub fn inherit(*_, other: T) {
        if (_.state == .Inherited) {
            _.state = .Set;
            _.value = other;
        }
    }

    pub fn unwrap(): T {
        if (_.state == .Set) {
            if (v := _.value) return v;
        }
        @panic("inherited workspace value has not been resolved");
    }
}

/// Inspect a TOML value to check whether it represents `{ workspace = true }`.
/// Rejects `{ workspace = false }` with `CargoTomlError.InvalidField`.
pub fn checkWorkspaceInheritedTable(val: TomlValue): !bool {
    if (val.kind != .Table) return false;
    if (ws_val := val.table_val.get("workspace")) {
        const b = ws_val.asBool() ?? return CargoTomlError.InvalidField;
        if (b) return true;
        return CargoTomlError.InvalidField;
    }
    return false;
}

pub fn inheritOwnedString(
    alloc: std.mem.Allocator,
    target: *Inheritable<[]const u8>,
    ws_val: ([]const u8)?,
): ! {
    if (target.isInherited()) {
        if (src := ws_val) {
            target.set(try unsafe { alloc.dupe(u8, src) });
        }
    }
}

pub fn maybeInheritOwnedString(
    alloc: std.mem.Allocator,
    target_opt: *(Inheritable<[]const u8>?),
    ws_val: ([]const u8)?,
): ! {
    if (target_opt.* != null && target_opt.*.?.isInherited()) {
        if (src := ws_val) {
            target_opt.*.?.set(try unsafe { alloc.dupe(u8, src) });
        }
    }
}

pub fn deinitInheritableString(alloc: std.mem.Allocator, field: *Inheritable<[]const u8>) {
    if (field.isSet()) {
        if (s := field.value) {
            if (s.len > 0) unsafe { alloc.free(s); }
        }
        field.value = null;
        field.state = .Inherited;
    }
}

pub fn deinitOptInheritableString(alloc: std.mem.Allocator, field_opt: *(Inheritable<[]const u8>?)) {
    if (field_opt.* != null) {
        deinitInheritableString(alloc, &field_opt.*.?);
        field_opt.* = null;
    }
}
