// Kubernetes & Blockchain test node modules: K3s, KwokCluster, AnvilNode, ParityEthereum, GanacheCli.

const std = @import("std");
import {
    ContainerPort, WaitFor, CgroupnsMode, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === Rancher K3s (src/k3s/mod.rs) ===
pub const K3S_IMAGE: []const u8 = "rancher/k3s";
pub const K3S_TAG: []const u8 = "v1.28.8-k3s1";
pub const K3S_API_PORT: u16 = 6443;
pub const K3S_TRAEFIK_HTTP_PORT: u16 = 80;
pub const K3S_TRAEFIK_HTTPS_PORT: u16 = 443;

pub struct K3s {
    tag: []const u8 = K3S_TAG,
    disable_traefik: bool = true,
    snapshotter: []const u8 = "native",

    pub static fn init(): K3s { return K3s{}; }
    pub fn withTag(*_, tag: []const u8): *K3s { _.tag = tag; return _; }
    pub fn withTraefik(*_, enabled: bool): *K3s { _.disable_traefik = !enabled; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, K3S_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(K3S_API_PORT))?;
        * = req.withPrivileged(true).withCgroupnsMode(.Host);
        req.addCmdArg(alloc, "server")?;
        req.addCmdArg(alloc, "--snapshotter")?;
        req.addCmdArg(alloc, _.snapshotter)?;
        if (_.disable_traefik) {
            req.addCmdArg(alloc, "--disable=traefik")?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Node controller sync successful")?)?;
        return req;
    }
}

// === Kubernetes KWOK Cluster (src/kwok/mod.rs) ===
pub const KWOK_IMAGE: []const u8 = "registry.k8s.io/kwok/cluster";
pub const KWOK_TAG: []const u8 = "v0.5.2-k8s.v1.29.2";
pub const KWOK_PORT: u16 = 8080;

pub struct KwokCluster {
    tag: []const u8 = KWOK_TAG,

    pub static fn init(): KwokCluster { return KwokCluster{}; }
    pub fn withTag(*_, tag: []const u8): *KwokCluster { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, KWOK_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(KWOK_PORT))?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Starting to serve on")?)?;
        return req;
    }
}

// === Foundry Anvil Ethereum Node (src/anvil/mod.rs) ===
pub const ANVIL_IMAGE: []const u8 = "ghcr.io/foundry-rs/foundry";
pub const ANVIL_TAG: []const u8 = "v1.1.0";
pub const ANVIL_PORT: u16 = 8545;

pub struct AnvilNode {
    tag: []const u8 = ANVIL_TAG,
    chain_id: u64? = null,
    fork_url: ([]const u8)? = null,
    fork_block_number: u64? = null,
    block_time_secs: u64? = null,
    accounts: u32 = 10,

    pub static fn init(): AnvilNode { return AnvilNode{}; }
    pub fn withTag(*_, tag: []const u8): *AnvilNode { _.tag = tag; return _; }
    pub fn withChainId(*_, id: u64): *AnvilNode { _.chain_id = id; return _; }
    pub fn withForkUrl(*_, url: []const u8): *AnvilNode { _.fork_url = url; return _; }
    pub fn withForkBlockNumber(*_, block: u64): *AnvilNode { _.fork_block_number = block; return _; }
    pub fn withBlockTimeSecs(*_, secs: u64): *AnvilNode { _.block_time_secs = secs; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ANVIL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ANVIL_PORT))?;
        req.setEntrypoint(alloc, "anvil")?;
        req.addCmdArg(alloc, "--host")?;
        req.addCmdArg(alloc, "0.0.0.0")?;
        if (cid := _.chain_id) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{cid})?;
            defer alloc.free(s);
            req.addCmdArg(alloc, "--chain-id")?;
            req.addCmdArg(alloc, s)?;
        }
        if (fu := _.fork_url) {
            req.addCmdArg(alloc, "--fork-url")?;
            req.addCmdArg(alloc, fu)?;
        }
        if (fb := _.fork_block_number) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{fb})?;
            defer alloc.free(s);
            req.addCmdArg(alloc, "--fork-block-number")?;
            req.addCmdArg(alloc, s)?;
        }
        if (bt := _.block_time_secs) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{bt})?;
            defer alloc.free(s);
            req.addCmdArg(alloc, "--block-time")?;
            req.addCmdArg(alloc, s)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Listening on 0.0.0.0:8545")?)?;
        return req;
    }
}

// === Parity Ethereum (src/parity_parity/mod.rs) ===
pub const PARITY_IMAGE: []const u8 = "parity/parity";
pub const PARITY_TAG: []const u8 = "v2.5.0";
pub const PARITY_RPC_PORT: u16 = 8545;

pub struct ParityEthereum {
    tag: []const u8 = PARITY_TAG,

    pub static fn init(): ParityEthereum { return ParityEthereum{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, PARITY_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(PARITY_RPC_PORT))?;
        req.addCmdArg(alloc, "--config=dev")?;
        req.addCmdArg(alloc, "--jsonrpc-interface=all")?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Public node URL:")?)?;
        return req;
    }
}

// === TruffleSuite Ganache CLI (src/trufflesuite_ganachecli/mod.rs) ===
pub const GANACHE_IMAGE: []const u8 = "trufflesuite/ganache-cli";
pub const GANACHE_TAG: []const u8 = "v6.1.3";
pub const GANACHE_PORT: u16 = 8545;

pub struct GanacheCli {
    tag: []const u8 = GANACHE_TAG,
    network_id: u32 = 42,
    number_of_accounts: u32 = 7,
    mnemonic: ([]const u8)? = null,

    pub static fn init(): GanacheCli { return GanacheCli{}; }
    pub fn withNetworkId(*_, id: u32): *GanacheCli { _.network_id = id; return _; }
    pub fn withAccounts(*_, n: u32): *GanacheCli { _.number_of_accounts = n; return _; }
    pub fn withMnemonic(*_, m: []const u8): *GanacheCli { _.mnemonic = m; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, GANACHE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(GANACHE_PORT))?;
        const nid = std.fmt.allocPrint(alloc, "{d}", .{_.network_id})?;
        defer alloc.free(nid);
        req.addCmdArg(alloc, "-i")?;
        req.addCmdArg(alloc, nid)?;
        const acc = std.fmt.allocPrint(alloc, "{d}", .{_.number_of_accounts})?;
        defer alloc.free(acc);
        req.addCmdArg(alloc, "-a")?;
        req.addCmdArg(alloc, acc)?;
        if (mn := _.mnemonic) {
            req.addCmdArg(alloc, "-m")?;
            req.addCmdArg(alloc, mn)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Listening on")?)?;
        return req;
    }
}
