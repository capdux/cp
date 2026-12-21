// packages/nodemailer/src/dns_mx_helper.cp
// Email deliverability DNS record helpers: MX record priority sorting,
// RFC 7208 SPF record parser, RFC 7489 DMARC policy parser, and
// sender domain alignment checker.

import { trim } from "cap:ascii";

const std = @import("std");

pub const MxRecord = struct {
    priority: u16,
    exchange: []const u8,
};

/// Sort MX records in-place by ascending RFC 5321 preference priority.
pub fn sortMxRecords(records: []MxRecord) {
    if (records.len < 2) return;
    let i: usize = 1;
    while (i < records.len) {
        const key = records[i];
        let j = i;
        while (j > 0 and records[j - 1].priority > key.priority) {
            records[j] = records[j - 1];
            j -= 1;
        }
        records[j] = key;
        i += 1;
    }
}

pub const SpfQualifier = enum(u8) {
    pass = 0,      // +
    fail = 1,      // -
    softfail = 2,  // ~
    neutral = 3,   // ?
};

pub const SpfMechanism = struct {
    qualifier: SpfQualifier,
    kind: []u8,
    argument: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.kind); }
        unsafe { alloc.free(_.argument); }
    }
};

pub const ParsedSpfRecord = struct {
    version: []u8,
    mechanisms: std.ArrayList(SpfMechanism),
    all_qualifier: SpfQualifier? = null,
    redirect: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.version); }
        for (*m of _.mechanisms.items) m.deinit(alloc);
        _.mechanisms.deinit(alloc);
        if (r := _.redirect) unsafe { alloc.free(r); }
    }
};

pub fn parseSpfRecord(alloc: std.mem.Allocator, txt: []const u8): !ParsedSpfRecord {
    const cleaned = trim(txt);
    if (!std.mem.startsWith(u8, cleaned, "v=spf1")) return error.InvalidSpfRecord;

    let rec = ParsedSpfRecord{
        version: try unsafe { alloc.dupe(u8, "spf1") },
        mechanisms: .empty,
        all_qualifier: null,
        redirect: null,
    };
    errdefer rec.deinit(alloc);

    let it = std.mem.splitScalar(u8, cleaned, ' ');
    * = it.next(); // skip v=spf1
    while (tok_raw := it.next()) {
        const tok = trim(tok_raw);
        if (tok.len == 0) continue;

        if (std.mem.startsWith(u8, tok, "redirect=")) {
            if (old := rec.redirect) unsafe { alloc.free(old); }
            rec.redirect = try unsafe { alloc.dupe(u8, tok["redirect=".len..]) };
            continue;
        }

        let qual: SpfQualifier = .pass;
        let body = tok;
        if (tok[0] == '+') {
            qual = .pass;
            body = tok[1..];
        } else if (tok[0] == '-') {
            qual = .fail;
            body = tok[1..];
        } else if (tok[0] == '~') {
            qual = .softfail;
            body = tok[1..];
        } else if (tok[0] == '?') {
            qual = .neutral;
            body = tok[1..];
        }

        if (std.ascii.eqlIgnoreCase(body, "all")) {
            rec.all_qualifier = qual;
            continue;
        }

        let kind_slice = body;
        let arg_slice: []const u8 = "";
        if (col := std.mem.indexOfScalar(u8, body, ':')) {
            kind_slice = body[0..col];
            arg_slice = body[col + 1 ..];
        } else if (sl := std.mem.indexOfScalar(u8, body, '/')) {
            kind_slice = body[0..sl];
            arg_slice = body[sl..];
        }
        const dk = try unsafe { alloc.dupe(u8, kind_slice) };
        errdefer { unsafe { alloc.free(dk); } }
        const da = try unsafe { alloc.dupe(u8, arg_slice) };
        try rec.mechanisms.append(alloc, .{ qualifier: qual, kind: dk, argument: da });
    }
    return rec;
}

pub const DmarcPolicy = enum(u8) {
    none = 0,
    quarantine = 1,
    reject = 2,
};

pub const DmarcAlignment = enum(u8) {
    relaxed = 0,
    strict = 1,
};

pub const ParsedDmarcRecord = struct {
    version: []u8,
    policy: DmarcPolicy = .none,
    subdomain_policy: DmarcPolicy? = null,
    adkim: DmarcAlignment = .relaxed,
    aspf: DmarcAlignment = .relaxed,
    pct: u8 = 100,
    rua: ([]u8)? = null,
    ruf: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.version); }
        if (v := _.rua) unsafe { alloc.free(v); }
        if (v := _.ruf) unsafe { alloc.free(v); }
    }
};

pub fn parseDmarcRecord(alloc: std.mem.Allocator, txt: []const u8): !ParsedDmarcRecord {
    const cleaned = trim(txt);
    if (!std.mem.startsWith(u8, cleaned, "v=DMARC1")) return error.InvalidDmarcRecord;

    let rec = ParsedDmarcRecord{
        version: try unsafe { alloc.dupe(u8, "DMARC1") },
        policy: .none,
        subdomain_policy: null,
        adkim: .relaxed,
        aspf: .relaxed,
        pct: 100,
        rua: null,
        ruf: null,
    };
    errdefer rec.deinit(alloc);

    let it = std.mem.splitScalar(u8, cleaned, ';');
    while (tag_raw := it.next()) {
        const tag = trim(tag_raw);
        if (tag.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, tag, '=') orelse continue;
        const k = trim(tag[0..eq]);
        const v = trim(tag[eq + 1 ..]);

        if (std.mem.eql(u8, k, "p")) {
            rec.policy = parseDmarcPolicyVal(v);
        } else if (std.mem.eql(u8, k, "sp")) {
            rec.subdomain_policy = parseDmarcPolicyVal(v);
        } else if (std.mem.eql(u8, k, "adkim")) {
            rec.adkim = if (std.ascii.eqlIgnoreCase(v, "s")) .strict else .relaxed;
        } else if (std.mem.eql(u8, k, "aspf")) {
            rec.aspf = if (std.ascii.eqlIgnoreCase(v, "s")) .strict else .relaxed;
        } else if (std.mem.eql(u8, k, "pct")) {
            rec.pct = std.fmt.parseInt(u8, v, 10) catch 100;
        } else if (std.mem.eql(u8, k, "rua")) {
            if (old := rec.rua) unsafe { alloc.free(old); }
            rec.rua = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "ruf")) {
            if (old := rec.ruf) unsafe { alloc.free(old); }
            rec.ruf = try unsafe { alloc.dupe(u8, v) };
        }
    }
    return rec;
}

fn parseDmarcPolicyVal(v: []const u8): DmarcPolicy {
    if (std.ascii.eqlIgnoreCase(v, "reject")) return .reject;
    if (std.ascii.eqlIgnoreCase(v, "quarantine")) return .quarantine;
    return .none;
}

/// Check DMARC domain alignment between header-from domain and DKIM/SPF domain.
pub fn domainsAligned(from_domain: []const u8, auth_domain: []const u8, mode: DmarcAlignment): bool {
    if (std.ascii.eqlIgnoreCase(from_domain, auth_domain)) return true;
    if (mode == .strict) return false;
    // Relaxed alignment: one is a subdomain of the other's organizational domain
    if (from_domain.len > auth_domain.len) {
        const diff = from_domain.len - auth_domain.len;
        if (from_domain[diff - 1] == '.' and std.ascii.eqlIgnoreCase(from_domain[diff..], auth_domain)) {
            return true;
        }
    } else if (auth_domain.len > from_domain.len) {
        const diff = auth_domain.len - from_domain.len;
        if (auth_domain[diff - 1] == '.' and std.ascii.eqlIgnoreCase(auth_domain[diff..], from_domain)) {
            return true;
        }
    }
    return false;
}
