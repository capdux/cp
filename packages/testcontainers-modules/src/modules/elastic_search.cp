// Dedicated 1:1 module wrapper for testcontainers-modules/elastic_search (docker.elastic.co/elasticsearch/elasticsearch:7.16.1).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct ElasticSearchMod {
    tag: []const u8 = "7.16.1",
    primary_port: u16 = 9200,
    secondary_port: u16 = 9300,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): ElasticSearchMod {
        return ElasticSearchMod{};
    }

    pub static fn imageName(): []const u8 {
        return "docker.elastic.co/elasticsearch/elasticsearch";
    }

    pub static fn defaultTag(): []const u8 {
        return "7.16.1";
    }

    pub static fn defaultPort(): u16 {
        return 9200;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/usr/share/elasticsearch/data";
    }

    pub fn withTag(*_, tag: []const u8): *ElasticSearchMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *ElasticSearchMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *ElasticSearchMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ElasticSearchMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ElasticSearchMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *ElasticSearchMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "docker.elastic.co/elasticsearch/elasticsearch", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(9300))?;
        req.addEnvVar(alloc, "discovery.type", "single-node")?;
        req.addEnvVar(alloc, "xpack.security.enabled", "false")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/usr/share/elasticsearch/data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "started")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: docker.elastic.co/elasticsearch/elasticsearch:{s}\n    ports:\n      - \"9200:9200\"
      - \"9300:9300\"\n",
            .{ service_name, _.tag },
        );
    }
}
