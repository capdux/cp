// POSIX permission formatting, symbolic mode parsing (u/g/o/a +|-|= r/w/x), umask calculation,
// and uid/gid/supplementary-group access evaluation for capability filesystems.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { AccessMode, FileType, Metadata, Permissions } from "./fs_types.cp";

/// Format a 10-character POSIX ls-style permission string (e.g. `"-rw-r--r--"` or `"drwxr-xr-x"`).
pub fn formatModeString(file_type: FileType, perms: Permissions): [10]u8 {
    let out: [10]u8 = ['-', '-', '-', '-', '-', '-', '-', '-', '-', '-'];
    out[0] = switch (file_type.kind) {
        .dir => 'd',
        .symlink => 'l',
        .block_device => 'b',
        .char_device => 'c',
        .fifo => 'p',
        .socket => 's',
        else => '-',
    };
    const m = perms.unixMode();
    if ((m & 0o400) != 0) out[1] = 'r';
    if ((m & 0o200) != 0) out[2] = 'w';
    if ((m & 0o100) != 0) out[3] = if ((m & 0o4000) != 0) 's' else 'x'
    else if ((m & 0o4000) != 0) out[3] = 'S';

    if ((m & 0o040) != 0) out[4] = 'r';
    if ((m & 0o020) != 0) out[5] = 'w';
    if ((m & 0o010) != 0) out[6] = if ((m & 0o2000) != 0) 's' else 'x'
    else if ((m & 0o2000) != 0) out[6] = 'S';

    if ((m & 0o004) != 0) out[7] = 'r';
    if ((m & 0o002) != 0) out[8] = 'w';
    if ((m & 0o001) != 0) out[9] = if ((m & 0o1000) != 0) 't' else 'x'
    else if ((m & 0o1000) != 0) out[9] = 'T';

    return out;
}

/// Apply a POSIX umask to a requested creation mode.
pub fn applyUmask(requested_mode: u32, umask: u32): u32 {
    return (requested_mode & 0o7777) & (~(umask & 0o777));
}

/// Apply a comma-separated symbolic chmod specification (e.g. `"u+x,go-w"` or `"a=r"`).
pub fn applySymbolicMode(current: Permissions, spec: []const u8): Permissions! {
    if (spec.len == 0) {
        return CapIoError.InvalidInput;
    }
    let mode: u32 = current.unixMode();
    let pos: usize = 0;

    while (pos < spec.len) {
        // Parse who mask: [ugoa]*
        let who_u = false;
        let who_g = false;
        let who_o = false;
        let saw_who = false;
        while (pos < spec.len) {
            const c = spec[pos];
            if (c == 'u') {
                who_u = true;
                saw_who = true;
                pos += 1;
            } else if (c == 'g') {
                who_g = true;
                saw_who = true;
                pos += 1;
            } else if (c == 'o') {
                who_o = true;
                saw_who = true;
                pos += 1;
            } else if (c == 'a') {
                who_u = true;
                who_g = true;
                who_o = true;
                saw_who = true;
                pos += 1;
            } else {
                break;
            }
        }
        if (!saw_who) {
            who_u = true;
            who_g = true;
            who_o = true;
        }
        if (pos >= spec.len) {
            return CapIoError.InvalidInput;
        }

        // Parse one or more op+perm clauses until ',' or end
        let saw_clause = false;
        while (pos < spec.len && spec[pos] != ',') {
            const op = spec[pos];
            if (op != '+' && op != '-' && op != '=') {
                return CapIoError.InvalidInput;
            }
            pos += 1;
            saw_clause = true;

            let perm_r = false;
            let perm_w = false;
            let perm_x = false;
            let perm_s = false;
            let perm_t = false;
            while (pos < spec.len && spec[pos] != ',' && spec[pos] != '+' && spec[pos] != '-' && spec[pos] != '=') {
                const pc = spec[pos];
                if (pc == 'r') perm_r = true
                else if (pc == 'w') perm_w = true
                else if (pc == 'x') perm_x = true
                else if (pc == 's') perm_s = true
                else if (pc == 't') perm_t = true
                else return CapIoError.InvalidInput;
                pos += 1;
            }

            let bits: u32 = 0;
            let clear_mask: u32 = 0;
            if (who_u) {
                clear_mask |= 0o4700;
                if (perm_r) bits |= 0o400;
                if (perm_w) bits |= 0o200;
                if (perm_x) bits |= 0o100;
                if (perm_s) bits |= 0o4000;
            }
            if (who_g) {
                clear_mask |= 0o2070;
                if (perm_r) bits |= 0o040;
                if (perm_w) bits |= 0o020;
                if (perm_x) bits |= 0o010;
                if (perm_s) bits |= 0o2000;
            }
            if (who_o) {
                clear_mask |= 0o1007;
                if (perm_r) bits |= 0o004;
                if (perm_w) bits |= 0o002;
                if (perm_x) bits |= 0o001;
                if (perm_t) bits |= 0o1000;
            }

            if (op == '+') {
                mode |= bits;
            } else if (op == '-') {
                mode &= (~bits);
            } else {
                mode = (mode & (~clear_mask)) | bits;
            }
        }
        if (!saw_clause) {
            return CapIoError.InvalidInput;
        }
        if (pos < spec.len && spec[pos] == ',') {
            pos += 1;
        }
    }

    return Permissions.fromMode(mode);
}

/// Caller identity used for POSIX discretionary access control evaluation.
pub struct CallerIdentity {
    uid: u32 = 1000;
    gid: u32 = 1000;
    supplementary_gids: []const u32 = &.{};

    pub static fn root(): CallerIdentity {
        return .{ .uid = 0, .gid = 0, .supplementary_gids = &.{} };
    }

    pub static fn user(uid: u32, gid: u32): CallerIdentity {
        return .{ .uid = uid, .gid = gid, .supplementary_gids = &.{} };
    }

    pub fn inGroup(target_gid: u32): bool {
        if (_.gid == target_gid) return true;
        let i: usize = 0;
        while (i < _.supplementary_gids.len) {
            if (_.supplementary_gids[i] == target_gid) return true;
            i += 1;
        }
        return false;
    }

    /// Evaluate whether this caller may access a file with `meta` under `req` mode.
    pub fn checkAccess(meta: Metadata, req: AccessMode): bool {
        const m = meta.perms().unixMode();
        if (_.uid == 0) {
            if (req.execute && !meta.isDir() && (m & 0o111) == 0) {
                return false;
            }
            return true;
        }
        const class_bits: u32 = if (_.uid == meta.uid)
            (m >> 6) & 0o7
        else if (_.inGroup(meta.gid))
            (m >> 3) & 0o7
        else
            m & 0o7;

        if (req.read && (class_bits & 4) == 0) return false;
        if (req.write && (class_bits & 2) == 0) return false;
        if (req.execute && (class_bits & 1) == 0) return false;
        return true;
    }
}
