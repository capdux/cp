// Cloud provider, container runtime, and hypervisor environment fingerprinting.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    readFileTrimmedBuf,
    readFileIntoBuf,
    pathExists,
    containsIgnoreCase,
    startsWithIgnoreCase,
    isWsl,
    isContainer,
} from "./util.cp";
import { SystemData, system } from "./system.cp";

pub enum CloudProvider {
    none,
    aws,
    gcp,
    azure,
    digitalocean,
    hetzner,
    oracle,
    alibaba,
    vultr,
    linode,
    ovh,
    scaleway,
    openstack,
}

pub enum ContainerRuntime {
    none,
    docker,
    podman,
    containerd,
    kubernetes,
    lxc,
    wsl,
}

pub struct EnvironmentFingerprint {
    pub is_virtual: bool = false,
    pub is_container: bool = false,
    pub is_wsl: bool = false,
    pub hypervisor: SmallStr = SmallStr.empty(),
    pub cloud: CloudProvider = .none,
    pub container_runtime: ContainerRuntime = .none,
}

/// Maps `CloudProvider` enum to display name.
pub fn cloudProviderName(c: CloudProvider): []const u8 {
    return switch (c) {
        .none => "",
        .aws => "AWS",
        .gcp => "Google Cloud",
        .azure => "Microsoft Azure",
        .digitalocean => "DigitalOcean",
        .hetzner => "Hetzner Cloud",
        .oracle => "Oracle Cloud",
        .alibaba => "Alibaba Cloud",
        .vultr => "Vultr",
        .linode => "Akamai / Linode",
        .ovh => "OVHcloud",
        .scaleway => "Scaleway",
        .openstack => "OpenStack",
    };
}

/// Maps `ContainerRuntime` enum to display name.
pub fn containerRuntimeName(r: ContainerRuntime): []const u8 {
    return switch (r) {
        .none => "",
        .docker => "docker",
        .podman => "podman",
        .containerd => "containerd",
        .kubernetes => "kubernetes",
        .lxc => "lxc",
        .wsl => "wsl",
    };
}

/// Classifies a cloud provider from DMI manufacturer, product name, BIOS vendor, and serial/UUID.
pub fn classifyCloudFromDmi(vendor: []const u8, model: []const u8, bios_vendor: []const u8, serial: []const u8): CloudProvider {
    if (containsIgnoreCase(vendor, "Amazon EC2") or containsIgnoreCase(bios_vendor, "Amazon EC2") or
        startsWithIgnoreCase(serial, "ec2"))
    {
        return .aws;
    }
    if (containsIgnoreCase(vendor, "Google") or containsIgnoreCase(model, "Google Compute Engine")) {
        return .gcp;
    }
    if (containsIgnoreCase(vendor, "Microsoft Corporation") and containsIgnoreCase(model, "Virtual Machine")) {
        return .azure;
    }
    if (containsIgnoreCase(vendor, "DigitalOcean")) return .digitalocean;
    if (containsIgnoreCase(vendor, "Hetzner")) return .hetzner;
    if (containsIgnoreCase(vendor, "OracleCloud") or containsIgnoreCase(model, "OracleCloud")) return .oracle;
    if (containsIgnoreCase(vendor, "Alibaba Cloud")) return .alibaba;
    if (containsIgnoreCase(vendor, "Vultr")) return .vultr;
    if (containsIgnoreCase(vendor, "Linode")) return .linode;
    if (containsIgnoreCase(vendor, "OVH")) return .ovh;
    if (containsIgnoreCase(vendor, "Scaleway")) return .scaleway;
    if (containsIgnoreCase(model, "OpenStack")) return .openstack;
    return .none;
}

/// Classifies container runtime from `/proc/1/cgroup` text and marker files.
pub fn classifyContainerRuntime(cgroup_text: []const u8, has_dockerenv: bool, has_containerenv: bool): ContainerRuntime {
    if (containsIgnoreCase(cgroup_text, "kubepods")) return .kubernetes;
    if (has_containerenv or containsIgnoreCase(cgroup_text, "libpod")) return .podman;
    if (has_dockerenv or containsIgnoreCase(cgroup_text, "docker")) return .docker;
    if (containsIgnoreCase(cgroup_text, "containerd")) return .containerd;
    if (containsIgnoreCase(cgroup_text, "lxc")) return .lxc;
    return .none;
}

/// Probes the current host to produce an `EnvironmentFingerprint`.
pub fn detectEnvironment(): EnvironmentFingerprint {
    let fp = EnvironmentFingerprint{};
    const sys = system();
    fp.is_virtual = sys.virtual;
    fp.hypervisor = sys.virtual_host;
    fp.is_wsl = isWsl();
    fp.is_container = isContainer();
    fp.cloud = classifyCloudFromDmi(sys.manufacturer.slice(), sys.model.slice(), "", sys.serial.slice());

    if (comptime builtin.os.tag == .linux) {
        let cg_buf: [2048]u8 = undefined;
        const cg = readFileIntoBuf("/proc/1/cgroup", &cg_buf) orelse "";
        const rt = classifyContainerRuntime(cg, pathExists("/.dockerenv"), pathExists("/run/.containerenv"));
        if (rt != .none) {
            fp.container_runtime = rt;
            fp.is_container = true;
        } else if (fp.is_wsl) {
            fp.container_runtime = .wsl;
        }
    }
    return fp;
}
