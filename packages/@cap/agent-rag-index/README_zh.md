# `@cap/agent-rag-index`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户混合检索 RAG 引擎，面向百万级低内存 AI Agent 场景打造。

## 核心能力

1. **零 FFI 文本分块与 Okapi BM25 词法检索（`chunkDocument` / `RagIndexHub`）**
   - 内置 UTF-8 安全的滑动重叠分块器，支持词边界对齐与增量增删改（`upsertChunk` / `deleteDocument` / `deleteTenant`）。
   - 标准 Okapi BM25（`k1 = 1.5, b = 0.75`），基于紧凑排序 `TermFreq` 切片与实时增量维护的文档频率表（`df_map`）。
2. **Int8 对称量化向量存储（4x 内存压缩）与余弦检索（`QuantizedVec` / `quantizeF32ToI8`）**
   - 将任意维度的 `[]const f32` embedding 量化为 `[]i8` + `f32 scale` + 缓存 `norm_i8`，向量主体内存占用降低 **75%**（4x 压缩），余弦相似度误差 `< 0.02`。
3. **Reciprocal Rank Fusion (RRF) 混合检索（`searchHybrid`）**
   - 通过 `w_bm25 / (k + r_bm25) + w_vec / (k + r_vec)` 融合 BM25 词法排名与 Int8 量化向量语义排名，支持 `namespace` 过滤与确定性 `top_k` 截断，返回结构化 `RagHit`。
4. **多租户严格隔离与全局共享只读知识库**
   - 严格按 `tenant_id` 隔离租户数据；支持 `tenant_id == ""` 全局只读公共知识库零拷贝共享检索，租户侧越权写入/删除直接拦截返回 `RagError.ReadOnlySharedKnowledge`。
5. **RFC 8878 Zstd (`"RAG1"`) 租户索引归档与跨实例无损恢复**
   - 基于 `cap:pack` 封装 36 字节 `"RAG1"` 双 FNV-1a 自校验帧，跨实例无损恢复分块文本、BM25 统计与 Int8 量化向量并立即可检索，拒绝篡改帧与跨租户恢复。

## 运行测试

```bash
cap test -m cap/test/testCapAgentRagIndex.cp
```
