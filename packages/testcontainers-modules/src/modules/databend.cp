// Dedicated 1:1 module wrapper for testcontainers-modules/databend (datafuselabs/databend:v1.2.615).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct DatabendMod {
    tag: []const u8 = "v1.2.615",
    primary_port: u16 = 8000,
    secondary_port: u16 = 3307,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): DatabendMod {
        return DatabendMod{};
    }

    pub static fn imageName(): []const u8 {
        return "datafuselabs/databend";
    }

    pub static fn defaultTag(): []const u8 {
        return "v1.2.615";
    }

    pub static fn defaultPort(): u16 {
        return 8000;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/databend";
    }

    pub fn withTag(*_, tag: []const u8): *DatabendMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *DatabendMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *DatabendMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *DatabendMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *DatabendMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *DatabendMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "datafuselabs/databend", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(3307))?;
        req.addEnvVar(alloc, "QUERY_DEFAULT_USER", "root")?;
        req.addEnvVar(alloc, "QUERY_DEFAULT_PASSWORD", "root")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/databend")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Listening for HTTP")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: datafuselabs/databend:{s}\n    ports:\n      - \"8000:8000\"
      - \"3307:3307\"\n",
            .{ service_name, _.tag },
        );
    }
}
