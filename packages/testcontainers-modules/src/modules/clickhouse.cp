// Dedicated 1:1 module wrapper for testcontainers-modules/clickhouse (clickhouse/clickhouse-server:23.3.8.21-alpine).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct ClickHouseMod {
    tag: []const u8 = "23.3.8.21-alpine",
    primary_port: u16 = 8123,
    secondary_port: u16 = 9000,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): ClickHouseMod {
        return ClickHouseMod{};
    }

    pub static fn imageName(): []const u8 {
        return "clickhouse/clickhouse-server";
    }

    pub static fn defaultTag(): []const u8 {
        return "23.3.8.21-alpine";
    }

    pub static fn defaultPort(): u16 {
        return 8123;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/clickhouse";
    }

    pub fn withTag(*_, tag: []const u8): *ClickHouseMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *ClickHouseMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *ClickHouseMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ClickHouseMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ClickHouseMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *ClickHouseMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "clickhouse/clickhouse-server", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(9000))?;
        req.addEnvVar(alloc, "CLICKHOUSE_DB", "default")?;
        req.addEnvVar(alloc, "CLICKHOUSE_USER", "default")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/clickhouse")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready for connections")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: clickhouse/clickhouse-server:{s}\n    ports:\n      - \"8123:8123\"
      - \"9000:9000\"\n",
            .{ service_name, _.tag },
        );
    }
}
