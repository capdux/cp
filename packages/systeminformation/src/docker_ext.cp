// Extended Docker Engine REST JSON parsers: container `/top` processes,
// container inspect, network list, and state/size normalization helpers.
// Ported from systeminformation/lib/docker.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    toU32,
    toU64,
    toI64,
} from "./util.cp";
import {
    DockerContainerProcessData,
    DockerContainerData,
    jsonGetString,
    jsonGetU64,
    jsonGetI64,
    jsonGetBool,
} from "./docker.cp";

// ============================================================================
// Docker Container Inspection & Network Structures
// ============================================================================

pub struct DockerContainerInspect {
    pub id: SmallStr = SmallStr.empty(),
    pub name: SmallStr = SmallStr.empty(),
    pub platform: SmallStr = SmallStr.empty(),
    pub driver: SmallStr = SmallStr.empty(),
    pub restart_count: u32 = 0,
    pub running: bool = false,
    pub paused: bool = false,
    pub restarting: bool = false,
    pub oom_killed: bool = false,
    pub pid: u32 = 0,
    pub exit_code: i32 = 0,
    pub started_at: SmallStr = SmallStr.empty(),
    pub finished_at: SmallStr = SmallStr.empty(),
    pub ip_address: SmallStr = SmallStr.empty(),
    pub mac_address: SmallStr = SmallStr.empty(),
}

pub struct DockerNetworkData {
    pub id: SmallStr = SmallStr.empty(),
    pub name: SmallStr = SmallStr.empty(),
    pub driver: SmallStr = SmallStr.empty(),
    pub scope: SmallStr = SmallStr.empty(),
    pub internal: bool = false,
    pub ipv6_enabled: bool = false,
}

// ============================================================================
// Parsers
// ============================================================================

/// Parses Docker Engine `/containers/<id>/json` inspection payload into `DockerContainerInspect`.
pub fn parseDockerContainerInspectJson(json: []const u8): DockerContainerInspect {
    let info = DockerContainerInspect{};
    info.id.set(jsonGetString(json, "Id"));
    const raw_name = jsonGetString(json, "Name");
    info.name.set(std.mem.trimStart(u8, raw_name, "/"));
    info.platform.set(jsonGetString(json, "Platform"));
    info.driver.set(jsonGetString(json, "Driver"));
    info.restart_count = @intCast(@min(jsonGetU64(json, "RestartCount"), std.math.maxInt(u32)));
    info.running = jsonGetBool(json, "Running");
    info.paused = jsonGetBool(json, "Paused");
    info.restarting = jsonGetBool(json, "Restarting");
    info.oom_killed = jsonGetBool(json, "OOMKilled");
    info.pid = @intCast(@min(jsonGetU64(json, "Pid"), std.math.maxInt(u32)));
    const ec = jsonGetI64(json, "ExitCode");
    if (ec >= std.math.minInt(i32) and ec <= std.math.maxInt(i32)) {
        info.exit_code = @intCast(ec);
    }
    info.started_at.set(jsonGetString(json, "StartedAt"));
    info.finished_at.set(jsonGetString(json, "FinishedAt"));
    info.ip_address.set(jsonGetString(json, "IPAddress"));
    info.mac_address.set(jsonGetString(json, "MacAddress"));
    return info;
}

/// Parses Docker Engine `/containers/<id>/top` JSON response (`{"Titles":[...],"Processes":[[...]]}`).
pub fn parseDockerTopJson(allocator: std.mem.Allocator, json: []const u8): ![]DockerContainerProcessData {
    let list = std.ArrayListUnmanaged(DockerContainerProcessData).empty;
    errdefer list.deinit(allocator);

    const p_key = std.mem.indexOf(u8, json, "\"Processes\"") orelse return list.toOwnedSlice(allocator);
    const outer_lb = std.mem.indexOfScalar(u8, json[p_key..], '[') orelse return list.toOwnedSlice(allocator);
    let pos = p_key + outer_lb + 1;

    while (pos < json.len) {
        // Find next inner array [...]
        while (pos < json.len and json[pos] != '[' and json[pos] != ']') pos += 1;
        if (pos >= json.len or json[pos] == ']') break;
        pos += 1;

        let cols: [12][]const u8 = undefined;
        let col_count: usize = 0;

        while (pos < json.len and json[pos] != ']') {
            if (json[pos] == '"') {
                pos += 1;
                const start = pos;
                while (pos < json.len and json[pos] != '"') {
                    if (json[pos] == '\\' and pos + 1 < json.len) pos += 1;
                    pos += 1;
                }
                if (col_count < cols.len) {
                    cols[col_count] = json[start..pos];
                    col_count += 1;
                }
                if (pos < json.len and json[pos] == '"') pos += 1;
            } else {
                pos += 1;
            }
        }
        if (pos < json.len and json[pos] == ']') pos += 1;

        if (col_count >= 4) {
            let proc = DockerContainerProcessData{};
            proc.user.set(cols[0]);
            proc.pid_host = toU32(cols[1], 0);
            proc.ppid = toU32(cols[2], 0);
            proc.command.set(cols[col_count - 1]);
            list.append(allocator, proc)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

/// Normalizes Docker container state string to lowercase canonical state (`running`, `exited`, `paused`, `created`, `restarting`, `dead`).
pub fn normalizeDockerState(raw: []const u8): []const u8 {
    const s = trimSpaces(raw);
    if (eqlIgnoreCase(s, "running") or startsWithIgnoreCase(s, "up")) return "running";
    if (eqlIgnoreCase(s, "paused") or containsIgnoreCase(s, "paused")) return "paused";
    if (eqlIgnoreCase(s, "restarting")) return "restarting";
    if (eqlIgnoreCase(s, "created")) return "created";
    if (eqlIgnoreCase(s, "dead")) return "dead";
    if (eqlIgnoreCase(s, "exited") or startsWithIgnoreCase(s, "exited")) return "exited";
    return s;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}
