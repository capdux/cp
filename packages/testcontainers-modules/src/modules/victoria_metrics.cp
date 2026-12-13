// Dedicated 1:1 module wrapper for testcontainers-modules/victoria_metrics (victoriametrics/victoria-metrics:v1.96.0).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct VictoriaMetricsMod {
    tag: []const u8 = "v1.96.0",
    primary_port: u16 = 8428,
    secondary_port: u16 = 0,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): VictoriaMetricsMod {
        return VictoriaMetricsMod{};
    }

    pub static fn imageName(): []const u8 {
        return "victoriametrics/victoria-metrics";
    }

    pub static fn defaultTag(): []const u8 {
        return "v1.96.0";
    }

    pub static fn defaultPort(): u16 {
        return 8428;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/victoria-metrics-data";
    }

    pub fn withTag(*_, tag: []const u8): *VictoriaMetricsMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *VictoriaMetricsMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *VictoriaMetricsMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *VictoriaMetricsMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *VictoriaMetricsMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *VictoriaMetricsMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "victoriametrics/victoria-metrics", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addEnvVar(alloc, "RETENTION_PERIOD", "1")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/victoria-metrics-data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "started server at")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: victoriametrics/victoria-metrics:{s}\n    ports:\n      - \"8428:8428\"\n",
            .{ service_name, _.tag },
        );
    }
}
