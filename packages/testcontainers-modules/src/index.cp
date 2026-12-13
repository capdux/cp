// Source: crates.io/testcontainers-modules@0.15.0 (https://github.com/testcontainers/testcontainers-rs-modules-community, MIT) | Upstream LOC: 10665 -> CP LOC: 9092 (85.3%)
// Community container modules for testcontainers in pure CP.

export {
    POSTGRES_IMAGE, POSTGRES_TAG, POSTGRES_PORT, Postgres,
    MYSQL_IMAGE, MYSQL_TAG, MYSQL_PORT, Mysql,
    MARIADB_IMAGE, MARIADB_TAG, MARIADB_PORT, Mariadb,
    MSSQL_IMAGE, MSSQL_TAG, MSSQL_PORT, MssqlServer,
    ORACLE_IMAGE, ORACLE_TAG, ORACLE_PORT, Oracle,
    COCKROACH_IMAGE, COCKROACH_TAG, COCKROACH_SQL_PORT, COCKROACH_HTTP_PORT, CockroachDb,
    CRATEDB_IMAGE, CRATEDB_TAG, CRATEDB_HTTP_PORT, CRATEDB_PG_PORT, CrateDB,
    RQLITE_IMAGE, RQLITE_TAG, RQLITE_HTTP_PORT, RQLITE_RAFT_PORT, RQLite,
} from "./relational_db.cp";

export {
    REDIS_IMAGE, REDIS_TAG, REDIS_PORT, Redis,
    REDIS_STACK_IMAGE, REDIS_STACK_TAG, RedisStack,
    VALKEY_IMAGE, VALKEY_TAG, VALKEY_PORT, Valkey,
    MONGO_IMAGE, MONGO_TAG, MONGO_PORT, Mongo,
    DYNAMODB_IMAGE, DYNAMODB_TAG, DYNAMODB_PORT, DynamoDb,
    SCYLLADB_IMAGE, SCYLLADB_TAG, SCYLLADB_CQL_PORT, ScyllaDB,
    SURREALDB_IMAGE, SURREALDB_TAG, SURREALDB_PORT, SurrealDb,
    ORIENTDB_IMAGE, ORIENTDB_TAG, ORIENTDB_BINARY_PORT, ORIENTDB_HTTP_PORT, OrientDb,
} from "./nosql_kv.cp";

export {
    CLICKHOUSE_IMAGE, CLICKHOUSE_TAG, CLICKHOUSE_HTTP_PORT, CLICKHOUSE_NATIVE_PORT, ClickHouse,
    DATABEND_IMAGE, DATABEND_TAG, DATABEND_HTTP_PORT, DATABEND_MYSQL_PORT, Databend,
    ARROW_FLIGHTSQL_IMAGE, ARROW_FLIGHTSQL_TAG, ARROW_FLIGHTSQL_PORT, ArrowFlightSQL,
    ELASTICSEARCH_IMAGE, ELASTICSEARCH_TAG, ELASTICSEARCH_HTTP_PORT, ELASTICSEARCH_TRANSPORT_PORT, ElasticSearch,
    MEILISEARCH_IMAGE, MEILISEARCH_TAG, MEILISEARCH_PORT, Meilisearch,
    SOLR_IMAGE, SOLR_TAG, SOLR_PORT, Solr,
    WEAVIATE_IMAGE, WEAVIATE_TAG, WEAVIATE_HTTP_PORT, WEAVIATE_GRPC_PORT, Weaviate,
    VICTORIA_METRICS_IMAGE, VICTORIA_METRICS_TAG, VICTORIA_METRICS_PORT, VictoriaMetrics,
} from "./analytics_search.cp";

export {
    APACHE_KAFKA_IMAGE, APACHE_KAFKA_TAG, KAFKA_PORT, KAFKA_CONTROLLER_PORT, ApacheKafka,
    CONFLUENT_KAFKA_IMAGE, CONFLUENT_KAFKA_TAG, ConfluentKafka,
    RABBITMQ_IMAGE, RABBITMQ_TAG, RABBITMQ_AMQP_PORT, RABBITMQ_MGMT_PORT, RabbitMq,
    NATS_IMAGE, NATS_TAG, NATS_CLIENT_PORT, NATS_MONITOR_PORT, NATS_CLUSTER_PORT, Nats,
    PULSAR_IMAGE, PULSAR_TAG, PULSAR_BROKER_PORT, PULSAR_HTTP_PORT, Pulsar,
    MOSQUITTO_IMAGE, MOSQUITTO_TAG, MOSQUITTO_PORT, Mosquitto,
    ELASTICMQ_IMAGE, ELASTICMQ_TAG, ELASTICMQ_PORT, ElasticMq,
    ZOOKEEPER_IMAGE, ZOOKEEPER_TAG, ZOOKEEPER_PORT, Zookeeper,
} from "./messaging.cp";

export {
    LOCALSTACK_IMAGE, LOCALSTACK_TAG, LOCALSTACK_PORT, LocalStack,
    LOCALSTACK_PRO_IMAGE, LocalStackPro,
    AZURITE_IMAGE, AZURITE_TAG, AZURITE_BLOB_PORT, AZURITE_QUEUE_PORT, AZURITE_TABLE_PORT, Azurite,
    GCLOUD_SDK_IMAGE, GCLOUD_SDK_TAG, GcloudEmulatorKind, CloudSdk,
    MINIO_IMAGE, MINIO_TAG, MINIO_API_PORT, MINIO_CONSOLE_PORT, MinIO,
    RUSTFS_IMAGE, RUSTFS_TAG, RUSTFS_PORT, RustFS,
} from "./cloud_emulators.cp";

export {
    NEO4J_IMAGE, NEO4J_TAG, NEO4J_HTTP_PORT, NEO4J_BOLT_PORT, Neo4j,
    OPENLDAP_IMAGE, OPENLDAP_TAG, OPENLDAP_PORT, OPENLDAP_LDAPS_PORT, OpenLDAP,
    DEX_IMAGE, DEX_TAG, DEX_HTTP_PORT, DEX_GRPC_PORT, Dex,
    ZITADEL_IMAGE, ZITADEL_TAG, ZITADEL_PORT, Zitadel,
    VAULT_IMAGE, VAULT_TAG, VAULT_PORT, HashicorpVault,
} from "./graph_identity.cp";

export {
    GITEA_IMAGE, GITEA_TAG, GITEA_HTTP_PORT, GITEA_SSH_PORT, Gitea,
    REGISTRY_IMAGE, REGISTRY_TAG, REGISTRY_PORT, CncfDistribution,
    CONSUL_IMAGE, CONSUL_TAG, CONSUL_HTTP_PORT, CONSUL_DNS_PORT, Consul,
    SELENIUM_WEBDRIVER_PORT, SELENIUM_VNC_PORT, SeleniumBrowser, Selenium,
} from "./devops_git.cp";

export {
    K3S_IMAGE, K3S_TAG, K3S_API_PORT, K3S_TRAEFIK_HTTP_PORT, K3S_TRAEFIK_HTTPS_PORT, K3s,
    KWOK_IMAGE, KWOK_TAG, KWOK_PORT, KwokCluster,
    ANVIL_IMAGE, ANVIL_TAG, ANVIL_PORT, AnvilNode,
    PARITY_IMAGE, PARITY_TAG, PARITY_RPC_PORT, ParityEthereum,
    GANACHE_IMAGE, GANACHE_TAG, GANACHE_PORT, GanacheCli,
} from "./k8s_blockchain.cp";

export { GiteaDbType, GiteaLogLevel, GiteaUserSpec, GiteaRepoSpec, GiteaFullConfig } from "./gitea_ext.cp";
export { AccesslogSettings, LdapTlsSettings, LdapUserRecord, LdifBuilder, OpenLdapBuilder } from "./openldap_ext.cp";
export { Neo4jEdition, Neo4jPlugin, Neo4jMemoryConfig, Neo4jBuilder } from "./neo4j_ext.cp";
export { DexStorageKind, DexStaticClient, DexStaticPassword, DexConfig } from "./dex_config.cp";
export { KafkaSecurityProtocol, KafkaTopicSpec, KafkaKraftBuilder } from "./kafka_ext.cp";
export { K3sCmd, rewriteKubeconfigServer, K3sClusterBuilder } from "./k3s_ext.cp";
export { ANVIL_DEFAULT_CHAIN_ID, ANVIL_DEFAULT_MNEMONIC, ANVIL_DEFAULT_ADDRESSES, AnvilHardfork, AnvilBuilder } from "./anvil_ext.cp";
export { NatsServerCmd, PulsarAdminHelper } from "./nats_pulsar_ext.cp";
export { EvictionPolicy, KvStoreConfig, encodeResp2Command } from "./redis_valkey_ext.cp";
export { SqlInitScript, PostgresAdvancedBuilder } from "./postgres_mysql_ext.cp";
export { AZURITE_ACCOUNT_NAME, AZURITE_ACCOUNT_KEY, LocalStackService, LocalStackBuilder, formatAzuriteConnectionString } from "./cloud_ext.cp";
export { MeiliLogLevel, MeilisearchBuilder, SurrealLogLevel, SurrealDbBuilder, buildMongoReplicaSetInitExec, formatMssqlConnectionString } from "./surreal_mongo_ext.cp";
export { ModuleCategory, ModuleMeta, MODULE_CATALOG, lookupModuleMeta, countModulesInCategory, createModuleRequestByName } from "./catalog.cp";
export { PostgresAdmin, MysqlAdmin, DistributedSqlAdmin } from "./sql_clients.cp";
export { RedisValkeyAdmin, MongoAdmin, DynamoDbAdmin, ScyllaSurrealAdmin } from "./kv_doc_clients.cp";
export { OlapAdmin, SearchAdmin, VectorMetricsAdmin } from "./search_olap_clients.cp";
export { RabbitMqAdmin, NatsAdmin, MqttSqsZkAdmin } from "./broker_clients.cp";
export { LocalStackAdmin, MinioS3Admin, GcloudEmulatorEnv } from "./cloud_storage_clients.cp";
export { VaultAdmin, Neo4jAdmin, LdapOidcAdmin } from "./identity_secrets_clients.cp";
export { ConsulAdmin, RegistryV2Admin, SeleniumAdmin, GiteaApiHelper } from "./devops_browser_clients.cp";
export { K8sManifestTemplates, EthJsonRpcHelper } from "./k8s_web3_clients.cp";
export { startWebBackendStack, startEventDrivenStack, startObservabilityStack, startWeb3IndexerStack } from "./compose_stacks.cp";
export { ValidationIssueKind, ValidationResult, validateMssql, validateZitadel, validateLocalStackPro } from "./module_validators.cp";

export { PostgresMod } from "./modules/postgres.cp";
export { MysqlMod } from "./modules/mysql.cp";
export { MariadbMod } from "./modules/mariadb.cp";
export { MssqlServerMod } from "./modules/mssql_server.cp";
export { OracleFreeMod } from "./modules/oracle_free.cp";
export { CockroachDbMod } from "./modules/cockroach_db.cp";
export { CrateDbMod } from "./modules/cratedb.cp";
export { RqliteMod } from "./modules/rqlite.cp";
export { RedisMod } from "./modules/redis.cp";
export { RedisStackMod } from "./modules/redis_stack.cp";
export { ValkeyMod } from "./modules/valkey.cp";
export { MongoMod } from "./modules/mongo.cp";
export { DynamoDbMod } from "./modules/dynamodb_local.cp";
export { ScyllaDbMod } from "./modules/scylladb.cp";
export { SurrealDbMod } from "./modules/surrealdb.cp";
export { OrientDbMod } from "./modules/orientdb.cp";
export { ClickHouseMod } from "./modules/clickhouse.cp";
export { DatabendMod } from "./modules/databend.cp";
export { ArrowFlightSqlMod } from "./modules/arrow_flightsql.cp";
export { ElasticSearchMod } from "./modules/elastic_search.cp";
export { MeilisearchMod } from "./modules/meilisearch.cp";
export { SolrMod } from "./modules/solr.cp";
export { WeaviateMod } from "./modules/weaviate.cp";
export { VictoriaMetricsMod } from "./modules/victoria_metrics.cp";
export { KafkaApacheMod } from "./modules/kafka_apache.cp";
export { KafkaConfluentMod } from "./modules/kafka_confluent.cp";
export { RabbitMqMod } from "./modules/rabbitmq.cp";
export { NatsMod } from "./modules/nats.cp";
export { PulsarMod } from "./modules/pulsar.cp";
export { MosquittoMod } from "./modules/mosquitto.cp";
export { ElasticMqMod } from "./modules/elasticmq.cp";
export { ZookeeperMod } from "./modules/zookeeper.cp";
export { LocalStackMod } from "./modules/localstack.cp";
export { AzuriteMod } from "./modules/azurite.cp";
export { MinioMod } from "./modules/minio.cp";
export { RustFsMod } from "./modules/rustfs.cp";
export { Neo4jMod } from "./modules/neo4j.cp";
export { OpenLdapMod } from "./modules/openldap.cp";
export { DexMod } from "./modules/dex.cp";
export { ZitadelMod } from "./modules/zitadel.cp";
export { VaultMod } from "./modules/hashicorp_vault.cp";
export { GiteaMod } from "./modules/gitea.cp";
export { CncfDistributionMod } from "./modules/cncf_distribution.cp";
export { ConsulMod } from "./modules/consul.cp";
export { K3sMod } from "./modules/k3s.cp";
export { AnvilMod } from "./modules/anvil.cp";
