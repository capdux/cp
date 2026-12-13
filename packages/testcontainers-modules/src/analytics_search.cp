// Analytics, OLAP, Search, Vector, and Time-Series modules: ClickHouse, Databend, ArrowFlightSQL, ElasticSearch, Meilisearch, Solr, Weaviate, VictoriaMetrics.

const std = @import("std");
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === ClickHouse (src/clickhouse/mod.rs) ===
pub const CLICKHOUSE_IMAGE: []const u8 = "clickhouse/clickhouse-server";
pub const CLICKHOUSE_TAG: []const u8 = "23.3.8.21-alpine";
pub const CLICKHOUSE_HTTP_PORT: u16 = 8123;
pub const CLICKHOUSE_NATIVE_PORT: u16 = 9000;

pub struct ClickHouse {
    tag: []const u8 = CLICKHOUSE_TAG,
    db: []const u8 = "default",
    user: []const u8 = "default",
    password: []const u8 = "",

    pub static fn init(): ClickHouse { return ClickHouse{}; }
    pub fn withTag(*_, tag: []const u8): *ClickHouse { _.tag = tag; return _; }
    pub fn withCredentials(*_, user: []const u8, pass: []const u8): *ClickHouse { _.user = user; _.password = pass; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, CLICKHOUSE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(CLICKHOUSE_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(CLICKHOUSE_NATIVE_PORT))?;
        req.addEnvVar(alloc, "CLICKHOUSE_DB", _.db)?;
        req.addEnvVar(alloc, "CLICKHOUSE_USER", _.user)?;
        if (_.password.len > 0) req.addEnvVar(alloc, "CLICKHOUSE_PASSWORD", _.password)?;
        let hw = HttpWaitStrategy.init(alloc, "/ping")?;
        * = hw.withPort(ContainerPort.tcp(CLICKHOUSE_HTTP_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === Databend (src/databend/mod.rs) ===
pub const DATABEND_IMAGE: []const u8 = "datafuselabs/databend";
pub const DATABEND_TAG: []const u8 = "v1.2.615";
pub const DATABEND_HTTP_PORT: u16 = 8000;
pub const DATABEND_MYSQL_PORT: u16 = 3307;

pub struct Databend {
    tag: []const u8 = DATABEND_TAG,
    user: []const u8 = "root",
    password: []const u8 = "root",

    pub static fn init(): Databend { return Databend{}; }
    pub fn withCredentials(*_, user: []const u8, pass: []const u8): *Databend { _.user = user; _.password = pass; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, DATABEND_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(DATABEND_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(DATABEND_MYSQL_PORT))?;
        req.addEnvVar(alloc, "QUERY_DEFAULT_USER", _.user)?;
        req.addEnvVar(alloc, "QUERY_DEFAULT_PASSWORD", _.password)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Listening for HTTP")?)?;
        return req;
    }
}

// === Arrow Flight SQL (src/arrow_flightsql/mod.rs) ===
pub const ARROW_FLIGHTSQL_IMAGE: []const u8 = "voltrondata/flight-sql";
pub const ARROW_FLIGHTSQL_TAG: []const u8 = "v1.4.1-slim";
pub const ARROW_FLIGHTSQL_PORT: u16 = 31337;

pub struct ArrowFlightSQL {
    tag: []const u8 = ARROW_FLIGHTSQL_TAG,
    backend: []const u8 = "duckdb",
    username: []const u8 = "flight_username",
    password: []const u8 = "flight_password",

    pub static fn init(): ArrowFlightSQL { return ArrowFlightSQL{}; }
    pub fn withBackend(*_, backend: []const u8): *ArrowFlightSQL { _.backend = backend; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ARROW_FLIGHTSQL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ARROW_FLIGHTSQL_PORT))?;
        req.addEnvVar(alloc, "FLIGHT_USERNAME", _.username)?;
        req.addEnvVar(alloc, "FLIGHT_PASSWORD", _.password)?;
        req.addCmdArg(alloc, "--backend")?;
        req.addCmdArg(alloc, _.backend)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Flight SQL server")?)?;
        return req;
    }
}

// === ElasticSearch (src/elastic_search/mod.rs) ===
pub const ELASTICSEARCH_IMAGE: []const u8 = "docker.elastic.co/elasticsearch/elasticsearch";
pub const ELASTICSEARCH_TAG: []const u8 = "7.16.1";
pub const ELASTICSEARCH_HTTP_PORT: u16 = 9200;
pub const ELASTICSEARCH_TRANSPORT_PORT: u16 = 9300;

pub struct ElasticSearch {
    tag: []const u8 = ELASTICSEARCH_TAG,
    single_node: bool = true,
    security_enabled: bool = false,

    pub static fn init(): ElasticSearch { return ElasticSearch{}; }
    pub fn withTag(*_, tag: []const u8): *ElasticSearch { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ELASTICSEARCH_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ELASTICSEARCH_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(ELASTICSEARCH_TRANSPORT_PORT))?;
        if (_.single_node) req.addEnvVar(alloc, "discovery.type", "single-node")?;
        req.addEnvVar(alloc, "xpack.security.enabled", if (_.security_enabled) "true" else "false")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "started")?)?;
        return req;
    }
}

// === Meilisearch (src/meilisearch/mod.rs) ===
pub const MEILISEARCH_IMAGE: []const u8 = "getmeili/meilisearch";
pub const MEILISEARCH_TAG: []const u8 = "v1.8.3";
pub const MEILISEARCH_PORT: u16 = 7700;

pub struct Meilisearch {
    tag: []const u8 = MEILISEARCH_TAG,
    master_key: ([]const u8)? = null,
    env_mode: []const u8 = "development",
    no_analytics: bool = true,

    pub static fn init(): Meilisearch { return Meilisearch{}; }
    pub fn withTag(*_, tag: []const u8): *Meilisearch { _.tag = tag; return _; }
    pub fn withMasterKey(*_, key: []const u8): *Meilisearch { _.master_key = key; return _; }
    pub fn withEnvMode(*_, mode: []const u8): *Meilisearch { _.env_mode = mode; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MEILISEARCH_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MEILISEARCH_PORT))?;
        req.addEnvVar(alloc, "MEILI_ENV", _.env_mode)?;
        if (mk := _.master_key) req.addEnvVar(alloc, "MEILI_MASTER_KEY", mk)?;
        if (_.no_analytics) req.addEnvVar(alloc, "MEILI_NO_ANALYTICS", "true")?;
        let hw = HttpWaitStrategy.init(alloc, "/health")?;
        * = hw.withPort(ContainerPort.tcp(MEILISEARCH_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === Apache Solr (src/solr/mod.rs) ===
pub const SOLR_IMAGE: []const u8 = "solr";
pub const SOLR_TAG: []const u8 = "9.5.0-slim";
pub const SOLR_PORT: u16 = 8983;

pub struct Solr {
    tag: []const u8 = SOLR_TAG,
    core_name: ([]const u8)? = null,

    pub static fn init(): Solr { return Solr{}; }
    pub fn withCore(*_, name: []const u8): *Solr { _.core_name = name; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, SOLR_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(SOLR_PORT))?;
        if (cn := _.core_name) {
            req.addCmdArg(alloc, "solr-precreate")?;
            req.addCmdArg(alloc, cn)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "o.e.j.s.Server Started")?)?;
        return req;
    }
}

// === Weaviate (src/weaviate/mod.rs) ===
pub const WEAVIATE_IMAGE: []const u8 = "semitechnologies/weaviate";
pub const WEAVIATE_TAG: []const u8 = "1.28.2";
pub const WEAVIATE_HTTP_PORT: u16 = 8080;
pub const WEAVIATE_GRPC_PORT: u16 = 50051;

pub struct Weaviate {
    tag: []const u8 = WEAVIATE_TAG,
    anonymous_access: bool = true,

    pub static fn init(): Weaviate { return Weaviate{}; }
    pub fn withTag(*_, tag: []const u8): *Weaviate { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, WEAVIATE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(WEAVIATE_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(WEAVIATE_GRPC_PORT))?;
        req.addEnvVar(alloc, "AUTHENTICATION_ANONYMOUS_ACCESS_ENABLED", if (_.anonymous_access) "true" else "false")?;
        req.addEnvVar(alloc, "PERSISTENCE_DATA_PATH", "/var/lib/weaviate")?;
        let hw = HttpWaitStrategy.init(alloc, "/v1/.well-known/ready")?;
        * = hw.withPort(ContainerPort.tcp(WEAVIATE_HTTP_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === VictoriaMetrics (src/victoria_metrics/mod.rs) ===
pub const VICTORIA_METRICS_IMAGE: []const u8 = "victoriametrics/victoria-metrics";
pub const VICTORIA_METRICS_TAG: []const u8 = "v1.96.0";
pub const VICTORIA_METRICS_PORT: u16 = 8428;

pub struct VictoriaMetrics {
    tag: []const u8 = VICTORIA_METRICS_TAG,
    retention_period: []const u8 = "1",

    pub static fn init(): VictoriaMetrics { return VictoriaMetrics{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, VICTORIA_METRICS_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(VICTORIA_METRICS_PORT))?;
        let hw = HttpWaitStrategy.init(alloc, "/health")?;
        * = hw.withPort(ContainerPort.tcp(VICTORIA_METRICS_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}
