// Docker Engine API response models and JSON field parsers.
// Mirrors the core response types re-exported by `crates.io/bollard@0.22.0/src/lib.rs` (bollard-stubs models).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { extractJsonStringFieldAlloc } from "./context.cp";
import { StringPair } from "./docker_types.cp";

/// Extract an integer JSON field value by key name (e.g., `"StatusCode":0`).
pub fn extractJsonIntField(json_text: []const u8, field_name: []const u8): i64? {
    let i: usize = 0;
    while (i + field_name.len + 3 < json_text.len) {
        if (json_text[i] == '"' &&
            std.mem.eql(u8, json_text[i + 1 .. i + 1 + field_name.len], field_name) &&
            json_text[i + 1 + field_name.len] == '"')
        {
            let p = i + 2 + field_name.len;
            while (p < json_text.len && isWs(json_text[p])) p += 1;
            if (p < json_text.len && json_text[p] == ':') {
                p += 1;
                while (p < json_text.len && isWs(json_text[p])) p += 1;
                const start = p;
                if (p < json_text.len && json_text[p] == '-') p += 1;
                while (p < json_text.len && json_text[p] >= '0' && json_text[p] <= '9') p += 1;
                if (p > start) {
                    return std.fmt.parseInt(i64, json_text[start..p], 10) catch null;
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Extract a boolean JSON field value by key name (e.g., `"Running":true`).
pub fn extractJsonBoolField(json_text: []const u8, field_name: []const u8): bool? {
    let i: usize = 0;
    while (i + field_name.len + 3 < json_text.len) {
        if (json_text[i] == '"' &&
            std.mem.eql(u8, json_text[i + 1 .. i + 1 + field_name.len], field_name) &&
            json_text[i + 1 + field_name.len] == '"')
        {
            let p = i + 2 + field_name.len;
            while (p < json_text.len && isWs(json_text[p])) p += 1;
            if (p < json_text.len && json_text[p] == ':') {
                p += 1;
                while (p < json_text.len && isWs(json_text[p])) p += 1;
                if (std.mem.startsWith(u8, json_text[p..], "true")) return true;
                if (std.mem.startsWith(u8, json_text[p..], "false")) return false;
            }
        }
        i += 1;
    }
    return null;
}

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/// Response returned by `POST /containers/create`.
pub struct ContainerCreateResponse {
    pub id: []u8,
    pub warnings: ManagedVec<[]u8>,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerCreateResponse {
        const id = (try extractJsonStringFieldAlloc(alloc, json_text, "Id")) orelse try unsafe { alloc.dupe(u8, "") };
        return ContainerCreateResponse {
            id: id,
            warnings: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        let i: usize = 0;
        while (i < _.warnings.items.len) {
            unsafe { alloc.free(_.warnings.items[i]); }
            i += 1;
        }
        _.warnings.deinit();
    }
}

/// Container runtime status enum.
pub enum ContainerStateStatus: u8 {
    Empty,
    Created,
    Running,
    Paused,
    Restarting,
    Removing,
    Exited,
    Dead,

    pub static fn parse(s: []const u8): ContainerStateStatus {
        if (std.mem.eql(u8, s, "created")) return ContainerStateStatus.Created;
        if (std.mem.eql(u8, s, "running")) return ContainerStateStatus.Running;
        if (std.mem.eql(u8, s, "paused")) return ContainerStateStatus.Paused;
        if (std.mem.eql(u8, s, "restarting")) return ContainerStateStatus.Restarting;
        if (std.mem.eql(u8, s, "removing")) return ContainerStateStatus.Removing;
        if (std.mem.eql(u8, s, "exited")) return ContainerStateStatus.Exited;
        if (std.mem.eql(u8, s, "dead")) return ContainerStateStatus.Dead;
        return ContainerStateStatus.Empty;
    }

    pub fn asStr(): []const u8 {
        if (_ == ContainerStateStatus.Created) return "created";
        if (_ == ContainerStateStatus.Running) return "running";
        if (_ == ContainerStateStatus.Paused) return "paused";
        if (_ == ContainerStateStatus.Restarting) return "restarting";
        if (_ == ContainerStateStatus.Removing) return "removing";
        if (_ == ContainerStateStatus.Exited) return "exited";
        if (_ == ContainerStateStatus.Dead) return "dead";
        return "";
    }
}

/// Container state block inside `GET /containers/{id}/json`.
pub struct ContainerState {
    pub status: ContainerStateStatus = ContainerStateStatus.Empty,
    pub running: bool = false,
    pub paused: bool = false,
    pub restarting: bool = false,
    pub oom_killed: bool = false,
    pub dead: bool = false,
    pub pid: i64 = 0,
    pub exit_code: i64 = 0,
    pub error_msg: ([]u8)? = null,
    pub started_at: ([]u8)? = null,
    pub finished_at: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerState {
        let st = ContainerState {};
        if (s := try extractJsonStringFieldAlloc(alloc, json_text, "Status")) {
            defer { unsafe { alloc.free(s); } }
            st.status = ContainerStateStatus.parse(s);
        }
        st.running = extractJsonBoolField(json_text, "Running") orelse false;
        st.paused = extractJsonBoolField(json_text, "Paused") orelse false;
        st.restarting = extractJsonBoolField(json_text, "Restarting") orelse false;
        st.oom_killed = extractJsonBoolField(json_text, "OOMKilled") orelse false;
        st.dead = extractJsonBoolField(json_text, "Dead") orelse false;
        st.pid = extractJsonIntField(json_text, "Pid") orelse 0;
        st.exit_code = extractJsonIntField(json_text, "ExitCode") orelse 0;
        st.error_msg = try extractJsonStringFieldAlloc(alloc, json_text, "Error");
        st.started_at = try extractJsonStringFieldAlloc(alloc, json_text, "StartedAt");
        st.finished_at = try extractJsonStringFieldAlloc(alloc, json_text, "FinishedAt");
        return st;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (e := _.error_msg) unsafe { alloc.free(e); }
        if (s := _.started_at) unsafe { alloc.free(s); }
        if (f := _.finished_at) unsafe { alloc.free(f); }
        _.error_msg = null;
        _.started_at = null;
        _.finished_at = null;
    }
}

/// Response returned by `GET /containers/{id}/json`.
pub struct ContainerInspectResponse {
    pub id: ([]u8)? = null,
    pub created: ([]u8)? = null,
    pub path: ([]u8)? = null,
    pub image: ([]u8)? = null,
    pub name: ([]u8)? = null,
    pub restart_count: i64 = 0,
    pub driver: ([]u8)? = null,
    pub platform: ([]u8)? = null,
    pub state: ContainerState = ContainerState {},

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerInspectResponse {
        let resp = ContainerInspectResponse {};
        resp.id = try extractJsonStringFieldAlloc(alloc, json_text, "Id");
        resp.created = try extractJsonStringFieldAlloc(alloc, json_text, "Created");
        resp.path = try extractJsonStringFieldAlloc(alloc, json_text, "Path");
        resp.image = try extractJsonStringFieldAlloc(alloc, json_text, "Image");
        resp.name = try extractJsonStringFieldAlloc(alloc, json_text, "Name");
        resp.restart_count = extractJsonIntField(json_text, "RestartCount") orelse 0;
        resp.driver = try extractJsonStringFieldAlloc(alloc, json_text, "Driver");
        resp.platform = try extractJsonStringFieldAlloc(alloc, json_text, "Platform");
        resp.state = try ContainerState.parseJson(alloc, json_text);
        return resp;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created) unsafe { alloc.free(v); }
        if (v := _.path) unsafe { alloc.free(v); }
        if (v := _.image) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.driver) unsafe { alloc.free(v); }
        if (v := _.platform) unsafe { alloc.free(v); }
        _.state.deinit(alloc);
    }
}

/// Response returned by `POST /containers/{id}/wait`.
pub struct ContainerWaitResponse {
    pub status_code: i64 = 0,
    pub error_message: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerWaitResponse {
        return ContainerWaitResponse {
            status_code: extractJsonIntField(json_text, "StatusCode") orelse 0,
            error_message: try extractJsonStringFieldAlloc(alloc, json_text, "Message"),
        };
    }

    pub fn isZeroExit(): bool {
        return _.status_code == 0 && _.error_message == null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (m := _.error_message) unsafe { alloc.free(m); }
        _.error_message = null;
    }
}

/// Container filesystem change kind (`GET /containers/{id}/changes`).
pub enum FilesystemChangeKind: u8 {
    Modified = 0,
    Added = 1,
    Deleted = 2,
}

/// Entry returned by `GET /containers/{id}/changes`.
pub struct FilesystemChange {
    pub path: []const u8,
    pub kind: FilesystemChangeKind,
}

/// Response returned by `GET /version`.
pub struct SystemVersion {
    pub version: ([]u8)? = null,
    pub api_version: ([]u8)? = null,
    pub min_api_version: ([]u8)? = null,
    pub git_commit: ([]u8)? = null,
    pub go_version: ([]u8)? = null,
    pub os: ([]u8)? = null,
    pub arch: ([]u8)? = null,
    pub kernel_version: ([]u8)? = null,
    pub experimental: bool = false,
    pub build_time: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !SystemVersion {
        return SystemVersion {
            version: try extractJsonStringFieldAlloc(alloc, json_text, "Version"),
            api_version: try extractJsonStringFieldAlloc(alloc, json_text, "ApiVersion"),
            min_api_version: try extractJsonStringFieldAlloc(alloc, json_text, "MinAPIVersion"),
            git_commit: try extractJsonStringFieldAlloc(alloc, json_text, "GitCommit"),
            go_version: try extractJsonStringFieldAlloc(alloc, json_text, "GoVersion"),
            os: try extractJsonStringFieldAlloc(alloc, json_text, "Os"),
            arch: try extractJsonStringFieldAlloc(alloc, json_text, "Arch"),
            kernel_version: try extractJsonStringFieldAlloc(alloc, json_text, "KernelVersion"),
            experimental: extractJsonBoolField(json_text, "Experimental") orelse false,
            build_time: try extractJsonStringFieldAlloc(alloc, json_text, "BuildTime"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.version) unsafe { alloc.free(v); }
        if (v := _.api_version) unsafe { alloc.free(v); }
        if (v := _.min_api_version) unsafe { alloc.free(v); }
        if (v := _.git_commit) unsafe { alloc.free(v); }
        if (v := _.go_version) unsafe { alloc.free(v); }
        if (v := _.os) unsafe { alloc.free(v); }
        if (v := _.arch) unsafe { alloc.free(v); }
        if (v := _.kernel_version) unsafe { alloc.free(v); }
        if (v := _.build_time) unsafe { alloc.free(v); }
    }
}

/// Response returned by `GET /info`.
pub struct SystemInfo {
    pub id: ([]u8)? = null,
    pub containers: i64 = 0,
    pub containers_running: i64 = 0,
    pub containers_paused: i64 = 0,
    pub containers_stopped: i64 = 0,
    pub images: i64 = 0,
    pub driver: ([]u8)? = null,
    pub mem_total: i64 = 0,
    pub ncpu: i64 = 0,
    pub operating_system: ([]u8)? = null,
    pub os_type: ([]u8)? = null,
    pub architecture: ([]u8)? = null,
    pub server_version: ([]u8)? = null,
    pub name: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !SystemInfo {
        return SystemInfo {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            containers: extractJsonIntField(json_text, "Containers") orelse 0,
            containers_running: extractJsonIntField(json_text, "ContainersRunning") orelse 0,
            containers_paused: extractJsonIntField(json_text, "ContainersPaused") orelse 0,
            containers_stopped: extractJsonIntField(json_text, "ContainersStopped") orelse 0,
            images: extractJsonIntField(json_text, "Images") orelse 0,
            driver: try extractJsonStringFieldAlloc(alloc, json_text, "Driver"),
            mem_total: extractJsonIntField(json_text, "MemTotal") orelse 0,
            ncpu: extractJsonIntField(json_text, "NCPU") orelse 0,
            operating_system: try extractJsonStringFieldAlloc(alloc, json_text, "OperatingSystem"),
            os_type: try extractJsonStringFieldAlloc(alloc, json_text, "OSType"),
            architecture: try extractJsonStringFieldAlloc(alloc, json_text, "Architecture"),
            server_version: try extractJsonStringFieldAlloc(alloc, json_text, "ServerVersion"),
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.driver) unsafe { alloc.free(v); }
        if (v := _.operating_system) unsafe { alloc.free(v); }
        if (v := _.os_type) unsafe { alloc.free(v); }
        if (v := _.architecture) unsafe { alloc.free(v); }
        if (v := _.server_version) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
    }
}

/// Progress item streamed by `POST /build` (`BuildInfo`).
pub struct BuildInfo {
    pub id: ([]u8)? = null,
    pub stream: ([]u8)? = null,
    pub error_msg: ([]u8)? = null,
    pub status: ([]u8)? = null,
    pub progress: ([]u8)? = null,
    pub aux_id: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !BuildInfo {
        return BuildInfo {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "id"),
            stream: try extractJsonStringFieldAlloc(alloc, json_text, "stream"),
            error_msg: try extractJsonStringFieldAlloc(alloc, json_text, "error"),
            status: try extractJsonStringFieldAlloc(alloc, json_text, "status"),
            progress: try extractJsonStringFieldAlloc(alloc, json_text, "progress"),
            aux_id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
        };
    }

    pub fn hasError(): bool {
        if (e := _.error_msg) return e.len > 0;
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.stream) unsafe { alloc.free(v); }
        if (v := _.error_msg) unsafe { alloc.free(v); }
        if (v := _.status) unsafe { alloc.free(v); }
        if (v := _.progress) unsafe { alloc.free(v); }
        if (v := _.aux_id) unsafe { alloc.free(v); }
    }
}

/// Progress item streamed by `POST /images/create` (`CreateImageInfo`).
pub struct CreateImageInfo {
    pub id: ([]u8)? = null,
    pub status: ([]u8)? = null,
    pub progress: ([]u8)? = null,
    pub error_msg: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !CreateImageInfo {
        return CreateImageInfo {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "id"),
            status: try extractJsonStringFieldAlloc(alloc, json_text, "status"),
            progress: try extractJsonStringFieldAlloc(alloc, json_text, "progress"),
            error_msg: try extractJsonStringFieldAlloc(alloc, json_text, "error"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.status) unsafe { alloc.free(v); }
        if (v := _.progress) unsafe { alloc.free(v); }
        if (v := _.error_msg) unsafe { alloc.free(v); }
    }
}

/// Progress item streamed by `POST /images/{name}/push` (`PushImageInfo`).
pub struct PushImageInfo {
    pub id: ([]u8)? = null,
    pub status: ([]u8)? = null,
    pub progress: ([]u8)? = null,
    pub error_msg: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !PushImageInfo {
        return PushImageInfo {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "id"),
            status: try extractJsonStringFieldAlloc(alloc, json_text, "status"),
            progress: try extractJsonStringFieldAlloc(alloc, json_text, "progress"),
            error_msg: try extractJsonStringFieldAlloc(alloc, json_text, "error"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.status) unsafe { alloc.free(v); }
        if (v := _.progress) unsafe { alloc.free(v); }
        if (v := _.error_msg) unsafe { alloc.free(v); }
    }
}

/// Response returned by `GET /exec/{id}/json`.
pub struct ExecInspectResponse {
    pub can_remove: bool = false,
    pub detach_keys: ([]u8)? = null,
    pub id: ([]u8)? = null,
    pub running: bool = false,
    pub exit_code: i64? = null,
    pub open_stdin: bool = false,
    pub open_stderr: bool = false,
    pub open_stdout: bool = false,
    pub container_id: ([]u8)? = null,
    pub pid: i64 = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ExecInspectResponse {
        return ExecInspectResponse {
            can_remove: extractJsonBoolField(json_text, "CanRemove") orelse false,
            detach_keys: try extractJsonStringFieldAlloc(alloc, json_text, "DetachKeys"),
            id: try extractJsonStringFieldAlloc(alloc, json_text, "ID"),
            running: extractJsonBoolField(json_text, "Running") orelse false,
            exit_code: extractJsonIntField(json_text, "ExitCode"),
            open_stdin: extractJsonBoolField(json_text, "OpenStdin") orelse false,
            open_stderr: extractJsonBoolField(json_text, "OpenStderr") orelse false,
            open_stdout: extractJsonBoolField(json_text, "OpenStdout") orelse false,
            container_id: try extractJsonStringFieldAlloc(alloc, json_text, "ContainerID"),
            pid: extractJsonIntField(json_text, "Pid") orelse 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.detach_keys) unsafe { alloc.free(v); }
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.container_id) unsafe { alloc.free(v); }
    }
}

/// Response returned by `GET /images/{name}/json`.
pub struct ImageInspect {
    pub id: ([]u8)? = null,
    pub parent: ([]u8)? = null,
    pub comment: ([]u8)? = null,
    pub created: ([]u8)? = null,
    pub docker_version: ([]u8)? = null,
    pub author: ([]u8)? = null,
    pub architecture: ([]u8)? = null,
    pub os: ([]u8)? = null,
    pub size: i64 = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ImageInspect {
        return ImageInspect {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            parent: try extractJsonStringFieldAlloc(alloc, json_text, "Parent"),
            comment: try extractJsonStringFieldAlloc(alloc, json_text, "Comment"),
            created: try extractJsonStringFieldAlloc(alloc, json_text, "Created"),
            docker_version: try extractJsonStringFieldAlloc(alloc, json_text, "DockerVersion"),
            author: try extractJsonStringFieldAlloc(alloc, json_text, "Author"),
            architecture: try extractJsonStringFieldAlloc(alloc, json_text, "Architecture"),
            os: try extractJsonStringFieldAlloc(alloc, json_text, "Os"),
            size: extractJsonIntField(json_text, "Size") orelse 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.parent) unsafe { alloc.free(v); }
        if (v := _.comment) unsafe { alloc.free(v); }
        if (v := _.created) unsafe { alloc.free(v); }
        if (v := _.docker_version) unsafe { alloc.free(v); }
        if (v := _.author) unsafe { alloc.free(v); }
        if (v := _.architecture) unsafe { alloc.free(v); }
        if (v := _.os) unsafe { alloc.free(v); }
    }
}

/// Event message streamed by `GET /events`.
pub struct EventMessage {
    pub event_type: ([]u8)? = null,
    pub action: ([]u8)? = null,
    pub status: ([]u8)? = null,
    pub id: ([]u8)? = null,
    pub from: ([]u8)? = null,
    pub scope: ([]u8)? = null,
    pub time: i64 = 0,
    pub time_nano: i64 = 0,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !EventMessage {
        return EventMessage {
            event_type: try extractJsonStringFieldAlloc(alloc, json_text, "Type"),
            action: try extractJsonStringFieldAlloc(alloc, json_text, "Action"),
            status: try extractJsonStringFieldAlloc(alloc, json_text, "status"),
            id: try extractJsonStringFieldAlloc(alloc, json_text, "id"),
            from: try extractJsonStringFieldAlloc(alloc, json_text, "from"),
            scope: try extractJsonStringFieldAlloc(alloc, json_text, "scope"),
            time: extractJsonIntField(json_text, "time") orelse 0,
            time_nano: extractJsonIntField(json_text, "timeNano") orelse 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.event_type) unsafe { alloc.free(v); }
        if (v := _.action) unsafe { alloc.free(v); }
        if (v := _.status) unsafe { alloc.free(v); }
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.from) unsafe { alloc.free(v); }
        if (v := _.scope) unsafe { alloc.free(v); }
    }
}

/// Network resource model returned by `GET /networks/{id}`.
pub struct NetworkModel {
    pub name: ([]u8)? = null,
    pub id: ([]u8)? = null,
    pub created: ([]u8)? = null,
    pub scope: ([]u8)? = null,
    pub driver: ([]u8)? = null,
    pub enable_ipv6: bool = false,
    pub internal: bool = false,
    pub attachable: bool = false,
    pub ingress: bool = false,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !NetworkModel {
        return NetworkModel {
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            created: try extractJsonStringFieldAlloc(alloc, json_text, "Created"),
            scope: try extractJsonStringFieldAlloc(alloc, json_text, "Scope"),
            driver: try extractJsonStringFieldAlloc(alloc, json_text, "Driver"),
            enable_ipv6: extractJsonBoolField(json_text, "EnableIPv6") orelse false,
            internal: extractJsonBoolField(json_text, "Internal") orelse false,
            attachable: extractJsonBoolField(json_text, "Attachable") orelse false,
            ingress: extractJsonBoolField(json_text, "Ingress") orelse false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created) unsafe { alloc.free(v); }
        if (v := _.scope) unsafe { alloc.free(v); }
        if (v := _.driver) unsafe { alloc.free(v); }
    }
}

/// Volume resource model returned by `GET /volumes/{name}`.
pub struct VolumeModel {
    pub name: ([]u8)? = null,
    pub driver: ([]u8)? = null,
    pub mountpoint: ([]u8)? = null,
    pub created_at: ([]u8)? = null,
    pub scope: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !VolumeModel {
        return VolumeModel {
            name: try extractJsonStringFieldAlloc(alloc, json_text, "Name"),
            driver: try extractJsonStringFieldAlloc(alloc, json_text, "Driver"),
            mountpoint: try extractJsonStringFieldAlloc(alloc, json_text, "Mountpoint"),
            created_at: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedAt"),
            scope: try extractJsonStringFieldAlloc(alloc, json_text, "Scope"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.name) unsafe { alloc.free(v); }
        if (v := _.driver) unsafe { alloc.free(v); }
        if (v := _.mountpoint) unsafe { alloc.free(v); }
        if (v := _.created_at) unsafe { alloc.free(v); }
        if (v := _.scope) unsafe { alloc.free(v); }
    }
}

/// Minimal POSIX ustar tarball archive builder for Docker `/build`, `/containers/{id}/archive`, and `/plugins/create`.
pub struct TarArchiveBuilder {
    pub buf: OwnedBytes,
    pub file_count: usize,

    pub static fn init(): TarArchiveBuilder {
        return TarArchiveBuilder {
            buf: OwnedBytes.init(std.heap.page_allocator),
            file_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    /// Append a regular file entry with 512-byte POSIX ustar header + padded content blocks.
    pub fn addFile(*_, alloc: std.mem.Allocator, rel_path: []const u8, content: []const u8, mode: u32): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        let header: [512]u8 = [0; 512];
        const name_len = if (rel_path.len > 100) 100 else rel_path.len;
        @memcpy(header[0..name_len], rel_path[0..name_len]);

        // mode (8 bytes octal)
        writeOctalField(header[100..108], mode & 0o7777);
        // uid / gid (0)
        writeOctalField(header[108..116], 0);
        writeOctalField(header[116..124], 0);
        // size (12 bytes octal)
        writeOctalField12(header[124..136], u64(content.len));
        // mtime (12 bytes octal)
        writeOctalField12(header[136..148], 0);
        // checksum placeholder: 8 spaces
        @memset(header[148..156], ' ');
        // typeflag: '0' (regular file)
        header[156] = '0';
        // magic: "ustar\0" + version "00"
        @memcpy(header[257..263], "ustar\x00");
        header[263] = '0';
        header[264] = '0';

        // Compute header checksum
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < 512) {
            sum += u32(header[i]);
            i += 1;
        }
        writeOctalField(header[148..156], sum);

        try _.buf.appendSlice(header[0..512]);
        if (content.len > 0) {
            try _.buf.appendSlice(content);
            const rem = content.len % 512;
            if (rem != 0) {
                let pad: [512]u8 = [0; 512];
                try _.buf.appendSlice(pad[0 .. 512 - rem]);
            }
        }
        _.file_count += 1;
    }

    /// Finish the tar archive by appending the standard two 512-byte zero EOF blocks.
    pub fn finishAlloc(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.buf.buf.len == 0) _.buf.alloc = alloc;
        let eof_blocks: [1024]u8 = [0; 1024];
        try _.buf.appendSlice(eof_blocks[0..1024]);
        return _.buf.toOwnedSlice();
    }
}

fn writeOctalField(dest: []u8, value: u32) {
    let v = value;
    dest[dest.len - 1] = 0;
    let i: usize = dest.len - 1;
    while (i > 0) {
        i -= 1;
        dest[i] = u8('0' + (v & 7));
        v >>= 3;
    }
}

fn writeOctalField12(dest: []u8, value: u64) {
    let v = value;
    dest[dest.len - 1] = 0;
    let i: usize = dest.len - 1;
    while (i > 0) {
        i -= 1;
        dest[i] = u8('0' + (v & 7));
        v >>= 3;
    }
}
