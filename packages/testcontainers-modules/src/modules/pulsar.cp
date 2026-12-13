// Dedicated 1:1 module wrapper for testcontainers-modules/pulsar (apachepulsar/pulsar:2.10.6).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct PulsarMod {
    tag: []const u8 = "2.10.6",
    primary_port: u16 = 6650,
    secondary_port: u16 = 8080,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): PulsarMod {
        return PulsarMod{};
    }

    pub static fn imageName(): []const u8 {
        return "apachepulsar/pulsar";
    }

    pub static fn defaultTag(): []const u8 {
        return "2.10.6";
    }

    pub static fn defaultPort(): u16 {
        return 6650;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/pulsar/data";
    }

    pub fn withTag(*_, tag: []const u8): *PulsarMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *PulsarMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *PulsarMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *PulsarMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *PulsarMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *PulsarMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "apachepulsar/pulsar", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(8080))?;
        req.addEnvVar(alloc, "PULSAR_MEM", "-Xms256m -Xmx512m")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/pulsar/data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "messaging service is ready")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "pulsar://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: apachepulsar/pulsar:{s}\n    ports:\n      - \"6650:6650\"
      - \"8080:8080\"\n",
            .{ service_name, _.tag },
        );
    }
}
