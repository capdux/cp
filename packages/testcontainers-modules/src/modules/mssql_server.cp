// Dedicated 1:1 module wrapper for testcontainers-modules/mssql_server (mcr.microsoft.com/mssql/server:2022-CU14-ubuntu-22.04).

const std = @import("std");
import {
    ContainerPort, WaitFor, Mount, ContainerRequest, Healthcheck, ReuseDirective,
} from "../../../testcontainers/src/index.cp";

pub struct MssqlServerMod {
    tag: []const u8 = "2022-CU14-ubuntu-22.04",
    primary_port: u16 = 1433,
    secondary_port: u16 = 0,
    data_volume: ([]const u8)? = null,
    network: ([]const u8)? = null,
    reuse: ReuseDirective = .Never,
    startup_timeout_ms: u64 = 60_000,
    custom_env_key: ([]const u8)? = null,
    custom_env_val: ([]const u8)? = null,

    pub static fn init(): MssqlServerMod {
        return MssqlServerMod{};
    }

    pub static fn imageName(): []const u8 {
        return "mcr.microsoft.com/mssql/server";
    }

    pub static fn defaultTag(): []const u8 {
        return "2022-CU14-ubuntu-22.04";
    }

    pub static fn defaultPort(): u16 {
        return 1433;
    }

    pub static fn defaultDataDir(): []const u8 {
        return "/var/opt/mssql";
    }

    pub fn withTag(*_, tag: []const u8): *MssqlServerMod {
        _.tag = tag;
        return _;
    }

    pub fn withDataVolume(*_, vol_name: []const u8): *MssqlServerMod {
        _.data_volume = vol_name;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): *MssqlServerMod {
        _.network = net;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *MssqlServerMod {
        _.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *MssqlServerMod {
        _.startup_timeout_ms = ms;
        return _;
    }

    pub fn withExtraEnv(*_, key: []const u8, val: []const u8): *MssqlServerMod {
        _.custom_env_key = key;
        _.custom_env_val = val;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "mcr.microsoft.com/mssql/server", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.primary_port))?;
        req.addEnvVar(alloc, "ACCEPT_EULA", "Y")?;
        req.addEnvVar(alloc, "MSSQL_SA_PASSWORD", "yourStrong(!)Password")?;
        if (k := _.custom_env_key) {
            if (v := _.custom_env_val) {
                req.addEnvVar(alloc, k, v)?;
            }
        }
        if (vol := _.data_volume) {
            req.addMount(alloc, Mount.volumeMount(alloc, vol, "/var/opt/mssql")?)?;
        }
        if (net := _.network) {
            req.setNetwork(alloc, net)?;
        }
        * = req.withReuse(_.reuse).withStartupTimeoutMs(_.startup_timeout_ms);
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "SQL Server is now ready for client connections.")?)?;
        return req;
    }

    pub fn endpointUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "sqlserver://{s}:{d}", .{ host, mapped_port });
    }

    pub fn composeServiceYaml(alloc: std.mem.Allocator, service_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "  {s}:\n    image: mcr.microsoft.com/mssql/server:{s}\n    ports:\n      - \"1433:1433\"\n",
            .{ service_name, _.tag },
        );
    }
}
