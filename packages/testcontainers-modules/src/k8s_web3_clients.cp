// Kubernetes manifest templates (K3s/KWOK) and Ethereum JSON-RPC helpers (Anvil/Ganache/Parity).

const std = @import("std");

/// Kubernetes YAML manifest generators for seeding K3s and KWOK clusters.
pub struct K8sManifestTemplates {
    pub static fn namespaceYaml(alloc: std.mem.Allocator, name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "apiVersion: v1\nkind: Namespace\nmetadata:\n  name: {s}\n",
            .{name},
        );
    }

    pub static fn kwokFakeNodeYaml(alloc: std.mem.Allocator, node_name: []const u8, cpu: []const u8, memory: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "apiVersion: v1\nkind: Node\nmetadata:\n  annotations:\n    kwok.x-k8s.io/node: fake\n  name: {s}\nstatus:\n  allocatable:\n    cpu: {s}\n    memory: {s}\n    pods: \"110\"\n",
            .{ node_name, cpu, memory },
        );
    }

    pub static fn configMapYaml(alloc: std.mem.Allocator, namespace: []const u8, name: []const u8, key: []const u8, val: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "apiVersion: v1\nkind: ConfigMap\nmetadata:\n  name: {s}\n  namespace: {s}\ndata:\n  {s}: \"{s}\"\n",
            .{ name, namespace, key, val },
        );
    }
}

/// Ethereum JSON-RPC 2.0 request builders for Anvil, Ganache, and Parity test nodes.
pub struct EthJsonRpcHelper {
    pub static fn rpcUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, port });
    }

    pub static fn ethChainId(alloc: std.mem.Allocator, id: u64): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"eth_chainId\",\"params\":[]}}", .{id});
    }

    pub static fn ethBlockNumber(alloc: std.mem.Allocator, id: u64): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"eth_blockNumber\",\"params\":[]}}", .{id});
    }

    pub static fn ethGetBalance(alloc: std.mem.Allocator, id: u64, address: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"eth_getBalance\",\"params\":[\"{s}\",\"latest\"]}}", .{ id, address });
    }

    pub static fn anvilMine(alloc: std.mem.Allocator, id: u64, blocks: u64): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"anvil_mine\",\"params\":[{d}]}}", .{ id, blocks });
    }

    pub static fn anvilSetBalance(alloc: std.mem.Allocator, id: u64, address: []const u8, hex_wei: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"anvil_setBalance\",\"params\":[\"{s}\",\"{s}\"]}}", .{ id, address, hex_wei });
    }

    pub static fn evmSnapshot(alloc: std.mem.Allocator, id: u64): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"evm_snapshot\",\"params\":[]}}", .{id});
    }

    pub static fn evmRevert(alloc: std.mem.Allocator, id: u64, snapshot_id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"evm_revert\",\"params\":[\"{s}\"]}}", .{ id, snapshot_id });
    }
}
