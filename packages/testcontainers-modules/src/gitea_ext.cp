// Extended Gitea configuration, app.ini generator, and admin CLI helpers (src/gitea/mod.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest, CopyToContainer, ExecCommand,
} from "../../testcontainers/src/index.cp";
import { GITEA_IMAGE, GITEA_TAG, GITEA_HTTP_PORT, GITEA_SSH_PORT } from "./devops_git.cp";

pub enum GiteaDbType: u8 {
    Sqlite3,
    Postgres,
    Mysql,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Sqlite3 => "sqlite3",
            .Postgres => "postgres",
            .Mysql => "mysql",
        };
    }
}

pub enum GiteaLogLevel: u8 {
    Trace,
    Debug,
    Info,
    Warn,
    Error,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Trace => "Trace",
            .Debug => "Debug",
            .Info => "Info",
            .Warn => "Warn",
            .Error => "Error",
        };
    }
}

/// User account to provision inside a Gitea test container via `gitea admin user create`.
pub struct GiteaUserSpec {
    username: []u8 = [],
    password: []u8 = [],
    email: []u8 = [],
    is_admin: bool = false,
    must_change_password: bool = false,

    pub static fn init(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, email: []const u8, is_admin: bool): GiteaUserSpec! {
        const u = alloc.dupe(u8, user)?;
        errdefer alloc.free(u);
        const p = alloc.dupe(u8, pass)?;
        errdefer alloc.free(p);
        return GiteaUserSpec{
            username: u,
            password: p,
            email: alloc.dupe(u8, email)?,
            is_admin: is_admin,
            must_change_password: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.username.len > 0) alloc.free(_.username);
        if (_.password.len > 0) alloc.free(_.password);
        if (_.email.len > 0) alloc.free(_.email);
    }

    pub fn buildCreateUserExec(alloc: std.mem.Allocator): ExecCommand! {
        let cmd = ExecCommand{};
        errdefer cmd.deinit(alloc);
        const base: [6][]const u8 = ["gitea", "admin", "user", "create", "--username", _.username];
        for (a of base) cmd.cmd.append(alloc, alloc.dupe(u8, a)?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, "--password")?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, _.password)?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, "--email")?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, _.email)?)?;
        if (_.is_admin) cmd.cmd.append(alloc, alloc.dupe(u8, "--admin")?)?;
        if (!_.must_change_password) {
            cmd.cmd.append(alloc, alloc.dupe(u8, "--must-change-password=false")?)?;
        }
        return cmd;
    }

    pub fn buildAccessTokenExec(alloc: std.mem.Allocator, token_name: []const u8, scopes: []const u8): ExecCommand! {
        let cmd = ExecCommand{};
        errdefer cmd.deinit(alloc);
        const args: [9][]const u8 = [
            "gitea", "admin", "user", "generate-access-token",
            "--username", _.username, "--token-name", token_name, "--raw",
        ];
        for (a of args) cmd.cmd.append(alloc, alloc.dupe(u8, a)?)?;
        if (scopes.len > 0) {
            cmd.cmd.append(alloc, alloc.dupe(u8, "--scopes")?)?;
            cmd.cmd.append(alloc, alloc.dupe(u8, scopes)?)?;
        }
        return cmd;
    }
}

/// Repository metadata payload for Gitea REST API `/api/v1/user/repos`.
pub struct GiteaRepoSpec {
    name: []const u8 = "test-repo",
    description: []const u8 = "",
    is_private: bool = false,
    auto_init: bool = true,
    default_branch: []const u8 = "main",

    pub fn toCreateJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"name\":\"{s}\",\"description\":\"{s}\",\"private\":{s},\"auto_init\":{s},\"default_branch\":\"{s}\"}}",
            .{
                _.name,
                _.description,
                if (_.is_private) "true" else "false",
                if (_.auto_init) "true" else "false",
                _.default_branch,
            },
        );
    }
}

/// Comprehensive Gitea server configuration generating `app.ini` and `ContainerRequest`.
pub struct GiteaFullConfig {
    tag: []const u8 = GITEA_TAG,
    app_name: []const u8 = "Gitea Test",
    domain: []const u8 = "localhost",
    http_port: u16 = GITEA_HTTP_PORT,
    ssh_port: u16 = GITEA_SSH_PORT,
    db_type: GiteaDbType = .Sqlite3,
    db_host: []const u8 = "127.0.0.1:5432",
    db_name: []const u8 = "gitea",
    db_user: []const u8 = "gitea",
    db_pass: []const u8 = "gitea",
    log_level: GiteaLogLevel = .Info,
    disable_registration: bool = false,
    require_signin_view: bool = false,
    enable_actions: bool = false,
    enable_packages: bool = true,
    users: std.ArrayList(GiteaUserSpec) = std.ArrayList(GiteaUserSpec).empty,

    pub static fn init(): GiteaFullConfig { return GiteaFullConfig{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*u of _.users.items) u.deinit(alloc);
        _.users.deinit(alloc);
    }

    pub fn withTag(*_, tag: []const u8): *GiteaFullConfig { _.tag = tag; return _; }
    pub fn withAppName(*_, name: []const u8): *GiteaFullConfig { _.app_name = name; return _; }
    pub fn withDbType(*_, db: GiteaDbType): *GiteaFullConfig { _.db_type = db; return _; }
    pub fn withLogLevel(*_, lvl: GiteaLogLevel): *GiteaFullConfig { _.log_level = lvl; return _; }
    pub fn withActions(*_, enabled: bool): *GiteaFullConfig { _.enable_actions = enabled; return _; }
    pub fn withPackages(*_, enabled: bool): *GiteaFullConfig { _.enable_packages = enabled; return _; }
    pub fn withDisableRegistration(*_, disable: bool): *GiteaFullConfig { _.disable_registration = disable; return _; }

    pub fn addUser(*_, alloc: std.mem.Allocator, user: []const u8, pass: []const u8, email: []const u8, is_admin: bool): !void {
        _.users.append(alloc, GiteaUserSpec.init(alloc, user, pass, email, is_admin)?)?;
    }

    /// Render a valid Gitea `app.ini` configuration file.
    pub fn renderAppIni(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "APP_NAME = {s}\nRUN_MODE = prod\n\n[server]\nDOMAIN = {s}\nHTTP_PORT = {d}\nSSH_PORT = {d}\nSTART_SSH_SERVER = true\n\n[database]\nDB_TYPE = {s}\nHOST = {s}\nNAME = {s}\nUSER = {s}\nPASSWD = {s}\n\n[security]\nINSTALL_LOCK = true\n\n[service]\nDISABLE_REGISTRATION = {s}\nREQUIRE_SIGNIN_VIEW = {s}\n\n[actions]\nENABLED = {s}\n\n[packages]\nENABLED = {s}\n\n[log]\nLEVEL = {s}\n",
            .{
                _.app_name,
                _.domain,
                _.http_port,
                _.ssh_port,
                _.db_type.asStr(),
                _.db_host,
                _.db_name,
                _.db_user,
                _.db_pass,
                if (_.disable_registration) "true" else "false",
                if (_.require_signin_view) "true" else "false",
                if (_.enable_actions) "true" else "false",
                if (_.enable_packages) "true" else "false",
                _.log_level.asStr(),
            },
        );
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, GITEA_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.http_port))?;
        req.addExposedPort(alloc, ContainerPort.tcp(_.ssh_port))?;
        const ini = _.renderAppIni(alloc)?;
        defer alloc.free(ini);
        req.addCopyTo(alloc, CopyToContainer.fromData(alloc, ini, "/data/gitea/conf/app.ini")?)?;
        let hw = HttpWaitStrategy.init(alloc, "/api/healthz")?;
        * = hw.withPort(ContainerPort.tcp(_.http_port)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }

    pub fn apiBaseUrl(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/api/v1", .{ host, mapped_port });
    }
}
