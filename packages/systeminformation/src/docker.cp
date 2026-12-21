// Docker Engine info, images, containers, container stats, processes, and volumes.
// Ported from systeminformation/lib/docker.js.
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    SmallStr,
    MedStr,
    trimSpaces,
    eqlIgnoreCase,
    toU32,
    toU64,
    toI64,
    toFloat,
    roundTo,
} from "./util.cp";
import { DockerSocket } from "./dockerSocket.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct DockerInfoData {
    pub id: SmallStr = SmallStr.empty(),
    pub containers: u32 = 0,
    pub containers_running: u32 = 0,
    pub containers_paused: u32 = 0,
    pub containers_stopped: u32 = 0,
    pub images: u32 = 0,
    pub driver: SmallStr = SmallStr.empty(),
    pub memory_limit: bool = false,
    pub swap_limit: bool = false,
    pub kernel_memory: bool = false,
    pub cpu_cfs_period: bool = false,
    pub cpu_cfs_quota: bool = false,
    pub cpu_shares: bool = false,
    pub cpu_set: bool = false,
    pub ipv4_forwarding: bool = false,
    pub oom_kill_disable: bool = false,
    pub ngoroutines: u32 = 0,
    pub ncpu: u32 = 0,
    pub mem_total: u64 = 0,
    pub operating_system: SmallStr = SmallStr.empty(),
    pub os_type: SmallStr = SmallStr.empty(),
    pub architecture: SmallStr = SmallStr.empty(),
    pub server_version: SmallStr = SmallStr.empty(),
    pub name: SmallStr = SmallStr.empty(),
    pub docker_root_dir: MedStr = MedStr.empty(),
}

pub struct DockerImageData {
    pub id: SmallStr = SmallStr.empty(),
    pub container: SmallStr = SmallStr.empty(),
    pub comment: MedStr = MedStr.empty(),
    pub os: SmallStr = SmallStr.empty(),
    pub architecture: SmallStr = SmallStr.empty(),
    pub parent: SmallStr = SmallStr.empty(),
    pub repo_tag: MedStr = MedStr.empty(),
    pub created: i64 = 0,
    pub size: u64 = 0,
    pub shared_size: i64 = 0,
    pub virtual_size: u64 = 0,
}

pub struct DockerContainerData {
    pub id: SmallStr = SmallStr.empty(),
    pub name: SmallStr = SmallStr.empty(),
    pub image: MedStr = MedStr.empty(),
    pub image_id: SmallStr = SmallStr.empty(),
    pub command: MedStr = MedStr.empty(),
    pub created: i64 = 0,
    pub state: SmallStr = SmallStr.empty(),
    pub status: SmallStr = SmallStr.empty(),
    pub restart_count: u32 = 0,
    pub platform: SmallStr = SmallStr.empty(),
}

pub struct DockerContainerStatsData {
    pub id: SmallStr = SmallStr.empty(),
    pub mem_usage: u64 = 0,
    pub mem_limit: u64 = 0,
    pub mem_percent: f64 = 0.0,
    pub cpu_percent: f64 = 0.0,
    pub pids: u32 = 0,
    pub net_rx: u64 = 0,
    pub net_tx: u64 = 0,
    pub block_read: u64 = 0,
    pub block_write: u64 = 0,
}

pub struct DockerContainerProcessData {
    pub pid_host: u32 = 0,
    pub ppid: u32 = 0,
    pub user: SmallStr = SmallStr.empty(),
    pub command: MedStr = MedStr.empty(),
}

pub struct DockerVolumeData {
    pub name: MedStr = MedStr.empty(),
    pub driver: SmallStr = SmallStr.empty(),
    pub mountpoint: MedStr = MedStr.empty(),
    pub created: SmallStr = SmallStr.empty(),
    pub scope: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Lightweight JSON Field Extractors for Docker Engine REST Payloads
// ============================================================================

fn findJsonKeyValueStart(json: []const u8, key: []const u8): usize? {
    let i: usize = 0;
    while (i + key.len + 2 < json.len) : (i += 1) {
        if (json[i] == '"') {
            const kstart = i + 1;
            const kend = kstart + key.len;
            if (kend < json.len and json[kend] == '"' and std.mem.eql(u8, json[kstart..kend], key)) {
                let p = kend + 1;
                while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\r' or json[p] == '\n')) p += 1;
                if (p < json.len and json[p] == ':') {
                    p += 1;
                    while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\r' or json[p] == '\n')) p += 1;
                    return p;
                }
            }
        }
    }
    return null;
}

/// Extracts a JSON string value for `key` (returns slice into `json`).
pub fn jsonGetString(json: []const u8, key: []const u8): []const u8 {
    const start = findJsonKeyValueStart(json, key) orelse return "";
    if (start >= json.len or json[start] != '"') return "";
    let i = start + 1;
    while (i < json.len) : (i += 1) {
        if (json[i] == '\\' and i + 1 < json.len) {
            i += 1;
            continue;
        }
        if (json[i] == '"') return json[start + 1 .. i];
    }
    return "";
}

/// Extracts a JSON unsigned integer value for `key`.
pub fn jsonGetU64(json: []const u8, key: []const u8): u64 {
    const start = findJsonKeyValueStart(json, key) orelse return 0;
    return toU64(json[start..], 0);
}

/// Extracts a JSON signed integer value for `key`.
pub fn jsonGetI64(json: []const u8, key: []const u8): i64 {
    const start = findJsonKeyValueStart(json, key) orelse return 0;
    return toI64(json[start..], 0);
}

/// Extracts a JSON boolean value for `key`.
pub fn jsonGetBool(json: []const u8, key: []const u8): bool {
    const start = findJsonKeyValueStart(json, key) orelse return false;
    if (start + 4 <= json.len and std.mem.eql(u8, json[start .. start + 4], "true")) return true;
    return false;
}

// ============================================================================
// Docker Engine JSON Parsers
// ============================================================================

/// Parses Docker Engine `/info` JSON response into `DockerInfoData`.
pub fn parseDockerInfoJson(json: []const u8): DockerInfoData {
    let info = DockerInfoData{};
    info.id.set(jsonGetString(json, "ID"));
    info.containers = @intCast(@min(jsonGetU64(json, "Containers"), std.math.maxInt(u32)));
    info.containers_running = @intCast(@min(jsonGetU64(json, "ContainersRunning"), std.math.maxInt(u32)));
    info.containers_paused = @intCast(@min(jsonGetU64(json, "ContainersPaused"), std.math.maxInt(u32)));
    info.containers_stopped = @intCast(@min(jsonGetU64(json, "ContainersStopped"), std.math.maxInt(u32)));
    info.images = @intCast(@min(jsonGetU64(json, "Images"), std.math.maxInt(u32)));
    info.driver.set(jsonGetString(json, "Driver"));
    info.memory_limit = jsonGetBool(json, "MemoryLimit");
    info.swap_limit = jsonGetBool(json, "SwapLimit");
    info.kernel_memory = jsonGetBool(json, "KernelMemory");
    info.cpu_cfs_period = jsonGetBool(json, "CpuCfsPeriod");
    info.cpu_cfs_quota = jsonGetBool(json, "CpuCfsQuota");
    info.cpu_shares = jsonGetBool(json, "CPUShares");
    info.cpu_set = jsonGetBool(json, "CPUSet");
    info.ipv4_forwarding = jsonGetBool(json, "IPv4Forwarding");
    info.oom_kill_disable = jsonGetBool(json, "OomKillDisable");
    info.ngoroutines = @intCast(@min(jsonGetU64(json, "NGoroutines"), std.math.maxInt(u32)));
    info.ncpu = @intCast(@min(jsonGetU64(json, "NCPU"), std.math.maxInt(u32)));
    info.mem_total = jsonGetU64(json, "MemTotal");
    info.operating_system.set(jsonGetString(json, "OperatingSystem"));
    info.os_type.set(jsonGetString(json, "OSType"));
    info.architecture.set(jsonGetString(json, "Architecture"));
    info.server_version.set(jsonGetString(json, "ServerVersion"));
    info.name.set(jsonGetString(json, "Name"));
    info.docker_root_dir.set(jsonGetString(json, "DockerRootDir"));
    return info;
}

/// Splits top-level `{ ... }` objects from a JSON array `[ { ... }, { ... } ]`.
fn iterateJsonObjects(allocator: std.mem.Allocator, json_arr: []const u8): ![][]const u8 {
    let objs = std.ArrayListUnmanaged([]const u8).empty;
    errdefer objs.deinit(allocator);

    let depth: i32 = 0;
    let in_str = false;
    let obj_start: usize = 0;
    let i: usize = 0;
    while (i < json_arr.len) : (i += 1) {
        const c = json_arr[i];
        if (in_str) {
            if (c == '\\' and i + 1 < json_arr.len) {
                i += 1;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == '{') {
            if (depth == 0) obj_start = i;
            depth += 1;
        } else if (c == '}') {
            depth -= 1;
            if (depth == 0) {
                objs.append(allocator, json_arr[obj_start .. i + 1])?;
            }
        }
    }
    return objs.toOwnedSlice(allocator);
}

/// Parses Docker Engine `/containers/json` response into `DockerContainerData`.
pub fn parseDockerContainersJson(allocator: std.mem.Allocator, json: []const u8): ![]DockerContainerData {
    let out = std.ArrayListUnmanaged(DockerContainerData).empty;
    errdefer out.deinit(allocator);

    const objs = iterateJsonObjects(allocator, json)?;
    defer { unsafe { allocator.free(objs); } }

    for (obj of objs) {
        let item = DockerContainerData{};
        item.id.set(jsonGetString(obj, "Id"));
        item.image.set(jsonGetString(obj, "Image"));
        item.image_id.set(jsonGetString(obj, "ImageID"));
        item.command.set(jsonGetString(obj, "Command"));
        item.created = jsonGetI64(obj, "Created");
        item.state.set(jsonGetString(obj, "State"));
        item.status.set(jsonGetString(obj, "Status"));
        // Extract first name from "Names":["/my-container"]
        if (nstart := findJsonKeyValueStart(obj, "Names")) {
            if (q1 := std.mem.indexOfScalar(u8, obj[nstart..], '"')) {
                const after_q1 = nstart + q1 + 1;
                if (q2 := std.mem.indexOfScalar(u8, obj[after_q1..], '"')) {
                    const raw_name = obj[after_q1 .. after_q1 + q2];
                    item.name.set(std.mem.trimStart(u8, raw_name, "/"));
                }
            }
        }
        if (!item.id.isEmpty()) {
            out.append(allocator, item)?;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Parses Docker Engine `/images/json` response into `DockerImageData`.
pub fn parseDockerImagesJson(allocator: std.mem.Allocator, json: []const u8): ![]DockerImageData {
    let out = ManagedVec<DockerImageData>.init(allocator);

    const objs = iterateJsonObjects(allocator, json)?;
    defer { unsafe { allocator.free(objs); } }

    for (obj of objs) {
        let item = DockerImageData{};
        item.id.set(jsonGetString(obj, "Id"));
        item.parent.set(jsonGetString(obj, "ParentId"));
        item.created = jsonGetI64(obj, "Created");
        item.size = jsonGetU64(obj, "Size");
        item.shared_size = jsonGetI64(obj, "SharedSize");
        item.virtual_size = jsonGetU64(obj, "VirtualSize");
        if (tstart := findJsonKeyValueStart(obj, "RepoTags")) {
            if (q1 := std.mem.indexOfScalar(u8, obj[tstart..], '"')) {
                const after_q1 = tstart + q1 + 1;
                if (q2 := std.mem.indexOfScalar(u8, obj[after_q1..], '"')) {
                    item.repo_tag.set(obj[after_q1 .. after_q1 + q2]);
                }
            }
        }
        if (!item.id.isEmpty()) {
            out.push(item)?;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Computes Docker container CPU percentage using official Docker CLI formula.
pub fn computeDockerCpuPercent(
    cpu_total: u64,
    precpu_total: u64,
    system_cpu: u64,
    presystem_cpu: u64,
    online_cpus: u32,
): f64 {
    if (cpu_total <= precpu_total or system_cpu <= presystem_cpu) return 0.0;
    const cpu_delta: f64 = @floatFromInt(cpu_total - precpu_total);
    const sys_delta: f64 = @floatFromInt(system_cpu - presystem_cpu);
    const cpus: f64 = @floatFromInt(if (online_cpus > 0) online_cpus else 1);
    return roundTo((cpu_delta / sys_delta) * cpus * 100.0, 2);
}

/// Parses Docker Engine `/containers/<id>/stats` JSON into `DockerContainerStatsData`.
pub fn parseDockerContainerStatsJson(id: []const u8, json: []const u8): DockerContainerStatsData {
    let st = DockerContainerStatsData{};
    st.id.set(id);
    st.mem_usage = jsonGetU64(json, "usage");
    st.mem_limit = jsonGetU64(json, "limit");
    if (st.mem_limit > 0) {
        st.mem_percent = roundTo(@as(f64, @floatFromInt(st.mem_usage)) * 100.0 / @as(f64, @floatFromInt(st.mem_limit)), 2);
    }
    st.pids = @intCast(@min(jsonGetU64(json, "current"), std.math.maxInt(u32)));
    st.net_rx = jsonGetU64(json, "rx_bytes");
    st.net_tx = jsonGetU64(json, "tx_bytes");
    return st;
}

/// Parses Docker Engine `/volumes` JSON response into `DockerVolumeData`.
pub fn parseDockerVolumesJson(allocator: std.mem.Allocator, json: []const u8): ![]DockerVolumeData {
    let out = std.ArrayListUnmanaged(DockerVolumeData).empty;
    errdefer out.deinit(allocator);

    const vstart = findJsonKeyValueStart(json, "Volumes") orelse return out.toOwnedSlice(allocator);
    const objs = iterateJsonObjects(allocator, json[vstart..])?;
    defer { unsafe { allocator.free(objs); } }

    for (obj of objs) {
        let item = DockerVolumeData{};
        item.name.set(jsonGetString(obj, "Name"));
        item.driver.set(jsonGetString(obj, "Driver"));
        item.mountpoint.set(jsonGetString(obj, "Mountpoint"));
        item.created.set(jsonGetString(obj, "CreatedAt"));
        item.scope.set(jsonGetString(obj, "Scope"));
        if (!item.name.isEmpty()) {
            out.append(allocator, item)?;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Checks whether a Docker daemon Unix socket is reachable on this host.
pub fn dockerAvailable(): bool {
    const ds = DockerSocket.init("");
    return ds.isAvailable();
}
