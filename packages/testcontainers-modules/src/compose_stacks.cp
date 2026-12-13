// Pre-wired multi-container integration test stack presets built on ContainerTopology.

const std = @import("std");
import { DockerClient, ContainerTopology } from "../../testcontainers/src/index.cp";
import { Postgres } from "./relational_db.cp";
import { Redis, Valkey } from "./nosql_kv.cp";
import { MinIO } from "./cloud_emulators.cp";
import { ApacheKafka, Nats } from "./messaging.cp";
import { ClickHouse, VictoriaMetrics } from "./analytics_search.cp";
import { AnvilNode } from "./k8s_blockchain.cp";

/// Launches a standard Web backend stack (`postgres` + `redis` + `minio`) on an isolated subnet.
pub fn startWebBackendStack(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8): ContainerTopology! {
    let topo = ContainerTopology.init(alloc, client, network_name, "172.28.0.0/16")?;
    errdefer topo.deinit(alloc);

    let pg_req = Postgres.init().toRequest(alloc)?;
    defer pg_req.deinit(alloc);
    * = topo.addService(alloc, "postgres", &pg_req)?;

    let redis_req = Redis.init().toRequest(alloc)?;
    defer redis_req.deinit(alloc);
    * = topo.addService(alloc, "redis", &redis_req)?;

    let minio_req = MinIO.init().toRequest(alloc)?;
    defer minio_req.deinit(alloc);
    * = topo.addService(alloc, "minio", &minio_req)?;

    return topo;
}

/// Launches an event-driven streaming stack (`kafka` + `nats` + `postgres`) on an isolated subnet.
pub fn startEventDrivenStack(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8): ContainerTopology! {
    let topo = ContainerTopology.init(alloc, client, network_name, "172.29.0.0/16")?;
    errdefer topo.deinit(alloc);

    let kafka_req = ApacheKafka.init().toRequest(alloc)?;
    defer kafka_req.deinit(alloc);
    * = topo.addService(alloc, "kafka", &kafka_req)?;

    let nats_req = Nats.init().toRequest(alloc)?;
    defer nats_req.deinit(alloc);
    * = topo.addService(alloc, "nats", &nats_req)?;

    let pg_req = Postgres.init().toRequest(alloc)?;
    defer pg_req.deinit(alloc);
    * = topo.addService(alloc, "postgres", &pg_req)?;

    return topo;
}

/// Launches an observability & analytics stack (`clickhouse` + `victoria-metrics` + `valkey`).
pub fn startObservabilityStack(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8): ContainerTopology! {
    let topo = ContainerTopology.init(alloc, client, network_name, "172.30.0.0/16")?;
    errdefer topo.deinit(alloc);

    let ch_req = ClickHouse.init().toRequest(alloc)?;
    defer ch_req.deinit(alloc);
    * = topo.addService(alloc, "clickhouse", &ch_req)?;

    let vm_req = VictoriaMetrics.init().toRequest(alloc)?;
    defer vm_req.deinit(alloc);
    * = topo.addService(alloc, "victoriametrics", &vm_req)?;

    let vk_req = Valkey.init().toRequest(alloc)?;
    defer vk_req.deinit(alloc);
    * = topo.addService(alloc, "valkey", &vk_req)?;

    return topo;
}

/// Launches a Web3 indexer stack (`anvil` + `postgres` + `redis`).
pub fn startWeb3IndexerStack(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8): ContainerTopology! {
    let topo = ContainerTopology.init(alloc, client, network_name, "172.31.0.0/16")?;
    errdefer topo.deinit(alloc);

    let anvil_req = AnvilNode.init().toRequest(alloc)?;
    defer anvil_req.deinit(alloc);
    * = topo.addService(alloc, "anvil", &anvil_req)?;

    let pg_req = Postgres.init().toRequest(alloc)?;
    defer pg_req.deinit(alloc);
    * = topo.addService(alloc, "postgres", &pg_req)?;

    let redis_req = Redis.init().toRequest(alloc)?;
    defer redis_req.deinit(alloc);
    * = topo.addService(alloc, "redis", &redis_req)?;

    return topo;
}
