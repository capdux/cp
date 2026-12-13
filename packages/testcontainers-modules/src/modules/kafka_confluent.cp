// Dedicated 1:1 module wrapper for testcontainers-modules/kafka_confluent (confluentinc/cp-kafka:6.1.1).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct KafkaConfluentMod {
    tag: []const u8 = "6.1.1",
    primary_port: u16 = 9092,
    secondary_port: u16 = 29092,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): KafkaConfluentMod {
        return KafkaConfluentMod{};
    }

    pub static fn imageName(): []const u8 {
        return "confluentinc/cp-kafka";
    }

    pub static fn defaultTag(): []const u8 {
        return "6.1.1";
    }

    pub static fn defaultPort(): u16 {
        return 9092;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/kafka/data";
    }

    pub fn withTag(*_, tag: []const u8): *KafkaConfluentMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *KafkaConfluentMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *KafkaConfluentMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *KafkaConfluentMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *KafkaConfluentMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *KafkaConfluentMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "confluentinc/cp-kafka", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(29092))?;
        req.addEnvVar(alloc, "KAFKA_BROKER_ID", "1")?;
        req.addEnvVar(alloc, "KAFKA_OFFSETS_TOPIC_REPLICATION_FACTOR", "1")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/kafka/data")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "started (kafka.server.KafkaServer)")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "kafka://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: confluentinc/cp-kafka:{s}\n    ports:\n      - \"9092:9092\"
      - \"29092:29092\"\n",
            .{ service_name, _.tag },
        );
    }
}
