// Grand Central Dispatch C ABI types, QoS classes, WorkItem, and DispatchSource abstractions (mirrors dispatch::ffi).
const std = @import("std");

pub const dispatch_time_t = u64;
pub const dispatch_once_t = isize;
pub const dispatch_function_t = *const fn (*anyopaque) callconv(.c) void;

pub const dispatch_object_t = opaque {};
pub const dispatch_queue_t = opaque {};
pub const dispatch_queue_attr_t = opaque {};
pub const dispatch_group_t = opaque {};
pub const dispatch_semaphore_t = opaque {};
pub const dispatch_source_t = opaque {};

pub const QOS_CLASS_USER_INTERACTIVE: u32 = 0x21;
pub const QOS_CLASS_USER_INITIATED: u32 = 0x19;
pub const QOS_CLASS_DEFAULT: u32 = 0x15;
pub const QOS_CLASS_UTILITY: u32 = 0x11;
pub const QOS_CLASS_BACKGROUND: u32 = 0x09;
pub const QOS_CLASS_UNSPECIFIED: u32 = 0x00;

pub const QosClass = enum(u32) {
    user_interactive = QOS_CLASS_USER_INTERACTIVE,
    user_initiated = QOS_CLASS_USER_INITIATED,
    default = QOS_CLASS_DEFAULT,
    utility = QOS_CLASS_UTILITY,
    background = QOS_CLASS_BACKGROUND,
    unspecified = QOS_CLASS_UNSPECIFIED,

    pub fn rawValue(): u32 {
        return @intFromEnum(_);
    }

    pub fn relativePriority(): i32 {
        return switch (_) {
            .user_interactive => 0,
            .user_initiated => -2,
            .default => -4,
            .utility => -8,
            .background => -15,
            .unspecified => -15,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .user_interactive => "user-interactive",
            .user_initiated => "user-initiated",
            .default => "default",
            .utility => "utility",
            .background => "background",
            .unspecified => "unspecified",
        };
    }
};

pub const WorkItemFlags = struct {
    pub bits: u32,

    pub const NONE: WorkItemFlags = WorkItemFlags{ .bits = 0 };
    pub const BARRIER: WorkItemFlags = WorkItemFlags{ .bits = 1 << 0 };
    pub const DETACHED: WorkItemFlags = WorkItemFlags{ .bits = 1 << 1 };
    pub const ASSIGN_CURRENT_CONTEXT: WorkItemFlags = WorkItemFlags{ .bits = 1 << 2 };
    pub const NO_QOS_CLASS: WorkItemFlags = WorkItemFlags{ .bits = 1 << 3 };
    pub const INHERIT_QOS_CLASS: WorkItemFlags = WorkItemFlags{ .bits = 1 << 4 };
    pub const ENFORCE_QOS_CLASS: WorkItemFlags = WorkItemFlags{ .bits = 1 << 5 };

    pub fn contains(other: WorkItemFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn unionWith(other: WorkItemFlags): WorkItemFlags {
        return WorkItemFlags{ .bits = _.bits | other.bits };
    }
};

pub const WorkItemState = enum(u8) {
    pending = 0,
    running = 1,
    completed = 2,
    cancelled = 3,
};

pub struct DispatchWorkItem {
    pub qos: QosClass,
    pub flags: WorkItemFlags,
    pub state: std.atomic.Value(u8),
    pub ctx_ptr: *anyopaque,
    pub invoke: *const fn (*anyopaque) void,

    pub static fn init(
        qos: QosClass,
        flags: WorkItemFlags,
        ctx_ptr: *anyopaque,
        invoke: *const fn (*anyopaque) void,
    ): DispatchWorkItem {
        return DispatchWorkItem{
            .qos = qos,
            .flags = flags,
            .state = std.atomic.Value(u8).init(@intFromEnum(WorkItemState.pending)),
            .ctx_ptr = ctx_ptr,
            .invoke = invoke,
        };
    }

    pub fn isCancelled(): bool {
        return _.state.load(.acquire) == @intFromEnum(WorkItemState.cancelled);
    }

    pub fn isCompleted(): bool {
        return _.state.load(.acquire) == @intFromEnum(WorkItemState.completed);
    }

    pub fn cancel(*_): bool {
        const prev = _.state.cmpxchgStrong(
            @intFromEnum(WorkItemState.pending),
            @intFromEnum(WorkItemState.cancelled),
            .acq_rel,
            .acquire,
        );
        return prev == null;
    }

    pub fn perform(*_): bool {
        const prev = _.state.cmpxchgStrong(
            @intFromEnum(WorkItemState.pending),
            @intFromEnum(WorkItemState.running),
            .acq_rel,
            .acquire,
        );
        if (prev != null) return false;
        _.invoke(_.ctx_ptr);
        _.state.store(@intFromEnum(WorkItemState.completed), .release);
        return true;
    }
}

pub const SourceKind = enum {
    timer,
    read,
    write,
    signal,
    user_data_add,
    user_data_or,
};

pub struct DispatchSource {
    pub kind: SourceKind,
    pub handle: usize,
    pub mask: usize,
    pub data: std.atomic.Value(usize),
    pub active: bool,
    pub cancelled: bool,

    pub static fn init(kind: SourceKind, handle: usize, mask: usize): DispatchSource {
        return DispatchSource{
            .kind = kind,
            .handle = handle,
            .mask = mask,
            .data = std.atomic.Value(usize).init(0),
            .active = false,
            .cancelled = false,
        };
    }

    pub fn activate(*_) {
        if (!_.cancelled) _.active = true;
    }

    pub fn suspendSource(*_) {
        _.active = false;
    }

    pub fn cancel(*_) {
        _.cancelled = true;
        _.active = false;
    }

    pub fn mergeData(*_, value: usize) {
        if (_.kind == .user_data_or) {
            * = _.data.rmw(.Or, value, .acq_rel);
        } else {
            * = _.data.fetchAdd(value, .acq_rel);
        }
    }

    pub fn consumeData(*_): usize {
        return _.data.swap(0, .acq_rel);
    }

    pub fn isCancelled(): bool {
        return _.cancelled;
    }
}
