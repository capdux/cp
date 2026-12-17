# `cap:mdns` — RFC 6762 mDNS & RFC 6763 DNS-SD 局域网服务发现标准库

> 源码：`lib/mdns/index.cp` | 纯 CP 零外部依赖实现（替代 `@homebridge/ciao` / `bonjour-service` / `multicast-dns`）

## 核心特性

- **RFC 6762 / RFC 6763 完整报文编解码**：支持 DNS 域名标签编码/解码（含 RFC 1035 指针压缩与防循环跳数上限 `16`）、mDNS 查询包构建（`buildMdnsQueryPacket`）、完整服务宣告包构建（`PTR` + `SRV` + `TXT` + `A` 组合记录，`buildMdnsAnnouncementPacket`）以及完整响应/查询报文解析（`parseMdnsPacket`）。
- **零堆分配确定性局域网服务注册表（`MdnsServiceRegistry`）**：固定容量 128 槽位，支持大小写不敏感匹配、按服务类型过滤（`findByType`）、RFC 6762 §10.1 `ttl_sec == 0` Goodbye 下线以及确定性 TTL 过期驱逐（`pruneExpired`）。

## 导出清单

- **常量**：`MDNS_MULTICAST_ADDR` (`"224.0.0.251"`), `MDNS_MULTICAST_IPV6` (`"ff02::fb"`), `MDNS_PORT` (`5353`), `MDNS_CLASS_IN` (`1`), `MDNS_CLASS_IN_CACHE_FLUSH` (`0x8001`), `MDNS_CLASS_IN_QU` (`0x8001`), `MDNS_FLAG_RESPONSE` (`0x8400`), `MDNS_DEFAULT_TTL` (`120`)
- **错误与枚举**：`MdnsError` (`BufferTooSmall`, `MalformedPacket`, `InvalidDomainName`, `CompressionLoop`, `OutOfMemory`), `MdnsRecordType` (`A`, `PTR`, `TXT`, `AAAA`, `SRV`, `ANY`), `recordTypeFromU16(raw): MdnsRecordType?`
- **数据结构**：`MdnsTxtKv`, `MdnsOwnedTxtKv`, `MdnsServiceSpec`, `MdnsHeader` (`isResponse`, `isAuthoritative`), `DecodedDnsName`, `MdnsQuestion`, `MdnsSrvData`, `MdnsRecord` (`deinit`), `MdnsPacket` (`deinit`)
- **编解码函数**：
  - `encodeDnsName(name: []const u8, out: []u8): usize!`
  - `decodeDnsName(alloc: std.mem.Allocator, packet: []const u8, start_offset: usize): DecodedDnsName!`
  - `buildMdnsQueryPacket(alloc: std.mem.Allocator, qname: []const u8, qtype: MdnsRecordType): ([]u8)!`
  - `buildMdnsAnnouncementPacket(alloc: std.mem.Allocator, spec: MdnsServiceSpec, ttl_sec: u32): ([]u8)!`
  - `parseMdnsPacket(alloc: std.mem.Allocator, raw: []const u8): MdnsPacket!`
- **内存服务注册表**：
  - `MdnsRegistryEntry` (`instanceName`, `serviceType`, `domainName`, `hostName`)
  - `MdnsServiceRegistry` (`init`, `count`, `clear`, `registerService`, `unregisterService`, `findByType`, `pruneExpired`)

## QuickStart 示例

```cp
const std = @import("std");
import {
    MdnsRecordType,
    MdnsTxtKv,
    MdnsServiceSpec,
    MdnsRegistryEntry,
    MdnsServiceRegistry,
    buildMdnsQueryPacket,
    buildMdnsAnnouncementPacket,
    parseMdnsPacket,
    MDNS_DEFAULT_TTL,
} from "cap:mdns";

fn mdnsQuickStart(alloc: std.mem.Allocator): void! {
    // 1. 构建 DNS-SD 服务宣告包（PTR + SRV + TXT + A）
    const txt: [1]MdnsTxtKv = [MdnsTxtKv { key: "ver", value: "1.0" }];
    const spec = MdnsServiceSpec {
        instance_name: "capclaw-node-1",
        service_type: "_capclaw._tcp",
        domain: "local",
        hostname: "capclaw-node-1.local",
        port: 8787,
        ipv4: [192, 168, 1, 42],
        txt_kv: txt[0..],
    };
    const wire = buildMdnsAnnouncementPacket(alloc, spec, MDNS_DEFAULT_TTL)?;
    defer alloc.free(wire);

    // 2. 解析收到的 mDNS 报文
    let pkt = parseMdnsPacket(alloc, wire)?;
    defer pkt.deinit(alloc);

    // 3. 在零堆局域网注册表中维护服务生命周期
    let reg = MdnsServiceRegistry.init();
    * = reg.registerService(spec, MDNS_DEFAULT_TTL, 1_000);
    let hits: [8]MdnsRegistryEntry = [MdnsRegistryEntry {}; 8];
    const n = reg.findByType("_capclaw._tcp", hits[0..]);
    * = n;
    * = reg.pruneExpired(125_000); // 驱逐过期条目

    // 4. 构建 PTR 查询包
    const query = buildMdnsQueryPacket(alloc, "_capclaw._tcp.local", MdnsRecordType.PTR)?;
    defer alloc.free(query);
}
```
