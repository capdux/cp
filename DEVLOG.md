## 2026-12-18 — Zstd 档位+共享字典编码、`cap:harness` Phase 1、`cap test` 多路径与生态注册收口

- **背景与目标**：
  1. 为 CapClaw / Capdux 落地高性价比 Zstd 温态内存压缩（可配 Level 1..=6 + 全局共享只读字典，解决 1–4 KB 小会话 JSON 压缩率瓶颈）；
  2. 将通用智能体编排范式（Plan-Execute-Critique-Verify、0B 休眠 Checkpoint、Fan-Out/Handoff、Loop/Budget 护栏、三预设）沉淀为纯 CP L1 标准库 `cap:harness`；
  3. 修复 `cap test` 多位置参数静默覆盖缺陷，并将近期交付的标准库与 5 个纯 CP `@cap/*` 包补齐至 `registry.json` 与双轨参考手册。
- **执行方案**：4 路无文件冲突子智能体分批并行交付 + 主智能体原子部署 `/root/.cap/bin/cap` 并执行联合多路径回归验证。
- **关键结果**：
  - `testCapHarness.cp` (6/6) + `testCapZstdLevelDict.cp` (3/3) + `testAgentRuntimeE2E.cp` (6/6) + `testPackZstdRustRefSuite.cp` (6/6) = **21/21 PASS**（3.96s）。
  - 1,000 并发 Agent 温态池从 686 KB 降至 501 KB（513 B/Agent）；64 会话共享字典从 112.6 KB 压至 3.78 KB（省 96.6%）。
