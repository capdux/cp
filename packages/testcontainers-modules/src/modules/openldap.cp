// Dedicated 1:1 module wrapper for testcontainers-modules/openldap (bitnamilegacy/openldap:2.6.10).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct OpenLdapMod {
    tag: []const u8 = "2.6.10",
    primary_port: u16 = 1389,
    secondary_port: u16 = 1636,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): OpenLdapMod {
        return OpenLdapMod{};
    }

    pub static fn imageName(): []const u8 {
        return "bitnamilegacy/openldap";
    }

    pub static fn defaultTag(): []const u8 {
        return "2.6.10";
    }

    pub static fn defaultPort(): u16 {
        return 1389;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/bitnami/openldap";
    }

    pub fn withTag(*_, tag: []const u8): *OpenLdapMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *OpenLdapMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *OpenLdapMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *OpenLdapMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *OpenLdapMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *OpenLdapMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "bitnamilegacy/openldap", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(1636))?;
        req.addEnvVar(alloc, "LDAP_ROOT", "dc=example,dc=org")?;
        req.addEnvVar(alloc, "LDAP_ADMIN_USERNAME", "admin")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/bitnami/openldap")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "slapd starting")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "ldap://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: bitnamilegacy/openldap:{s}\n    ports:\n      - \"1389:1389\"
      - \"1636:1636\"\n",
            .{ service_name, _.tag },
        );
    }
}
