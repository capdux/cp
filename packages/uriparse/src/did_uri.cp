// W3C Decentralized Identifier (DID) Core 1.0 URI parser and validator.
// Syntax: `did:<method-name>:<method-specific-id>[/path][?query][#fragment]`.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isHexDigit, validatePercentEncodedSlice } from "./utility.cp";

pub error DidError {
    NotDidScheme,
    MissingMethod,
    InvalidMethod,
    MissingMethodSpecificId,
    InvalidMethodSpecificId,
    InvalidPath,
    InvalidQuery,
    InvalidFragment,
    OutOfMemory,
}

/// Validates W3C DID method-name (`1*( %x61-7A / DIGIT )` — lowercase ASCII letters and digits only).
pub fn isValidDidMethod(method: []const u8): bool {
    if (method.len == 0) return false;
    for (i of 0..method.len) {
        const b = method[i];
        if (!((b >= 'a' && b <= 'z') || (b >= '0' && b <= '9'))) return false;
    }
    return true;
}

/// Validates W3C DID method-specific-id (`*( *idchar ":" ) 1*idchar`).
pub fn isValidDidId(id: []const u8): bool {
    if (id.len == 0) return false;
    if (id[id.len - 1] == ':') return false;
    let i: usize = 0;
    while (i < id.len) {
        const b = id[i];
        if (b == '%') {
            if (i + 2 >= id.len || !isHexDigit(id[i + 1]) || !isHexDigit(id[i + 2])) return false;
            i += 3;
            continue;
        }
        const ok = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
            (b >= '0' && b <= '9') || b == '.' || b == '-' || b == '_' || b == ':';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Parsed W3C Decentralized Identifier URI (`did:method:id[/path][?query][#fragment]`).
pub struct DidUri {
    pub alloc: std.mem.Allocator,
    pub method: []u8,
    pub id: []u8,
    pub path: ([]u8)?,
    pub query: ([]u8)?,
    pub fragment: ([]u8)?,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !DidUri {
        if (input.len < 6 || !std.mem.eql(u8, input[0..4], "did:")) {
            return DidError.NotDidScheme;
        }
        let rest = input[4..];

        // Extract #fragment
        let frag_opt: ([]u8)? = null;
        errdefer if (frag_opt != null) unsafe { alloc.free(frag_opt.?); }
        if (hash := std.mem.indexOfScalar(u8, rest, '#')) {
            const fs = rest[hash + 1 ..];
            let norm = true;
            if (!validatePercentEncodedSlice(fs, true, true, true, true, true, &norm)) {
                return DidError.InvalidFragment;
            }
            frag_opt = try unsafe { alloc.dupe(u8, fs) };
            rest = rest[0..hash];
        }

        // Extract ?query
        let query_opt: ([]u8)? = null;
        errdefer if (query_opt != null) unsafe { alloc.free(query_opt.?); }
        if (q := std.mem.indexOfScalar(u8, rest, '?')) {
            const qs = rest[q + 1 ..];
            let norm = true;
            if (!validatePercentEncodedSlice(qs, true, true, true, true, true, &norm)) {
                return DidError.InvalidQuery;
            }
            query_opt = try unsafe { alloc.dupe(u8, qs) };
            rest = rest[0..q];
        }

        // Extract /path
        let path_opt: ([]u8)? = null;
        errdefer if (path_opt != null) unsafe { alloc.free(path_opt.?); }
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            const ps = rest[slash..];
            let norm = true;
            if (!validatePercentEncodedSlice(ps, true, true, true, true, false, &norm)) {
                return DidError.InvalidPath;
            }
            path_opt = try unsafe { alloc.dupe(u8, ps) };
            rest = rest[0..slash];
        }

        const colon = std.mem.indexOfScalar(u8, rest, ':') orelse return DidError.MissingMethod;
        const m_slice = rest[0..colon];
        const id_slice = rest[colon + 1 ..];
        if (!isValidDidMethod(m_slice)) return DidError.InvalidMethod;
        if (id_slice.len == 0) return DidError.MissingMethodSpecificId;
        if (!isValidDidId(id_slice)) return DidError.InvalidMethodSpecificId;

        const m_owned = try unsafe { alloc.dupe(u8, m_slice) };
        errdefer { unsafe { alloc.free(m_owned); } }
        const id_owned = try unsafe { alloc.dupe(u8, id_slice) };
        errdefer { unsafe { alloc.free(id_owned); } }

        return DidUri {
            alloc: alloc,
            method: m_owned,
            id: id_owned,
            path: path_opt,
            query: query_opt,
            fragment: frag_opt,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); }
        unsafe { _.alloc.free(_.id); }
        if (p := _.path) unsafe { _.alloc.free(p); }
        if (q := _.query) unsafe { _.alloc.free(q); }
        if (f := _.fragment) unsafe { _.alloc.free(f); }
    }

    /// Returns the bare DID without path, query, or fragment (`did:<method>:<id>`).
    pub fn bareDid(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("did:");
        try out.appendSlice(_.method);
        try out.appendByte(':');
        try out.appendSlice(_.id);
        return try out.toOwnedSlice();
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("did:");
        try out.appendSlice(_.method);
        try out.appendByte(':');
        try out.appendSlice(_.id);
        if (p := _.path) try out.appendSlice(p);
        if (q := _.query) {
            try out.appendByte('?');
            try out.appendSlice(q);
        }
        if (f := _.fragment) {
            try out.appendByte('#');
            try out.appendSlice(f);
        }
        return try out.toOwnedSlice();
    }

    pub fn eql(other: *const DidUri): bool {
        if (!std.mem.eql(u8, _.method, other.method)) return false;
        if (!std.mem.eql(u8, _.id, other.id)) return false;
        if ((_.path == null) != (other.path == null)) return false;
        if (p := _.path) {
            if (!std.mem.eql(u8, p, other.path.?)) return false;
        }
        if ((_.query == null) != (other.query == null)) return false;
        if (q := _.query) {
            if (!std.mem.eql(u8, q, other.query.?)) return false;
        }
        if ((_.fragment == null) != (other.fragment == null)) return false;
        if (f := _.fragment) {
            if (!std.mem.eql(u8, f, other.fragment.?)) return false;
        }
        return true;
    }
}
