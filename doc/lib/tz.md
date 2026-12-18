# `cap:tz` — IANA TZif 时区解析与夏令时转换引擎

> 源码：[lib/tz/index.cp](file:///data/dev/cp/lib/tz/index.cp)  
> 定位：零外部依赖的 IANA TZif（`/usr/share/zoneinfo`）二进制时区文件解析器与 UTC/本地时间偏移查询引擎（封装 Zig 0.17 `std.Tz`）。

## 核心导出

### 错误集与偏移信息
- `TzError`：时区文件不存在、非法 TZif 格式或内存不足等错误集。
- `OffsetInfo`：查询命中的时区偏移快照，提供：
  - `abbr(): []const u8` — 时区缩写（如 `"UTC"`、`"CST"`、`"PDT"`）；
  - `offsetMinutes(): i32` — 相对 UTC 的分钟偏移量。

### `TimeZone` 与顶层便捷函数
- `TimeZone`：
  - `TimeZone.parse(allocator, data: []const u8): TimeZone!` — 从内存 TZif 字节流解析；
  - `TimeZone.loadFile(allocator, path: []const u8): TimeZone!` — 从指定路径加载 TZif 文件；
  - `TimeZone.loadZone(allocator, zone_name: []const u8): TimeZone!` — 按 IANA 名称（如 `"Asia/Shanghai"`、`"America/New_York"`）加载系统时区；
  - `deinit(*_)`、`transitionCount(): usize`、`timetypeCount(): usize`、`footer(): ([]const u8)?`；
  - `lookup(utc_timestamp: i64): OffsetInfo`、`offsetSeconds(utc_timestamp: i64): i32`、`isDst(utc_timestamp: i64): bool`、`utcToLocal(utc_timestamp: i64): i64`。
- 顶层便捷函数：`parseTz(allocator, data)`、`loadZoneFile(allocator, path)`、`loadZone(allocator, zone_name)`。

## 最小示例

```typescript
import { loadZone } from "cap:tz";

pub fn convertUtc(alloc: std.mem.Allocator, utc_ts: i64) !void {
    let tz = loadZone(alloc, "Asia/Shanghai")?;
    defer tz.deinit();
    const local_ts = tz.utcToLocal(utc_ts);
    const info = tz.lookup(utc_ts);
    @print("local={d}, abbr={s}, dst={}\n", local_ts, info.abbr(), tz.isDst(utc_ts));
}
```
