# `cap:cas` — 内容寻址存储与 SQLite WAL 去重内核

> 源码目录：`lib/cas/`（`cas.cp` / `index.cp`）  
> 参考实现：Fossil SQLite CAS（`schema.c` / `content.c` / `blob.c`）  
> 依赖：`cap:sqlite`、`cap:pack`（纯 CP RFC 8878 Zstd，零 `-lzstd` C 链接依赖）、`cap:crypto`（SHA-256）

---

## 1. 概述与设计特性

`cap:cas` 提供单文件 SQLite WAL + SHA-256 内容寻址去重 + 纯 CP RFC 8878 Zstandard 自动压缩的持久化存储内核：

- **SHA-256 确定性去重**：相同内容的 Blob 仅写入一次（`oid` 为 64 位小写十六进制 SHA-256 指纹）。
- **纯 CP SIMD LZ4 自动压缩（兼容 Zstd 旧块）**：长度 `>= 64` 字节且压缩后体积更小的载荷自动以 `cap:pack` 纯 CP SIMD `Lz4Block.compress` 压缩落盘（`compressed = 2`，实测重复文本可达 10x+ 高压缩率，零 `-lzstd` C 链接依赖），同时向后兼容 `compressed = 1` 的 Zstd 数据块透明解压，解压时以 `raw_size` 作为上限防解压炸弹。
- **开箱即用 WAL 并发**：自动启用 `PRAGMA journal_mode=WAL; synchronous=NORMAL; foreign_keys=ON;` 与 5000ms `busyTimeout`。
- **完整版本/变更表结构**：内置 `repos`、`blobs`、`changes`、`conflicts`、`oplog` 5 张索引表。

---

## 2. 导出 API

```cp
import { CasStore, casNowSec, escapeJsonString } from "cap:cas";
```

### `CasStore`

| 方法 | 签名 | 说明 |
|---|---|---|
| `CasStore.open` | `static fn open(db_path: []const u8): CasStore!` | 打开或初始化 SQLite WAL CAS 数据库（支持 `":memory:"`） |
| `close` | `fn close(*_)` | 关闭底层 SQLite 连接 |
| `putBlob` | `fn putBlob(*_, alloc: std.mem.Allocator, raw: []const u8): ([]u8)!` | 计算 SHA-256 去重并在 `raw.len >= 64` 时自动 Zstd 压缩落盘，返回所有权归调用方的 64 字节 hex `oid` |
| `getBlob` | `fn getBlob(*_, alloc: std.mem.Allocator, oid: []const u8): (([]u8)?)!` | 按 `oid` 读取并自动透明解压，不存在返回 `null` |
| `statsJson` | `fn statsJson(*_, alloc: std.mem.Allocator): ([]u8)!` | 返回 `{"blobs":N,"raw_bytes":N,"stored_bytes":N,"repos":N,"changes":N,"open_conflicts":N}` JSON 统计 |

### 辅助函数

- `pub fn casNowSec(): i64` — 返回当前 Unix 秒级时间戳。
- `pub fn escapeJsonString(alloc: std.mem.Allocator, s: []const u8): ([]u8)!` — 按 RFC 8259 转义 JSON 字符串（含控制字符 `\u00xx`）。

---

## 3. 使用示例

```cp
const std = @import("std");
import { CasStore } from "cap:cas";

fn main()! {
    const alloc = std.heap.page_allocator;
    let store = CasStore.open(":memory:")?;
    defer store.close();

    const data = "deterministic content-addressable storage payload repeating repeating repeating!";
    const oid = store.putBlob(alloc, data)?;
    defer alloc.free(oid);

    if (restored := store.getBlob(alloc, oid)?) {
        defer alloc.free(restored);
        // std.mem.eql(u8, restored, data) == true
    }
}
```
