// Type definitions for CP

export class Postgres {
    tag: &[]u8,
    db_name: &[]u8,
    user: &[]u8,
    password: &[]u8,
    host_auth_method: (&[]u8)?,
    init_sql: (&[]u8)?,
    fn init(): Postgres;
    fn withTag(_: auto, tag: &[]u8): &mut Postgres;
    fn withDbName(_: auto, name: &[]u8): &mut Postgres;
    fn withUser(_: auto, user: &[]u8): &mut Postgres;
    fn withPassword(_: auto, pass: &[]u8): &mut Postgres;
    fn withHostAuthMethod(_: auto, method: &[]u8): &mut Postgres;
    fn withInitSql(_: auto, sql: &[]u8): &mut Postgres;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn connectionUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class Mysql {
    tag: &[]u8,
    root_password: (&[]u8)?,
    allow_empty_root: bool,
    database: (&[]u8)?,
    user: (&[]u8)?,
    password: (&[]u8)?,
    init_sql: (&[]u8)?,
    fn init(): Mysql;
    fn withTag(_: auto, tag: &[]u8): &mut Mysql;
    fn withRootPassword(_: auto, pass: &[]u8): &mut Mysql;
    fn withDatabase(_: auto, db: &[]u8): &mut Mysql;
    fn withUser(_: auto, user: &[]u8, pass: &[]u8): &mut Mysql;
    fn withInitSql(_: auto, sql: &[]u8): &mut Mysql;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn connectionUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class Mariadb {
    tag: &[]u8,
    root_password: (&[]u8)?,
    database: (&[]u8)?,
    user: (&[]u8)?,
    password: (&[]u8)?,
    fn init(): Mariadb;
    fn withTag(_: auto, tag: &[]u8): &mut Mariadb;
    fn withRootPassword(_: auto, pass: &[]u8): &mut Mariadb;
    fn withDatabase(_: auto, db: &[]u8): &mut Mariadb;
    fn withUser(_: auto, u: &[]u8, p: &[]u8): &mut Mariadb;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class MssqlServer {
    tag: &[]u8,
    accept_eula: bool,
    sa_password: &[]u8,
    pid: &[]u8,
    fn init(): MssqlServer;
    fn withAcceptEula(_: auto): &mut MssqlServer;
    fn withSaPassword(_: auto, pass: &[]u8): &mut MssqlServer;
    fn withPid(_: auto, pid: &[]u8): &mut MssqlServer;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Oracle {
    tag: &[]u8,
    password: &[]u8,
    app_user: (&[]u8)?,
    app_user_password: (&[]u8)?,
    fn init(): Oracle;
    fn withPassword(_: auto, pass: &[]u8): &mut Oracle;
    fn withAppUser(_: auto, user: &[]u8, pass: &[]u8): &mut Oracle;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class CockroachDb {
    tag: &[]u8,
    insecure: bool,
    database: (&[]u8)?,
    fn init(): CockroachDb;
    fn withTag(_: auto, tag: &[]u8): &mut CockroachDb;
    fn withDatabase(_: auto, db: &[]u8): &mut CockroachDb;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class CrateDB {
    tag: &[]u8,
    heap_size: &[]u8,
    fn init(): CrateDB;
    fn withTag(_: auto, tag: &[]u8): &mut CrateDB;
    fn withHeapSize(_: auto, sz: &[]u8): &mut CrateDB;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class RQLite {
    tag: &[]u8,
    fn init(): RQLite;
    fn withTag(_: auto, tag: &[]u8): &mut RQLite;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Redis {
    tag: &[]u8,
    password: (&[]u8)?,
    appendonly: bool,
    fn init(): Redis;
    fn withTag(_: auto, tag: &[]u8): &mut Redis;
    fn withPassword(_: auto, pass: &[]u8): &mut Redis;
    fn withAppendOnly(_: auto, enabled: bool): &mut Redis;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn connectionUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class RedisStack {
    tag: &[]u8,
    fn init(): RedisStack;
    fn withTag(_: auto, tag: &[]u8): &mut RedisStack;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Valkey {
    tag: &[]u8,
    password: (&[]u8)?,
    maxmemory: (&[]u8)?,
    databases: u32,
    fn init(): Valkey;
    fn withTag(_: auto, tag: &[]u8): &mut Valkey;
    fn withPassword(_: auto, pass: &[]u8): &mut Valkey;
    fn withMaxMemory(_: auto, mem: &[]u8): &mut Valkey;
    fn withDatabases(_: auto, n: u32): &mut Valkey;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Mongo {
    tag: &[]u8,
    root_username: (&[]u8)?,
    root_password: (&[]u8)?,
    replica_set: (&[]u8)?,
    fn init(): Mongo;
    fn withTag(_: auto, tag: &[]u8): &mut Mongo;
    fn withRootCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut Mongo;
    fn withReplicaSet(_: auto, rs: &[]u8): &mut Mongo;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn connectionUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class DynamoDb {
    tag: &[]u8,
    in_memory: bool,
    shared_db: bool,
    fn init(): DynamoDb;
    fn withTag(_: auto, tag: &[]u8): &mut DynamoDb;
    fn withSharedDb(_: auto, shared: bool): &mut DynamoDb;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ScyllaDB {
    tag: &[]u8,
    smp: u32,
    memory: &[]u8,
    developer_mode: bool,
    fn init(): ScyllaDB;
    fn withTag(_: auto, tag: &[]u8): &mut ScyllaDB;
    fn withSmp(_: auto, smp: u32): &mut ScyllaDB;
    fn withMemory(_: auto, mem: &[]u8): &mut ScyllaDB;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class SurrealDb {
    tag: &[]u8,
    username: &[]u8,
    password: &[]u8,
    strict: bool,
    storage: &[]u8,
    fn init(): SurrealDb;
    fn withTag(_: auto, tag: &[]u8): &mut SurrealDb;
    fn withCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut SurrealDb;
    fn withStrict(_: auto, strict: bool): &mut SurrealDb;
    fn withStorage(_: auto, storage: &[]u8): &mut SurrealDb;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class OrientDb {
    tag: &[]u8,
    root_password: &[]u8,
    fn init(): OrientDb;
    fn withRootPassword(_: auto, pass: &[]u8): &mut OrientDb;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ClickHouse {
    tag: &[]u8,
    db: &[]u8,
    user: &[]u8,
    password: &[]u8,
    fn init(): ClickHouse;
    fn withTag(_: auto, tag: &[]u8): &mut ClickHouse;
    fn withCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut ClickHouse;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Databend {
    tag: &[]u8,
    user: &[]u8,
    password: &[]u8,
    fn init(): Databend;
    fn withCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut Databend;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ArrowFlightSQL {
    tag: &[]u8,
    backend: &[]u8,
    username: &[]u8,
    password: &[]u8,
    fn init(): ArrowFlightSQL;
    fn withBackend(_: auto, backend: &[]u8): &mut ArrowFlightSQL;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ElasticSearch {
    tag: &[]u8,
    single_node: bool,
    security_enabled: bool,
    fn init(): ElasticSearch;
    fn withTag(_: auto, tag: &[]u8): &mut ElasticSearch;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Meilisearch {
    tag: &[]u8,
    master_key: (&[]u8)?,
    env_mode: &[]u8,
    no_analytics: bool,
    fn init(): Meilisearch;
    fn withTag(_: auto, tag: &[]u8): &mut Meilisearch;
    fn withMasterKey(_: auto, key: &[]u8): &mut Meilisearch;
    fn withEnvMode(_: auto, mode: &[]u8): &mut Meilisearch;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Solr {
    tag: &[]u8,
    core_name: (&[]u8)?,
    fn init(): Solr;
    fn withCore(_: auto, name: &[]u8): &mut Solr;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Weaviate {
    tag: &[]u8,
    anonymous_access: bool,
    fn init(): Weaviate;
    fn withTag(_: auto, tag: &[]u8): &mut Weaviate;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class VictoriaMetrics {
    tag: &[]u8,
    retention_period: &[]u8,
    fn init(): VictoriaMetrics;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ApacheKafka {
    tag: &[]u8,
    cluster_id: &[]u8,
    node_id: u32,
    fn init(): ApacheKafka;
    fn withTag(_: auto, tag: &[]u8): &mut ApacheKafka;
    fn withClusterId(_: auto, id: &[]u8): &mut ApacheKafka;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ConfluentKafka {
    tag: &[]u8,
    broker_id: u32,
    zookeeper_connect: &[]u8,
    fn init(): ConfluentKafka;
    fn withTag(_: auto, tag: &[]u8): &mut ConfluentKafka;
    fn withZookeeper(_: auto, zk: &[]u8): &mut ConfluentKafka;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class RabbitMq {
    tag: &[]u8,
    default_user: &[]u8,
    default_pass: &[]u8,
    default_vhost: &[]u8,
    fn init(): RabbitMq;
    fn withTag(_: auto, tag: &[]u8): &mut RabbitMq;
    fn withCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut RabbitMq;
    fn withVhost(_: auto, vhost: &[]u8): &mut RabbitMq;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn amqpUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class Nats {
    tag: &[]u8,
    jetstream: bool,
    user: (&[]u8)?,
    password: (&[]u8)?,
    auth_token: (&[]u8)?,
    fn init(): Nats;
    fn withTag(_: auto, tag: &[]u8): &mut Nats;
    fn withJetStream(_: auto, enabled: bool): &mut Nats;
    fn withUserPass(_: auto, user: &[]u8, pass: &[]u8): &mut Nats;
    fn withAuthToken(_: auto, tok: &[]u8): &mut Nats;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Pulsar {
    tag: &[]u8,
    enable_transactions: bool,
    fn init(): Pulsar;
    fn withTag(_: auto, tag: &[]u8): &mut Pulsar;
    fn withTransactions(_: auto, enabled: bool): &mut Pulsar;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Mosquitto {
    tag: &[]u8,
    fn init(): Mosquitto;
    fn withTag(_: auto, tag: &[]u8): &mut Mosquitto;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ElasticMq {
    tag: &[]u8,
    fn init(): ElasticMq;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Zookeeper {
    tag: &[]u8,
    allow_anonymous_login: bool,
    fn init(): Zookeeper;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class LocalStack {
    tag: &[]u8,
    services: (&[]u8)?,
    default_region: &[]u8,
    fn init(): LocalStack;
    fn withTag(_: auto, tag: &[]u8): &mut LocalStack;
    fn withServices(_: auto, services: &[]u8): &mut LocalStack;
    fn withRegion(_: auto, region: &[]u8): &mut LocalStack;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class LocalStackPro {
    tag: &[]u8,
    auth_token: &[]u8,
    services: (&[]u8)?,
    fn init(auth_token: &[]u8): LocalStackPro;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Azurite {
    tag: &[]u8,
    in_memory: bool,
    skip_api_version_check: bool,
    fn init(): Azurite;
    fn withTag(_: auto, tag: &[]u8): &mut Azurite;
    fn withSkipApiVersionCheck(_: auto, skip: bool): &mut Azurite;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export enum GcloudEmulatorKind {
    PubSub,
    Datastore,
    Firestore,
    Bigtable,
    Spanner
}

export class CloudSdk {
    tag: &[]u8,
    emulator: GcloudEmulatorKind,
    project: &[]u8,
    fn pubsub(): CloudSdk;
    fn datastore(project: &[]u8): CloudSdk;
    fn firestore(): CloudSdk;
    fn bigtable(): CloudSdk;
    fn spanner(): CloudSdk;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class MinIO {
    tag: &[]u8,
    root_user: &[]u8,
    root_password: &[]u8,
    fn init(): MinIO;
    fn withTag(_: auto, tag: &[]u8): &mut MinIO;
    fn withCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut MinIO;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class RustFS {
    tag: &[]u8,
    access_key: &[]u8,
    secret_key: &[]u8,
    fn init(): RustFS;
    fn withCredentials(_: auto, ak: &[]u8, sk: &[]u8): &mut RustFS;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Neo4j {
    tag: &[]u8,
    user: &[]u8,
    password: &[]u8,
    enterprise: bool,
    apoc_enabled: bool,
    fn init(): Neo4j;
    fn withTag(_: auto, tag: &[]u8): &mut Neo4j;
    fn withAuth(_: auto, user: &[]u8, pass: &[]u8): &mut Neo4j;
    fn withEnterprise(_: auto, enabled: bool): &mut Neo4j;
    fn withApoc(_: auto, enabled: bool): &mut Neo4j;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn boltUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class OpenLDAP {
    tag: &[]u8,
    root_dn: &[]u8,
    admin_username: &[]u8,
    admin_password: &[]u8,
    users: (&[]u8)?,
    passwords: (&[]u8)?,
    custom_ldif: (&[]u8)?,
    fn init(): OpenLDAP;
    fn withTag(_: auto, tag: &[]u8): &mut OpenLDAP;
    fn withRootDn(_: auto, dn: &[]u8): &mut OpenLDAP;
    fn withAdminCredentials(_: auto, user: &[]u8, pass: &[]u8): &mut OpenLDAP;
    fn withUsers(_: auto, users: &[]u8, passwords: &[]u8): &mut OpenLDAP;
    fn withCustomLdif(_: auto, ldif: &[]u8): &mut OpenLDAP;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Dex {
    tag: &[]u8,
    issuer: &[]u8,
    enable_password_db: bool,
    config_yaml: (&[]u8)?,
    fn init(): Dex;
    fn withTag(_: auto, tag: &[]u8): &mut Dex;
    fn withIssuer(_: auto, issuer: &[]u8): &mut Dex;
    fn withConfigYaml(_: auto, yaml: &[]u8): &mut Dex;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Zitadel {
    tag: &[]u8,
    masterkey: &[]u8,
    db_host: &[]u8,
    fn init(): Zitadel;
    fn withMasterkey(_: auto, key: &[]u8): &mut Zitadel;
    fn withDbHost(_: auto, host: &[]u8): &mut Zitadel;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class HashicorpVault {
    tag: &[]u8,
    root_token: &[]u8,
    listen_addr: &[]u8,
    fn init(): HashicorpVault;
    fn withTag(_: auto, tag: &[]u8): &mut HashicorpVault;
    fn withRootToken(_: auto, token: &[]u8): &mut HashicorpVault;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Gitea {
    tag: &[]u8,
    admin_user: &[]u8,
    admin_password: &[]u8,
    admin_email: &[]u8,
    disable_registration: bool,
    fn init(): Gitea;
    fn withTag(_: auto, tag: &[]u8): &mut Gitea;
    fn withAdminAccount(_: auto, user: &[]u8, pass: &[]u8, email: &[]u8): &mut Gitea;
    fn withDisableRegistration(_: auto, disable: bool): &mut Gitea;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class CncfDistribution {
    tag: &[]u8,
    enable_delete: bool,
    fn init(): CncfDistribution;
    fn withTag(_: auto, tag: &[]u8): &mut CncfDistribution;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class Consul {
    tag: &[]u8,
    local_config: (&[]u8)?,
    fn init(): Consul;
    fn withTag(_: auto, tag: &[]u8): &mut Consul;
    fn withLocalConfig(_: auto, json: &[]u8): &mut Consul;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export enum SeleniumBrowser {
    Chrome,
    Firefox,
    Edge
}

export class Selenium {
    browser: SeleniumBrowser,
    tag: &[]u8,
    shm_size: u64,
    fn chrome(): Selenium;
    fn firefox(): Selenium;
    fn edge(): Selenium;
    fn withTag(_: auto, tag: &[]u8): &mut Selenium;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class K3s {
    tag: &[]u8,
    disable_traefik: bool,
    snapshotter: &[]u8,
    fn init(): K3s;
    fn withTag(_: auto, tag: &[]u8): &mut K3s;
    fn withTraefik(_: auto, enabled: bool): &mut K3s;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class KwokCluster {
    tag: &[]u8,
    fn init(): KwokCluster;
    fn withTag(_: auto, tag: &[]u8): &mut KwokCluster;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class AnvilNode {
    tag: &[]u8,
    chain_id: u64?,
    fork_url: (&[]u8)?,
    fork_block_number: u64?,
    block_time_secs: u64?,
    accounts: u32,
    fn init(): AnvilNode;
    fn withTag(_: auto, tag: &[]u8): &mut AnvilNode;
    fn withChainId(_: auto, id: u64): &mut AnvilNode;
    fn withForkUrl(_: auto, url: &[]u8): &mut AnvilNode;
    fn withForkBlockNumber(_: auto, block: u64): &mut AnvilNode;
    fn withBlockTimeSecs(_: auto, secs: u64): &mut AnvilNode;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class ParityEthereum {
    tag: &[]u8,
    fn init(): ParityEthereum;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class GanacheCli {
    tag: &[]u8,
    network_id: u32,
    number_of_accounts: u32,
    mnemonic: (&[]u8)?,
    fn init(): GanacheCli;
    fn withNetworkId(_: auto, id: u32): &mut GanacheCli;
    fn withAccounts(_: auto, n: u32): &mut GanacheCli;
    fn withMnemonic(_: auto, m: &[]u8): &mut GanacheCli;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export enum GiteaDbType {
    Sqlite3,
    Postgres,
    Mysql
}

export enum GiteaLogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error
}

export class GiteaUserSpec {
    username: []u8,
    password: []u8,
    email: []u8,
    is_admin: bool,
    must_change_password: bool,
    fn init(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, email: &[]u8, is_admin: bool): !GiteaUserSpec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn buildCreateUserExec(alloc: std.mem.Allocator): !ExecCommand;
    fn buildAccessTokenExec(alloc: std.mem.Allocator, token_name: &[]u8, scopes: &[]u8): !ExecCommand;
}

export class GiteaRepoSpec {
    name: &[]u8,
    description: &[]u8,
    is_private: bool,
    auto_init: bool,
    default_branch: &[]u8,
    fn toCreateJson(alloc: std.mem.Allocator): ![]u8;
}

export class GiteaFullConfig {
    tag: &[]u8,
    app_name: &[]u8,
    domain: &[]u8,
    http_port: u16,
    ssh_port: u16,
    db_type: GiteaDbType,
    db_host: &[]u8,
    db_name: &[]u8,
    db_user: &[]u8,
    db_pass: &[]u8,
    log_level: GiteaLogLevel,
    disable_registration: bool,
    require_signin_view: bool,
    enable_actions: bool,
    enable_packages: bool,
    users: std.ArrayList(GiteaUserSpec),
    fn init(): GiteaFullConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withTag(_: auto, tag: &[]u8): &mut GiteaFullConfig;
    fn withAppName(_: auto, name: &[]u8): &mut GiteaFullConfig;
    fn withDbType(_: auto, db: GiteaDbType): &mut GiteaFullConfig;
    fn withLogLevel(_: auto, lvl: GiteaLogLevel): &mut GiteaFullConfig;
    fn withActions(_: auto, enabled: bool): &mut GiteaFullConfig;
    fn withPackages(_: auto, enabled: bool): &mut GiteaFullConfig;
    fn withDisableRegistration(_: auto, disable: bool): &mut GiteaFullConfig;
    fn addUser(_: auto, alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, email: &[]u8, is_admin: bool): !void;
    fn renderAppIni(alloc: std.mem.Allocator): ![]u8;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn apiBaseUrl(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class AccesslogSettings {
    enabled: bool,
    log_ops: &[]u8,
    log_purge: &[]u8,
    log_db_suffix: &[]u8,
    fn disabled(): AccesslogSettings;
    fn enabledWrites(): AccesslogSettings;
    fn withLogOps(_: auto, ops: &[]u8): &mut AccesslogSettings;
    fn withLogPurge(_: auto, purge: &[]u8): &mut AccesslogSettings;
}

export class LdapTlsSettings {
    enabled: bool,
    cert_file: &[]u8,
    key_file: &[]u8,
    ca_file: &[]u8,
    fn disabled(): LdapTlsSettings;
    fn enabledDefault(): LdapTlsSettings;
}

export class LdapUserRecord {
    uid: []u8,
    cn: []u8,
    sn: []u8,
    mail: []u8,
    password: []u8,
    ou: []u8,
    fn init(alloc: std.mem.Allocator, uid: &[]u8, cn: &[]u8, sn: &[]u8, mail: &[]u8, password: &[]u8, ou: &[]u8): !LdapUserRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn dn(alloc: std.mem.Allocator, root_dn: &[]u8): ![]u8;
}

export class LdifBuilder {
    root_dn: []u8,
    ous: std.ArrayList([]u8),
    users: std.ArrayList(LdapUserRecord),
    fn init(alloc: std.mem.Allocator, root_dn: &[]u8): !LdifBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addOu(_: auto, alloc: std.mem.Allocator, ou_name: &[]u8): !void;
    fn addUser(_: auto, alloc: std.mem.Allocator, uid: &[]u8, cn: &[]u8, sn: &[]u8, mail: &[]u8, pass: &[]u8, ou: &[]u8): !void;
    fn renderLdif(alloc: std.mem.Allocator): ![]u8;
    fn userCount(): usize;
}

export class OpenLdapBuilder {
    tag: &[]u8,
    root_dn: &[]u8,
    admin_user: &[]u8,
    admin_pass: &[]u8,
    config_admin_pass: &[]u8,
    accesslog: AccesslogSettings,
    tls: LdapTlsSettings,
    enable_memberof: bool,
    allow_anon_binding: bool,
    fn init(): OpenLdapBuilder;
    fn withAccesslog(_: auto, al: AccesslogSettings): &mut OpenLdapBuilder;
    fn withTls(_: auto, tls: LdapTlsSettings): &mut OpenLdapBuilder;
    fn withAllowAnonBinding(_: auto, allow: bool): &mut OpenLdapBuilder;
    fn toRequest(alloc: std.mem.Allocator, ldif: (&[]u8)?): !ContainerRequest;
    fn ldapUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export enum Neo4jEdition {
    Community,
    Enterprise
}

export enum Neo4jPlugin {
    Apoc,
    GraphDataScience,
    Bloom,
    N10s
}

export class Neo4jMemoryConfig {
    heap_initial: &[]u8,
    heap_max: &[]u8,
    pagecache_size: &[]u8,
    fn small(): Neo4jMemoryConfig;
    fn medium(): Neo4jMemoryConfig;
}

export class Neo4jBuilder {
    version: &[]u8,
    edition: Neo4jEdition,
    user: &[]u8,
    password: &[]u8,
    auth_disabled: bool,
    memory: Neo4jMemoryConfig,
    plugins: std.ArrayList(Neo4jPlugin),
    unrestricted_procs: (&[]u8)?,
    fn init(): Neo4jBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withVersion(_: auto, ver: &[]u8): &mut Neo4jBuilder;
    fn withEdition(_: auto, ed: Neo4jEdition): &mut Neo4jBuilder;
    fn withAuth(_: auto, user: &[]u8, pass: &[]u8): &mut Neo4jBuilder;
    fn withoutAuth(_: auto): &mut Neo4jBuilder;
    fn withMemory(_: auto, mem: Neo4jMemoryConfig): &mut Neo4jBuilder;
    fn withUnrestrictedProcs(_: auto, procs: &[]u8): &mut Neo4jBuilder;
    fn addPlugin(_: auto, alloc: std.mem.Allocator, plugin: Neo4jPlugin): !void;
    fn formatPluginsJson(alloc: std.mem.Allocator): ![]u8;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export enum DexStorageKind {
    Memory,
    Sqlite3,
    Postgres
}

export class DexStaticClient {
    id: []u8,
    secret: []u8,
    name: []u8,
    redirect_uri: []u8,
    fn init(alloc: std.mem.Allocator, id: &[]u8, secret: &[]u8, name: &[]u8, redirect_uri: &[]u8): !DexStaticClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DexStaticPassword {
    email: []u8,
    bcrypt_hash: []u8,
    username: []u8,
    user_id: []u8,
    fn init(alloc: std.mem.Allocator, email: &[]u8, hash: &[]u8, username: &[]u8, user_id: &[]u8): !DexStaticPassword;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DexConfig {
    issuer: &[]u8,
    storage: DexStorageKind,
    sqlite_file: &[]u8,
    web_http: &[]u8,
    grpc_addr: &[]u8,
    enable_password_db: bool,
    clients: std.ArrayList(DexStaticClient),
    passwords: std.ArrayList(DexStaticPassword),
    fn init(): DexConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withIssuer(_: auto, issuer: &[]u8): &mut DexConfig;
    fn withStorage(_: auto, st: DexStorageKind): &mut DexConfig;
    fn addStaticClient(_: auto, alloc: std.mem.Allocator, id: &[]u8, secret: &[]u8, name: &[]u8, redirect_uri: &[]u8): !void;
    fn addStaticPassword(_: auto, alloc: std.mem.Allocator, email: &[]u8, hash: &[]u8, username: &[]u8, user_id: &[]u8): !void;
    fn renderYaml(alloc: std.mem.Allocator): ![]u8;
    fn toRequest(alloc: std.mem.Allocator, tag: &[]u8): !ContainerRequest;
}

export enum KafkaSecurityProtocol {
    Plaintext,
    Ssl,
    SaslPlaintext,
    SaslSsl
}

export class KafkaTopicSpec {
    name: &[]u8,
    partitions: u32,
    replication_factor: u16,
    retention_ms: i64?,
    cleanup_policy: (&[]u8)?,
    fn init(name: &[]u8): KafkaTopicSpec;
    fn withPartitions(_: auto, n: u32): &mut KafkaTopicSpec;
    fn withReplicationFactor(_: auto, rf: u16): &mut KafkaTopicSpec;
    fn withRetentionMs(_: auto, ms: i64): &mut KafkaTopicSpec;
    fn withCleanupPolicy(_: auto, policy: &[]u8): &mut KafkaTopicSpec;
    fn buildCreateTopicExec(alloc: std.mem.Allocator, bootstrap_server: &[]u8): !ExecCommand;
}

export class KafkaKraftBuilder {
    tag: &[]u8,
    cluster_id: &[]u8,
    node_id: u32,
    advertised_host: &[]u8,
    advertised_port: u16,
    auto_create_topics: bool,
    num_partitions: u32,
    log_retention_hours: u32,
    fn init(): KafkaKraftBuilder;
    fn withTag(_: auto, tag: &[]u8): &mut KafkaKraftBuilder;
    fn withAdvertised(_: auto, host: &[]u8, port: u16): &mut KafkaKraftBuilder;
    fn withAutoCreateTopics(_: auto, enabled: bool): &mut KafkaKraftBuilder;
    fn withNumPartitions(_: auto, n: u32): &mut KafkaKraftBuilder;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn bootstrapServer(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export class K3sCmd {
    snapshotter: &[]u8,
    disable_traefik: bool,
    disable_servicelb: bool,
    disable_metrics_server: bool,
    tls_san: (&[]u8)?,
    cluster_cidr: (&[]u8)?,
    service_cidr: (&[]u8)?,
    fn init(): K3sCmd;
    fn withSnapshotter(_: auto, snap: &[]u8): &mut K3sCmd;
    fn withTlsSan(_: auto, san: &[]u8): &mut K3sCmd;
    fn withTraefik(_: auto, enabled: bool): &mut K3sCmd;
    fn withMetricsServer(_: auto, enabled: bool): &mut K3sCmd;
    fn applyToRequest(alloc: std.mem.Allocator, req: &mut ContainerRequest): !void;
}

export fn rewriteKubeconfigServer(alloc: std.mem.Allocator, raw_yaml: &[]u8, host: &[]u8, mapped_port: u16): ![]u8;
export class K3sClusterBuilder {
    tag: &[]u8,
    cmd: K3sCmd,
    kubeconfig_mode: &[]u8,
    fn init(): K3sClusterBuilder;
    fn withTag(_: auto, tag: &[]u8): &mut K3sClusterBuilder;
    fn withCmd(_: auto, cmd: K3sCmd): &mut K3sClusterBuilder;
    fn toRequest(alloc: std.mem.Allocator, manifest_yaml: (&[]u8)?): !ContainerRequest;
}

export enum AnvilHardfork {
    London,
    Shanghai,
    Cancun,
    Prague,
    Latest
}

export class AnvilBuilder {
    tag: &[]u8,
    chain_id: u64,
    accounts: u32,
    balance_eth: u64,
    hardfork: AnvilHardfork,
    gas_limit: u64?,
    gas_price: u64?,
    block_time_secs: u64?,
    fork_url: (&[]u8)?,
    fork_block_number: u64?,
    no_mining: bool,
    fn init(): AnvilBuilder;
    fn withChainId(_: auto, id: u64): &mut AnvilBuilder;
    fn withAccounts(_: auto, n: u32): &mut AnvilBuilder;
    fn withBalanceEth(_: auto, eth: u64): &mut AnvilBuilder;
    fn withHardfork(_: auto, hf: AnvilHardfork): &mut AnvilBuilder;
    fn withGasLimit(_: auto, limit: u64): &mut AnvilBuilder;
    fn withBlockTimeSecs(_: auto, secs: u64): &mut AnvilBuilder;
    fn withFork(_: auto, url: &[]u8, block: u64?): &mut AnvilBuilder;
    fn withNoMining(_: auto, no_mine: bool): &mut AnvilBuilder;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn buildJsonRpcCall(alloc: std.mem.Allocator, id: u64, method: &[]u8, params_json: &[]u8): ![]u8;
}

export class NatsServerCmd {
    user: (&[]u8)?,
    password: (&[]u8)?,
    auth_token: (&[]u8)?,
    jetstream: bool,
    store_dir: (&[]u8)?,
    max_payload_bytes: u64?,
    http_port: u16?,
    cluster_name: (&[]u8)?,
    debug: bool,
    trace: bool,
    fn init(): NatsServerCmd;
    fn withUser(_: auto, user: &[]u8): &mut NatsServerCmd;
    fn withPassword(_: auto, pass: &[]u8): &mut NatsServerCmd;
    fn withAuthToken(_: auto, tok: &[]u8): &mut NatsServerCmd;
    fn withJetStream(_: auto, enabled: bool): &mut NatsServerCmd;
    fn withStoreDir(_: auto, dir: &[]u8): &mut NatsServerCmd;
    fn withMaxPayload(_: auto, bytes: u64): &mut NatsServerCmd;
    fn withClusterName(_: auto, name: &[]u8): &mut NatsServerCmd;
    fn withDebug(_: auto, enabled: bool): &mut NatsServerCmd;
    fn withTrace(_: auto, enabled: bool): &mut NatsServerCmd;
    fn toRequest(alloc: std.mem.Allocator, tag: &[]u8): !ContainerRequest;
}

export class PulsarAdminHelper {
    fn createTenantExec(alloc: std.mem.Allocator, tenant: &[]u8): !ExecCommand;
    fn createNamespaceExec(alloc: std.mem.Allocator, tenant: &[]u8, namespace: &[]u8): !ExecCommand;
    fn createPartitionedTopicExec(alloc: std.mem.Allocator, topic: &[]u8, partitions: u32): !ExecCommand;
    fn brokerUrl(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn adminHttpUrl(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export enum EvictionPolicy {
    NoEviction,
    AllKeysLru,
    VolatileLru,
    AllKeysLfu,
    AllKeysRandom,
    VolatileTtl
}

export class KvStoreConfig {
    port: u16,
    password: (&[]u8)?,
    maxmemory: (&[]u8)?,
    eviction_policy: EvictionPolicy,
    appendonly: bool,
    databases: u32,
    notify_keyspace_events: (&[]u8)?,
    fn init(): KvStoreConfig;
    fn withPassword(_: auto, pass: &[]u8): &mut KvStoreConfig;
    fn withMaxMemory(_: auto, mem: &[]u8): &mut KvStoreConfig;
    fn withEvictionPolicy(_: auto, pol: EvictionPolicy): &mut KvStoreConfig;
    fn withAppendOnly(_: auto, enabled: bool): &mut KvStoreConfig;
    fn withDatabases(_: auto, n: u32): &mut KvStoreConfig;
    fn withKeyspaceEvents(_: auto, flags: &[]u8): &mut KvStoreConfig;
    fn renderConf(alloc: std.mem.Allocator): ![]u8;
    fn toValkeyRequest(alloc: std.mem.Allocator, tag: &[]u8): !ContainerRequest;
}

export fn encodeResp2Command(alloc: std.mem.Allocator, args: &[]&[]u8): ![]u8;
export class SqlInitScript {
    filename: []u8,
    sql_body: []u8,
    fn init(alloc: std.mem.Allocator, filename: &[]u8, sql: &[]u8): !SqlInitScript;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PostgresAdvancedBuilder {
    tag: &[]u8,
    db_name: &[]u8,
    user: &[]u8,
    password: &[]u8,
    max_connections: u32,
    shared_buffers: &[]u8,
    log_statement: &[]u8,
    scripts: std.ArrayList(SqlInitScript),
    fn init(): PostgresAdvancedBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withTag(_: auto, tag: &[]u8): &mut PostgresAdvancedBuilder;
    fn withDb(_: auto, db: &[]u8, user: &[]u8, pass: &[]u8): &mut PostgresAdvancedBuilder;
    fn withMaxConnections(_: auto, n: u32): &mut PostgresAdvancedBuilder;
    fn withSharedBuffers(_: auto, sz: &[]u8): &mut PostgresAdvancedBuilder;
    fn withLogStatement(_: auto, mode: &[]u8): &mut PostgresAdvancedBuilder;
    fn addInitScript(_: auto, alloc: std.mem.Allocator, filename: &[]u8, sql: &[]u8): !void;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn buildPsqlExec(alloc: std.mem.Allocator, sql_query: &[]u8): !ExecCommand;
    fn jdbcUrl(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export enum LocalStackService {
    S3,
    Sqs,
    Sns,
    DynamoDb,
    Lambda,
    Kms,
    SecretsManager,
    Ssm,
    Iam,
    Sts,
    EventBridge,
    Kinesis
}

export class LocalStackBuilder {
    tag: &[]u8,
    region: &[]u8,
    debug: bool,
    services: std.ArrayList(LocalStackService),
    fn init(): LocalStackBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withRegion(_: auto, region: &[]u8): &mut LocalStackBuilder;
    fn withDebug(_: auto, enabled: bool): &mut LocalStackBuilder;
    fn addService(_: auto, alloc: std.mem.Allocator, svc: LocalStackService): !void;
    fn formatServicesCsv(alloc: std.mem.Allocator): ![]u8;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUrl(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export fn formatAzuriteConnectionString(alloc: std.mem.Allocator, host: &[]u8, blob_port: u16, queue_port: u16, table_port: u16): ![]u8;
export enum MeiliLogLevel {
    Off,
    Error,
    Warn,
    Info,
    Debug,
    Trace
}

export class MeilisearchBuilder {
    tag: &[]u8,
    master_key: (&[]u8)?,
    env_mode: &[]u8,
    log_level: MeiliLogLevel,
    http_payload_size_limit: u64,
    no_analytics: bool,
    dump_dir: (&[]u8)?,
    fn init(): MeilisearchBuilder;
    fn withMasterKey(_: auto, key: &[]u8): &mut MeilisearchBuilder;
    fn withLogLevel(_: auto, lvl: MeiliLogLevel): &mut MeilisearchBuilder;
    fn withPayloadSizeLimit(_: auto, bytes: u64): &mut MeilisearchBuilder;
    fn withDumpDir(_: auto, dir: &[]u8): &mut MeilisearchBuilder;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export enum SurrealLogLevel {
    None,
    Error,
    Warn,
    Info,
    Debug,
    Trace
}

export class SurrealDbBuilder {
    tag: &[]u8,
    user: &[]u8,
    pass: &[]u8,
    log_level: SurrealLogLevel,
    strict: bool,
    allow_all_caps: bool,
    storage_backend: &[]u8,
    fn init(): SurrealDbBuilder;
    fn withLogLevel(_: auto, lvl: SurrealLogLevel): &mut SurrealDbBuilder;
    fn withStrict(_: auto, s: bool): &mut SurrealDbBuilder;
    fn withAllowAllCaps(_: auto, allow: bool): &mut SurrealDbBuilder;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn wsEndpoint(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
}

export fn buildMongoReplicaSetInitExec(alloc: std.mem.Allocator): !ExecCommand;
export fn formatMssqlConnectionString(alloc: std.mem.Allocator, host: &[]u8, port: u16, user: &[]u8, pass: &[]u8, db: &[]u8): ![]u8;
export enum ModuleCategory {
    RelationalDb,
    NoSqlKv,
    AnalyticsSearch,
    Messaging,
    CloudEmulator,
    GraphIdentity,
    DevOpsGit,
    K8sBlockchain
}

export class ModuleMeta {
    id: &[]u8,
    image: &[]u8,
    default_tag: &[]u8,
    primary_port: u16,
    category: ModuleCategory,
}

export fn lookupModuleMeta(id: &[]u8): ModuleMeta?;
export fn countModulesInCategory(cat: ModuleCategory): usize;
export fn createModuleRequestByName(alloc: std.mem.Allocator, id: &[]u8): !ContainerRequest;
export class PostgresAdmin {
    fn createDatabaseExec(alloc: std.mem.Allocator, user: &[]u8, db_name: &[]u8): !ExecCommand;
    fn dropDatabaseExec(alloc: std.mem.Allocator, user: &[]u8, db_name: &[]u8): !ExecCommand;
    fn createRoleExec(alloc: std.mem.Allocator, admin_user: &[]u8, role: &[]u8, pass: &[]u8): !ExecCommand;
    fn grantAllExec(alloc: std.mem.Allocator, admin_user: &[]u8, db_name: &[]u8, role: &[]u8): !ExecCommand;
    fn pgIsReadyExec(alloc: std.mem.Allocator, user: &[]u8, db: &[]u8): !ExecCommand;
    fn libpqDsn(alloc: std.mem.Allocator, host: &[]u8, port: u16, user: &[]u8, pass: &[]u8, db: &[]u8, sslmode: &[]u8): ![]u8;
}

export class MysqlAdmin {
    fn execSql(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, sql: &[]u8): !ExecCommand;
    fn createDatabaseExec(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, db_name: &[]u8): !ExecCommand;
    fn pingExec(alloc: std.mem.Allocator, user: &[]u8): !ExecCommand;
    fn jdbcUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, db: &[]u8): ![]u8;
}

export class DistributedSqlAdmin {
    fn cockroachSqlExec(alloc: std.mem.Allocator, sql: &[]u8): !ExecCommand;
    fn cockroachUri(alloc: std.mem.Allocator, host: &[]u8, port: u16, db: &[]u8): ![]u8;
    fn oracleEasyConnect(alloc: std.mem.Allocator, host: &[]u8, port: u16, service: &[]u8): ![]u8;
    fn rqliteQueryUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn rqliteExecuteUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn crateSqlEndpoint(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
}

export class RedisValkeyAdmin {
    fn pingResp2(alloc: std.mem.Allocator): ![]u8;
    fn authResp2(alloc: std.mem.Allocator, password: &[]u8): ![]u8;
    fn flushAllExec(alloc: std.mem.Allocator, binary: &[]u8): !ExecCommand;
    fn setKeyExec(alloc: std.mem.Allocator, binary: &[]u8, key: &[]u8, val: &[]u8): !ExecCommand;
}

export class MongoAdmin {
    fn evalExec(alloc: std.mem.Allocator, js_expr: &[]u8): !ExecCommand;
    fn createCollectionExec(alloc: std.mem.Allocator, db: &[]u8, collection: &[]u8): !ExecCommand;
    fn pingExec(alloc: std.mem.Allocator): !ExecCommand;
}

export class DynamoDbAdmin {
    fn endpointUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn createSimpleTableJson(alloc: std.mem.Allocator, table_name: &[]u8, pk_name: &[]u8, pk_type: &[]u8): ![]u8;
}

export class ScyllaSurrealAdmin {
    fn cqlshExec(alloc: std.mem.Allocator, cql: &[]u8): !ExecCommand;
    fn createKeyspaceCql(alloc: std.mem.Allocator, keyspace: &[]u8, rf: u32): ![]u8;
    fn surrealDefineNsDb(alloc: std.mem.Allocator, ns: &[]u8, db: &[]u8): ![]u8;
    fn orientHttpUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, db: &[]u8): ![]u8;
}

export class OlapAdmin {
    fn clickhouseHttpUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, db: &[]u8): ![]u8;
    fn databendDsn(alloc: std.mem.Allocator, host: &[]u8, port: u16, user: &[]u8, pass: &[]u8): ![]u8;
    fn flightSqlUri(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
}

export class SearchAdmin {
    fn elasticIndexCreateJson(alloc: std.mem.Allocator, shards: u32, replicas: u32): ![]u8;
    fn elasticClusterHealthUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn meiliCreateIndexJson(alloc: std.mem.Allocator, uid: &[]u8, primary_key: &[]u8): ![]u8;
    fn meiliSearchJson(alloc: std.mem.Allocator, query: &[]u8, limit: u32): ![]u8;
    fn solrSelectUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, core: &[]u8, query: &[]u8): ![]u8;
}

export class VectorMetricsAdmin {
    fn weaviateClassJson(alloc: std.mem.Allocator, class_name: &[]u8, vectorizer: &[]u8): ![]u8;
    fn weaviateReadyUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn victoriaImportPrometheusUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn victoriaQueryUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, promql: &[]u8): ![]u8;
    fn formatPrometheusLine(alloc: std.mem.Allocator, metric: &[]u8, value: f64, timestamp_ms: i64): ![]u8;
}

export class RabbitMqAdmin {
    fn declareQueueJson(alloc: std.mem.Allocator, durable: bool, auto_delete: bool): ![]u8;
    fn declareExchangeJson(alloc: std.mem.Allocator, ex_type: &[]u8, durable: bool): ![]u8;
    fn mgmtQueueUrl(alloc: std.mem.Allocator, host: &[]u8, mgmt_port: u16, vhost_enc: &[]u8, queue: &[]u8): ![]u8;
    fn addUserExec(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8): !ExecCommand;
}

export class NatsAdmin {
    fn clientUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn monitorVarzUrl(alloc: std.mem.Allocator, host: &[]u8, monitor_port: u16): ![]u8;
    fn jetStreamStreamConfigJson(alloc: std.mem.Allocator, name: &[]u8, subject: &[]u8, max_msgs: i64): ![]u8;
}

export class MqttSqsZkAdmin {
    fn renderMosquittoConf(alloc: std.mem.Allocator, port: u16, allow_anonymous: bool): ![]u8;
    fn renderElasticMqQueueHocon(alloc: std.mem.Allocator, queue_name: &[]u8, visibility_timeout_secs: u32): ![]u8;
    fn elasticMqQueueUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, queue_name: &[]u8): ![]u8;
    fn zookeeperConnectString(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
}

export class LocalStackAdmin {
    fn createS3BucketExec(alloc: std.mem.Allocator, bucket: &[]u8): !ExecCommand;
    fn createSqsQueueExec(alloc: std.mem.Allocator, queue_name: &[]u8): !ExecCommand;
    fn createSnsTopicExec(alloc: std.mem.Allocator, topic_name: &[]u8): !ExecCommand;
}

export class MinioS3Admin {
    fn s3EndpointUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn publicReadBucketPolicyJson(alloc: std.mem.Allocator, bucket: &[]u8): ![]u8;
    fn mcMakeBucketExec(alloc: std.mem.Allocator, alias: &[]u8, bucket: &[]u8): !ExecCommand;
}

export class GcloudEmulatorEnv {
    fn envVarName(kind: GcloudEmulatorKind): &[]u8;
    fn formatHostPort(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
}

export class VaultAdmin {
    fn kvWriteJson(alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): ![]u8;
    fn kvSecretUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, mount: &[]u8, path: &[]u8): ![]u8;
    fn enableEngineExec(alloc: std.mem.Allocator, engine: &[]u8, path: &[]u8): !ExecCommand;
}

export class Neo4jAdmin {
    fn cypherTransactionJson(alloc: std.mem.Allocator, cypher: &[]u8): ![]u8;
    fn cypherShellExec(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, cypher: &[]u8): !ExecCommand;
    fn httpCommitUrl(alloc: std.mem.Allocator, host: &[]u8, http_port: u16, db: &[]u8): ![]u8;
}

export class LdapOidcAdmin {
    fn ldapSearchExec(alloc: std.mem.Allocator, base_dn: &[]u8, filter: &[]u8): !ExecCommand;
    fn oidcDiscoveryUrl(alloc: std.mem.Allocator, issuer: &[]u8): ![]u8;
    fn oidcTokenUrl(alloc: std.mem.Allocator, issuer: &[]u8): ![]u8;
}

export class ConsulAdmin {
    fn kvUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, key: &[]u8): ![]u8;
    fn registerServiceJson(alloc: std.mem.Allocator, id: &[]u8, name: &[]u8, address: &[]u8, port: u16): ![]u8;
}

export class RegistryV2Admin {
    fn catalogUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn tagsListUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16, repo: &[]u8): ![]u8;
    fn imageRef(alloc: std.mem.Allocator, host: &[]u8, port: u16, repo: &[]u8, tag: &[]u8): ![]u8;
}

export class SeleniumAdmin {
    fn webdriverUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn newSessionCapabilitiesJson(alloc: std.mem.Allocator, browser: SeleniumBrowser, headless: bool): ![]u8;
}

export class GiteaApiHelper {
    fn createOrgJson(alloc: std.mem.Allocator, username: &[]u8, full_name: &[]u8): ![]u8;
    fn createWebhookJson(alloc: std.mem.Allocator, target_url: &[]u8, secret: &[]u8): ![]u8;
}

export class K8sManifestTemplates {
    fn namespaceYaml(alloc: std.mem.Allocator, name: &[]u8): ![]u8;
    fn kwokFakeNodeYaml(alloc: std.mem.Allocator, node_name: &[]u8, cpu: &[]u8, memory: &[]u8): ![]u8;
    fn configMapYaml(alloc: std.mem.Allocator, namespace: &[]u8, name: &[]u8, key: &[]u8, val: &[]u8): ![]u8;
}

export class EthJsonRpcHelper {
    fn rpcUrl(alloc: std.mem.Allocator, host: &[]u8, port: u16): ![]u8;
    fn ethChainId(alloc: std.mem.Allocator, id: u64): ![]u8;
    fn ethBlockNumber(alloc: std.mem.Allocator, id: u64): ![]u8;
    fn ethGetBalance(alloc: std.mem.Allocator, id: u64, address: &[]u8): ![]u8;
    fn anvilMine(alloc: std.mem.Allocator, id: u64, blocks: u64): ![]u8;
    fn anvilSetBalance(alloc: std.mem.Allocator, id: u64, address: &[]u8, hex_wei: &[]u8): ![]u8;
    fn evmSnapshot(alloc: std.mem.Allocator, id: u64): ![]u8;
    fn evmRevert(alloc: std.mem.Allocator, id: u64, snapshot_id: &[]u8): ![]u8;
}

export fn startWebBackendStack(alloc: std.mem.Allocator, client: &mut DockerClient, network_name: &[]u8): !ContainerTopology;
export fn startEventDrivenStack(alloc: std.mem.Allocator, client: &mut DockerClient, network_name: &[]u8): !ContainerTopology;
export fn startObservabilityStack(alloc: std.mem.Allocator, client: &mut DockerClient, network_name: &[]u8): !ContainerTopology;
export fn startWeb3IndexerStack(alloc: std.mem.Allocator, client: &mut DockerClient, network_name: &[]u8): !ContainerTopology;
export enum ValidationIssueKind {
    EulaNotAccepted,
    WeakPassword,
    InvalidMasterkeyLength,
    MissingAuthToken,
    InvalidPort
}

export class ValidationResult {
    valid: bool,
    issue: ValidationIssueKind?,
    detail: &[]u8,
    fn ok(): ValidationResult;
    fn fail(issue: ValidationIssueKind, detail: &[]u8): ValidationResult;
}

export fn validateMssql(ms: MssqlServer): ValidationResult;
export fn validateZitadel(z: Zitadel): ValidationResult;
export fn validateLocalStackPro(lp: LocalStackPro): ValidationResult;
export class PostgresMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): PostgresMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut PostgresMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut PostgresMod;
    fn withNetwork(_: auto, net: &[]u8): &mut PostgresMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut PostgresMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut PostgresMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut PostgresMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MysqlMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MysqlMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MysqlMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MysqlMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MysqlMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MysqlMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MysqlMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MysqlMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MariadbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MariadbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MariadbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MariadbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MariadbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MariadbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MariadbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MariadbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MssqlServerMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MssqlServerMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MssqlServerMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MssqlServerMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MssqlServerMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MssqlServerMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MssqlServerMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MssqlServerMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class OracleFreeMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): OracleFreeMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut OracleFreeMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut OracleFreeMod;
    fn withNetwork(_: auto, net: &[]u8): &mut OracleFreeMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut OracleFreeMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut OracleFreeMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut OracleFreeMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class CockroachDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): CockroachDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut CockroachDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut CockroachDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut CockroachDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut CockroachDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut CockroachDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut CockroachDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class CrateDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): CrateDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut CrateDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut CrateDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut CrateDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut CrateDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut CrateDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut CrateDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class RqliteMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): RqliteMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut RqliteMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut RqliteMod;
    fn withNetwork(_: auto, net: &[]u8): &mut RqliteMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut RqliteMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut RqliteMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut RqliteMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class RedisMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): RedisMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut RedisMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut RedisMod;
    fn withNetwork(_: auto, net: &[]u8): &mut RedisMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut RedisMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut RedisMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut RedisMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class RedisStackMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): RedisStackMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut RedisStackMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut RedisStackMod;
    fn withNetwork(_: auto, net: &[]u8): &mut RedisStackMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut RedisStackMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut RedisStackMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut RedisStackMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ValkeyMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ValkeyMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ValkeyMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ValkeyMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ValkeyMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ValkeyMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ValkeyMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ValkeyMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MongoMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MongoMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MongoMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MongoMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MongoMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MongoMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MongoMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MongoMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class DynamoDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): DynamoDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut DynamoDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut DynamoDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut DynamoDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut DynamoDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut DynamoDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut DynamoDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ScyllaDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ScyllaDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ScyllaDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ScyllaDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ScyllaDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ScyllaDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ScyllaDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ScyllaDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class SurrealDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): SurrealDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut SurrealDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut SurrealDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut SurrealDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut SurrealDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut SurrealDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut SurrealDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class OrientDbMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): OrientDbMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut OrientDbMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut OrientDbMod;
    fn withNetwork(_: auto, net: &[]u8): &mut OrientDbMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut OrientDbMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut OrientDbMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut OrientDbMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ClickHouseMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ClickHouseMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ClickHouseMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ClickHouseMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ClickHouseMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ClickHouseMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ClickHouseMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ClickHouseMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class DatabendMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): DatabendMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut DatabendMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut DatabendMod;
    fn withNetwork(_: auto, net: &[]u8): &mut DatabendMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut DatabendMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut DatabendMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut DatabendMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ArrowFlightSqlMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ArrowFlightSqlMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ArrowFlightSqlMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ArrowFlightSqlMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ArrowFlightSqlMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ArrowFlightSqlMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ArrowFlightSqlMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ArrowFlightSqlMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ElasticSearchMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ElasticSearchMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ElasticSearchMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ElasticSearchMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ElasticSearchMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ElasticSearchMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ElasticSearchMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ElasticSearchMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MeilisearchMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MeilisearchMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MeilisearchMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MeilisearchMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MeilisearchMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MeilisearchMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MeilisearchMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MeilisearchMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class SolrMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): SolrMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut SolrMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut SolrMod;
    fn withNetwork(_: auto, net: &[]u8): &mut SolrMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut SolrMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut SolrMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut SolrMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class WeaviateMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): WeaviateMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut WeaviateMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut WeaviateMod;
    fn withNetwork(_: auto, net: &[]u8): &mut WeaviateMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut WeaviateMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut WeaviateMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut WeaviateMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class VictoriaMetricsMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): VictoriaMetricsMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut VictoriaMetricsMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut VictoriaMetricsMod;
    fn withNetwork(_: auto, net: &[]u8): &mut VictoriaMetricsMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut VictoriaMetricsMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut VictoriaMetricsMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut VictoriaMetricsMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class KafkaApacheMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): KafkaApacheMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut KafkaApacheMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut KafkaApacheMod;
    fn withNetwork(_: auto, net: &[]u8): &mut KafkaApacheMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut KafkaApacheMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut KafkaApacheMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut KafkaApacheMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class KafkaConfluentMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): KafkaConfluentMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut KafkaConfluentMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut KafkaConfluentMod;
    fn withNetwork(_: auto, net: &[]u8): &mut KafkaConfluentMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut KafkaConfluentMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut KafkaConfluentMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut KafkaConfluentMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class RabbitMqMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): RabbitMqMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut RabbitMqMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut RabbitMqMod;
    fn withNetwork(_: auto, net: &[]u8): &mut RabbitMqMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut RabbitMqMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut RabbitMqMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut RabbitMqMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class NatsMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): NatsMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut NatsMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut NatsMod;
    fn withNetwork(_: auto, net: &[]u8): &mut NatsMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut NatsMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut NatsMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut NatsMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class PulsarMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): PulsarMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut PulsarMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut PulsarMod;
    fn withNetwork(_: auto, net: &[]u8): &mut PulsarMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut PulsarMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut PulsarMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut PulsarMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MosquittoMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MosquittoMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MosquittoMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MosquittoMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MosquittoMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MosquittoMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MosquittoMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MosquittoMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ElasticMqMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ElasticMqMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ElasticMqMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ElasticMqMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ElasticMqMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ElasticMqMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ElasticMqMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ElasticMqMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ZookeeperMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ZookeeperMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ZookeeperMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ZookeeperMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ZookeeperMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ZookeeperMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ZookeeperMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ZookeeperMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class LocalStackMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): LocalStackMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut LocalStackMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut LocalStackMod;
    fn withNetwork(_: auto, net: &[]u8): &mut LocalStackMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut LocalStackMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut LocalStackMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut LocalStackMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class AzuriteMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): AzuriteMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut AzuriteMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut AzuriteMod;
    fn withNetwork(_: auto, net: &[]u8): &mut AzuriteMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut AzuriteMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut AzuriteMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut AzuriteMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class MinioMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): MinioMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut MinioMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut MinioMod;
    fn withNetwork(_: auto, net: &[]u8): &mut MinioMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut MinioMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut MinioMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut MinioMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class RustFsMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): RustFsMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut RustFsMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut RustFsMod;
    fn withNetwork(_: auto, net: &[]u8): &mut RustFsMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut RustFsMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut RustFsMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut RustFsMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class Neo4jMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): Neo4jMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut Neo4jMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut Neo4jMod;
    fn withNetwork(_: auto, net: &[]u8): &mut Neo4jMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut Neo4jMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut Neo4jMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut Neo4jMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class OpenLdapMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): OpenLdapMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut OpenLdapMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut OpenLdapMod;
    fn withNetwork(_: auto, net: &[]u8): &mut OpenLdapMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut OpenLdapMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut OpenLdapMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut OpenLdapMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class DexMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): DexMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut DexMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut DexMod;
    fn withNetwork(_: auto, net: &[]u8): &mut DexMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut DexMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut DexMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut DexMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ZitadelMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ZitadelMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ZitadelMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ZitadelMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ZitadelMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ZitadelMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ZitadelMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ZitadelMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class VaultMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): VaultMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut VaultMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut VaultMod;
    fn withNetwork(_: auto, net: &[]u8): &mut VaultMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut VaultMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut VaultMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut VaultMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class GiteaMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): GiteaMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut GiteaMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut GiteaMod;
    fn withNetwork(_: auto, net: &[]u8): &mut GiteaMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut GiteaMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut GiteaMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut GiteaMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class CncfDistributionMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): CncfDistributionMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut CncfDistributionMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut CncfDistributionMod;
    fn withNetwork(_: auto, net: &[]u8): &mut CncfDistributionMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut CncfDistributionMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut CncfDistributionMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut CncfDistributionMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class ConsulMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): ConsulMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut ConsulMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut ConsulMod;
    fn withNetwork(_: auto, net: &[]u8): &mut ConsulMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ConsulMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ConsulMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut ConsulMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class K3sMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): K3sMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut K3sMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut K3sMod;
    fn withNetwork(_: auto, net: &[]u8): &mut K3sMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut K3sMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut K3sMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut K3sMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

export class AnvilMod {
    tag: &[]u8,
    primary_port: u16,
    secondary_port: u16,
    data_volume: (&[]u8)?,
    network: (&[]u8)?,
    reuse: ReuseDirective,
    startup_timeout_ms: u64,
    custom_env_key: (&[]u8)?,
    custom_env_val: (&[]u8)?,
    fn init(): AnvilMod;
    fn imageName(): &[]u8;
    fn defaultTag(): &[]u8;
    fn defaultPort(): u16;
    fn defaultDataDir(): &[]u8;
    fn withTag(_: auto, tag: &[]u8): &mut AnvilMod;
    fn withDataVolume(_: auto, vol_name: &[]u8): &mut AnvilMod;
    fn withNetwork(_: auto, net: &[]u8): &mut AnvilMod;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut AnvilMod;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut AnvilMod;
    fn withExtraEnv(_: auto, key: &[]u8, val: &[]u8): &mut AnvilMod;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
    fn endpointUri(alloc: std.mem.Allocator, host: &[]u8, mapped_port: u16): ![]u8;
    fn composeServiceYaml(alloc: std.mem.Allocator, service_name: &[]u8): ![]u8;
}

