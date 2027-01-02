// Messaging & streaming broker modules: Apache Kafka, Confluent Kafka, RabbitMQ, NATS, Pulsar, Mosquitto, ElasticMQ, Zookeeper.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === Apache Kafka KRaft (src/kafka/apache.rs) ===
pub const APACHE_KAFKA_IMAGE: []const u8 = "apache/kafka";
pub const APACHE_KAFKA_TAG: []const u8 = "3.8.0";
pub const KAFKA_PORT: u16 = 9092;
pub const KAFKA_CONTROLLER_PORT: u16 = 9093;

pub struct ApacheKafka {
    tag: []const u8 = APACHE_KAFKA_TAG,
    cluster_id: []const u8 = "4L6g3nShT-eMCtK--X86sw",
    node_id: u32 = 1,

    pub static fn init(): ApacheKafka { return ApacheKafka{}; }
    pub fn withTag(*_, tag: []const u8): *ApacheKafka { _.tag = tag; return _; }
    pub fn withClusterId(*_, id: []const u8): *ApacheKafka { _.cluster_id = id; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, APACHE_KAFKA_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(KAFKA_PORT))?;
        req.addEnvVar(alloc, "CLUSTER_ID", _.cluster_id)?;
        let nid = OwnedBytes.init(alloc);
        nid.appendFmt("{d}", .{_.node_id})?;
        req.addEnvVar(alloc, "KAFKA_NODE_ID", nid.asSlice())?;
        req.addEnvVar(alloc, "KAFKA_PROCESS_ROLES", "broker,controller")?;
        req.addEnvVar(alloc, "KAFKA_LISTENERS", "PLAINTEXT://0.0.0.0:9092,CONTROLLER://0.0.0.0:9093")?;
        req.addEnvVar(alloc, "KAFKA_CONTROLLER_LISTENER_NAMES", "CONTROLLER")?;
        req.addEnvVar(alloc, "KAFKA_OFFSETS_TOPIC_REPLICATION_FACTOR", "1")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Kafka Server started")?)?;
        return req;
    }
}

// === Confluent Kafka (src/kafka/confluent.rs) ===
pub const CONFLUENT_KAFKA_IMAGE: []const u8 = "confluentinc/cp-kafka";
pub const CONFLUENT_KAFKA_TAG: []const u8 = "6.1.1";

pub struct ConfluentKafka {
    tag: []const u8 = CONFLUENT_KAFKA_TAG,
    broker_id: u32 = 1,
    zookeeper_connect: []const u8 = "localhost:2181",

    pub static fn init(): ConfluentKafka { return ConfluentKafka{}; }
    pub fn withTag(*_, tag: []const u8): *ConfluentKafka { _.tag = tag; return _; }
    pub fn withZookeeper(*_, zk: []const u8): *ConfluentKafka { _.zookeeper_connect = zk; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, CONFLUENT_KAFKA_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(KAFKA_PORT))?;
        let bid = OwnedBytes.init(alloc);
        bid.appendFmt("{d}", .{_.broker_id})?;
        req.addEnvVar(alloc, "KAFKA_BROKER_ID", bid.asSlice())?;
        req.addEnvVar(alloc, "KAFKA_ZOOKEEPER_CONNECT", _.zookeeper_connect)?;
        req.addEnvVar(alloc, "KAFKA_OFFSETS_TOPIC_REPLICATION_FACTOR", "1")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "started (kafka.server.KafkaServer)")?)?;
        return req;
    }
}

// === RabbitMQ (src/rabbitmq/mod.rs) ===
pub const RABBITMQ_IMAGE: []const u8 = "rabbitmq";
pub const RABBITMQ_TAG: []const u8 = "3.8.22-management";
pub const RABBITMQ_AMQP_PORT: u16 = 5672;
pub const RABBITMQ_MGMT_PORT: u16 = 15672;

pub struct RabbitMq {
    tag: []const u8 = RABBITMQ_TAG,
    default_user: []const u8 = "guest",
    default_pass: []const u8 = "guest",
    default_vhost: []const u8 = "/",

    pub static fn init(): RabbitMq { return RabbitMq{}; }
    pub fn withTag(*_, tag: []const u8): *RabbitMq { _.tag = tag; return _; }
    pub fn withCredentials(*_, user: []const u8, pass: []const u8): *RabbitMq {
        _.default_user = user;
        _.default_pass = pass;
        return _;
    }
    pub fn withVhost(*_, vhost: []const u8): *RabbitMq { _.default_vhost = vhost; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, RABBITMQ_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(RABBITMQ_AMQP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(RABBITMQ_MGMT_PORT))?;
        req.addEnvVar(alloc, "RABBITMQ_DEFAULT_USER", _.default_user)?;
        req.addEnvVar(alloc, "RABBITMQ_DEFAULT_PASS", _.default_pass)?;
        req.addEnvVar(alloc, "RABBITMQ_DEFAULT_VHOST", _.default_vhost)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Server startup complete")?)?;
        return req;
    }

    pub fn amqpUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "amqp://{s}:{s}@{s}:{d}", .{
            _.default_user, _.default_pass, host, mapped_port,
        });
    }
}

// === NATS (src/nats/mod.rs) ===
pub const NATS_IMAGE: []const u8 = "nats";
pub const NATS_TAG: []const u8 = "2.10.14";
pub const NATS_CLIENT_PORT: u16 = 4222;
pub const NATS_MONITOR_PORT: u16 = 8222;
pub const NATS_CLUSTER_PORT: u16 = 6222;

pub struct Nats {
    tag: []const u8 = NATS_TAG,
    jetstream: bool = false,
    user: ([]const u8)? = null,
    password: ([]const u8)? = null,
    auth_token: ([]const u8)? = null,

    pub static fn init(): Nats { return Nats{}; }
    pub fn withTag(*_, tag: []const u8): *Nats { _.tag = tag; return _; }
    pub fn withJetStream(*_, enabled: bool): *Nats { _.jetstream = enabled; return _; }
    pub fn withUserPass(*_, user: []const u8, pass: []const u8): *Nats { _.user = user; _.password = pass; return _; }
    pub fn withAuthToken(*_, tok: []const u8): *Nats { _.auth_token = tok; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, NATS_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(NATS_CLIENT_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(NATS_MONITOR_PORT))?;
        if (_.jetstream) req.addCmdArg(alloc, "-js")?;
        if (u := _.user) {
            req.addCmdArg(alloc, "--user")?;
            req.addCmdArg(alloc, u)?;
        }
        if (p := _.password) {
            req.addCmdArg(alloc, "--pass")?;
            req.addCmdArg(alloc, p)?;
        }
        if (tok := _.auth_token) {
            req.addCmdArg(alloc, "--auth")?;
            req.addCmdArg(alloc, tok)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Server is ready")?)?;
        return req;
    }
}

// === Apache Pulsar (src/pulsar/mod.rs) ===
pub const PULSAR_IMAGE: []const u8 = "apachepulsar/pulsar";
pub const PULSAR_TAG: []const u8 = "2.10.6";
pub const PULSAR_BROKER_PORT: u16 = 6650;
pub const PULSAR_HTTP_PORT: u16 = 8080;

pub struct Pulsar {
    tag: []const u8 = PULSAR_TAG,
    enable_transactions: bool = false,

    pub static fn init(): Pulsar { return Pulsar{}; }
    pub fn withTag(*_, tag: []const u8): *Pulsar { _.tag = tag; return _; }
    pub fn withTransactions(*_, enabled: bool): *Pulsar { _.enable_transactions = enabled; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, PULSAR_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(PULSAR_BROKER_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(PULSAR_HTTP_PORT))?;
        req.addCmdArg(alloc, "bin/pulsar")?;
        req.addCmdArg(alloc, "standalone")?;
        if (_.enable_transactions) req.addEnvVar(alloc, "PULSAR_PREFIX_transactionCoordinatorEnabled", "true")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "messaging service is ready")?)?;
        return req;
    }
}

// === Eclipse Mosquitto MQTT (src/mosquitto/mod.rs) ===
pub const MOSQUITTO_IMAGE: []const u8 = "eclipse-mosquitto";
pub const MOSQUITTO_TAG: []const u8 = "2.0.18";
pub const MOSQUITTO_PORT: u16 = 1883;

pub struct Mosquitto {
    tag: []const u8 = MOSQUITTO_TAG,

    pub static fn init(): Mosquitto { return Mosquitto{}; }
    pub fn withTag(*_, tag: []const u8): *Mosquitto { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MOSQUITTO_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MOSQUITTO_PORT))?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "mosquitto version")?)?;
        return req;
    }
}

// === ElasticMQ SQS (src/elasticmq/mod.rs) ===
pub const ELASTICMQ_IMAGE: []const u8 = "softwaremill/elasticmq";
pub const ELASTICMQ_TAG: []const u8 = "1.5.2";
pub const ELASTICMQ_PORT: u16 = 9324;

pub struct ElasticMq {
    tag: []const u8 = ELASTICMQ_TAG,

    pub static fn init(): ElasticMq { return ElasticMq{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ELASTICMQ_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ELASTICMQ_PORT))?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Started ElasticMQ")?)?;
        return req;
    }
}

// === Zookeeper (src/zookeeper/mod.rs) ===
pub const ZOOKEEPER_IMAGE: []const u8 = "bitnamilegacy/zookeeper";
pub const ZOOKEEPER_TAG: []const u8 = "3.9.0";
pub const ZOOKEEPER_PORT: u16 = 2181;

pub struct Zookeeper {
    tag: []const u8 = ZOOKEEPER_TAG,
    allow_anonymous_login: bool = true,

    pub static fn init(): Zookeeper { return Zookeeper{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ZOOKEEPER_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ZOOKEEPER_PORT))?;
        req.addEnvVar(alloc, "ALLOW_ANONYMOUS_LOGIN", if (_.allow_anonymous_login) "yes" else "no")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "binding to port")?)?;
        return req;
    }
}
