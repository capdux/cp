// Dedicated 1:1 module wrapper for testcontainers-modules/orientdb (orientdb:3.2.19).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct OrientDbMod {
    tag: []const u8 = "3.2.19",
    primary_port: u16 = 2424,
    secondary_port: u16 = 2480,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): OrientDbMod {
        return OrientDbMod{};
    }

    pub static fn imageName(): []const u8 {
        return "orientdb";
    }

    pub static fn defaultTag(): []const u8 {
        return "3.2.19";
    }

    pub static fn defaultPort(): u16 {
        return 2424;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/orientdb/databases";
    }

    pub fn withTag(*_, tag: []const u8): *OrientDbMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *OrientDbMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *OrientDbMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *OrientDbMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *OrientDbMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *OrientDbMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "orientdb", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(2480))?;
        req.addEnvVar(alloc, "ORIENTDB_ROOT_PASSWORD", "root")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/orientdb/databases")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "OrientDB Studio available at")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: orientdb:{s}\n    ports:\n      - \"2424:2424\"
      - \"2480:2480\"\n",
            .{ service_name, _.tag },
        );
    }
}
