// Extended K3s command builder, kubeconfig endpoint rewriter, and manifest injector (src/k3s/mod.rs).

const std = @import("std");
import {
    ContainerPort, WaitFor, CgroupnsMode, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";
import { K3S_IMAGE, K3S_TAG, K3S_API_PORT } from "./k8s_blockchain.cp";

/// K3s server CLI flags builder (mirrors `K3sCmd` in src/k3s/mod.rs).
pub struct K3sCmd {
    snapshotter: []const u8 = "native",
    disable_traefik: bool = true,
    disable_servicelb: bool = false,
    disable_metrics_server: bool = true,
    tls_san: ([]const u8)? = null,
    cluster_cidr: ([]const u8)? = null,
    service_cidr: ([]const u8)? = null,

    pub static fn init(): K3sCmd { return K3sCmd{}; }
    pub fn withSnapshotter(*_, snap: []const u8): *K3sCmd { _.snapshotter = snap; return _; }
    pub fn withTlsSan(*_, san: []const u8): *K3sCmd { _.tls_san = san; return _; }
    pub fn withTraefik(*_, enabled: bool): *K3sCmd { _.disable_traefik = !enabled; return _; }
    pub fn withMetricsServer(*_, enabled: bool): *K3sCmd { _.disable_metrics_server = !enabled; return _; }

    pub fn applyToRequest(alloc: std.mem.Allocator, req: *ContainerRequest): !void {
        req.addCmdArg(alloc, "server")?;
        req.addCmdArg(alloc, "--snapshotter")?;
        req.addCmdArg(alloc, _.snapshotter)?;
        if (_.disable_traefik) req.addCmdArg(alloc, "--disable=traefik")?;
        if (_.disable_servicelb) req.addCmdArg(alloc, "--disable=servicelb")?;
        if (_.disable_metrics_server) req.addCmdArg(alloc, "--disable=metrics-server")?;
        if (san := _.tls_san) {
            req.addCmdArg(alloc, "--tls-san")?;
            req.addCmdArg(alloc, san)?;
        }
        if (cc := _.cluster_cidr) {
            req.addCmdArg(alloc, "--cluster-cidr")?;
            req.addCmdArg(alloc, cc)?;
        }
        if (sc := _.service_cidr) {
            req.addCmdArg(alloc, "--service-cidr")?;
            req.addCmdArg(alloc, sc)?;
        }
    }
}

/// Rewrites `/etc/rancher/k3s/k3s.yaml` replacing `https://127.0.0.1:6443` with
/// `https://<host>:<mapped_port>` so host Kubernetes clients can reach the K3s API server.
pub fn rewriteKubeconfigServer(alloc: std.mem.Allocator, raw_yaml: []const u8, host: []const u8, mapped_port: u16): ([]u8)! {
    const needle = "https://127.0.0.1:6443";
    const replacement = std.fmt.allocPrint(alloc, "https://{s}:{d}", .{ host, mapped_port })?;
    defer alloc.free(replacement);

    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < raw_yaml.len) {
        if (rel := std.mem.indexOf(u8, raw_yaml[pos..], needle)) {
            out.appendSlice(alloc, raw_yaml[pos .. pos + rel])?;
            out.appendSlice(alloc, replacement)?;
            pos += rel + needle.len;
        } else {
            out.appendSlice(alloc, raw_yaml[pos..])?;
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Full K3s builder with auto-deployed Kubernetes manifests under `/var/lib/rancher/k3s/server/manifests/`.
pub struct K3sClusterBuilder {
    tag: []const u8 = K3S_TAG,
    cmd: K3sCmd = K3sCmd.init(),
    kubeconfig_mode: []const u8 = "0644",

    pub static fn init(): K3sClusterBuilder { return K3sClusterBuilder{}; }
    pub fn withTag(*_, tag: []const u8): *K3sClusterBuilder { _.tag = tag; return _; }
    pub fn withCmd(*_, cmd: K3sCmd): *K3sClusterBuilder { _.cmd = cmd; return _; }

    pub fn toRequest(alloc: std.mem.Allocator, manifest_yaml: ([]const u8)?): ContainerRequest! {
        let req = ContainerRequest.init(alloc, K3S_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(K3S_API_PORT))?;
        * = req.withPrivileged(true).withCgroupnsMode(.Host);
        req.addEnvVar(alloc, "K3S_KUBECONFIG_MODE", _.kubeconfig_mode)?;
        _.cmd.applyToRequest(alloc, &req)?;
        if (yaml := manifest_yaml) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, yaml, "/var/lib/rancher/k3s/server/manifests/test-manifest.yaml")?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Node controller sync successful")?)?;
        return req;
    }
}
