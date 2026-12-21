// Tracing field visitors for Tokio console instrumentation spans & events (src/visitors.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    MetaId, Field, FieldName, FieldValue, Location,
    ResourceKind, KnownResourceKind,
} from "../../console-api/src/index.cp";
import { WakeOp } from "./stats.cp";
import { UpdateOp, AttributeUpdate } from "./attribute.cp";

pub const LOCATION_FILE: []const u8 = "loc.file";
pub const LOCATION_LINE: []const u8 = "loc.line";
pub const LOCATION_COLUMN: []const u8 = "loc.col";
pub const INHERIT_FIELD_NAME: []const u8 = "inherit_child_attrs";

pub const RES_SPAN_NAME: []const u8 = "runtime.resource";
pub const RES_CONCRETE_TYPE_FIELD_NAME: []const u8 = "concrete_type";
pub const RES_VIZ_FIELD_NAME: []const u8 = "is_internal";
pub const RES_KIND_FIELD_NAME: []const u8 = "kind";
pub const RES_KIND_TIMER: []const u8 = "Timer";

pub const TASK_SPAWN_SPAN_NAME: []const u8 = "runtime.spawn";
pub const TASK_NAME_FIELD: []const u8 = "task.name";
pub const TASK_KIND_FIELD: []const u8 = "kind";
pub const TASK_ID_FIELD: []const u8 = "task.id";

pub const ASYNC_OP_SPAN_NAME: []const u8 = "runtime.resource.async_op";
pub const ASYNC_OP_POLL_SPAN_NAME: []const u8 = "runtime.resource.async_op.poll";
pub const ASYNC_OP_SOURCE_FIELD: []const u8 = "source";

pub const POLL_OP_EVENT_NAME: []const u8 = "runtime.resource.poll_op";
pub const POLL_OP_NAME_FIELD: []const u8 = "op_name";
pub const POLL_OP_IS_READY_FIELD: []const u8 = "is_ready";

pub const WAKER_EVENT_NAME: []const u8 = "runtime.waker";
pub const WAKER_OP_FIELD: []const u8 = "op";
pub const WAKER_TASK_ID_FIELD: []const u8 = "task.id";

pub const STATE_UPDATE_EVENT_NAME: []const u8 = "runtime.resource.state_update";
pub const ASYNC_OP_STATE_UPDATE_EVENT_NAME: []const u8 = "runtime.resource.async_op.state_update";
pub const STATE_UPDATE_OP_FIELD: []const u8 = "op";
pub const STATE_UPDATE_UNIT_FIELD: []const u8 = "unit";

/// Generic key-value field passed into visitors.
pub struct VisitField {
    name: []const u8 = "",
    value: FieldValue = FieldValue.fromStr(""),
}

/// Extracts `Location` fields (`loc.file`, `loc.line`, `loc.col`) from tracing fields.
pub struct LocationVisitor {
    file: ([]u8)? = null,
    line: u32? = null,
    column: u32? = null,

    pub static fn init(): LocationVisitor {
        return LocationVisitor{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (f := _.file) { unsafe { alloc.free(f); } _.file = null; }
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): bool! {
        if (strEq(f.name, LOCATION_FILE)) {
            if (f.value.tag == .StrVal || f.value.tag == .DebugVal) {
                if (old := _.file) unsafe { alloc.free(old); }
                _.file = unsafe { alloc.dupe(u8, f.value.str_val) }?;
                return true;
            }
        } else if (strEq(f.name, LOCATION_LINE)) {
            if (f.value.tag == .U64Val) {
                _.line = @truncate(f.value.u64_val);
                return true;
            }
        } else if (strEq(f.name, LOCATION_COLUMN)) {
            if (f.value.tag == .U64Val) {
                _.column = @truncate(f.value.u64_val);
                return true;
            }
        }
        return false;
    }

    pub fn intoLocation(*_): Location? {
        if (_.file == null && _.line == null && _.column == null) return null;
        const loc = Location{
            file: _.file,
            module_path: null,
            line: _.line,
            column: _.column,
        };
        _.file = null;
        return loc;
    }
}

/// Collects arbitrary tracing span fields into `console-api` `Field` entries.
pub struct FieldVisitor {
    meta_id: u64 = 0,
    fields: std.ArrayList(Field) = std.ArrayList(Field).empty,

    pub static fn init(meta_id: u64): FieldVisitor {
        return FieldVisitor{ meta_id: meta_id };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        const name_copy = unsafe { alloc.dupe(u8, f.name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }

        let val_copy = f.value;
        if ((val_copy.tag == .StrVal || val_copy.tag == .DebugVal) && val_copy.str_val.len > 0) {
            val_copy.str_val = unsafe { alloc.dupe(u8, val_copy.str_val) }?;
        }
        errdefer val_copy.deinit(alloc);

        _.fields.append(alloc, Field{
            name: FieldName.fromStr(name_copy),
            value: val_copy,
            metadata_id: MetaId.fromU64(_.meta_id),
        })?;
    }

    pub fn takeFields(*_): std.ArrayList(Field) {
        const out = _.fields;
        _.fields = std.ArrayList(Field).empty;
        return out;
    }
}

/// Visitor for `runtime.spawn` task spans (src/visitors.rs `TaskVisitor`).
pub struct TaskVisitor {
    field_visitor: FieldVisitor,
    location_visitor: LocationVisitor = LocationVisitor.init(),
    task_name: ([]u8)? = null,
    task_kind: ([]u8)? = null,
    task_id: u64? = null,

    pub static fn init(meta_id: u64): TaskVisitor {
        return TaskVisitor{ field_visitor: FieldVisitor.init(meta_id) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.field_visitor.deinit(alloc);
        _.location_visitor.deinit(alloc);
        if (n := _.task_name) { unsafe { alloc.free(n); } _.task_name = null; }
        if (k := _.task_kind) { unsafe { alloc.free(k); } _.task_kind = null; }
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        if (_.location_visitor.visit(alloc, f)?) return;
        if (strEq(f.name, TASK_NAME_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (old := _.task_name) unsafe { alloc.free(old); }
            _.task_name = unsafe { alloc.dupe(u8, f.value.str_val) }?;
        } else if (strEq(f.name, TASK_KIND_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (old := _.task_kind) unsafe { alloc.free(old); }
            _.task_kind = unsafe { alloc.dupe(u8, f.value.str_val) }?;
        } else if (strEq(f.name, TASK_ID_FIELD) && f.value.tag == .U64Val) {
            _.task_id = f.value.u64_val;
        }
        _.field_visitor.record(alloc, f)?;
    }

    pub fn isBlocking(): bool {
        if (k := _.task_kind) {
            return strEq(k, "blocking") || strEq(k, "BLOCKING");
        }
        return false;
    }
}

/// Parsed result produced by `ResourceVisitor`.
pub struct ResourceVisitorResult {
    concrete_type: []u8 = [],
    kind: ResourceKind = ResourceKind.fromKnown(.Timer),
    location: Location? = null,
    is_internal: bool = false,
    inherit_child_attrs: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.concrete_type.len > 0) { unsafe { alloc.free(_.concrete_type); } _.concrete_type = []; }
        _.kind.deinit(alloc);
        if (*loc := _.location) loc.deinit(alloc);
    }
}

/// Visitor for `runtime.resource` spans (src/visitors.rs `ResourceVisitor`).
pub struct ResourceVisitor {
    concrete_type: ([]u8)? = null,
    kind: ResourceKind? = null,
    location_visitor: LocationVisitor = LocationVisitor.init(),
    is_internal: bool = false,
    inherit_child_attrs: bool = false,

    pub static fn init(): ResourceVisitor {
        return ResourceVisitor{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ct := _.concrete_type) { unsafe { alloc.free(ct); } _.concrete_type = null; }
        if (*k := _.kind) k.deinit(alloc);
        _.location_visitor.deinit(alloc);
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        if (_.location_visitor.visit(alloc, f)?) return;
        if (strEq(f.name, RES_CONCRETE_TYPE_FIELD_NAME)) {
            if (f.value.tag == .StrVal || f.value.tag == .DebugVal) {
                if (old := _.concrete_type) unsafe { alloc.free(old); }
                _.concrete_type = unsafe { alloc.dupe(u8, f.value.str_val) }?;
            }
        } else if (strEq(f.name, RES_KIND_FIELD_NAME)) {
            if (f.value.tag == .StrVal || f.value.tag == .DebugVal) {
                if (*old := _.kind) old.deinit(alloc);
                if (strEq(f.value.str_val, RES_KIND_TIMER)) {
                    _.kind = ResourceKind.fromKnown(.Timer);
                } else {
                    _.kind = ResourceKind.fromOther(unsafe { alloc.dupe(u8, f.value.str_val) }?);
                }
            }
        } else if (strEq(f.name, RES_VIZ_FIELD_NAME) && f.value.tag == .BoolVal) {
            _.is_internal = f.value.bool_val;
        } else if (strEq(f.name, INHERIT_FIELD_NAME) && f.value.tag == .BoolVal) {
            _.inherit_child_attrs = f.value.bool_val;
        }
    }

    pub fn result(*_, alloc: std.mem.Allocator): ResourceVisitorResult?! {
        const ct = _.concrete_type orelse return null;
        const k = _.kind orelse ResourceKind.fromOther(unsafe { alloc.dupe(u8, "unknown") }?);
        _.concrete_type = null;
        _.kind = null;
        return ResourceVisitorResult{
            concrete_type: ct,
            kind: k,
            location: _.location_visitor.intoLocation(),
            is_internal: _.is_internal,
            inherit_child_attrs: _.inherit_child_attrs,
        };
    }
}

/// Visitor for `runtime.resource.async_op` spans.
pub struct AsyncOpVisitor {
    source: ([]u8)? = null,
    inherit_child_attrs: bool = false,

    pub static fn init(): AsyncOpVisitor { return AsyncOpVisitor{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.source) { unsafe { alloc.free(s); } _.source = null; }
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        if (strEq(f.name, ASYNC_OP_SOURCE_FIELD)) {
            if (f.value.tag == .StrVal || f.value.tag == .DebugVal) {
                if (old := _.source) unsafe { alloc.free(old); }
                _.source = unsafe { alloc.dupe(u8, f.value.str_val) }?;
            }
        } else if (strEq(f.name, INHERIT_FIELD_NAME) && f.value.tag == .BoolVal) {
            _.inherit_child_attrs = f.value.bool_val;
        }
    }

    pub fn takeSource(*_): ([]u8)? {
        const s = _.source;
        _.source = null;
        return s;
    }
}

/// Visitor for `runtime.waker` events.
pub struct WakerVisitor {
    task_id: u64? = null,
    op: WakeOp? = null,

    pub static fn init(): WakerVisitor { return WakerVisitor{}; }

    pub fn visit(*_, f: VisitField) {
        if (strEq(f.name, WAKER_TASK_ID_FIELD) && f.value.tag == .U64Val) {
            _.task_id = f.value.u64_val;
        } else if (strEq(f.name, WAKER_OP_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (strEq(f.value.str_val, "waker.wake")) {
                _.op = .Wake;
            } else if (strEq(f.value.str_val, "waker.wake_by_ref")) {
                _.op = .WakeByRef;
            } else if (strEq(f.value.str_val, "waker.clone")) {
                _.op = .Clone;
            } else if (strEq(f.value.str_val, "waker.drop")) {
                _.op = .Drop;
            }
        }
    }
}

/// Visitor for `runtime.resource.poll_op` events.
pub struct PollOpVisitor {
    op_name: ([]u8)? = null,
    is_ready: bool? = null,

    pub static fn init(): PollOpVisitor { return PollOpVisitor{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.op_name) { unsafe { alloc.free(n); } _.op_name = null; }
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        if (strEq(f.name, POLL_OP_NAME_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (old := _.op_name) unsafe { alloc.free(old); }
            _.op_name = unsafe { alloc.dupe(u8, f.value.str_val) }?;
        } else if (strEq(f.name, POLL_OP_IS_READY_FIELD) && f.value.tag == .BoolVal) {
            _.is_ready = f.value.bool_val;
        }
    }
}

/// Visitor for `runtime.resource.state_update` & `runtime.resource.async_op.state_update` events.
pub struct StateUpdateVisitor {
    meta_id: u64 = 0,
    op: UpdateOp? = null,
    unit: ([]u8)? = null,
    attr_name: ([]u8)? = null,
    attr_value: FieldValue? = null,
    inherit_child_attrs: bool = false,

    pub static fn init(meta_id: u64): StateUpdateVisitor {
        return StateUpdateVisitor{ meta_id: meta_id };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (u := _.unit) { unsafe { alloc.free(u); } _.unit = null; }
        if (n := _.attr_name) { unsafe { alloc.free(n); } _.attr_name = null; }
        if (*v := _.attr_value) { v.deinit(alloc); _.attr_value = null; }
    }

    pub fn visit(*_, alloc: std.mem.Allocator, f: VisitField): !void {
        if (strEq(f.name, STATE_UPDATE_OP_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (strEq(f.value.str_val, "add")) {
                _.op = .Add;
            } else if (strEq(f.value.str_val, "sub")) {
                _.op = .Sub;
            } else if (strEq(f.value.str_val, "override")) {
                _.op = .Override;
            }
        } else if (strEq(f.name, STATE_UPDATE_UNIT_FIELD) && (f.value.tag == .StrVal || f.value.tag == .DebugVal)) {
            if (old := _.unit) unsafe { alloc.free(old); }
            _.unit = unsafe { alloc.dupe(u8, f.value.str_val) }?;
        } else if (strEq(f.name, INHERIT_FIELD_NAME) && f.value.tag == .BoolVal) {
            _.inherit_child_attrs = f.value.bool_val;
        } else {
            if (old := _.attr_name) unsafe { alloc.free(old); }
            _.attr_name = unsafe { alloc.dupe(u8, f.name) }?;
            if (*old_v := _.attr_value) old_v.deinit(alloc);
            let v_copy = f.value;
            if ((v_copy.tag == .StrVal || v_copy.tag == .DebugVal) && v_copy.str_val.len > 0) {
                v_copy.str_val = unsafe { alloc.dupe(u8, v_copy.str_val) }?;
            }
            _.attr_value = v_copy;
        }
    }

    pub fn intoUpdate(*_): AttributeUpdate? {
        const name = _.attr_name orelse return null;
        const val = _.attr_value orelse return null;
        const out = AttributeUpdate{
            name: name,
            value: val,
            meta_id: _.meta_id,
            op: _.op,
            unit: _.unit,
            inherit_child_attrs: _.inherit_child_attrs,
        };
        _.attr_name = null;
        _.attr_value = null;
        _.unit = null;
        return out;
    }
}
