// Dedicated 1:1 module wrapper for testcontainers-modules/neo4j (neo4j:5.23-community).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct Neo4jMod {
    tag: []const u8 = "5.23-community",
    primary_port: u16 = 7687,
    secondary_port: u16 = 7474,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): Neo4jMod {
        return Neo4jMod{};
    }

    pub static fn imageName(): []const u8 {
        return "neo4j";
    }

    pub static fn defaultTag(): []const u8 {
        return "5.23-community";
    }

    pub static fn defaultPort(): u16 {
        return 7687;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/data";
    }

    pub fn withTag(*_, tag: []const u8): *Neo4jMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *Neo4jMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *Neo4jMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *Neo4jMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *Neo4jMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *Neo4jMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "neo4j", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(7474))?;
        req.addEnvVar(alloc, "NEO4J_AUTH", "neo4j/neo4j_test_password")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Bolt enabled on")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "bolt://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: neo4j:{s}\n    ports:\n      - \"7687:7687\"
      - \"7474:7474\"\n",
            .{ service_name, _.tag },
        );
    }
}
