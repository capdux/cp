// Dynamic resource & async-op attribute tracking for console-subscriber (src/attribute.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    MetaId, Field, FieldName, FieldValue, Attribute,
} from "../../console-api/src/index.cp";

/// Operation applied to an existing numeric attribute when a state update arrives.
pub enum UpdateOp: u8 {
    Add,
    Sub,
    Override,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Add => "add",
            .Sub => "sub",
            .Override => "override",
        };
    }
}

/// Incoming attribute update emitted by a resource or async-op state update event.
pub struct AttributeUpdate {
    name: []const u8 = "",
    value: FieldValue = FieldValue.fromU64(0),
    meta_id: u64 = 0,
    op: UpdateOp? = null,
    unit: ([]const u8)? = null,
    inherit_child_attrs: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = ""; }
        _.value.deinit(alloc);
        if (u := _.unit) { unsafe { alloc.free(u); } _.unit = null; }
    }

    pub fn clone(alloc: std.mem.Allocator): AttributeUpdate! {
        const name_copy = if (_.name.len > 0) unsafe { alloc.dupe(u8, _.name) }? else "";
        errdefer if (name_copy.len > 0) unsafe { alloc.free(name_copy); }
        let val_copy = _.value;
        if ((val_copy.tag == .StrVal || val_copy.tag == .DebugVal) && val_copy.str_val.len > 0) {
            val_copy.str_val = unsafe { alloc.dupe(u8, val_copy.str_val) }?;
        }
        errdefer val_copy.deinit(alloc);
        let unit_copy: ([]const u8)? = null;
        if (u := _.unit) {
            unit_copy = unsafe { alloc.dupe(u8, u) }?;
        }
        return AttributeUpdate{
            name: name_copy,
            value: val_copy,
            meta_id: _.meta_id,
            op: _.op,
            unit: unit_copy,
            inherit_child_attrs: _.inherit_child_attrs,
        };
    }
}

/// Stored attribute entry keyed by `(meta_id, field_name)`.
pub struct StoredAttribute {
    meta_id: u64 = 0,
    name: []u8 = [],
    value: FieldValue = FieldValue.fromU64(0),
    unit: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = []; }
        _.value.deinit(alloc);
        if (u := _.unit) { unsafe { alloc.free(u); } _.unit = null; }
    }

    pub fn toProto(alloc: std.mem.Allocator): Attribute! {
        const name_dup = unsafe { alloc.dupe(u8, _.name) }?;
        errdefer { unsafe { alloc.free(name_dup); } }

        let val_dup = _.value;
        if ((val_dup.tag == .StrVal || val_dup.tag == .DebugVal) && val_dup.str_val.len > 0) {
            val_dup.str_val = unsafe { alloc.dupe(u8, val_dup.str_val) }?;
        }
        errdefer val_dup.deinit(alloc);

        let unit_dup: ([]const u8)? = null;
        if (u := _.unit) {
            unit_dup = unsafe { alloc.dupe(u8, u) }?;
        }

        return Attribute{
            field: Field{
                name: FieldName.fromStr(name_dup),
                value: val_dup,
                metadata_id: MetaId.fromU64(_.meta_id),
            },
            unit: unit_dup,
        };
    }
}

/// Collection of dynamic attributes attached to a Resource or AsyncOp.
pub struct Attributes {
    entries: std.ArrayList(StoredAttribute) = std.ArrayList(StoredAttribute).empty,

    pub static fn init(): Attributes {
        return Attributes{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.entries.items) entry.deinit(alloc);
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn get(meta_id: u64, name: []const u8): StoredAttribute? {
        for (entry of _.entries.items) {
            if (entry.meta_id == meta_id && strEq(entry.name, name)) {
                return entry;
            }
        }
        return null;
    }

    /// Apply an `AttributeUpdate` to the attribute table, performing saturating
    /// Add/Sub for numeric values or replacing the value on Override.
    pub fn update(*_, alloc: std.mem.Allocator, upd: AttributeUpdate): !void {
        for (*entry of _.entries.items) {
            if (entry.meta_id == upd.meta_id && strEq(entry.name, upd.name)) {
                applyAttributeOp(alloc, &entry, upd)?;
                return;
            }
        }
        // Insert new entry
        const name_copy = unsafe { alloc.dupe(u8, upd.name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        let val_copy = upd.value;
        if ((val_copy.tag == .StrVal || val_copy.tag == .DebugVal) && val_copy.str_val.len > 0) {
            val_copy.str_val = unsafe { alloc.dupe(u8, val_copy.str_val) }?;
        }
        errdefer val_copy.deinit(alloc);

        let unit_copy: ([]u8)? = null;
        if (u := upd.unit) {
            unit_copy = unsafe { alloc.dupe(u8, u) }?;
        }
        errdefer if (u := unit_copy) unsafe { alloc.free(u); }

        _.entries.append(alloc, StoredAttribute{
            meta_id: upd.meta_id,
            name: name_copy,
            value: val_copy,
            unit: unit_copy,
        })?;
    }

    /// Convert all stored attributes into a list of `console-api` protobuf `Attribute`s.
    pub fn toProtoList(alloc: std.mem.Allocator): std.ArrayList(Attribute)! {
        let out: std.ArrayList(Attribute) = std.ArrayList(Attribute).empty;
        errdefer {
            for (*a of out.items) a.deinit(alloc);
            out.deinit(alloc);
        }
        for (entry of _.entries.items) {
            out.append(alloc, entry.toProto(alloc)?)?;
        }
        return out;
    }
}

fn applyAttributeOp(alloc: std.mem.Allocator, entry: *StoredAttribute, upd: AttributeUpdate): !void {
    const op = upd.op orelse .Override;
    switch (op) {
        .Add => {
            if (entry.value.tag == .U64Val && upd.value.tag == .U64Val) {
                entry.value.u64_val = entry.value.u64_val +| upd.value.u64_val;
                return;
            }
            if (entry.value.tag == .I64Val && upd.value.tag == .I64Val) {
                entry.value.i64_val = entry.value.i64_val +| upd.value.i64_val;
                return;
            }
        },
        .Sub => {
            if (entry.value.tag == .U64Val && upd.value.tag == .U64Val) {
                entry.value.u64_val = entry.value.u64_val -| upd.value.u64_val;
                return;
            }
            if (entry.value.tag == .I64Val && upd.value.tag == .I64Val) {
                entry.value.i64_val = entry.value.i64_val -| upd.value.i64_val;
                return;
            }
        },
        .Override => {},
    }

    // Fallback or Override: replace value and optional unit
    entry.value.deinit(alloc);
    let new_val = upd.value;
    if ((new_val.tag == .StrVal || new_val.tag == .DebugVal) && new_val.str_val.len > 0) {
        new_val.str_val = unsafe { alloc.dupe(u8, new_val.str_val) }?;
    }
    entry.value = new_val;

    if (u := upd.unit) {
        if (old_u := entry.unit) unsafe { alloc.free(old_u); }
        entry.unit = unsafe { alloc.dupe(u8, u) }?;
    }
}
