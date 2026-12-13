// Dedicated 1:1 module wrapper for testcontainers-modules/scylladb (scylladb/scylla:2025.1.0).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct ScyllaDbMod {
    tag: []const u8 = "2025.1.0",
    primary_port: u16 = 9042,
    secondary_port: u16 = 9180,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): ScyllaDbMod {
        return ScyllaDbMod{};
    }

    pub static fn imageName(): []const u8 {
        return "scylladb/scylla";
    }

    pub static fn defaultTag(): []const u8 {
        return "2025.1.0";
    }

    pub static fn defaultPort(): u16 {
        return 9042;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/scylla";
    }

    pub fn withTag(*_, tag: []const u8): *ScyllaDbMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *ScyllaDbMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *ScyllaDbMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ScyllaDbMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ScyllaDbMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *ScyllaDbMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "scylladb/scylla", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(9180))?;
        req.addEnvVar(alloc, "SCYLLA_DEVELOPER_MODE", "1")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/scylla")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Starting listening for CQL clients")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "cql://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: scylladb/scylla:{s}\n    ports:\n      - \"9042:9042\"
      - \"9180:9180\"\n",
            .{ service_name, _.tag },
        );
    }
}
