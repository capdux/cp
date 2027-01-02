// Container reuse fingerprinting, label matching, and reuse cache (src/runners/async_runner.rs, image_ext.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { ContainerRequest, ReuseDirective } from "./image.cp";
import { DockerClient, ContainerRecord, TC_LABEL_REUSE_HASH, TC_LABEL_SESSION_ID } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Deterministic 64-bit FNV-1a + SHA-like hex fingerprint of a `ContainerRequest`
/// used to identify reusable containers across test runs.
pub struct ReuseFingerprint {
    hash_lo: u64 = 0,
    hash_hi: u64 = 0,
    hex: [32]u8 = std.mem.zeroes([32]u8),

    pub static fn compute(req: *ContainerRequest): ReuseFingerprint {
        let h1: u64 = 0xcbf29ce484222325;
        let h2: u64 = 0x84222325cbf29ce4;

        mixSlice(&h1, &h2, req.image.name);
        mixByte(&h1, &h2, ':');
        mixSlice(&h1, &h2, req.image.selection.value);
        mixByte(&h1, &h2, '|');

        if (ep := req.entrypoint) {
            mixSlice(&h1, &h2, "ep=");
            mixSlice(&h1, &h2, ep);
        }
        if (usr := req.user) {
            mixSlice(&h1, &h2, "user=");
            mixSlice(&h1, &h2, usr);
        }
        if (wd := req.working_dir) {
            mixSlice(&h1, &h2, "wd=");
            mixSlice(&h1, &h2, wd);
        }
        if (net := req.network) {
            mixSlice(&h1, &h2, "net=");
            mixSlice(&h1, &h2, net);
        }
        for (a of req.cmd.items) {
            mixSlice(&h1, &h2, "cmd=");
            mixSlice(&h1, &h2, a);
        }
        for (kv of req.env_vars.items) {
            mixSlice(&h1, &h2, "env=");
            mixSlice(&h1, &h2, kv.key);
            mixByte(&h1, &h2, '=');
            mixSlice(&h1, &h2, kv.value);
        }
        for (p of req.exposed_ports.items) {
            mixU64(&h1, &h2, @as(u64, p.port));
            mixByte(&h1, &h2, @intFromEnum(p.protocol));
        }
        for (mp of req.mapped_ports.items) {
            mixU64(&h1, &h2, @as(u64, mp.host_port));
            mixU64(&h1, &h2, @as(u64, mp.container_port.port));
        }
        for (m of req.mounts.items) {
            mixByte(&h1, &h2, @intFromEnum(m.mount_type));
            if (s := m.source) mixSlice(&h1, &h2, s);
            if (t := m.target) mixSlice(&h1, &h2, t);
        }
        if (req.privileged) mixByte(&h1, &h2, 1);

        let fp = ReuseFingerprint{ hash_lo: h1, hash_hi: h2 };
        writeHex64(fp.hex[0..16], h2);
        writeHex64(fp.hex[16..32], h1);
        return fp;
    }

    pub fn asHex(*_): []const u8 {
        return &_.hex;
    }

    pub fn eql(other: ReuseFingerprint): bool {
        return _.hash_lo == other.hash_lo && _.hash_hi == other.hash_hi;
    }
}

/// Result of querying `ReuseEvaluator` for an existing reusable container.
pub struct ReuseLookupResult {
    found: bool = false,
    container_id: ([]u8)? = null,
    fingerprint_hex: [32]u8 = std.mem.zeroes([32]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (cid := _.container_id) { freeBytes(alloc, cid); _.container_id = null; }
    }
}

/// Evaluates `ReuseDirective` (`Never`, `CurrentSession`, `Always`) against a `DockerClient`
/// and stamps reuse hash labels onto newly created containers.
pub struct ReuseEvaluator {
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(): ReuseEvaluator {
        return ReuseEvaluator{};
    }

    /// Look up an already-running container matching `req`'s fingerprint and `ReuseDirective`.
    pub fn findReusable(*_, alloc: std.mem.Allocator, client: *DockerClient, req: *ContainerRequest): ReuseLookupResult! {
        let fp = ReuseFingerprint.compute(req);
        let res = ReuseLookupResult{ found: false, fingerprint_hex: fp.hex };
        if (req.reuse == .Never) {
            _.misses += 1;
            return res;
        }
        const fp_slice: []const u8 = &fp.hex;

        for (c of client.containers.items) {
            if (c.status != .Running) continue;
            const hash_lbl = c.getLabel(TC_LABEL_REUSE_HASH) orelse continue;
            if (!strEq(hash_lbl, fp_slice)) continue;
            if (req.reuse == .CurrentSession) {
                const sid = c.getLabel(TC_LABEL_SESSION_ID) orelse continue;
                if (!strEq(sid, client.session_id)) continue;
            }
            res.found = true;
            res.container_id = dupeBytes(alloc, c.id)?;
            _.hits += 1;
            return res;
        }
        _.misses += 1;
        return res;
    }

    /// Stamp the computed reuse hash label onto `req` before container creation.
    pub static fn stampReuseLabel(alloc: std.mem.Allocator, req: *ContainerRequest): ReuseFingerprint! {
        let fp = ReuseFingerprint.compute(req);
        if (req.reuse != .Never) {
            req.addLabel(alloc, TC_LABEL_REUSE_HASH, fp.asHex())?;
        }
        return fp;
    }

    pub fn hitCount(): u64 { return _.hits; }
    pub fn missCount(): u64 { return _.misses; }
}

fn mixByte(h1: *u64, h2: *u64, b: u8) {
    h1.* = (h1.* ^ @as(u64, b)) *% 0x100000001b3;
    h2.* = (h2.* +% @as(u64, b) +% 0x9e3779b97f4a7c15) ^ (h1.* >> 17);
}

fn mixSlice(h1: *u64, h2: *u64, s: []const u8) {
    for (b of s) mixByte(h1, h2, b);
    mixByte(h1, h2, 0xff);
}

fn mixU64(h1: *u64, h2: *u64, v: u64) {
    let x = v;
    for (i of 0..8) {
        * = i;
        mixByte(h1, h2, @truncate(x & 0xff));
        x >>= 8;
    }
}

fn writeHex64(dst: []u8, val: u64) {
    const digits = "0123456789abcdef";
    let v = val;
    let i: usize = 16;
    while (i > 0) {
        i -= 1;
        const nib: usize = @intCast(v & 0xf);
        dst[i] = digits[nib];
        v >>= 4;
    }
}
