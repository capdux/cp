// Dedicated 1:1 module wrapper for testcontainers-modules/cockroach_db (cockroachdb/cockroach:v24.1.1).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct CockroachDbMod {
    tag: []const u8 = "v24.1.1",
    primary_port: u16 = 26257,
    secondary_port: u16 = 8080,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): CockroachDbMod {
        return CockroachDbMod{};
    }

    pub static fn imageName(): []const u8 {
        return "cockroachdb/cockroach";
    }

    pub static fn defaultTag(): []const u8 {
        return "v24.1.1";
    }

    pub static fn defaultPort(): u16 {
        return 26257;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/cockroach/cockroach-data";
    }

    pub fn withTag(*_, tag: []const u8): *CockroachDbMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *CockroachDbMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *CockroachDbMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *CockroachDbMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *CockroachDbMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *CockroachDbMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "cockroachdb/cockroach", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(8080))?;
        req.addEnvVar(alloc, "COCKROACH_DATABASE", "defaultdb")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/cockroach/cockroach-data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "CockroachDB node starting")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "postgresql://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: cockroachdb/cockroach:{s}\n    ports:\n      - \"26257:26257\"
      - \"8080:8080\"\n",
            .{ service_name, _.tag },
        );
    }
}
