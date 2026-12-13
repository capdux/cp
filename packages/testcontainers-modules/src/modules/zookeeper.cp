// Dedicated 1:1 module wrapper for testcontainers-modules/zookeeper (bitnamilegacy/zookeeper:3.9.0).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct ZookeeperMod {
    tag: []const u8 = "3.9.0",
    primary_port: u16 = 2181,
    secondary_port: u16 = 2888,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): ZookeeperMod {
        return ZookeeperMod{};
    }

    pub static fn imageName(): []const u8 {
        return "bitnamilegacy/zookeeper";
    }

    pub static fn defaultTag(): []const u8 {
        return "3.9.0";
    }

    pub static fn defaultPort(): u16 {
        return 2181;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/bitnami/zookeeper";
    }

    pub fn withTag(*_, tag: []const u8): *ZookeeperMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *ZookeeperMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *ZookeeperMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ZookeeperMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ZookeeperMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *ZookeeperMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "bitnamilegacy/zookeeper", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(2888))?;
        req.addEnvVar(alloc, "ALLOW_ANONYMOUS_LOGIN", "yes")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/bitnami/zookeeper")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "binding to port")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "zookeeper://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: bitnamilegacy/zookeeper:{s}\n    ports:\n      - \"2181:2181\"
      - \"2888:2888\"\n",
            .{ service_name, _.tag },
        );
    }
}
