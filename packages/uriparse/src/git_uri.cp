// Git remote URL & SCP-like syntax parser (`git@host:org/repo.git`, `https://`, `ssh://`, `git://`).
const std = @import("std");
import { parsePort } from "./authority.cp";

pub error GitUriError {
    InvalidFormat,
    MissingHost,
    MissingRepoPath,
    InvalidPort,
    OutOfMemory,
}

pub enum GitProtocol {
    Https,
    Http,
    Ssh,
    Scp,
    Git,
    File,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Https => "https",
            .Http => "http",
            .Ssh => "ssh",
            .Scp => "ssh",
            .Git => "git",
            .File => "file",
        };
    }
}

/// Parsed Git remote repository locator supporting standard URLs and SCP-style `user@host:path`.
pub struct GitRemoteUri {
    pub alloc: std.mem.Allocator,
    pub protocol: GitProtocol,
    pub user: ([]u8)?,
    pub host: []u8,
    pub port: u16?,
    pub owner: ([]u8)?,
    pub repo: []u8,
    pub raw_path: []u8,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !GitRemoteUri {
        if (input.len == 0) return GitUriError.InvalidFormat;

        let proto: GitProtocol = .Scp;
        let user_opt: ([]u8)? = null;
        errdefer if (user_opt != null) alloc.free(user_opt.?);
        let host_slice: []const u8 = "";
        let port_val: u16? = null;
        let path_slice: []const u8 = "";

        if (sep := std.mem.indexOf(u8, input, "://")) {
            const sc = input[0..sep];
            if (std.ascii.eqlIgnoreCase(sc, "https")) {
                proto = .Https;
            } else if (std.ascii.eqlIgnoreCase(sc, "http")) {
                proto = .Http;
            } else if (std.ascii.eqlIgnoreCase(sc, "ssh")) {
                proto = .Ssh;
            } else if (std.ascii.eqlIgnoreCase(sc, "git")) {
                proto = .Git;
            } else if (std.ascii.eqlIgnoreCase(sc, "file")) {
                proto = .File;
            } else {
                return GitUriError.InvalidFormat;
            }

            let rest = input[sep + 3 ..];
            const slash = std.mem.indexOfScalar(u8, rest, '/') orelse return GitUriError.MissingRepoPath;
            let auth = rest[0..slash];
            path_slice = rest[slash + 1 ..];

            if (at := std.mem.indexOfScalar(u8, auth, '@')) {
                user_opt = try alloc.dupe(u8, auth[0..at]);
                auth = auth[at + 1 ..];
            }
            if (colon := std.mem.lastIndexOfScalar(u8, auth, ':')) {
                host_slice = auth[0..colon];
                port_val = parsePort(auth[colon + 1 ..]) catch return GitUriError.InvalidPort;
            } else {
                host_slice = auth;
            }
        } else {
            // SCP-like syntax: [user@]host:path/to/repo.git
            const colon = std.mem.indexOfScalar(u8, input, ':') orelse return GitUriError.InvalidFormat;
            let host_part = input[0..colon];
            path_slice = input[colon + 1 ..];
            if (at := std.mem.indexOfScalar(u8, host_part, '@')) {
                user_opt = try alloc.dupe(u8, host_part[0..at]);
                host_part = host_part[at + 1 ..];
            }
            host_slice = host_part;
            proto = .Scp;
        }

        if (proto != .File && host_slice.len == 0) return GitUriError.MissingHost;
        // Strip leading `/` and trailing `.git` or `/`
        while (path_slice.len > 0 && path_slice[0] == '/') path_slice = path_slice[1..];
        while (path_slice.len > 0 && path_slice[path_slice.len - 1] == '/') path_slice = path_slice[0 .. path_slice.len - 1];
        if (path_slice.len == 0) return GitUriError.MissingRepoPath;

        const raw_path_owned = try alloc.dupe(u8, path_slice);
        errdefer alloc.free(raw_path_owned);

        const clean_path = if (std.mem.endsWith(u8, path_slice, ".git"))
            path_slice[0 .. path_slice.len - 4]
        else
            path_slice;
        if (clean_path.len == 0) return GitUriError.MissingRepoPath;

        let owner_opt: ([]u8)? = null;
        errdefer if (owner_opt != null) alloc.free(owner_opt.?);
        let repo_slice = clean_path;
        if (last_slash := std.mem.lastIndexOfScalar(u8, clean_path, '/')) {
            owner_opt = try alloc.dupe(u8, clean_path[0..last_slash]);
            repo_slice = clean_path[last_slash + 1 ..];
        }
        if (repo_slice.len == 0) return GitUriError.MissingRepoPath;

        const host_owned = try alloc.dupe(u8, host_slice);
        errdefer alloc.free(host_owned);
        const repo_owned = try alloc.dupe(u8, repo_slice);
        errdefer alloc.free(repo_owned);

        return GitRemoteUri {
            alloc: alloc,
            protocol: proto,
            user: user_opt,
            host: host_owned,
            port: port_val,
            owner: owner_opt,
            repo: repo_owned,
            raw_path: raw_path_owned,
        };
    }

    pub fn deinit(*_) {
        if (u := _.user) _.alloc.free(u);
        _.alloc.free(_.host);
        if (o := _.owner) _.alloc.free(o);
        _.alloc.free(_.repo);
        _.alloc.free(_.raw_path);
    }

    /// Formats as canonical HTTPS clone URL (`https://<host>/<owner>/<repo>.git`).
    pub fn toHttpsUrl(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "https://");
        try out.appendSlice(alloc, _.host);
        try out.append(alloc, '/');
        if (o := _.owner) {
            try out.appendSlice(alloc, o);
            try out.append(alloc, '/');
        }
        try out.appendSlice(alloc, _.repo);
        try out.appendSlice(alloc, ".git");
        return try out.toOwnedSlice(alloc);
    }

    /// Formats as canonical SCP-style SSH clone URL (`git@<host>:<owner>/<repo>.git`).
    pub fn toScpUrl(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        const u = _.user orelse "git";
        try out.appendSlice(alloc, u);
        try out.append(alloc, '@');
        try out.appendSlice(alloc, _.host);
        try out.append(alloc, ':');
        if (o := _.owner) {
            try out.appendSlice(alloc, o);
            try out.append(alloc, '/');
        }
        try out.appendSlice(alloc, _.repo);
        try out.appendSlice(alloc, ".git");
        return try out.toOwnedSlice(alloc);
    }
}
