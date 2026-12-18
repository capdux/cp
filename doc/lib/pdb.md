# `cap:pdb` — Windows PDB MSF 7.0 调试符号超级块解析器

> 源码：[lib/pdb/index.cp](file:///data/dev/cp/lib/pdb/index.cp)  
> 定位：零堆分配、严格边界校验的 Windows PDB MSF 7.0（Multi-Stream File）调试符号超级块与流目录元数据解析库（复用 Zig 0.17 `std.pdb` 魔数与 `StreamType`）。

## 核心导出

### 错误集、常量与类型
- `PdbError`：非法 MSF 魔数、无效块尺寸或输入缓冲区不足错误集。
- `MSF_MAGIC`、`MSF_MAGIC_LEN`、`SUPERBLOCK_SIZE` (`MSF_MAGIC_LEN + 24`)。
- `StreamType`（映射 `std.pdb.StreamType`）。

### 数据结构与函数
- `PdbSuperBlock`：PDB MSF 7.0 超级块元数据，提供：
  - `expectedFileSize(): u64` — 按 `block_size * num_blocks` 计算预期文件大小；
  - `directoryBlockCount(): u32` — 流目录占用的块数量；
  - `blockMapOffset(): u64` — 目录块映射表在文件中的字节偏移。
- `isValidBlockSize(block_size: u32): bool` — 校验合法的 MSF 块大小（512 / 1024 / 2048 / 4096 等）。
- `parsePdbHeader(bytes: []const u8): PdbSuperBlock!` — 解析 MSF 7.0 超级块。
- `isPdb(bytes: []const u8): bool` — 快速魔数嗅探。

## 最小示例

```typescript
import { isPdb, parsePdbHeader } from "cap:pdb";

pub fn inspectPdb(bytes: []const u8) {
    if (!isPdb(bytes)) return;
    if (sb := parsePdbHeader(bytes) catch null) {
        @print("PDB expectedSize={d}, dirBlocks={d}\n", sb.expectedFileSize(), sb.directoryBlockCount());
    }
}
```
