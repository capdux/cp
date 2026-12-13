// Broker administration, config file generation, and REST helpers (RabbitMQ, NATS, Mosquitto, ElasticMQ, Zookeeper).

const std = @import("std");
import { ExecCommand } from "../../testcontainers/src/index.cp";

/// RabbitMQ Management HTTP API & `rabbitmqctl` command helpers.
pub struct RabbitMqAdmin {
    pub static fn declareQueueJson(alloc: std.mem.Allocator, durable: bool, auto_delete: bool): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"durable\":{s},\"auto_delete\":{s}}}",
            .{ if (durable) "true" else "false", if (auto_delete) "true" else "false" },
        );
    }

    pub static fn declareExchangeJson(alloc: std.mem.Allocator, ex_type: []const u8, durable: bool): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"type\":\"{s}\",\"durable\":{s}}}",
            .{ ex_type, if (durable) "true" else "false" },
        );
    }

    pub static fn mgmtQueueUrl(alloc: std.mem.Allocator, host: []const u8, mgmt_port: u16, vhost_enc: []const u8, queue: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/api/queues/{s}/{s}", .{ host, mgmt_port, vhost_enc, queue });
    }

    pub static fn addUserExec(alloc: std.mem.Allocator, user: []const u8, pass: []const u8): ExecCommand! {
        const argv: [4][]const u8 = ["rabbitmqctl", "add_user", user, pass];
        return ExecCommand.init(alloc, &argv);
    }
}

/// NATS JetStream configuration JSON & URL builders.
pub struct NatsAdmin {
    pub static fn clientUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "nats://{s}:{d}", .{ host, port });
    }

    pub static fn monitorVarzUrl(alloc: std.mem.Allocator, host: []const u8, monitor_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/varz", .{ host, monitor_port });
    }

    pub static fn jetStreamStreamConfigJson(alloc: std.mem.Allocator, name: []const u8, subject: []const u8, max_msgs: i64): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"name\":\"{s}\",\"subjects\":[\"{s}\"],\"max_msgs\":{d},\"storage\":\"memory\"}}",
            .{ name, subject, max_msgs },
        );
    }
}

/// Mosquitto `mosquitto.conf`, ElasticMQ HOCON config, and Zookeeper 4-letter command helpers.
pub struct MqttSqsZkAdmin {
    pub static fn renderMosquittoConf(alloc: std.mem.Allocator, port: u16, allow_anonymous: bool): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "listener {d}\nallow_anonymous {s}\npersistence false\n",
            .{ port, if (allow_anonymous) "true" else "false" },
        );
    }

    pub static fn renderElasticMqQueueHocon(alloc: std.mem.Allocator, queue_name: []const u8, visibility_timeout_secs: u32): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "queues {{\n  {s} {{\n    defaultVisibilityTimeout = {d} seconds\n  }}\n}}\n",
            .{ queue_name, visibility_timeout_secs },
        );
    }

    pub static fn elasticMqQueueUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, queue_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/000000000000/{s}", .{ host, port, queue_name });
    }

    pub static fn zookeeperConnectString(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ host, port });
    }
}
