// Low-level `sockaddr` IP & link-layer MAC decoders and CIDR netmask / broadcast calculators.
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/sockaddr.rs.

import {
    Ipv4Addr,
    Ipv6Addr,
} from "../../../lib/net/address.cp";
import { IpAddr, MacAddr } from "./types.cp";

const std = @import("std");

/// Compute an IPv4 netmask from a CIDR prefix length (`0..=32`).
pub fn ipv4NetmaskFromPrefix(prefixlen: u8): Ipv4Addr {
    if (prefixlen == 0) return Ipv4Addr.any();
    if (prefixlen >= 32) return Ipv4Addr.broadcast();
    const host_bits: u5 = @intCast(32 - prefixlen);
    const mask_u32: u32 = (~@as(u32, 0)) << host_bits;
    return Ipv4Addr.init(
        @intCast((mask_u32 >> 24) & 0xFF),
        @intCast((mask_u32 >> 16) & 0xFF),
        @intCast((mask_u32 >> 8) & 0xFF),
        @intCast(mask_u32 & 0xFF),
    );
}

/// Compute an IPv6 netmask from a CIDR prefix length (`0..=128`).
pub fn ipv6NetmaskFromPrefix(prefixlen: u8): Ipv6Addr {
    let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let rem: u8 = if (prefixlen > 128) 128 else prefixlen;
    let i: usize = 0;
    while (i < 8) {
        if (rem >= 16) {
            segs[i] = 0xFFFF;
            rem -= 16;
        } else if (rem > 0) {
            const shift: u4 = @intCast(16 - rem);
            segs[i] = (~@as(u16, 0)) << shift;
            rem = 0;
        } else {
            segs[i] = 0;
        }
        i += 1;
    }
    return Ipv6Addr { segments: segs };
}

/// Count set bits in an IPv4 netmask to recover the CIDR prefix length.
pub fn ipv4PrefixFromNetmask(mask: Ipv4Addr): u8 {
    let ones: u8 = 0;
    let i: usize = 0;
    while (i < 4) {
        ones += @popCount(mask.octets[i]);
        i += 1;
    }
    return ones;
}

/// Count set bits in an IPv6 netmask to recover the CIDR prefix length.
pub fn ipv6PrefixFromNetmask(mask: Ipv6Addr): u8 {
    let ones: u8 = 0;
    let i: usize = 0;
    while (i < 8) {
        ones += @popCount(mask.segments[i]);
        i += 1;
    }
    return ones;
}

/// Compute the IPv4 broadcast address from an IP and netmask (`ip | ~netmask`).
pub fn ipv4Broadcast(ip: Ipv4Addr, netmask: Ipv4Addr): Ipv4Addr {
    return Ipv4Addr.init(
        ip.octets[0] | ~netmask.octets[0],
        ip.octets[1] | ~netmask.octets[1],
        ip.octets[2] | ~netmask.octets[2],
        ip.octets[3] | ~netmask.octets[3],
    );
}

/// Decode a libc `sockaddr` pointer into an `IpAddr` (IPv4 or IPv6).
/// When `include_link_local` is false, IPv6 `fe80::/10` addresses return `null`
/// (matching upstream default feature behavior without `link-local`).
pub fn toIpAddr(sa_opt: (*const std.c.sockaddr)?, include_link_local: bool): IpAddr? {
    if (sa_opt == null) return null;
    const sa = sa_opt.?;
    const fam: u16 = sa.family;
    if (fam == std.c.AF.INET) {
        const sin: *const std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(sa)) };
        const b: [4]u8 = @bitCast(sin.addr);
        return IpAddr.fromV4(Ipv4Addr.init(b[0], b[1], b[2], b[3]));
    }
    if (fam == std.c.AF.INET6) {
        const sin6: *const std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(sa)) };
        if (!include_link_local && sin6.addr[0] == 0xFE && (sin6.addr[1] & 0xC0) == 0x80) {
            return null;
        }
        return IpAddr.fromV6Bytes(sin6.addr);
    }
    return null;
}

/// Extract a 6-byte hardware (MAC) address from a Linux `AF_PACKET` (`sockaddr_ll`) pointer.
/// Returns `null` for non-link-layer addresses or hardware lengths != 6.
pub fn toMac(sa_opt: (*const std.c.sockaddr)?): MacAddr? {
    if (sa_opt == null) return null;
    const sa = sa_opt.?;
    if (sa.family != std.os.linux.AF.PACKET) return null;
    const sll: *const std.os.linux.sockaddr.ll = unsafe { @ptrCast(@alignCast(sa)) };
    if (sll.halen != 6) return null;
    return MacAddr.init(
        sll.addr[0],
        sll.addr[1],
        sll.addr[2],
        sll.addr[3],
        sll.addr[4],
        sll.addr[5],
    );
}

/// Parse an IPv4 address from raw `sockaddr_in` bytes (family u16 LE/native, port u16 BE, addr [4]u8).
pub fn parseSockaddrInBytes(buf: []const u8): Ipv4Addr? {
    if (buf.len < 8) return null;
    const fam = std.mem.readInt(u16, buf[0..2], .little);
    if (fam != std.c.AF.INET) return null;
    return Ipv4Addr.init(buf[4], buf[5], buf[6], buf[7]);
}

/// Parse an IPv6 address from raw `sockaddr_in6` bytes (family u16, port u16, flow u32, addr [16]u8).
pub fn parseSockaddrIn6Bytes(buf: []const u8): Ipv6Addr? {
    if (buf.len < 24) return null;
    const fam = std.mem.readInt(u16, buf[0..2], .little);
    if (fam != std.c.AF.INET6) return null;
    let b: [16]u8 = undefined;
    @memcpy(b[0..16], buf[8..24]);
    return IpAddr.fromV6Bytes(b).v6;
}

/// Parse a 6-byte MAC address from raw Linux `sockaddr_ll` bytes (halen at offset 11, addr at offset 12..18).
pub fn parseSockaddrLlBytes(buf: []const u8): MacAddr? {
    if (buf.len < 18) return null;
    const fam = std.mem.readInt(u16, buf[0..2], .little);
    if (fam != std.os.linux.AF.PACKET) return null;
    const halen = buf[11];
    if (halen != 6) return null;
    return MacAddr.init(buf[12], buf[13], buf[14], buf[15], buf[16], buf[17]);
}

/// Parse a 6-byte MAC address from BSD/Apple `sockaddr_dl` bytes (sdl_len, sdl_family, sdl_index,
/// sdl_type, sdl_nlen, sdl_alen, sdl_slen, sdl_data[nlen..nlen+6]).
pub fn parseSockaddrDlBytes(buf: []const u8, af_link: u8): MacAddr? {
    if (buf.len < 8) return null;
    const sdl_len: usize = buf[0];
    const sdl_family = buf[1];
    if (sdl_family != af_link) return null;
    const nlen: usize = buf[5];
    const alen: usize = buf[6];
    if (alen != 6) return null;
    const mac_off: usize = 8 + nlen;
    if (mac_off + 6 > buf.len) return null;
    if (sdl_len > 0 && mac_off + 6 > sdl_len) return null;
    return MacAddr.init(
        buf[mac_off],
        buf[mac_off + 1],
        buf[mac_off + 2],
        buf[mac_off + 3],
        buf[mac_off + 4],
        buf[mac_off + 5],
    );
}
