// Docker daemon capability detection and pre-flight health probe.

const std = @import("std");
import { strEq } from "cap:ascii";
import { SystemVersion, SystemInfo } from "./bollard_models.cp";
import { DockerApiVersion } from "./bollard_client.cp";

/// Detected feature flags of the target Docker / Podman daemon.
pub struct DaemonCapabilities {
    supports_buildkit: bool = true,
    supports_cgroup_v2: bool = true,
    supports_health_start_interval: bool = true,
    supports_tmpfs_options: bool = true,
    total_cpus: i64 = 1,
    total_memory_bytes: i64 = 0,

    pub static fn fromSystem(ver: *const SystemVersion, info: *const SystemInfo): DaemonCapabilities {
        const parsed = DockerApiVersion.parse(ver.api_version) catch DockerApiVersion{};
        return DaemonCapabilities{
            supports_buildkit: parsed.isAtLeast(1, 39),
            supports_cgroup_v2: strEq(info.cgroup_version, "2"),
            supports_health_start_interval: parsed.supportsHealthStartInterval(),
            supports_tmpfs_options: parsed.supportsMountTmpfsOptions(),
            total_cpus: info.ncpu,
            total_memory_bytes: info.mem_total,
        };
    }

    pub fn hasEnoughMemory(required_bytes: i64): bool {
        return _.total_memory_bytes >= required_bytes;
    }

    pub fn formatSummary(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "daemon(cpus={d}, mem={d}MB, buildkit={s}, cgroupv2={s})",
            .{
                _.total_cpus,
                @divFloor(_.total_memory_bytes, 1024 * 1024),
                if (_.supports_buildkit) "yes" else "no",
                if (_.supports_cgroup_v2) "yes" else "no",
            },
        );
    }
}
