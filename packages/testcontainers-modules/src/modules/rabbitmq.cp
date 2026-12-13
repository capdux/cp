// Dedicated 1:1 module wrapper for testcontainers-modules/rabbitmq (rabbitmq:3.8.22-management).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct RabbitMqMod {
    tag: []const u8 = "3.8.22-management",
    primary_port: u16 = 5672,
    secondary_port: u16 = 15672,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): RabbitMqMod {
        return RabbitMqMod{};
    }

    pub static fn imageName(): []const u8 {
        return "rabbitmq";
    }

    pub static fn defaultTag(): []const u8 {
        return "3.8.22-management";
    }

    pub static fn defaultPort(): u16 {
        return 5672;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/lib/rabbitmq";
    }

    pub fn withTag(*_, tag: []const u8): *RabbitMqMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *RabbitMqMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *RabbitMqMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *RabbitMqMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *RabbitMqMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *RabbitMqMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "rabbitmq", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(15672))?;
        req.addEnvVar(alloc, "RABBITMQ_DEFAULT_USER", "guest")?;
        req.addEnvVar(alloc, "RABBITMQ_DEFAULT_PASS", "guest")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/lib/rabbitmq")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Server startup complete")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "amqp://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: rabbitmq:{s}\n    ports:\n      - \"5672:5672\"
      - \"15672:15672\"\n",
            .{ service_name, _.tag },
        );
    }
}
