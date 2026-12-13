// Dedicated 1:1 module wrapper for testcontainers-modules/mosquitto (eclipse-mosquitto:2.0.18).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct MosquittoMod {
    tag: []const u8 = "2.0.18",
    primary_port: u16 = 1883,
    secondary_port: u16 = 9001,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): MosquittoMod {
        return MosquittoMod{};
    }

    pub static fn imageName(): []const u8 {
        return "eclipse-mosquitto";
    }

    pub static fn defaultTag(): []const u8 {
        return "2.0.18";
    }

    pub static fn defaultPort(): u16 {
        return 1883;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/mosquitto/data";
    }

    pub fn withTag(*_, tag: []const u8): *MosquittoMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *MosquittoMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *MosquittoMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *MosquittoMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *MosquittoMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *MosquittoMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "eclipse-mosquitto", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(9001))?;
        req.addEnvVar(alloc, "MOSQUITTO_ALLOW_ANONYMOUS", "true")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/mosquitto/data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "mosquitto version")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "mqtt://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: eclipse-mosquitto:{s}\n    ports:\n      - \"1883:1883\"
      - \"9001:9001\"\n",
            .{ service_name, _.tag },
        );
    }
}
