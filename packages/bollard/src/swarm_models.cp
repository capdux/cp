// Swarm, Service, Node, Task, Secret, Plugin, and Prune response models & JSON parsers.
// Mirrors the Swarm/Plugin/Prune models re-exported by `crates.io/bollard@0.22.0`.

const std = @import("std");
import { extractJsonStringFieldAlloc } from "./context.cp";
import { extractJsonIntField, extractJsonBoolField } from "./models.cp";

/// Swarm join tokens returned inside `GET /swarm`.
pub struct SwarmJoinTokens {
    pub worker: ([]u8)? = null,
    pub manager: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !SwarmJoinTokens {
        return SwarmJoinTokens {
            worker: try extractJsonStringFieldAlloc(alloc, json_text, "Worker"),
            manager: try extractJsonStringFieldAlloc(alloc, json_text, "Manager"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.worker) unsafe { alloc.free(v); }
        if (v := _.manager) unsafe { alloc.free(v); }
        _.worker = null;
        _.manager = null;
    }
}

/// Swarm cluster resource model returned by `GET /swarm`.
pub struct SwarmModel {
    pub id: ([]u8)? = null,
    pub version_index: i64 = 0,
    pub created_at: ([]u8)? = null,
    pub updated_at: ([]u8)? = null,
    pub join_tokens: SwarmJoinTokens = SwarmJoinTokens {},
    pub root_rotation_in_progress: bool = false,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !SwarmModel {
        return SwarmModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            version_index: extractJsonIntField(json_text, "Index") orelse 0,
            created_at: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedAt"),
            updated_at: try extractJsonStringFieldAlloc(alloc, json_text, "UpdatedAt"),
            join_tokens: try SwarmJoinTokens.parseJson(alloc, json_text),
            root_rotation_in_progress: extractJsonBoolField(json_text, "RootRotationInProgress") orelse false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created_at) unsafe { alloc.free(v); }
        if (v := _.updated_at) unsafe { alloc.free(v); }
        _.join_tokens.deinit(alloc);
    }
}

/// Swarm service resource model returned by `GET /services/{id}`.
pub struct ServiceModel {
    pub id: ([]u8)? = null,
    pub version_index: i64 = 0,
    pub created_at: ([]u8)? = null,
    pub updated_at: ([]u8)? = null,
    pub name: ([]u8)? = null,
    pub image: ([]u8)? = null,
    pub replicas: i64 = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ServiceModel {
        return ServiceModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            version_index: extractJsonIntField(json_text, "Index") orelse 0,
            created_at: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedAt"),
            updated_at: try extractJsonStringFieldAlloc(alloc, json_text, "UpdatedAt"),
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
            image: try extractJsonStringFieldAlloc(alloc, json_text, "Image"),
            replicas: extractJsonIntField(json_text, "Replicas") orelse 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created_at) unsafe { alloc.free(v); }
        if (v := _.updated_at) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.image) unsafe { alloc.free(v); }
    }
}

/// Swarm node resource model returned by `GET /nodes/{id}`.
pub struct NodeModel {
    pub id: ([]u8)? = null,
    pub version_index: i64 = 0,
    pub created_at: ([]u8)? = null,
    pub updated_at: ([]u8)? = null,
    pub hostname: ([]u8)? = null,
    pub role: ([]u8)? = null,
    pub availability: ([]u8)? = null,
    pub status_state: ([]u8)? = null,
    pub addr: ([]u8)? = null,
    pub is_leader: bool = false,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !NodeModel {
        return NodeModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            version_index: extractJsonIntField(json_text, "Index") orelse 0,
            created_at: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedAt"),
            updated_at: try extractJsonStringFieldAlloc(alloc, json_text, "UpdatedAt"),
            hostname: try extractJsonStringFieldAlloc(alloc, json_text, "Hostname"),
            role: try extractJsonStringFieldAlloc(alloc, json_text, "Role"),
            availability: try extractJsonStringFieldAlloc(alloc, json_text, "Availability"),
            status_state: try extractJsonStringFieldAlloc(alloc, json_text, "State"),
            addr: try extractJsonStringFieldAlloc(alloc, json_text, "Addr"),
            is_leader: extractJsonBoolField(json_text, "Leader") orelse false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created_at) unsafe { alloc.free(v); }
        if (v := _.updated_at) unsafe { alloc.free(v); }
        if (v := _.hostname) unsafe { alloc.free(v); }
        if (v := _.role) unsafe { alloc.free(v); }
        if (v := _.availability) unsafe { alloc.free(v); }
        if (v := _.status_state) unsafe { alloc.free(v); }
        if (v := _.addr) unsafe { alloc.free(v); }
    }
}

/// Swarm task lifecycle state enum.
pub enum TaskState: u8 {
    New,
    Allocated,
    Pending,
    Assigned,
    Accepted,
    Preparing,
    Ready,
    Starting,
    Running,
    Complete,
    Shutdown,
    Failed,
    Rejected,
    Remove,
    Orphaned,
    Unknown,

    pub static fn parse(s: []const u8): TaskState {
        if (std.mem.eql(u8, s, "new")) return TaskState.New;
        if (std.mem.eql(u8, s, "allocated")) return TaskState.Allocated;
        if (std.mem.eql(u8, s, "pending")) return TaskState.Pending;
        if (std.mem.eql(u8, s, "assigned")) return TaskState.Assigned;
        if (std.mem.eql(u8, s, "accepted")) return TaskState.Accepted;
        if (std.mem.eql(u8, s, "preparing")) return TaskState.Preparing;
        if (std.mem.eql(u8, s, "ready")) return TaskState.Ready;
        if (std.mem.eql(u8, s, "starting")) return TaskState.Starting;
        if (std.mem.eql(u8, s, "running")) return TaskState.Running;
        if (std.mem.eql(u8, s, "complete")) return TaskState.Complete;
        if (std.mem.eql(u8, s, "shutdown")) return TaskState.Shutdown;
        if (std.mem.eql(u8, s, "failed")) return TaskState.Failed;
        if (std.mem.eql(u8, s, "rejected")) return TaskState.Rejected;
        if (std.mem.eql(u8, s, "remove")) return TaskState.Remove;
        if (std.mem.eql(u8, s, "orphaned")) return TaskState.Orphaned;
        return TaskState.Unknown;
    }

    pub fn isTerminal(): bool {
        return _ == TaskState.Complete ||
            _ == TaskState.Shutdown ||
            _ == TaskState.Failed ||
            _ == TaskState.Rejected ||
            _ == TaskState.Remove ||
            _ == TaskState.Orphaned;
    }
}

/// Swarm task resource model returned by `GET /tasks/{id}`.
pub struct TaskModel {
    pub id: ([]u8)? = null,
    pub version_index: i64 = 0,
    pub service_id: ([]u8)? = null,
    pub node_id: ([]u8)? = null,
    pub slot: i64 = 0,
    pub state: TaskState = TaskState.Unknown,
    pub desired_state: TaskState = TaskState.Unknown,
    pub container_id: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !TaskModel {
        let model = TaskModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            version_index: extractJsonIntField(json_text, "Index") orelse 0,
            service_id: try extractJsonStringFieldAlloc(alloc, json_text, "ServiceID"),
            node_id: try extractJsonStringFieldAlloc(alloc, json_text, "NodeID"),
            slot: extractJsonIntField(json_text, "Slot") orelse 0,
            container_id: try extractJsonStringFieldAlloc(alloc, json_text, "ContainerID"),
        };
        if (st := try extractJsonStringFieldAlloc(alloc, json_text, "State")) {
            defer { unsafe { alloc.free(st); } }
            model.state = TaskState.parse(st);
        }
        if (ds := try extractJsonStringFieldAlloc(alloc, json_text, "DesiredState")) {
            defer { unsafe { alloc.free(ds); } }
            model.desired_state = TaskState.parse(ds);
        }
        return model;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.service_id) unsafe { alloc.free(v); }
        if (v := _.node_id) unsafe { alloc.free(v); }
        if (v := _.container_id) unsafe { alloc.free(v); }
    }
}

/// Swarm secret resource model returned by `GET /secrets/{id}`.
pub struct SecretModel {
    pub id: ([]u8)? = null,
    pub version_index: i64 = 0,
    pub created_at: ([]u8)? = null,
    pub updated_at: ([]u8)? = null,
    pub name: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !SecretModel {
        return SecretModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            version_index: extractJsonIntField(json_text, "Index") orelse 0,
            created_at: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedAt"),
            updated_at: try extractJsonStringFieldAlloc(alloc, json_text, "UpdatedAt"),
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created_at) unsafe { alloc.free(v); }
        if (v := _.updated_at) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
    }
}

/// Docker plugin resource model returned by `GET /plugins/{name}/json`.
pub struct PluginModel {
    pub id: ([]u8)? = null,
    pub name: ([]u8)? = null,
    pub enabled: bool = false,
    pub plugin_reference: ([]u8)? = null,
    pub description: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !PluginModel {
        return PluginModel {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
            enabled: extractJsonBoolField(json_text, "Enabled") orelse false,
            plugin_reference: try extractJsonStringFieldAlloc(alloc, json_text, "PluginReference"),
            description: try extractJsonStringFieldAlloc(alloc, json_text, "Description"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.plugin_reference) unsafe { alloc.free(v); }
        if (v := _.description) unsafe { alloc.free(v); }
    }
}

/// Reclaimed space summary returned by container/image/volume/build prune endpoints.
pub struct SpaceReclaimedResponse {
    pub space_reclaimed: i64 = 0,

    pub static fn parseJson(json_text: []const u8): SpaceReclaimedResponse {
        return SpaceReclaimedResponse {
            space_reclaimed: extractJsonIntField(json_text, "SpaceReclaimed") orelse 0,
        };
    }
}

/// Image search item returned by `GET /images/search`.
pub struct ImageSearchResponseItem {
    pub name: ([]u8)? = null,
    pub description: ([]u8)? = null,
    pub is_official: bool = false,
    pub is_automated: bool = false,
    pub star_count: i64 = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ImageSearchResponseItem {
        return ImageSearchResponseItem {
            name: try extractJsonStringFieldAlloc(alloc, json_text, "name"),
            description: try extractJsonStringFieldAlloc(alloc, json_text, "description"),
            is_official: extractJsonBoolField(json_text, "is_official") orelse false,
            is_automated: extractJsonBoolField(json_text, "is_automated") orelse false,
            star_count: extractJsonIntField(json_text, "star_count") orelse 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.description) unsafe { alloc.free(v); }
    }
}
