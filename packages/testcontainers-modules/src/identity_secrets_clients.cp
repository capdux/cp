// Identity, Directory, Graph, and Secrets API/CLI helpers (Vault, Neo4j, OpenLDAP, Dex, Zitadel).

const std = @import("std");
import { ExecCommand } from "../../testcontainers/src/index.cp";

/// HashiCorp Vault KV v2 API JSON & CLI helpers.
pub struct VaultAdmin {
    pub static fn kvWriteJson(alloc: std.mem.Allocator, key: []const u8, value: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"data\":{{\"{s}\":\"{s}\"}}}}", .{ key, value });
    }

    pub static fn kvSecretUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, mount: []const u8, path: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/v1/{s}/data/{s}", .{ host, port, mount, path });
    }

    pub static fn enableEngineExec(alloc: std.mem.Allocator, engine: []const u8, path: []const u8): ExecCommand! {
        const pflag = std.fmt.allocPrint(alloc, "-path={s}", .{path})?;
        defer alloc.free(pflag);
        const argv: [4][]const u8 = ["vault", "secrets", "enable", pflag];
        let cmd = ExecCommand.init(alloc, &argv)?;
        errdefer cmd.deinit(alloc);
        cmd.cmd.append(alloc, alloc.dupe(u8, engine)?)?;
        return cmd;
    }
}

/// Neo4j Cypher HTTP transaction JSON & `cypher-shell` helpers.
pub struct Neo4jAdmin {
    pub static fn cypherTransactionJson(alloc: std.mem.Allocator, cypher: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"statements\":[{{\"statement\":\"{s}\"}}]}}", .{cypher});
    }

    pub static fn cypherShellExec(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, cypher: []const u8): ExecCommand! {
        const argv: [6][]const u8 = ["cypher-shell", "-u", user, "-p", pass, cypher];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn httpCommitUrl(alloc: std.mem.Allocator, host: []const u8, http_port: u16, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/db/{s}/tx/commit", .{ host, http_port, db });
    }
}

/// OpenLDAP & OIDC (Dex / Zitadel) endpoint and CLI helpers.
pub struct LdapOidcAdmin {
    pub static fn ldapSearchExec(alloc: std.mem.Allocator, base_dn: []const u8, filter: []const u8): ExecCommand! {
        const argv: [6][]const u8 = ["ldapsearch", "-x", "-b", base_dn, filter, "dn"];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn oidcDiscoveryUrl(alloc: std.mem.Allocator, issuer: []const u8): ([]u8)! {
        const trimmed = std.mem.trimEnd(u8, issuer, "/");
        return std.fmt.allocPrint(alloc, "{s}/.well-known/openid-configuration", .{trimmed});
    }

    pub static fn oidcTokenUrl(alloc: std.mem.Allocator, issuer: []const u8): ([]u8)! {
        const trimmed = std.mem.trimEnd(u8, issuer, "/");
        return std.fmt.allocPrint(alloc, "{s}/token", .{trimmed});
    }
}
