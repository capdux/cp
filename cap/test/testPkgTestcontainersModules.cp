// Comprehensive test suite for packages/testcontainers-modules (testcontainers-modules@0.15.0 pure-CP port)

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    DockerClient, Watchdog, ContainerRunner, ContainerPort,
} from "../../packages/testcontainers/src/index.cp";
import {
    Postgres, POSTGRES_PORT, Mysql, Mariadb, MssqlServer, CockroachDb,
    Redis, REDIS_PORT, Valkey, Mongo, SurrealDb,
    ClickHouse, Meilisearch, Weaviate, VictoriaMetrics,
    ApacheKafka, KAFKA_PORT, RabbitMq, Nats, Pulsar,
    LocalStack, LocalStackPro, Azurite, CloudSdk, MinIO,
    Neo4j, OpenLDAP, Dex, Zitadel, HashicorpVault,
    Gitea, CncfDistribution, Consul, Selenium,
    K3s, KwokCluster, AnvilNode, GanacheCli,
    GiteaFullConfig, LdifBuilder, OpenLdapBuilder, AccesslogSettings,
    Neo4jBuilder, Neo4jPlugin, DexConfig, KafkaTopicSpec, KafkaKraftBuilder,
    K3sClusterBuilder, rewriteKubeconfigServer, AnvilBuilder, ANVIL_DEFAULT_ADDRESSES,
    NatsServerCmd, PulsarAdminHelper, KvStoreConfig, encodeResp2Command,
    PostgresAdvancedBuilder, LocalStackBuilder, LocalStackService, formatAzuriteConnectionString,
    MeilisearchBuilder, SurrealDbBuilder, lookupModuleMeta, createModuleRequestByName,
    PostgresAdmin, RedisValkeyAdmin, SearchAdmin, RabbitMqAdmin, VaultAdmin,
    SeleniumAdmin, K8sManifestTemplates, EthJsonRpcHelper,
    startWebBackendStack, startEventDrivenStack,
    validateMssql, validateZitadel, validateLocalStackPro,
    PostgresMod, RedisMod, KafkaApacheMod, K3sMod, AnvilMod, GiteaMod,
} from "../../packages/testcontainers-modules/src/index.cp";

fn assertEq(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    let client = DockerClient.defaultClient(alloc)?;
    defer client.deinit(alloc);
    let watchdog = Watchdog.init();
    defer watchdog.deinit(alloc);
    let runner = ContainerRunner.init(&client, &watchdog);

    // 1. Relational DB: Postgres + PostgresAdvancedBuilder + PostgresMod
    let pg = Postgres.init();
    * = pg.withTag("16-alpine").withDbName("appdb").withUser("app").withPassword("pw");
    let pg_req = pg.toRequest(alloc)?;
    defer pg_req.deinit(alloc);
    let pg_c = runner.startSync(alloc, &pg_req)?;
    defer pg_c.deinit(alloc);
    assertEq(pg_c.isRunning()?, "postgres running");
    const pg_port = pg_c.getHostPortIpv4(alloc, ContainerPort.tcp(POSTGRES_PORT))?;
    const pg_uri = pg.connectionUri(alloc, "127.0.0.1", pg_port)?;
    defer alloc.free(pg_uri);
    assertEq(std.mem.indexOf(u8, pg_uri, "postgres://app:pw@127.0.0.1:") != null, "postgres URI");

    let pg_mod = PostgresMod.init();
    * = pg_mod.withTag("16-alpine").withDataVolume("pgdata");
    const pg_yaml = pg_mod.composeServiceYaml(alloc, "db")?;
    defer alloc.free(pg_yaml);
    assertEq(std.mem.indexOf(u8, pg_yaml, "postgres:16-alpine") != null, "PostgresMod compose YAML");

    // 2. NoSQL & KV: Redis, Valkey, KvStoreConfig, RESP2
    let kv = KvStoreConfig.init();
    * = kv.withPassword("s3cr3t").withMaxMemory("256mb").withEvictionPolicy(.AllKeysLru);
    const kv_conf = kv.renderConf(alloc)?;
    defer alloc.free(kv_conf);
    assertEq(std.mem.indexOf(u8, kv_conf, "maxmemory-policy allkeys-lru") != null, "valkey.conf");
    const ping_wire = RedisValkeyAdmin.pingResp2(alloc)?;
    defer alloc.free(ping_wire);
    assertEq(strEq(ping_wire, "*1\r\n$4\r\nPING\r\n"), "RESP2 PING");

    // 3. Messaging: Apache Kafka KRaft + Topic exec + NATS + RabbitMQ
    let kafka_b = KafkaKraftBuilder.init();
    * = kafka_b.withNumPartitions(3);
    let kafka_req = kafka_b.toRequest(alloc)?;
    defer kafka_req.deinit(alloc);
    assertEq(strEq(kafka_req.getEnvVar("KAFKA_NUM_PARTITIONS").?, "3"), "kafka partitions env");
    let topic_spec = KafkaTopicSpec.init("orders");
    * = topic_spec.withPartitions(6);
    let topic_exec = topic_spec.buildCreateTopicExec(alloc, "localhost:9092")?;
    defer topic_exec.deinit(alloc);
    assertEq(topic_exec.cmd.items.len >= 10, "kafka-topics exec args");

    // 4. Identity & Directory: Gitea app.ini, OpenLDAP LDIF, Dex YAML, Neo4j plugins
    let gitea = GiteaFullConfig.init();
    defer gitea.deinit(alloc);
    * = gitea.withActions(true);
    const app_ini = gitea.renderAppIni(alloc)?;
    defer alloc.free(app_ini);
    assertEq(std.mem.indexOf(u8, app_ini, "INSTALL_LOCK = true") != null, "Gitea app.ini");

    let ldif_b = LdifBuilder.init(alloc, "dc=example,dc=org")?;
    defer ldif_b.deinit(alloc);
    ldif_b.addOu(alloc, "users")?;
    ldif_b.addUser(alloc, "alice", "Alice", "Smith", "alice@example.org", "secret", "users")?;
    const ldif = ldif_b.renderLdif(alloc)?;
    defer alloc.free(ldif);
    assertEq(std.mem.indexOf(u8, ldif, "dn: uid=alice,ou=users,dc=example,dc=org") != null, "LDIF user DN");

    let dex = DexConfig.init();
    defer dex.deinit(alloc);
    dex.addStaticClient(alloc, "app-id", "app-secret", "App", "http://localhost/cb")?;
    const dex_yaml = dex.renderYaml(alloc)?;
    defer alloc.free(dex_yaml);
    assertEq(std.mem.indexOf(u8, dex_yaml, "id: app-id") != null, "Dex YAML static client");

    let neo = Neo4jBuilder.init();
    defer neo.deinit(alloc);
    neo.addPlugin(alloc, .Apoc)?;
    const pj = neo.formatPluginsJson(alloc)?;
    defer alloc.free(pj);
    assertEq(strEq(pj, "[\"apoc\"]"), "Neo4j APOC plugin JSON");

    // 5. K3s kubeconfig rewrite & Anvil JSON-RPC & LocalStack + Azurite
    const orig_kc = "clusters:\n- cluster:\n    server: https://127.0.0.1:6443\n";
    const rewritten_kc = rewriteKubeconfigServer(alloc, orig_kc, "127.0.0.1", 34567)?;
    defer alloc.free(rewritten_kc);
    assertEq(std.mem.indexOf(u8, rewritten_kc, "https://127.0.0.1:34567") != null, "K3s kubeconfig rewrite");

    const rpc_bal = EthJsonRpcHelper.ethGetBalance(alloc, 1, ANVIL_DEFAULT_ADDRESSES[0])?;
    defer alloc.free(rpc_bal);
    assertEq(std.mem.indexOf(u8, rpc_bal, "eth_getBalance") != null, "Anvil JSON-RPC");

    let ls = LocalStackBuilder.init();
    defer ls.deinit(alloc);
    ls.addService(alloc, .S3)?;
    ls.addService(alloc, .Sqs)?;
    const svcs = ls.formatServicesCsv(alloc)?;
    defer alloc.free(svcs);
    assertEq(strEq(svcs, "s3,sqs"), "LocalStack services CSV");

    const az_cs = formatAzuriteConnectionString(alloc, "127.0.0.1", 10000, 10001, 10002)?;
    defer alloc.free(az_cs);
    assertEq(std.mem.indexOf(u8, az_cs, "AccountName=devstoreaccount1") != null, "Azurite conn string");

    // 6. Module catalog lookup, dynamic creation, multi-container stack & validators
    const meta = lookupModuleMeta("clickhouse").?;
    assertEq(meta.primary_port == 8123, "catalog clickhouse port 8123");
    let dyn_req = createModuleRequestByName(alloc, "meilisearch")?;
    defer dyn_req.deinit(alloc);
    assertEq(strEq(dyn_req.image.name, "getmeili/meilisearch"), "dynamic meilisearch image");

    let web_stack = startWebBackendStack(alloc, &client, "web-test-net")?;
    defer web_stack.deinit(alloc);
    assertEq(web_stack.nodeCount() == 3, "web backend stack has 3 services");
    assertEq(web_stack.resolveAlias("postgres") != null, "web stack DNS postgres");

    assertEq(!validateMssql(MssqlServer.init()).valid, "MSSQL EULA validator catches unaccepted");
    assertEq(validateZitadel(Zitadel.init()).valid, "Zitadel default 32-byte key valid");
    assertEq(!validateLocalStackPro(LocalStackPro.init("")).valid, "LocalStackPro empty token rejected");

    std.debug.print("PASS: testPkgTestcontainersModules (all assertions passed)\n", .{});
}
