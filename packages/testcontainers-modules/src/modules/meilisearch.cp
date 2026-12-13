// Dedicated 1:1 module wrapper for testcontainers-modules/meilisearch (getmeili/meilisearch:v1.8.3).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct MeilisearchMod {
    tag: []const u8 = "v1.8.3",
    primary_port: u16 = 7700,
    secondary_port: u16 = 0,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): MeilisearchMod {
        return MeilisearchMod{};
    }

    pub static fn imageName(): []const u8 {
        return "getmeili/meilisearch";
    }

    pub static fn defaultTag(): []const u8 {
        return "v1.8.3";
    }

    pub static fn defaultPort(): u16 {
        return 7700;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/meili_data";
    }

    pub fn withTag(*_, tag: []const u8): *MeilisearchMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *MeilisearchMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *MeilisearchMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *MeilisearchMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *MeilisearchMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *MeilisearchMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "getmeili/meilisearch", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addEnvVar(alloc, "MEILI_ENV", "development")?;
        req.addEnvVar(alloc, "MEILI_NO_ANALYTICS", "true")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/meili_data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Server listening on")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: getmeili/meilisearch:{s}\n    ports:\n      - \"7700:7700\"\n",
            .{ service_name, _.tag },
        );
    }
}
