// Dedicated 1:1 module wrapper for testcontainers-modules/localstack (localstack/localstack:4.5).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct LocalStackMod {
    tag: []const u8 = "4.5",
    primary_port: u16 = 4566,
    secondary_port: u16 = 4510,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): LocalStackMod {
        return LocalStackMod{};
    }

    pub static fn imageName(): []const u8 {
        return "localstack/localstack";
    }

    pub static fn defaultTag(): []const u8 {
        return "4.5";
    }

    pub static fn defaultPort(): u16 {
        return 4566;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/localstack";
    }

    pub fn withTag(*_, tag: []const u8): *LocalStackMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *LocalStackMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *LocalStackMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *LocalStackMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *LocalStackMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *LocalStackMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "localstack/localstack", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(4510))?;
        req.addEnvVar(alloc, "AWS_DEFAULT_REGION", "us-east-1")?;
        req.addEnvVar(alloc, "DEBUG", "0")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/localstack")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready.")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: localstack/localstack:{s}\n    ports:\n      - \"4566:4566\"
      - \"4510:4510\"\n",
            .{ service_name, _.tag },
        );
    }
}
