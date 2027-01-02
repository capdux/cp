// Extended Kafka KRaft & Confluent listener configuration and topic/admin CLI helpers (src/kafka/*).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ContainerPort, WaitFor, ContainerRequest, ExecCommand,
} from "../../testcontainers/src/index.cp";
import { APACHE_KAFKA_IMAGE, APACHE_KAFKA_TAG, KAFKA_PORT, KAFKA_CONTROLLER_PORT } from "./messaging.cp";

pub enum KafkaSecurityProtocol: u8 {
    Plaintext,
    Ssl,
    SaslPlaintext,
    SaslSsl,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Plaintext => "PLAINTEXT",
            .Ssl => "SSL",
            .SaslPlaintext => "SASL_PLAINTEXT",
            .SaslSsl => "SASL_SSL",
        };
    }
}

pub struct KafkaTopicSpec {
    name: []const u8 = "test-topic",
    partitions: u32 = 1,
    replication_factor: u16 = 1,
    retention_ms: i64? = null,
    cleanup_policy: ([]const u8)? = null,

    pub static fn init(name: []const u8): KafkaTopicSpec {
        return KafkaTopicSpec{ name: name };
    }

    pub fn withPartitions(*_, n: u32): *KafkaTopicSpec { _.partitions = n; return _; }
    pub fn withReplicationFactor(*_, rf: u16): *KafkaTopicSpec { _.replication_factor = rf; return _; }
    pub fn withRetentionMs(*_, ms: i64): *KafkaTopicSpec { _.retention_ms = ms; return _; }
    pub fn withCleanupPolicy(*_, policy: []const u8): *KafkaTopicSpec { _.cleanup_policy = policy; return _; }

    /// Build a `kafka-topics.sh --create` exec command for provisioning this topic inside the container.
    pub fn buildCreateTopicExec(alloc: std.mem.Allocator, bootstrap_server: []const u8): ExecCommand! {
        let part_s = OwnedBytes.init(alloc);
        part_s.appendFmt("{d}", .{_.partitions})?;
        let rf_s = OwnedBytes.init(alloc);
        rf_s.appendFmt("{d}", .{_.replication_factor})?;
        let ret_cfg = OwnedBytes.init(alloc);
        let cp_cfg = OwnedBytes.init(alloc);

        let argv = ManagedVec<[]const u8>.init(alloc);
        const base: [11][]const u8 = [
            "/opt/kafka/bin/kafka-topics.sh", "--create", "--if-not-exists",
            "--bootstrap-server", bootstrap_server,
            "--topic", _.name,
            "--partitions", part_s.asSlice(),
            "--replication-factor", rf_s.asSlice(),
        ];
        argv.appendSlice(&base)?;

        if (ret := _.retention_ms) {
            ret_cfg.appendFmt("retention.ms={d}", .{ret})?;
            argv.push("--config")?;
            argv.push(ret_cfg.asSlice())?;
        }
        if (cp := _.cleanup_policy) {
            cp_cfg.appendFmt("cleanup.policy={s}", .{cp})?;
            argv.push("--config")?;
            argv.push(cp_cfg.asSlice())?;
        }
        return ExecCommand.init(alloc, argv.asSlice());
    }
}

/// Complete Apache Kafka KRaft builder supporting dual internal/external listeners and auto-topic config.
pub struct KafkaKraftBuilder {
    tag: []const u8 = APACHE_KAFKA_TAG,
    cluster_id: []const u8 = "4L6g3nShT-eMCtK--X86sw",
    node_id: u32 = 1,
    advertised_host: []const u8 = "127.0.0.1",
    advertised_port: u16 = KAFKA_PORT,
    auto_create_topics: bool = true,
    num_partitions: u32 = 1,
    log_retention_hours: u32 = 168,

    pub static fn init(): KafkaKraftBuilder { return KafkaKraftBuilder{}; }
    pub fn withTag(*_, tag: []const u8): *KafkaKraftBuilder { _.tag = tag; return _; }
    pub fn withAdvertised(*_, host: []const u8, port: u16): *KafkaKraftBuilder {
        _.advertised_host = host;
        _.advertised_port = port;
        return _;
    }
    pub fn withAutoCreateTopics(*_, enabled: bool): *KafkaKraftBuilder { _.auto_create_topics = enabled; return _; }
    pub fn withNumPartitions(*_, n: u32): *KafkaKraftBuilder { _.num_partitions = n; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, APACHE_KAFKA_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(KAFKA_PORT))?;
        req.addEnvVar(alloc, "CLUSTER_ID", _.cluster_id)?;

        let tmp = OwnedBytes.init(alloc);
        tmp.appendFmt("{d}", .{_.node_id})?;
        req.addEnvVar(alloc, "KAFKA_NODE_ID", tmp.asSlice())?;
        req.addEnvVar(alloc, "KAFKA_PROCESS_ROLES", "broker,controller")?;
        req.addEnvVar(alloc, "KAFKA_LISTENERS", "PLAINTEXT://0.0.0.0:9092,CONTROLLER://0.0.0.0:9093")?;

        tmp.clear();
        tmp.appendFmt("PLAINTEXT://{s}:{d}", .{ _.advertised_host, _.advertised_port })?;
        req.addEnvVar(alloc, "KAFKA_ADVERTISED_LISTENERS", tmp.asSlice())?;
        req.addEnvVar(alloc, "KAFKA_CONTROLLER_LISTENER_NAMES", "CONTROLLER")?;
        req.addEnvVar(alloc, "KAFKA_LISTENER_SECURITY_PROTOCOL_MAP", "CONTROLLER:PLAINTEXT,PLAINTEXT:PLAINTEXT")?;
        req.addEnvVar(alloc, "KAFKA_CONTROLLER_QUORUM_VOTERS", "1@localhost:9093")?;
        req.addEnvVar(alloc, "KAFKA_OFFSETS_TOPIC_REPLICATION_FACTOR", "1")?;
        req.addEnvVar(alloc, "KAFKA_TRANSACTION_STATE_LOG_REPLICATION_FACTOR", "1")?;
        req.addEnvVar(alloc, "KAFKA_TRANSACTION_STATE_LOG_MIN_ISR", "1")?;
        req.addEnvVar(alloc, "KAFKA_AUTO_CREATE_TOPICS_ENABLE", if (_.auto_create_topics) "true" else "false")?;

        tmp.clear();
        tmp.appendFmt("{d}", .{_.num_partitions})?;
        req.addEnvVar(alloc, "KAFKA_NUM_PARTITIONS", tmp.asSlice())?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Kafka Server started")?)?;
        return req;
    }

    pub fn bootstrapServer(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ host, mapped_port });
    }
}
