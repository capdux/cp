// POSIX /etc/resolv.conf parser (nameserver, search, domain, options ndots/timeout/attempts).

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { Ipv4Addr, SocketAddr } from "./runtime.cp";

pub struct ResolvConf {
    nameservers: ManagedVec<SocketAddr> = ManagedVec<SocketAddr>.init(std.heap.page_allocator),
    search_domains: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    ndots: u8 = 1,
    timeout_secs: u32 = 5,
    attempts: u32 = 2,
    use_edns0: bool = false,
    use_tcp: bool = false,

    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): ResolvConf! {
        let rc = ResolvConf{
            nameservers: ManagedVec<SocketAddr>.init(alloc),
            search_domains: ManagedVec<[]u8>.init(alloc),
        };
        errdefer rc.deinit(alloc);

        let pos: usize = 0;
        while (pos < content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n') : (end += 1) {}
            const line = std.mem.trim(u8, content[pos..end], " \t\r");
            pos = if (end < content.len) end + 1 else content.len;
            if (line.len == 0 || line[0] == '#' || line[0] == ';') continue;

            if (startsWith(line, "nameserver ")) {
                const ip_s = std.mem.trim(u8, line[11..], " \t");
                if (ip := Ipv4Addr.parse(ip_s) catch null) {
                    rc.nameservers.push(SocketAddr.initV4(ip, 53))?;
                }
            } else if (startsWith(line, "search ") || startsWith(line, "domain ")) {
                const rest = std.mem.trim(u8, line[7..], " \t");
                let p: usize = 0;
                while (p < rest.len) {
                    while (p < rest.len && (rest[p] == ' ' || rest[p] == '\t')) : (p += 1) {}
                    if (p >= rest.len) break;
                    const s = p;
                    while (p < rest.len && rest[p] != ' ' && rest[p] != '\t') : (p += 1) {}
                    rc.search_domains.push(unsafe { alloc.dupe(u8, rest[s..p]) }?)?;
                }
            } else if (startsWith(line, "options ")) {
                const rest = std.mem.trim(u8, line[8..], " \t");
                let p: usize = 0;
                while (p < rest.len) {
                    while (p < rest.len && (rest[p] == ' ' || rest[p] == '\t')) : (p += 1) {}
                    if (p >= rest.len) break;
                    const s = p;
                    while (p < rest.len && rest[p] != ' ' && rest[p] != '\t') : (p += 1) {}
                    const tok = rest[s..p];
                    if (startsWith(tok, "ndots:")) {
                        rc.ndots = std.fmt.parseInt(u8, tok[6..], 10) catch rc.ndots;
                    } else if (startsWith(tok, "timeout:")) {
                        rc.timeout_secs = std.fmt.parseInt(u32, tok[8..], 10) catch rc.timeout_secs;
                    } else if (startsWith(tok, "attempts:")) {
                        rc.attempts = std.fmt.parseInt(u32, tok[9..], 10) catch rc.attempts;
                    } else if (strEq(tok, "edns0")) {
                        rc.use_edns0 = true;
                    } else if (strEq(tok, "use-vc")) {
                        rc.use_tcp = true;
                    }
                }
            }
        }
        return rc;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nameservers.deinit();
        for (d of _.search_domains.items) unsafe { alloc.free(d); }
        _.search_domains.deinit();
    }

    pub fn nameserverCount(): usize { return _.nameservers.items.len; }
    pub fn searchDomainCount(): usize { return _.search_domains.items.len; }
}
