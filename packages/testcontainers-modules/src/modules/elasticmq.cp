// Dedicated 1:1 module wrapper for testcontainers-modules/elasticmq (softwaremill/elasticmq:1.5.2).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct ElasticMqMod {
    tag: []const u8 = "1.5.2",
    primary_port: u16 = 9324,
    secondary_port: u16 = 9325,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): ElasticMqMod {
        return ElasticMqMod{};
    }

    pub static fn imageName(): []const u8 {
        return "softwaremill/elasticmq";
    }

    pub static fn defaultTag(): []const u8 {
        return "1.5.2";
    }

    pub static fn defaultPort(): u16 {
        return 9324;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/opt/elasticmq";
    }

    pub fn withTag(*_, tag: []const u8): *ElasticMqMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *ElasticMqMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *ElasticMqMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ElasticMqMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ElasticMqMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *ElasticMqMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "softwaremill/elasticmq", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(9325))?;
        req.addEnvVar(alloc, "ELASTICMQ_PORT", "9324")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/opt/elasticmq")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Started ElasticMQ")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: softwaremill/elasticmq:{s}\n    ports:\n      - \"9324:9324\"
      - \"9325:9325\"\n",
            .{ service_name, _.tag },
        );
    }
}
