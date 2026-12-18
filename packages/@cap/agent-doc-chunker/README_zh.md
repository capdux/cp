# `@cap/agent-doc-chunker`

面向 **CapRead / CapCode / CapClaw RAG 知识库摄取层** 的 100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 多租户文档结构化分块、内容哈希增量去重、可验证防幻觉引用锚点与 RFC 8878 Zstd（`"DCK1"`）冷归档引擎。

## 核心能力

1. **4 大格式结构感知分块（`DocFormat` / `chunkDocument`）**
   - **`Markdown`**：实时追踪 6 级 ATX 标题栈，自动生成标题层级面包屑（如 `Guide > Auth > OAuth`）并注入每个分块的锚点与可选前缀；绝不从 `` ``` `` / `~~~` 代码块围栏或 Markdown 表格行中间劈断。
   - **`Code`**：按函数/类/结构体/枚举/Trait 边界（`fn `、`pub fn `、`async fn `、`class `、`struct `、`enum `、`trait `、`def `、`function `）智能切分，自动绑定前导文档注释，提取 `symbol_name` 并携带精确起止行号（`line_start..line_end`）。
   - **`Prose`**：UTF-8 多字节边界安全（中文汉字与 Emoji 绝不劈断）的段落与句末标点切分，支持可配 `max_chunk_bytes` 与滑动窗口 `overlap_bytes`。
   - **`JsonLines`**：严格按换行记录边界聚合与切分，绝不截断单条 JSON 记录。

2. **内容哈希增量差异计算（`diffDocumentChunks`）**
   - 基于 FNV-1a64 + SHA-256 双重内容哈希，在文档更新重索引时精确区分 `Unchanged` / `Added` / `Removed` 分块，并提供 `embeddingSavingsBps()` 节省率统计，避免对未变更块重复计算向量嵌入（典型节省 **80–95%** 嵌入成本）。

3. **可验证防幻觉引用锚点（`CitationAnchor` & `verifyCitationQuote`）**
   - 每个分块自带 `(doc_id, chunk_index, byte_start, byte_end, line_start, line_end, heading_path, symbol_name, content_hash, sha256_digest)`。
   - `verifyCitationQuote` / `verifyCitationQuoteWithHeading` 对模型生成的引用片段执行精确原文与内容哈希核验，命中时返回精确的文档字节偏移与行号区间，篡改、编造或陈旧引用将被立即拦截拒绝。

4. **多租户文档分块注册表（`DocChunkerHub`）与 RFC 8878 Zstd（`"DCK1"`）冷归档**
   - 严格多租户隔离、内置增量更新统计与 Markdown 运维报告（`renderMarkdownReport`）。
   - 36 字节双 FNV-1a64 自校验 `"DCK1"` 归档帧，基于 `cap:pack`（`zstdCompressWithLevel`/`zstdDecompress`）实现高倍率压缩、单比特篡改检测（`ChecksumMismatch`）、全量/单租户导出与跨实例无损冷恢复。
   - 零外部 C/FFI 依赖，显式 `std.mem.Allocator`，经 `std.heap.DebugAllocator(.{})` 验证 **0 bytes leaked**。

## 与 `@cap/agent-rag-index` 联动示例

```cp
const std = @import("std");
import {
    DocFormat,
    ChunkConfig,
    DocChunkerHub,
} from "@cap/agent-doc-chunker";
import { RagIndexHub } from "@cap/agent-rag-index";

pub fn ingestAndVerify(
    alloc: std.mem.Allocator,
    chunker: *DocChunkerHub,
    rag: *RagIndexHub,
    tenant_id: []const u8,
    doc_id: []const u8,
    markdown: []const u8,
    now_ms: i64,
): void! {
    const cfg = ChunkConfig {
        format: DocFormat.Markdown,
        max_chunk_bytes: 512,
        min_chunk_bytes: 64,
        overlap_bytes: 0,
        preserve_code_blocks: true,
        preserve_tables: true,
        include_heading_prefix: true,
    };

    // 1. 摄取或增量更新文档，自动计算块级差异与嵌入节省率
    const report = chunker.ingestDocument(tenant_id, doc_id, markdown, cfg, now_ms)?;

    // 2. 将变更分块送入 @cap/agent-rag-index 建立混合检索索引
    if (chunks := chunker.getDocumentChunks(tenant_id, doc_id)) {
        let i: usize = 0;
        while (i < chunks.len) {
            const c = &chunks[i];
            // 使用嵌入模型编码 c.text 并写入 rag.upsertChunk(...)
            * = c;
            i += 1;
        }
    }

    // 3. 在向用户输出回答前核验 LLM 引用片段，消除引用幻觉
    let verify = chunker.verifyCitationQuote(
        alloc,
        tenant_id,
        doc_id,
        0,
        "文档中的真实引用片段",
        0,
    )?;
    defer verify.deinit();
    if (!verify.verified) {
        // 拦截编造或篡改的引用
    }
    * = report;
}
```

## `"DCK1"` 归档帧头布局（36 字节）

| 偏移 | 长度 | 字段 | 说明 |
| --- | --- | --- | --- |
| `0..4` | 4B | `magic` | 固定魔数 `"DCK1"` |
| `4` | 1B | `version` | 协议版本号（`1`） |
| `5` | 1B | `flags` | Bit 0：`DCK_FLAG_ZSTD`（`1`） |
| `6..8` | 2B | `reserved` | 保留清零 |
| `8..12` | 4B | `raw_len` | 解压后原始载荷长度（`u32` LE） |
| `12..16` | 4B | `compressed_len` | Zstd 压缩载荷长度（`u32` LE） |
| `16..24` | 8B | `raw_checksum` | 原始载荷 FNV-1a64 校验和（`u64` LE） |
| `24..32` | 8B | `frame_checksum` | 全帧（`[24..32]` 置零）FNV-1a64 校验和（`u64` LE） |
| `32..36` | 4B | `doc_count` | 归档包含的文档总数（`u32` LE） |

## 验收测试

```bash
cap test -m cap/test/testCapAgentDocChunker.cp
```

5 个生产级测试场景全部通过，且 `DebugAllocator` 确认 **0 bytes leaked**。
