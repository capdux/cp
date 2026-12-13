// Additional container networking, port-mapping range parser, and container log line collector utilities.

const std = @import("std");
import { TcErr } from "./error.cp";
import { ContainerPort, PortProtocol, PortMapping } from "./ports.cp";

/// Parse a Docker CLI port mapping string such as:
/// - `"8080:80"`
/// - `"127.0.0.1:8080:80/tcp"`
/// - `"5353:53/udp"`
pub fn parsePortMappingSpec(spec: []const u8): PortMapping! {
    const trimmed = std.mem.trim(u8, spec, " \t");
    if (trimmed.len == 0) return TcErr.InvalidPortSpec;

    const first_colon = std.mem.indexOfScalar(u8, trimmed, ':') orelse return TcErr.InvalidPortSpec;
    const last_colon = std.mem.lastIndexOfScalar(u8, trimmed, ':') orelse return TcErr.InvalidPortSpec;

    if (first_colon == last_colon) {
        // host_port:container_port[/proto]
        const hp = std.fmt.parseInt(u16, trimmed[0..first_colon], 10) catch return TcErr.InvalidPortSpec;
        const cp = ContainerPort.parse(trimmed[first_colon + 1 ..])?;
        return PortMapping.init(hp, cp);
    }

    // host_ip:host_port:container_port[/proto]
    const host_ip = trimmed[0..first_colon];
    const hp_str = trimmed[first_colon + 1 .. last_colon];
    const hp = std.fmt.parseInt(u16, hp_str, 10) catch return TcErr.InvalidPortSpec;
    const cp = ContainerPort.parse(trimmed[last_colon + 1 ..])?;
    return PortMapping.withIp(host_ip, hp, cp);
}

/// Parse a comma-separated list of exposed port specs (`"80,443/tcp,53/udp"`).
pub fn parseExposedPortList(alloc: std.mem.Allocator, list_spec: []const u8): std.ArrayList(ContainerPort)! {
    let out: std.ArrayList(ContainerPort) = std.ArrayList(ContainerPort).empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < list_spec.len) {
        let end = pos;
        while (end < list_spec.len && list_spec[end] != ',') : (end += 1) {}
        const part = std.mem.trim(u8, list_spec[pos..end], " \t");
        pos = if (end < list_spec.len) end + 1 else list_spec.len;
        if (part.len == 0) continue;
        out.append(alloc, ContainerPort.parse(part)?)?;
    }
    return out;
}

/// Validates a Docker container name according to `[a-zA-Z0-9][a-zA-Z0-9_.-]*`.
pub fn isValidContainerName(name: []const u8): bool {
    if (name.len == 0 || name.len > 128) return false;
    const c0 = name[0];
    const first_ok = (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || (c0 >= '0' && c0 <= '9');
    if (!first_ok) return false;
    for (c of name[1..]) {
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '.' || c == '-';
        if (!ok) return false;
    }
    return true;
}

/// Validates a Docker network or volume name.
pub fn isValidDockerResourceName(name: []const u8): bool {
    return isValidContainerName(name);
}

/// Generates a deterministic unique container name prefixing `base` with `session_id` and `seq`.
pub fn generateScopedName(alloc: std.mem.Allocator, base: []const u8, session_id: []const u8, seq: u64): ([]u8)! {
    const short_sess = if (session_id.len > 8) session_id[0..8] else session_id;
    return std.fmt.allocPrint(alloc, "tc-{s}-{s}-{d}", .{ base, short_sess, seq });
}
