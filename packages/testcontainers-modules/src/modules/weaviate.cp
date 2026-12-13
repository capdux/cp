// Dedicated 1:1 module wrapper for testcontainers-modules/weaviate (semitechnologies/weaviate:1.28.2).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct WeaviateMod {
    tag: []const u8 = "1.28.2",
    primary_port: u16 = 8080,
    secondary_port: u16 = 50051,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): WeaviateMod {
        return WeaviateMod{};
    }

    pub static fn imageName(): []const u8 {
        return "semitechnologies/weaviate";
    }

    pub static fn defaultTag(): []const u8 {
        return "1.28.2";
    }

    pub static fn defaultPort(): u16 {
        return 8080;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/weaviate";
    }

    pub fn withTag(*_, tag: []const u8): *WeaviateMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *WeaviateMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *WeaviateMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *WeaviateMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *WeaviateMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *WeaviateMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "semitechnologies/weaviate", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(50051))?;
        req.addEnvVar(alloc, "AUTHENTICATION_ANONYMOUS_ACCESS_ENABLED", "true")?;
        req.addEnvVar(alloc, "PERSISTENCE_DATA_PATH", "/var/lib/weaviate")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/weaviate")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Serving weaviate at")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: semitechnologies/weaviate:{s}\n    ports:\n      - \"8080:8080\"
      - \"50051:50051\"\n",
            .{ service_name, _.tag },
        );
    }
}
