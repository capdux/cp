// Extended Neo4j edition, plugin, memory tuning, and config builder (src/neo4j/mod.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ContainerPort, WaitFor, ContainerRequest,
} from "../../testcontainers/src/index.cp";
import { NEO4J_IMAGE, NEO4J_TAG, NEO4J_HTTP_PORT, NEO4J_BOLT_PORT } from "./graph_identity.cp";

pub enum Neo4jEdition: u8 {
    Community,
    Enterprise,

    pub fn tagSuffix(): []const u8 {
        return switch (_) { .Community => "community", .Enterprise => "enterprise" };
    }
}

pub enum Neo4jPlugin: u8 {
    Apoc,
    GraphDataScience,
    Bloom,
    N10s,

    pub fn pluginName(): []const u8 {
        return switch (_) {
            .Apoc => "apoc",
            .GraphDataScience => "graph-data-science",
            .Bloom => "bloom",
            .N10s => "n10s",
        };
    }
}

pub struct Neo4jMemoryConfig {
    heap_initial: []const u8 = "256m",
    heap_max: []const u8 = "512m",
    pagecache_size: []const u8 = "256m",

    pub static fn small(): Neo4jMemoryConfig { return Neo4jMemoryConfig{}; }
    pub static fn medium(): Neo4jMemoryConfig {
        return Neo4jMemoryConfig{ heap_initial: "512m", heap_max: "1G", pagecache_size: "512m" };
    }
}

/// Full Neo4j container configuration mirroring `Neo4j` & `Neo4jImage` in src/neo4j/mod.rs.
pub struct Neo4jBuilder {
    version: []const u8 = "5.23",
    edition: Neo4jEdition = .Community,
    user: []const u8 = "neo4j",
    password: []const u8 = "neo4j_test_pass",
    auth_disabled: bool = false,
    memory: Neo4jMemoryConfig = Neo4jMemoryConfig.small(),
    plugins: ManagedVec<Neo4jPlugin> = ManagedVec<Neo4jPlugin>.init(std.heap.page_allocator),
    unrestricted_procs: ([]const u8)? = null,

    pub static fn init(): Neo4jBuilder { return Neo4jBuilder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.plugins.deinit();
    }

    pub fn withVersion(*_, ver: []const u8): *Neo4jBuilder { _.version = ver; return _; }
    pub fn withEdition(*_, ed: Neo4jEdition): *Neo4jBuilder { _.edition = ed; return _; }
    pub fn withAuth(*_, user: []const u8, pass: []const u8): *Neo4jBuilder { _.user = user; _.password = pass; _.auth_disabled = false; return _; }
    pub fn withoutAuth(*_): *Neo4jBuilder { _.auth_disabled = true; return _; }
    pub fn withMemory(*_, mem: Neo4jMemoryConfig): *Neo4jBuilder { _.memory = mem; return _; }
    pub fn withUnrestrictedProcs(*_, procs: []const u8): *Neo4jBuilder { _.unrestricted_procs = procs; return _; }

    pub fn addPlugin(*_, alloc: std.mem.Allocator, plugin: Neo4jPlugin): !void {
        for (p of _.plugins.items) {
            if (p == plugin) return;
        }
        if (_.plugins.buf.len == 0) _.plugins.alloc = alloc;
        _.plugins.push(plugin)?;
    }

    fn formatPluginsJsonBuf(alloc: std.mem.Allocator): OwnedBytes! {
        let buf = OwnedBytes.init(alloc);
        buf.appendByte('[')?;
        for (i of 0.._.plugins.items.len) {
            if (i > 0) buf.appendByte(',')?;
            buf.appendFmt("\"{s}\"", .{_.plugins.items[i].pluginName()})?;
        }
        buf.appendByte(']')?;
        return buf;
    }

    pub fn formatPluginsJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = _.formatPluginsJsonBuf(alloc)?;
        return buf.toOwnedSlice();
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let full_tag = OwnedBytes.init(alloc);
        full_tag.appendFmt("{s}-{s}", .{ _.version, _.edition.tagSuffix() })?;

        let req = ContainerRequest.init(alloc, NEO4J_IMAGE, full_tag.asSlice())?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(NEO4J_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(NEO4J_BOLT_PORT))?;

        if (_.auth_disabled) {
            req.addEnvVar(alloc, "NEO4J_AUTH", "none")?;
        } else {
            let auth = OwnedBytes.init(alloc);
            auth.appendFmt("{s}/{s}", .{ _.user, _.password })?;
            req.addEnvVar(alloc, "NEO4J_AUTH", auth.asSlice())?;
        }
        if (_.edition == .Enterprise) {
            req.addEnvVar(alloc, "NEO4J_ACCEPT_LICENSE_AGREEMENT", "yes")?;
        }
        req.addEnvVar(alloc, "NEO4J_server_memory_heap_initial__size", _.memory.heap_initial)?;
        req.addEnvVar(alloc, "NEO4J_server_memory_heap_max__size", _.memory.heap_max)?;
        req.addEnvVar(alloc, "NEO4J_server_memory_pagecache_size", _.memory.pagecache_size)?;

        if (_.plugins.items.len > 0) {
            let pj = _.formatPluginsJsonBuf(alloc)?;
            req.addEnvVar(alloc, "NEO4J_PLUGINS", pj.asSlice())?;
        }
        if (up := _.unrestricted_procs) {
            req.addEnvVar(alloc, "NEO4J_dbms_security_procedures_unrestricted", up)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Bolt enabled on")?)?;
        return req;
    }
}
