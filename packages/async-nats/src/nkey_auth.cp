// NATS NKey Base32 / CRC16-CCITT validation and `.creds` JWT/Seed file parser
// Ported from crates.io/async-nats@0.53.0 src/{auth_utils,auth,crypto}.rs
const std = @import("std");
import { NatsErr } from "./errors.cp";

pub const NKEY_PREFIX_SEED: u8 = 18 << 3;     // 'S'
pub const NKEY_PREFIX_USER: u8 = 20 << 3;     // 'U'
pub const NKEY_PREFIX_ACCOUNT: u8 = 0 << 3;   // 'A'
pub const NKEY_PREFIX_SERVER: u8 = 13 << 3;   // 'N'
pub const NKEY_PREFIX_OPERATOR: u8 = 14 << 3; // 'O'

// CRC16-XMODEM / CCITT used by NATS NKeys
pub fn crc16Nkey(data: []const u8): u16 {
    let crc: u16 = 0;
    let i: usize = 0;
    while (i < data.len) {
        crc ^= (data[i] as u16) << 8;
        let bit: usize = 0;
        while (bit < 8) {
            if ((crc & 0x8000) != 0) {
                crc = (crc << 1) ^ 0x1021;
            } else {
                crc = crc << 1;
            }
            bit += 1;
        }
        i += 1;
    }
    return crc;
}

pub struct ParsedCredentials {
    pub jwt: []u8;
    pub nkey_seed: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.jwt);
        alloc.free(_.nkey_seed);
    }
}

// Parse standard NATS `.creds` file containing BEGIN NATS USER JWT and BEGIN USER NKEY SEED blocks
pub fn parseNatsCredentials(alloc: std.mem.Allocator, content: string): !ParsedCredentials {
    const jwt_begin = "-----BEGIN NATS USER JWT-----";
    const jwt_end = "------END NATS USER JWT------";
    const seed_begin = "-----BEGIN USER NKEY SEED-----";
    const seed_end = "------END USER NKEY SEED------";

    const j_start_idx = std.mem.indexOf(u8, content, jwt_begin) orelse return NatsErr.InvalidCredentials;
    const j_body_start = j_start_idx + jwt_begin.len;
    const j_end_idx = std.mem.indexOfPos(u8, content, j_body_start, jwt_end) orelse return NatsErr.InvalidCredentials;
    const jwt_trimmed = std.mem.trim(u8, content[j_body_start..j_end_idx], " \t\r\n");

    const s_start_idx = std.mem.indexOf(u8, content, seed_begin) orelse return NatsErr.InvalidCredentials;
    const s_body_start = s_start_idx + seed_begin.len;
    const s_end_idx = std.mem.indexOfPos(u8, content, s_body_start, seed_end) orelse return NatsErr.InvalidCredentials;
    const seed_trimmed = std.mem.trim(u8, content[s_body_start..s_end_idx], " \t\r\n");

    if (jwt_trimmed.len == 0 || seed_trimmed.len < 2 || seed_trimmed[0] != 'S') {
        return NatsErr.InvalidCredentials;
    }
    return ParsedCredentials{
        jwt: alloc.dupe(u8, jwt_trimmed)?,
        nkey_seed: alloc.dupe(u8, seed_trimmed)?,
    };
}

// Subject Transform rewriter (e.g., src="foo.*.*", dest="bar.$2.$1")
pub fn applySubjectTransform(
    alloc: std.mem.Allocator,
    src_pattern: string,
    dest_template: string,
    subject: string,
): !([]u8)? {
    let wildcards = std.ArrayListUnmanaged([]const u8).empty;
    defer wildcards.deinit(alloc);

    let p_it = std.mem.splitScalar(u8, src_pattern, '.');
    let s_it = std.mem.splitScalar(u8, subject, '.');
    while (true) {
        const pt_opt = p_it.next();
        const st_opt = s_it.next();
        if (pt_opt == null && st_opt == null) { break; }
        const pt = pt_opt orelse return null;
        const st = st_opt orelse return null;
        if (std.mem.eql(u8, pt, ">")) {
            // Capture remainder
            wildcards.append(alloc, st)?;
            break;
        } else if (std.mem.eql(u8, pt, "*")) {
            wildcards.append(alloc, st)?;
        } else if (!std.mem.eql(u8, pt, st)) {
            return null;
        }
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < dest_template.len) {
        if (dest_template[i] == '$' && i + 1 < dest_template.len && dest_template[i + 1] >= '1' && dest_template[i + 1] <= '9') {
            const idx = (dest_template[i + 1] - '1') as usize;
            if (idx < wildcards.items.len) {
                out.appendSlice(alloc, wildcards.items[idx])?;
            }
            i += 2;
        } else {
            out.append(alloc, dest_template[i])?;
            i += 1;
        }
    }
    const res = out.toOwnedSlice(alloc)?;
    return res;
}
