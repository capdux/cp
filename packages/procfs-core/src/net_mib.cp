// Typed SNMP/SNMP6 MIBs, ARP/Route/Unix bitflags, and TcpRtoAlgorithm.
// Mirrors crates.io/procfs-core/src/net.rs typed MIB structures.

const std = @import("std");
import { LineIter, SplitWhitespace, trimAscii, splitOnce, parseI64, parseU64 } from "./error.cp";
import { IpForwarding } from "./net.cp";

/// TCP retransmission timeout algorithm (`TcpRtoAlgorithm` in RFC 1213).
pub enum TcpRtoAlgorithm: u8 {
    other = 1,
    constant = 2,
    rsre = 3,
    vanj = 4,
    rfc2988 = 5,
    unknown = 0,

    pub static fn fromI64(v: i64): TcpRtoAlgorithm {
        return switch (v) {
            1 => TcpRtoAlgorithm.other,
            2 => TcpRtoAlgorithm.constant,
            3 => TcpRtoAlgorithm.rsre,
            4 => TcpRtoAlgorithm.vanj,
            5 => TcpRtoAlgorithm.rfc2988,
            else => TcpRtoAlgorithm.unknown,
        };
    }
}

/// ARP entry flags bitmask (`ATF_*` from Linux `if_arp.h`).
pub struct ArpFlags {
    bits: u32,

    pub const COMPLETE: u32 = 0x02;
    pub const PERMANENT: u32 = 0x04;
    pub const PUBLISH: u32 = 0x08;
    pub const USE_TRAILERS: u32 = 0x10;
    pub const NETMASK: u32 = 0x20;
    pub const DONT_PUBLISH: u32 = 0x40;

    pub static fn fromBits(raw: u32): ArpFlags {
        return ArpFlags { bits: raw };
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn isComplete(): bool { return _.contains(ArpFlags.COMPLETE); }
    pub fn isPermanent(): bool { return _.contains(ArpFlags.PERMANENT); }
}

/// Kernel routing table flags bitmask (`RTF_*` from Linux `route.h`).
pub struct RouteFlags {
    bits: u32,

    pub const UP: u32 = 0x0001;
    pub const GATEWAY: u32 = 0x0002;
    pub const HOST: u32 = 0x0004;
    pub const REINSTATE: u32 = 0x0008;
    pub const DYNAMIC: u32 = 0x0010;
    pub const MODIFIED: u32 = 0x0020;
    pub const MTU: u32 = 0x0040;
    pub const WINDOW: u32 = 0x0080;
    pub const IRTT: u32 = 0x0100;
    pub const REJECT: u32 = 0x0200;

    pub static fn fromBits(raw: u32): RouteFlags {
        return RouteFlags { bits: raw };
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn isUp(): bool { return _.contains(RouteFlags.UP); }
    pub fn isGateway(): bool { return _.contains(RouteFlags.GATEWAY); }
    pub fn isHost(): bool { return _.contains(RouteFlags.HOST); }
}

/// UNIX socket type constants (`SOCK_*`).
pub enum UnixSocketType: u16 {
    stream = 1,
    dgram = 2,
    raw = 3,
    rdm = 4,
    seqpacket = 5,
    dccp = 6,
    packet = 10,
    unknown = 0,

    pub static fn fromU16(v: u16): UnixSocketType {
        return switch (v) {
            1 => UnixSocketType.stream,
            2 => UnixSocketType.dgram,
            3 => UnixSocketType.raw,
            4 => UnixSocketType.rdm,
            5 => UnixSocketType.seqpacket,
            6 => UnixSocketType.dccp,
            10 => UnixSocketType.packet,
            else => UnixSocketType.unknown,
        };
    }
}

/// Strongly-typed IPv4 SNMP MIB statistics parsed from `/proc/net/snmp`.
pub struct SnmpMib {
    // Ip group
    ip_forwarding: IpForwarding,
    ip_default_ttl: u64,
    ip_in_receives: u64,
    ip_in_hdr_errors: u64,
    ip_in_addr_errors: u64,
    ip_forw_datagrams: u64,
    ip_in_unknown_protos: u64,
    ip_in_discards: u64,
    ip_in_delivers: u64,
    ip_out_requests: u64,
    ip_out_discards: u64,
    ip_out_no_routes: u64,
    ip_reasm_timeout: u64,
    ip_reasm_reqds: u64,
    ip_reasm_oks: u64,
    ip_reasm_fails: u64,
    ip_frag_oks: u64,
    ip_frag_fails: u64,
    ip_frag_creates: u64,
    // Icmp group
    icmp_in_msgs: u64,
    icmp_in_errors: u64,
    icmp_in_csum_errors: u64,
    icmp_in_dest_unreachs: u64,
    icmp_in_time_excds: u64,
    icmp_in_parm_probs: u64,
    icmp_in_src_quenchs: u64,
    icmp_in_redirects: u64,
    icmp_in_echos: u64,
    icmp_in_echo_reps: u64,
    icmp_in_timestamps: u64,
    icmp_in_timestamp_reps: u64,
    icmp_in_addr_masks: u64,
    icmp_in_addr_mask_reps: u64,
    icmp_out_msgs: u64,
    icmp_out_errors: u64,
    icmp_out_dest_unreachs: u64,
    icmp_out_time_excds: u64,
    icmp_out_parm_probs: u64,
    icmp_out_src_quenchs: u64,
    icmp_out_redirects: u64,
    icmp_out_echos: u64,
    icmp_out_echo_reps: u64,
    icmp_out_timestamps: u64,
    icmp_out_timestamp_reps: u64,
    icmp_out_addr_masks: u64,
    icmp_out_addr_mask_reps: u64,
    // Tcp group
    tcp_rto_algorithm: TcpRtoAlgorithm,
    tcp_rto_min: u64,
    tcp_rto_max: u64,
    tcp_max_conn: i64,
    tcp_active_opens: u64,
    tcp_passive_opens: u64,
    tcp_attempt_fails: u64,
    tcp_estab_resets: u64,
    tcp_curr_estab: u64,
    tcp_in_segs: u64,
    tcp_out_segs: u64,
    tcp_retrans_segs: u64,
    tcp_in_errs: u64,
    tcp_out_rsts: u64,
    tcp_in_csum_errors: u64,
    // Udp group
    udp_in_datagrams: u64,
    udp_no_ports: u64,
    udp_in_errors: u64,
    udp_out_datagrams: u64,
    udp_rcvbuf_errors: u64,
    udp_sndbuf_errors: u64,
    udp_in_csum_errors: u64,
    udp_ignored_multi: u64,

    pub static fn zeroed(): SnmpMib {
        return SnmpMib {
            ip_forwarding: IpForwarding.unknown,
            ip_default_ttl: 0, ip_in_receives: 0, ip_in_hdr_errors: 0, ip_in_addr_errors: 0,
            ip_forw_datagrams: 0, ip_in_unknown_protos: 0, ip_in_discards: 0, ip_in_delivers: 0,
            ip_out_requests: 0, ip_out_discards: 0, ip_out_no_routes: 0, ip_reasm_timeout: 0,
            ip_reasm_reqds: 0, ip_reasm_oks: 0, ip_reasm_fails: 0, ip_frag_oks: 0,
            ip_frag_fails: 0, ip_frag_creates: 0,
            icmp_in_msgs: 0, icmp_in_errors: 0, icmp_in_csum_errors: 0, icmp_in_dest_unreachs: 0,
            icmp_in_time_excds: 0, icmp_in_parm_probs: 0, icmp_in_src_quenchs: 0, icmp_in_redirects: 0,
            icmp_in_echos: 0, icmp_in_echo_reps: 0, icmp_in_timestamps: 0, icmp_in_timestamp_reps: 0,
            icmp_in_addr_masks: 0, icmp_in_addr_mask_reps: 0, icmp_out_msgs: 0, icmp_out_errors: 0,
            icmp_out_dest_unreachs: 0, icmp_out_time_excds: 0, icmp_out_parm_probs: 0,
            icmp_out_src_quenchs: 0, icmp_out_redirects: 0, icmp_out_echos: 0, icmp_out_echo_reps: 0,
            icmp_out_timestamps: 0, icmp_out_timestamp_reps: 0, icmp_out_addr_masks: 0,
            icmp_out_addr_mask_reps: 0,
            tcp_rto_algorithm: TcpRtoAlgorithm.unknown,
            tcp_rto_min: 0, tcp_rto_max: 0, tcp_max_conn: -1, tcp_active_opens: 0,
            tcp_passive_opens: 0, tcp_attempt_fails: 0, tcp_estab_resets: 0, tcp_curr_estab: 0,
            tcp_in_segs: 0, tcp_out_segs: 0, tcp_retrans_segs: 0, tcp_in_errs: 0,
            tcp_out_rsts: 0, tcp_in_csum_errors: 0,
            udp_in_datagrams: 0, udp_no_ports: 0, udp_in_errors: 0, udp_out_datagrams: 0,
            udp_rcvbuf_errors: 0, udp_sndbuf_errors: 0, udp_in_csum_errors: 0, udp_ignored_multi: 0,
        };
    }

    pub static fn parse(data: []const u8): !SnmpMib {
        let m = SnmpMib.zeroed();
        let lines = LineIter.init(data);
        while (hdr_line := lines.next()) {
            const val_line = lines.next() orelse break;
            const h_pair = splitOnce(trimAscii(hdr_line), ':') orelse continue;
            const v_pair = splitOnce(trimAscii(val_line), ':') orelse continue;
            const grp = trimAscii(h_pair.left);

            let h_sp = SplitWhitespace.init(h_pair.right);
            let v_sp = SplitWhitespace.init(v_pair.right);
            while (k := h_sp.next()) {
                const v_s = v_sp.next() orelse break;
                const iv = parseI64(v_s) catch 0;
                const uv: u64 = if (iv >= 0) @intCast(iv) else 0;
                if (std.mem.eql(u8, grp, "Ip")) {
                    m.applyIp(k, uv);
                }
            if (std.mem.eql(u8, grp, "Icmp")) {
                    m.applyIcmp(k, uv);
                }
            if (std.mem.eql(u8, grp, "Tcp")) {
                    m.applyTcp(k, iv, uv);
                }
            if (std.mem.eql(u8, grp, "Udp")) {
                    m.applyUdp(k, uv);
                }
            }
        }
        return m;
    }

    fn applyIp(*_, k: []const u8, uv: u64) {
        if (std.mem.eql(u8, k, "Forwarding")) {
            _.ip_forwarding = if (uv == 1) IpForwarding.forwarding else if (uv == 2) IpForwarding.not_forwarding else IpForwarding.unknown;
        }
            if (std.mem.eql(u8, k, "DefaultTTL")) { _.ip_default_ttl = uv; }
            if (std.mem.eql(u8, k, "InReceives")) { _.ip_in_receives = uv; }
            if (std.mem.eql(u8, k, "InHdrErrors")) { _.ip_in_hdr_errors = uv; }
            if (std.mem.eql(u8, k, "InAddrErrors")) { _.ip_in_addr_errors = uv; }
            if (std.mem.eql(u8, k, "ForwDatagrams")) { _.ip_forw_datagrams = uv; }
            if (std.mem.eql(u8, k, "InUnknownProtos")) { _.ip_in_unknown_protos = uv; }
            if (std.mem.eql(u8, k, "InDiscards")) { _.ip_in_discards = uv; }
            if (std.mem.eql(u8, k, "InDelivers")) { _.ip_in_delivers = uv; }
            if (std.mem.eql(u8, k, "OutRequests")) { _.ip_out_requests = uv; }
            if (std.mem.eql(u8, k, "OutDiscards")) { _.ip_out_discards = uv; }
            if (std.mem.eql(u8, k, "OutNoRoutes")) { _.ip_out_no_routes = uv; }
            if (std.mem.eql(u8, k, "ReasmTimeout")) { _.ip_reasm_timeout = uv; }
            if (std.mem.eql(u8, k, "ReasmReqds")) { _.ip_reasm_reqds = uv; }
            if (std.mem.eql(u8, k, "ReasmOKs")) { _.ip_reasm_oks = uv; }
            if (std.mem.eql(u8, k, "ReasmFails")) { _.ip_reasm_fails = uv; }
            if (std.mem.eql(u8, k, "FragOKs")) { _.ip_frag_oks = uv; }
            if (std.mem.eql(u8, k, "FragFails")) { _.ip_frag_fails = uv; }
            if (std.mem.eql(u8, k, "FragCreates")) { _.ip_frag_creates = uv; }
    }

    fn applyIcmp(*_, k: []const u8, uv: u64) {
        if (std.mem.eql(u8, k, "InMsgs")) { _.icmp_in_msgs = uv; }
            if (std.mem.eql(u8, k, "InErrors")) { _.icmp_in_errors = uv; }
            if (std.mem.eql(u8, k, "InCsumErrors")) { _.icmp_in_csum_errors = uv; }
            if (std.mem.eql(u8, k, "InDestUnreachs")) { _.icmp_in_dest_unreachs = uv; }
            if (std.mem.eql(u8, k, "InTimeExcds")) { _.icmp_in_time_excds = uv; }
            if (std.mem.eql(u8, k, "InParmProbs")) { _.icmp_in_parm_probs = uv; }
            if (std.mem.eql(u8, k, "InSrcQuenchs")) { _.icmp_in_src_quenchs = uv; }
            if (std.mem.eql(u8, k, "InRedirects")) { _.icmp_in_redirects = uv; }
            if (std.mem.eql(u8, k, "InEchos")) { _.icmp_in_echos = uv; }
            if (std.mem.eql(u8, k, "InEchoReps")) { _.icmp_in_echo_reps = uv; }
            if (std.mem.eql(u8, k, "InTimestamps")) { _.icmp_in_timestamps = uv; }
            if (std.mem.eql(u8, k, "InTimestampReps")) { _.icmp_in_timestamp_reps = uv; }
            if (std.mem.eql(u8, k, "InAddrMasks")) { _.icmp_in_addr_masks = uv; }
            if (std.mem.eql(u8, k, "InAddrMaskReps")) { _.icmp_in_addr_mask_reps = uv; }
            if (std.mem.eql(u8, k, "OutMsgs")) { _.icmp_out_msgs = uv; }
            if (std.mem.eql(u8, k, "OutErrors")) { _.icmp_out_errors = uv; }
            if (std.mem.eql(u8, k, "OutDestUnreachs")) { _.icmp_out_dest_unreachs = uv; }
            if (std.mem.eql(u8, k, "OutTimeExcds")) { _.icmp_out_time_excds = uv; }
            if (std.mem.eql(u8, k, "OutParmProbs")) { _.icmp_out_parm_probs = uv; }
            if (std.mem.eql(u8, k, "OutSrcQuenchs")) { _.icmp_out_src_quenchs = uv; }
            if (std.mem.eql(u8, k, "OutRedirects")) { _.icmp_out_redirects = uv; }
            if (std.mem.eql(u8, k, "OutEchos")) { _.icmp_out_echos = uv; }
            if (std.mem.eql(u8, k, "OutEchoReps")) { _.icmp_out_echo_reps = uv; }
            if (std.mem.eql(u8, k, "OutTimestamps")) { _.icmp_out_timestamps = uv; }
            if (std.mem.eql(u8, k, "OutTimestampReps")) { _.icmp_out_timestamp_reps = uv; }
            if (std.mem.eql(u8, k, "OutAddrMasks")) { _.icmp_out_addr_masks = uv; }
            if (std.mem.eql(u8, k, "OutAddrMaskReps")) { _.icmp_out_addr_mask_reps = uv; }
    }

    fn applyTcp(*_, k: []const u8, iv: i64, uv: u64) {
        if (std.mem.eql(u8, k, "RtoAlgorithm")) { _.tcp_rto_algorithm = TcpRtoAlgorithm.fromI64(iv); }
            if (std.mem.eql(u8, k, "RtoMin")) { _.tcp_rto_min = uv; }
            if (std.mem.eql(u8, k, "RtoMax")) { _.tcp_rto_max = uv; }
            if (std.mem.eql(u8, k, "MaxConn")) { _.tcp_max_conn = iv; }
            if (std.mem.eql(u8, k, "ActiveOpens")) { _.tcp_active_opens = uv; }
            if (std.mem.eql(u8, k, "PassiveOpens")) { _.tcp_passive_opens = uv; }
            if (std.mem.eql(u8, k, "AttemptFails")) { _.tcp_attempt_fails = uv; }
            if (std.mem.eql(u8, k, "EstabResets")) { _.tcp_estab_resets = uv; }
            if (std.mem.eql(u8, k, "CurrEstab")) { _.tcp_curr_estab = uv; }
            if (std.mem.eql(u8, k, "InSegs")) { _.tcp_in_segs = uv; }
            if (std.mem.eql(u8, k, "OutSegs")) { _.tcp_out_segs = uv; }
            if (std.mem.eql(u8, k, "RetransSegs")) { _.tcp_retrans_segs = uv; }
            if (std.mem.eql(u8, k, "InErrs")) { _.tcp_in_errs = uv; }
            if (std.mem.eql(u8, k, "OutRsts")) { _.tcp_out_rsts = uv; }
            if (std.mem.eql(u8, k, "InCsumErrors")) { _.tcp_in_csum_errors = uv; }
    }

    fn applyUdp(*_, k: []const u8, uv: u64) {
        if (std.mem.eql(u8, k, "InDatagrams")) { _.udp_in_datagrams = uv; }
            if (std.mem.eql(u8, k, "NoPorts")) { _.udp_no_ports = uv; }
            if (std.mem.eql(u8, k, "InErrors")) { _.udp_in_errors = uv; }
            if (std.mem.eql(u8, k, "OutDatagrams")) { _.udp_out_datagrams = uv; }
            if (std.mem.eql(u8, k, "RcvbufErrors")) { _.udp_rcvbuf_errors = uv; }
            if (std.mem.eql(u8, k, "SndbufErrors")) { _.udp_sndbuf_errors = uv; }
            if (std.mem.eql(u8, k, "InCsumErrors")) { _.udp_in_csum_errors = uv; }
            if (std.mem.eql(u8, k, "IgnoredMulti")) { _.udp_ignored_multi = uv; }
    }
}

/// Strongly-typed IPv6 SNMP6 MIB statistics parsed from `/proc/net/snmp6`.
pub struct Snmp6Mib {
    ip6_in_receives: u64,
    ip6_in_hdr_errors: u64,
    ip6_in_too_big_errors: u64,
    ip6_in_no_routes: u64,
    ip6_in_addr_errors: u64,
    ip6_in_unknown_protos: u64,
    ip6_in_truncated_pkts: u64,
    ip6_in_discards: u64,
    ip6_in_delivers: u64,
    ip6_out_forw_datagrams: u64,
    ip6_out_requests: u64,
    ip6_out_discards: u64,
    ip6_out_no_routes: u64,
    ip6_reasm_timeout: u64,
    ip6_reasm_reqds: u64,
    ip6_reasm_oks: u64,
    ip6_reasm_fails: u64,
    ip6_frag_oks: u64,
    ip6_frag_fails: u64,
    ip6_frag_creates: u64,
    ip6_in_mcast_pkts: u64,
    ip6_out_mcast_pkts: u64,
    ip6_in_octets: u64,
    ip6_out_octets: u64,
    ip6_in_mcast_octets: u64,
    ip6_out_mcast_octets: u64,
    ip6_in_bcast_octets: u64,
    ip6_out_bcast_octets: u64,
    icmp6_in_msgs: u64,
    icmp6_in_errors: u64,
    icmp6_out_msgs: u64,
    icmp6_out_errors: u64,
    icmp6_in_csum_errors: u64,
    udp6_in_datagrams: u64,
    udp6_no_ports: u64,
    udp6_in_errors: u64,
    udp6_out_datagrams: u64,
    udp6_rcvbuf_errors: u64,
    udp6_sndbuf_errors: u64,
    udp6_in_csum_errors: u64,
    udp6_ignored_multi: u64,

    pub static fn zeroed(): Snmp6Mib {
        return Snmp6Mib {
            ip6_in_receives: 0, ip6_in_hdr_errors: 0, ip6_in_too_big_errors: 0,
            ip6_in_no_routes: 0, ip6_in_addr_errors: 0, ip6_in_unknown_protos: 0,
            ip6_in_truncated_pkts: 0, ip6_in_discards: 0, ip6_in_delivers: 0,
            ip6_out_forw_datagrams: 0, ip6_out_requests: 0, ip6_out_discards: 0,
            ip6_out_no_routes: 0, ip6_reasm_timeout: 0, ip6_reasm_reqds: 0,
            ip6_reasm_oks: 0, ip6_reasm_fails: 0, ip6_frag_oks: 0,
            ip6_frag_fails: 0, ip6_frag_creates: 0, ip6_in_mcast_pkts: 0,
            ip6_out_mcast_pkts: 0, ip6_in_octets: 0, ip6_out_octets: 0,
            ip6_in_mcast_octets: 0, ip6_out_mcast_octets: 0, ip6_in_bcast_octets: 0,
            ip6_out_bcast_octets: 0, icmp6_in_msgs: 0, icmp6_in_errors: 0,
            icmp6_out_msgs: 0, icmp6_out_errors: 0, icmp6_in_csum_errors: 0,
            udp6_in_datagrams: 0, udp6_no_ports: 0, udp6_in_errors: 0,
            udp6_out_datagrams: 0, udp6_rcvbuf_errors: 0, udp6_sndbuf_errors: 0,
            udp6_in_csum_errors: 0, udp6_ignored_multi: 0,
        };
    }

    pub static fn parse(data: []const u8): !Snmp6Mib {
        let m = Snmp6Mib.zeroed();
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            let sp = SplitWhitespace.init(line);
            const k = sp.next() orelse continue;
            const v_s = sp.next() orelse continue;
            const v = parseU64(v_s) catch 0;
            if (std.mem.eql(u8, k, "Ip6InReceives")) { m.ip6_in_receives = v; }
            if (std.mem.eql(u8, k, "Ip6InHdrErrors")) { m.ip6_in_hdr_errors = v; }
            if (std.mem.eql(u8, k, "Ip6InTooBigErrors")) { m.ip6_in_too_big_errors = v; }
            if (std.mem.eql(u8, k, "Ip6InNoRoutes")) { m.ip6_in_no_routes = v; }
            if (std.mem.eql(u8, k, "Ip6InAddrErrors")) { m.ip6_in_addr_errors = v; }
            if (std.mem.eql(u8, k, "Ip6InUnknownProtos")) { m.ip6_in_unknown_protos = v; }
            if (std.mem.eql(u8, k, "Ip6InTruncatedPkts")) { m.ip6_in_truncated_pkts = v; }
            if (std.mem.eql(u8, k, "Ip6InDiscards")) { m.ip6_in_discards = v; }
            if (std.mem.eql(u8, k, "Ip6InDelivers")) { m.ip6_in_delivers = v; }
            if (std.mem.eql(u8, k, "Ip6OutForwDatagrams")) { m.ip6_out_forw_datagrams = v; }
            if (std.mem.eql(u8, k, "Ip6OutRequests")) { m.ip6_out_requests = v; }
            if (std.mem.eql(u8, k, "Ip6OutDiscards")) { m.ip6_out_discards = v; }
            if (std.mem.eql(u8, k, "Ip6OutNoRoutes")) { m.ip6_out_no_routes = v; }
            if (std.mem.eql(u8, k, "Ip6ReasmTimeout")) { m.ip6_reasm_timeout = v; }
            if (std.mem.eql(u8, k, "Ip6ReasmReqds")) { m.ip6_reasm_reqds = v; }
            if (std.mem.eql(u8, k, "Ip6ReasmOKs")) { m.ip6_reasm_oks = v; }
            if (std.mem.eql(u8, k, "Ip6ReasmFails")) { m.ip6_reasm_fails = v; }
            if (std.mem.eql(u8, k, "Ip6FragOKs")) { m.ip6_frag_oks = v; }
            if (std.mem.eql(u8, k, "Ip6FragFails")) { m.ip6_frag_fails = v; }
            if (std.mem.eql(u8, k, "Ip6FragCreates")) { m.ip6_frag_creates = v; }
            if (std.mem.eql(u8, k, "Ip6InMcastPkts")) { m.ip6_in_mcast_pkts = v; }
            if (std.mem.eql(u8, k, "Ip6OutMcastPkts")) { m.ip6_out_mcast_pkts = v; }
            if (std.mem.eql(u8, k, "Ip6InOctets")) { m.ip6_in_octets = v; }
            if (std.mem.eql(u8, k, "Ip6OutOctets")) { m.ip6_out_octets = v; }
            if (std.mem.eql(u8, k, "Ip6InMcastOctets")) { m.ip6_in_mcast_octets = v; }
            if (std.mem.eql(u8, k, "Ip6OutMcastOctets")) { m.ip6_out_mcast_octets = v; }
            if (std.mem.eql(u8, k, "Ip6InBcastOctets")) { m.ip6_in_bcast_octets = v; }
            if (std.mem.eql(u8, k, "Ip6OutBcastOctets")) { m.ip6_out_bcast_octets = v; }
            if (std.mem.eql(u8, k, "Icmp6InMsgs")) { m.icmp6_in_msgs = v; }
            if (std.mem.eql(u8, k, "Icmp6InErrors")) { m.icmp6_in_errors = v; }
            if (std.mem.eql(u8, k, "Icmp6OutMsgs")) { m.icmp6_out_msgs = v; }
            if (std.mem.eql(u8, k, "Icmp6OutErrors")) { m.icmp6_out_errors = v; }
            if (std.mem.eql(u8, k, "Icmp6InCsumErrors")) { m.icmp6_in_csum_errors = v; }
            if (std.mem.eql(u8, k, "Udp6InDatagrams")) { m.udp6_in_datagrams = v; }
            if (std.mem.eql(u8, k, "Udp6NoPorts")) { m.udp6_no_ports = v; }
            if (std.mem.eql(u8, k, "Udp6InErrors")) { m.udp6_in_errors = v; }
            if (std.mem.eql(u8, k, "Udp6OutDatagrams")) { m.udp6_out_datagrams = v; }
            if (std.mem.eql(u8, k, "Udp6RcvbufErrors")) { m.udp6_rcvbuf_errors = v; }
            if (std.mem.eql(u8, k, "Udp6SndbufErrors")) { m.udp6_sndbuf_errors = v; }
            if (std.mem.eql(u8, k, "Udp6InCsumErrors")) { m.udp6_in_csum_errors = v; }
            if (std.mem.eql(u8, k, "Udp6IgnoredMulti")) { m.udp6_ignored_multi = v; }
        }
        return m;
    }
}
