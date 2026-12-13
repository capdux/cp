// Unified catalog of all 42+ testcontainers-modules community images with metadata lookup and dynamic factory.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { ContainerRequest, TcErr } from "../../testcontainers/src/index.cp";
import { Postgres, Mysql, Mariadb, MssqlServer, Oracle, CockroachDb, CrateDB, RQLite } from "./relational_db.cp";
import { Redis, RedisStack, Valkey, Mongo, DynamoDb, ScyllaDB, SurrealDb, OrientDb } from "./nosql_kv.cp";
import { ClickHouse, Databend, ArrowFlightSQL, ElasticSearch, Meilisearch, Solr, Weaviate, VictoriaMetrics } from "./analytics_search.cp";
import { ApacheKafka, ConfluentKafka, RabbitMq, Nats, Pulsar, Mosquitto, ElasticMq, Zookeeper } from "./messaging.cp";
import { LocalStack, Azurite, CloudSdk, MinIO, RustFS } from "./cloud_emulators.cp";
import { Neo4j, OpenLDAP, Dex, Zitadel, HashicorpVault } from "./graph_identity.cp";
import { Gitea, CncfDistribution, Consul, Selenium } from "./devops_git.cp";
import { K3s, KwokCluster, AnvilNode, ParityEthereum, GanacheCli } from "./k8s_blockchain.cp";

pub enum ModuleCategory: u8 {
    RelationalDb,
    NoSqlKv,
    AnalyticsSearch,
    Messaging,
    CloudEmulator,
    GraphIdentity,
    DevOpsGit,
    K8sBlockchain,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .RelationalDb => "relational_db",
            .NoSqlKv => "nosql_kv",
            .AnalyticsSearch => "analytics_search",
            .Messaging => "messaging",
            .CloudEmulator => "cloud_emulator",
            .GraphIdentity => "graph_identity",
            .DevOpsGit => "devops_git",
            .K8sBlockchain => "k8s_blockchain",
        };
    }
}

pub struct ModuleMeta {
    id: []const u8 = "",
    image: []const u8 = "",
    default_tag: []const u8 = "",
    primary_port: u16 = 0,
    category: ModuleCategory = .RelationalDb,
}

pub const MODULE_CATALOG: [42]ModuleMeta = [
    ModuleMeta{ id: "postgres", image: "postgres", default_tag: "11-alpine", primary_port: 5432, category: .RelationalDb },
    ModuleMeta{ id: "mysql", image: "mysql", default_tag: "8.1", primary_port: 3306, category: .RelationalDb },
    ModuleMeta{ id: "mariadb", image: "mariadb", default_tag: "11.3", primary_port: 3306, category: .RelationalDb },
    ModuleMeta{ id: "mssql", image: "mcr.microsoft.com/mssql/server", default_tag: "2022-CU14-ubuntu-22.04", primary_port: 1433, category: .RelationalDb },
    ModuleMeta{ id: "oracle", image: "gvenzl/oracle-free", default_tag: "23-slim-faststart", primary_port: 1521, category: .RelationalDb },
    ModuleMeta{ id: "cockroachdb", image: "cockroachdb/cockroach", default_tag: "v24.1.1", primary_port: 26257, category: .RelationalDb },
    ModuleMeta{ id: "cratedb", image: "crate", default_tag: "5.10.6", primary_port: 4200, category: .RelationalDb },
    ModuleMeta{ id: "rqlite", image: "rqlite/rqlite", default_tag: "8.36.3", primary_port: 4001, category: .RelationalDb },
    ModuleMeta{ id: "redis", image: "redis", default_tag: "5.0", primary_port: 6379, category: .NoSqlKv },
    ModuleMeta{ id: "redis-stack", image: "redis/redis-stack-server", default_tag: "7.2.0-v8", primary_port: 6379, category: .NoSqlKv },
    ModuleMeta{ id: "valkey", image: "valkey/valkey", default_tag: "8.0.2-alpine", primary_port: 6379, category: .NoSqlKv },
    ModuleMeta{ id: "mongo", image: "mongo", default_tag: "5.0.6", primary_port: 27017, category: .NoSqlKv },
    ModuleMeta{ id: "dynamodb", image: "amazon/dynamodb-local", default_tag: "2.0.0", primary_port: 8000, category: .NoSqlKv },
    ModuleMeta{ id: "scylladb", image: "scylladb/scylla", default_tag: "2025.1.0", primary_port: 9042, category: .NoSqlKv },
    ModuleMeta{ id: "surrealdb", image: "surrealdb/surrealdb", default_tag: "v2.2", primary_port: 8000, category: .NoSqlKv },
    ModuleMeta{ id: "orientdb", image: "orientdb", default_tag: "3.2.19", primary_port: 2424, category: .NoSqlKv },
    ModuleMeta{ id: "clickhouse", image: "clickhouse/clickhouse-server", default_tag: "23.3.8.21-alpine", primary_port: 8123, category: .AnalyticsSearch },
    ModuleMeta{ id: "databend", image: "datafuselabs/databend", default_tag: "v1.2.615", primary_port: 8000, category: .AnalyticsSearch },
    ModuleMeta{ id: "arrow-flightsql", image: "voltrondata/flight-sql", default_tag: "v1.4.1-slim", primary_port: 31337, category: .AnalyticsSearch },
    ModuleMeta{ id: "elasticsearch", image: "docker.elastic.co/elasticsearch/elasticsearch", default_tag: "7.16.1", primary_port: 9200, category: .AnalyticsSearch },
    ModuleMeta{ id: "meilisearch", image: "getmeili/meilisearch", default_tag: "v1.8.3", primary_port: 7700, category: .AnalyticsSearch },
    ModuleMeta{ id: "solr", image: "solr", default_tag: "9.5.0-slim", primary_port: 8983, category: .AnalyticsSearch },
    ModuleMeta{ id: "weaviate", image: "semitechnologies/weaviate", default_tag: "1.28.2", primary_port: 8080, category: .AnalyticsSearch },
    ModuleMeta{ id: "victoria-metrics", image: "victoriametrics/victoria-metrics", default_tag: "v1.96.0", primary_port: 8428, category: .AnalyticsSearch },
    ModuleMeta{ id: "kafka", image: "apache/kafka", default_tag: "3.8.0", primary_port: 9092, category: .Messaging },
    ModuleMeta{ id: "confluent-kafka", image: "confluentinc/cp-kafka", default_tag: "6.1.1", primary_port: 9092, category: .Messaging },
    ModuleMeta{ id: "rabbitmq", image: "rabbitmq", default_tag: "3.8.22-management", primary_port: 5672, category: .Messaging },
    ModuleMeta{ id: "nats", image: "nats", default_tag: "2.10.14", primary_port: 4222, category: .Messaging },
    ModuleMeta{ id: "pulsar", image: "apachepulsar/pulsar", default_tag: "2.10.6", primary_port: 6650, category: .Messaging },
    ModuleMeta{ id: "mosquitto", image: "eclipse-mosquitto", default_tag: "2.0.18", primary_port: 1883, category: .Messaging },
    ModuleMeta{ id: "elasticmq", image: "softwaremill/elasticmq", default_tag: "1.5.2", primary_port: 9324, category: .Messaging },
    ModuleMeta{ id: "zookeeper", image: "bitnamilegacy/zookeeper", default_tag: "3.9.0", primary_port: 2181, category: .Messaging },
    ModuleMeta{ id: "localstack", image: "localstack/localstack", default_tag: "4.5", primary_port: 4566, category: .CloudEmulator },
    ModuleMeta{ id: "azurite", image: "mcr.microsoft.com/azure-storage/azurite", default_tag: "3.34.0", primary_port: 10000, category: .CloudEmulator },
    ModuleMeta{ id: "minio", image: "minio/minio", default_tag: "RELEASE.2025-02-28T09-55-16Z", primary_port: 9000, category: .CloudEmulator },
    ModuleMeta{ id: "rustfs", image: "rustfs/rustfs", default_tag: "latest", primary_port: 9000, category: .CloudEmulator },
    ModuleMeta{ id: "neo4j", image: "neo4j", default_tag: "5.23-community", primary_port: 7687, category: .GraphIdentity },
    ModuleMeta{ id: "openldap", image: "bitnamilegacy/openldap", default_tag: "2.6.10", primary_port: 1389, category: .GraphIdentity },
    ModuleMeta{ id: "dex", image: "dexidp/dex", default_tag: "v2.41.1", primary_port: 5556, category: .GraphIdentity },
    ModuleMeta{ id: "vault", image: "hashicorp/vault", default_tag: "1.18", primary_port: 8200, category: .GraphIdentity },
    ModuleMeta{ id: "gitea", image: "gitea/gitea", default_tag: "1.22.6", primary_port: 3000, category: .DevOpsGit },
    ModuleMeta{ id: "anvil", image: "ghcr.io/foundry-rs/foundry", default_tag: "v1.1.0", primary_port: 8545, category: .K8sBlockchain },
];

pub fn lookupModuleMeta(id: []const u8): ModuleMeta? {
    for (m of MODULE_CATALOG) {
        if (eqIgnoreCase(m.id, id)) return m;
    }
    return null;
}

pub fn countModulesInCategory(cat: ModuleCategory): usize {
    let n: usize = 0;
    for (m of MODULE_CATALOG) {
        if (m.category == cat) n += 1;
    }
    return n;
}

/// Construct a default `ContainerRequest` for any supported community module by ID.
pub fn createModuleRequestByName(alloc: std.mem.Allocator, id: []const u8): ContainerRequest! {
    if (eqIgnoreCase(id, "postgres")) return Postgres.init().toRequest(alloc);
    if (eqIgnoreCase(id, "mysql")) return Mysql.init().toRequest(alloc);
    if (eqIgnoreCase(id, "mariadb")) return Mariadb.init().toRequest(alloc);
    if (eqIgnoreCase(id, "mssql")) return MssqlServer.init().toRequest(alloc);
    if (eqIgnoreCase(id, "oracle")) return Oracle.init().toRequest(alloc);
    if (eqIgnoreCase(id, "cockroachdb")) return CockroachDb.init().toRequest(alloc);
    if (eqIgnoreCase(id, "cratedb")) return CrateDB.init().toRequest(alloc);
    if (eqIgnoreCase(id, "rqlite")) return RQLite.init().toRequest(alloc);
    if (eqIgnoreCase(id, "redis")) return Redis.init().toRequest(alloc);
    if (eqIgnoreCase(id, "redis-stack")) return RedisStack.init().toRequest(alloc);
    if (eqIgnoreCase(id, "valkey")) return Valkey.init().toRequest(alloc);
    if (eqIgnoreCase(id, "mongo")) return Mongo.init().toRequest(alloc);
    if (eqIgnoreCase(id, "dynamodb")) return DynamoDb.init().toRequest(alloc);
    if (eqIgnoreCase(id, "scylladb")) return ScyllaDB.init().toRequest(alloc);
    if (eqIgnoreCase(id, "surrealdb")) return SurrealDb.init().toRequest(alloc);
    if (eqIgnoreCase(id, "orientdb")) return OrientDb.init().toRequest(alloc);
    if (eqIgnoreCase(id, "clickhouse")) return ClickHouse.init().toRequest(alloc);
    if (eqIgnoreCase(id, "databend")) return Databend.init().toRequest(alloc);
    if (eqIgnoreCase(id, "arrow-flightsql")) return ArrowFlightSQL.init().toRequest(alloc);
    if (eqIgnoreCase(id, "elasticsearch")) return ElasticSearch.init().toRequest(alloc);
    if (eqIgnoreCase(id, "meilisearch")) return Meilisearch.init().toRequest(alloc);
    if (eqIgnoreCase(id, "solr")) return Solr.init().toRequest(alloc);
    if (eqIgnoreCase(id, "weaviate")) return Weaviate.init().toRequest(alloc);
    if (eqIgnoreCase(id, "victoria-metrics")) return VictoriaMetrics.init().toRequest(alloc);
    if (eqIgnoreCase(id, "kafka")) return ApacheKafka.init().toRequest(alloc);
    if (eqIgnoreCase(id, "confluent-kafka")) return ConfluentKafka.init().toRequest(alloc);
    if (eqIgnoreCase(id, "rabbitmq")) return RabbitMq.init().toRequest(alloc);
    if (eqIgnoreCase(id, "nats")) return Nats.init().toRequest(alloc);
    if (eqIgnoreCase(id, "pulsar")) return Pulsar.init().toRequest(alloc);
    if (eqIgnoreCase(id, "mosquitto")) return Mosquitto.init().toRequest(alloc);
    if (eqIgnoreCase(id, "elasticmq")) return ElasticMq.init().toRequest(alloc);
    if (eqIgnoreCase(id, "zookeeper")) return Zookeeper.init().toRequest(alloc);
    if (eqIgnoreCase(id, "localstack")) return LocalStack.init().toRequest(alloc);
    if (eqIgnoreCase(id, "azurite")) return Azurite.init().toRequest(alloc);
    if (eqIgnoreCase(id, "minio")) return MinIO.init().toRequest(alloc);
    if (eqIgnoreCase(id, "rustfs")) return RustFS.init().toRequest(alloc);
    if (eqIgnoreCase(id, "neo4j")) return Neo4j.init().toRequest(alloc);
    if (eqIgnoreCase(id, "openldap")) return OpenLDAP.init().toRequest(alloc);
    if (eqIgnoreCase(id, "dex")) return Dex.init().toRequest(alloc);
    if (eqIgnoreCase(id, "zitadel")) return Zitadel.init().toRequest(alloc);
    if (eqIgnoreCase(id, "vault")) return HashicorpVault.init().toRequest(alloc);
    if (eqIgnoreCase(id, "gitea")) return Gitea.init().toRequest(alloc);
    if (eqIgnoreCase(id, "registry")) return CncfDistribution.init().toRequest(alloc);
    if (eqIgnoreCase(id, "consul")) return Consul.init().toRequest(alloc);
    if (eqIgnoreCase(id, "selenium")) return Selenium.chrome().toRequest(alloc);
    if (eqIgnoreCase(id, "k3s")) return K3s.init().toRequest(alloc);
    if (eqIgnoreCase(id, "kwok")) return KwokCluster.init().toRequest(alloc);
    if (eqIgnoreCase(id, "anvil")) return AnvilNode.init().toRequest(alloc);
    if (eqIgnoreCase(id, "parity")) return ParityEthereum.init().toRequest(alloc);
    if (eqIgnoreCase(id, "ganache")) return GanacheCli.init().toRequest(alloc);
    return TcErr.InvalidImageReference;
}
