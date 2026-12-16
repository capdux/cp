// End-to-end test suite for cap:mdns (RFC 6762/6763 mDNS / DNS-SD LAN discovery)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    MDNS_MULTICAST_ADDR,
    MDNS_PORT,
    MDNS_CLASS_IN,
    MdnsError,
    MdnsRecordType,
    MdnsTxtKv,
    MdnsServiceSpec,
    MdnsRegistryEntry,
    MdnsServiceRegistry,
    DecodedDnsName,
    encodeDnsName,
    decodeDnsName,
    buildMdnsQueryPacket,
    buildMdnsAnnouncementPacket,
    parseMdnsPacket,
} from "cap:mdns";

test("1. cap:mdns — constants, encodeDnsName, decodeDnsName, and error guards", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, MDNS_MULTICAST_ADDR, "224.0.0.251")).toBe(true);
    expect_eq(MDNS_PORT, 5353 as u16);
    expect_eq(MdnsRecordType.A as u16, 1 as u16);
    expect_eq(MdnsRecordType.PTR as u16, 12 as u16);
    expect_eq(MdnsRecordType.TXT as u16, 16 as u16);
    expect_eq(MdnsRecordType.AAAA as u16, 28 as u16);
    expect_eq(MdnsRecordType.SRV as u16, 33 as u16);
    expect_eq(MdnsRecordType.ANY as u16, 255 as u16);

    // Encode + decode standard domain name (with and without trailing dot)
    let wire: [256]u8 = [0; 256];
    const n1 = encodeDnsName("_capclaw._tcp.local", wire[0..256])?;
    expect_eq(n1, 21 as usize);
    const dn1 = decodeDnsName(alloc, wire[0..n1], 0)?;
    defer alloc.free(dn1.name);
    expect(std.mem.eql(u8, dn1.name, "_capclaw._tcp.local")).toBe(true);
    expect_eq(dn1.next_offset, n1);

    const n2 = encodeDnsName("_capclaw._tcp.local.", wire[0..256])?;
    expect_eq(n2, n1);

    // BufferTooSmall guard
    let tiny: [4]u8 = [0; 4];
    let got_small = false;
    let _r1 = encodeDnsName("node.local", tiny[0..4]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "BufferTooSmall")) {
            got_small = true;
        }
        0 as usize
    };
    expect(got_small).toBe(true);

    // InvalidDomainName guard (empty string & consecutive dots)
    let got_inv1 = false;
    let _r2 = encodeDnsName("", wire[0..256]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidDomainName")) {
            got_inv1 = true;
        }
        0 as usize
    };
    expect(got_inv1).toBe(true);

    let got_inv2 = false;
    let _r3 = encodeDnsName("bad..local", wire[0..256]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidDomainName")) {
            got_inv2 = true;
        }
        0 as usize
    };
    expect(got_inv2).toBe(true);
});

test("2. cap:mdns — RFC 1035 pointer compression decode and loop protection", () => {
    const alloc = std.heap.page_allocator;

    // Hand-crafted packet with pointer compression:
    // Offset 0:  \x05local\x00
    // Offset 7:  \x04_tcp\xC0\x00       -> "_tcp.local"
    // Offset 14: \x08_capclaw\xC0\x07   -> "_capclaw._tcp.local"
    const pkt: [25]u8 = [
        5, 'l', 'o', 'c', 'a', 'l', 0,
        4, '_', 't', 'c', 'p', 0xC0, 0x00,
        8, '_', 'c', 'a', 'p', 'c', 'l', 'a', 'w', 0xC0, 0x07,
    ];
    const dn = decodeDnsName(alloc, pkt[0..25], 14)?;
    defer alloc.free(dn.name);
    expect(std.mem.eql(u8, dn.name, "_capclaw._tcp.local")).toBe(true);
    expect_eq(dn.next_offset, 25 as usize);

    // Self-loop pointer at offset 0: 0xC0 0x00
    const self_loop: [2]u8 = [0xC0, 0x00];
    let got_loop1 = false;
    let _l1 = decodeDnsName(alloc, self_loop[0..2], 0) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "CompressionLoop")) {
            got_loop1 = true;
        }
        DecodedDnsName { name: "", next_offset: 0 }
    };
    expect(got_loop1).toBe(true);

    // Two-node mutual pointer cycle: offset 0 -> 2, offset 2 -> 0
    const mutual_loop: [4]u8 = [0xC0, 0x02, 0xC0, 0x00];
    let got_loop2 = false;
    let _l2 = decodeDnsName(alloc, mutual_loop[0..4], 0) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "CompressionLoop")) {
            got_loop2 = true;
        }
        DecodedDnsName { name: "", next_offset: 0 }
    };
    expect(got_loop2).toBe(true);
});

test("3. cap:mdns — buildMdnsQueryPacket and parseMdnsPacket round-trip", () => {
    const alloc = std.heap.page_allocator;
    const raw = buildMdnsQueryPacket(alloc, "_capclaw._tcp.local", MdnsRecordType.PTR)?;
    defer alloc.free(raw);

    let parsed = parseMdnsPacket(alloc, raw)?;
    defer parsed.deinit(alloc);

    expect_eq(parsed.header.id, 0 as u16);
    expect(parsed.header.isResponse()).toBe(false);
    expect_eq(parsed.header.qdcount, 1 as u16);
    expect_eq(parsed.header.ancount, 0 as u16);
    expect_eq(parsed.questions.len, 1 as usize);
    expect(std.mem.eql(u8, parsed.questions[0].name, "_capclaw._tcp.local")).toBe(true);
    expect_eq(parsed.questions[0].qtype, MdnsRecordType.PTR as u16);
    expect_eq(parsed.questions[0].qclass, MDNS_CLASS_IN);
});

test("4. cap:mdns — buildMdnsAnnouncementPacket (PTR + SRV + TXT + A) round-trip", () => {
    const alloc = std.heap.page_allocator;
    const txt_pairs: [4]MdnsTxtKv = [
        MdnsTxtKv { key: "version", value: "2.1.0" },
        MdnsTxtKv { key: "role", value: "gateway" },
        MdnsTxtKv { key: "tls", value: "1" },
        MdnsTxtKv { key: "auth", value: "" },
    ];
    const spec = MdnsServiceSpec {
        instance_name: "CapClaw-Node",
        service_type: "_capclaw._tcp",
        domain: "local",
        hostname: "capclaw-node.local",
        port: 18789,
        ipv4: [192, 168, 1, 42],
        txt_kv: txt_pairs[0..4],
    };

    const raw = buildMdnsAnnouncementPacket(alloc, spec, 120)?;
    defer alloc.free(raw);

    let pkt = parseMdnsPacket(alloc, raw)?;
    defer pkt.deinit(alloc);

    expect(pkt.header.isResponse()).toBe(true);
    expect(pkt.header.isAuthoritative()).toBe(true);
    expect_eq(pkt.header.qdcount, 0 as u16);
    expect_eq(pkt.header.ancount, 4 as u16);
    expect_eq(pkt.answers.len, 4 as usize);

    // Answer 0: PTR
    const r_ptr = pkt.answers[0];
    expect_eq(r_ptr.rtype, MdnsRecordType.PTR as u16);
    expect(r_ptr.cache_flush).toBe(false);
    expect_eq(r_ptr.ttl, 120 as u32);
    expect(std.mem.eql(u8, r_ptr.name, "_capclaw._tcp.local")).toBe(true);
    expect(std.mem.eql(u8, r_ptr.ptr_target, "CapClaw-Node._capclaw._tcp.local")).toBe(true);

    // Answer 1: SRV (compressed name)
    const r_srv = pkt.answers[1];
    expect_eq(r_srv.rtype, MdnsRecordType.SRV as u16);
    expect(r_srv.cache_flush).toBe(true);
    expect(std.mem.eql(u8, r_srv.name, "CapClaw-Node._capclaw._tcp.local")).toBe(true);
    expect_eq(r_srv.srv.priority, 0 as u16);
    expect_eq(r_srv.srv.weight, 0 as u16);
    expect_eq(r_srv.srv.port, 18789 as u16);
    expect(std.mem.eql(u8, r_srv.srv.target, "capclaw-node.local")).toBe(true);

    // Answer 2: TXT (key=value entries)
    const r_txt = pkt.answers[2];
    expect_eq(r_txt.rtype, MdnsRecordType.TXT as u16);
    expect(r_txt.cache_flush).toBe(true);
    expect(std.mem.eql(u8, r_txt.name, "CapClaw-Node._capclaw._tcp.local")).toBe(true);
    expect_eq(r_txt.txt_entries.len, 4 as usize);
    expect(std.mem.eql(u8, r_txt.txt_entries[0].key, "version")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[0].value, "2.1.0")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[1].key, "role")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[1].value, "gateway")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[2].key, "tls")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[2].value, "1")).toBe(true);
    expect(std.mem.eql(u8, r_txt.txt_entries[3].key, "auth")).toBe(true);
    expect_eq(r_txt.txt_entries[3].value.len, 0 as usize);

    // Answer 3: A (compressed hostname -> IPv4)
    const r_a = pkt.answers[3];
    expect_eq(r_a.rtype, MdnsRecordType.A as u16);
    expect(r_a.cache_flush).toBe(true);
    expect(std.mem.eql(u8, r_a.name, "capclaw-node.local")).toBe(true);
    expect_eq(r_a.ipv4[0], 192 as u8);
    expect_eq(r_a.ipv4[1], 168 as u8);
    expect_eq(r_a.ipv4[2], 1 as u8);
    expect_eq(r_a.ipv4[3], 42 as u8);
});

test("5. cap:mdns — MdnsServiceRegistry register, findByType, unregister, and pruneExpired", () => {
    let reg = MdnsServiceRegistry.init();
    expect_eq(reg.count(), 0 as usize);

    const s1 = MdnsServiceSpec {
        instance_name: "Node-Alpha",
        service_type: "_capclaw._tcp",
        domain: "local",
        hostname: "alpha.local",
        port: 18789,
        ipv4: [10, 0, 0, 10],
    };
    const s2 = MdnsServiceSpec {
        instance_name: "Node-Beta",
        service_type: "_capclaw._tcp",
        domain: "local",
        hostname: "beta.local",
        port: 18790,
        ipv4: [10, 0, 0, 11],
    };
    const s3 = MdnsServiceSpec {
        instance_name: "Printer-1",
        service_type: "_ipp._tcp",
        domain: "local",
        hostname: "printer.local",
        port: 631,
        ipv4: [10, 0, 0, 20],
    };

    expect(reg.registerService(s1, 60, 1000)).toBe(true);
    expect(reg.registerService(s2, 120, 1000)).toBe(true);
    expect(reg.registerService(s3, 300, 1000)).toBe(true);
    expect_eq(reg.count(), 3 as usize);

    // Upsert Node-Alpha with updated port
    const s1_upd = MdnsServiceSpec {
        instance_name: "node-alpha", // case-insensitive match
        service_type: "_CAPCLAW._TCP",
        domain: "local",
        hostname: "alpha.local",
        port: 19999,
        ipv4: [10, 0, 0, 10],
    };
    expect(reg.registerService(s1_upd, 60, 1000)).toBe(true);
    expect_eq(reg.count(), 3 as usize);

    // findByType("_capclaw._tcp") -> 2 results
    let results: [8]MdnsRegistryEntry = [MdnsRegistryEntry {}; 8];
    const found = reg.findByType("_capclaw._tcp", results[0..8]);
    expect_eq(found, 2 as usize);
    expect_eq(results[0].port, 19999 as u16);
    expect_eq(results[1].port, 18790 as u16);

    // pruneExpired at t = 70_000ms (Node-Alpha expires at 61_000ms; Node-Beta at 121_000ms)
    const pruned = reg.pruneExpired(70000);
    expect_eq(pruned, 1 as usize);
    expect_eq(reg.count(), 2 as usize);

    // unregisterService
    expect(reg.unregisterService("Node-Beta", "_capclaw._tcp")).toBe(true);
    expect(reg.unregisterService("Node-Beta", "_capclaw._tcp")).toBe(false);
    expect_eq(reg.count(), 1 as usize);

    // Goodbye packet (ttl == 0) unregisters Printer-1
    expect(reg.registerService(s3, 0, 75000)).toBe(true);
    expect_eq(reg.count(), 0 as usize);
});
