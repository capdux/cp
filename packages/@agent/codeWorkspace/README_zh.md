# `@agent/codeWorkspace`

100% 纯 CP 实现（零 C/FFI、确定性 `~init()` / `deinit()` RAII、`std.heap.DebugAllocator` 零内存泄漏）的多租户 **编程智能体工作区、精准补丁与 RepoMap 引擎**，用于支撑 Capdux 云端多租户编程智能体 CapCode。

## 核心能力

- **严格租户路径沙箱（`TenantPathJail`）**：
  - 规范化相对路径（如 `./src//main.cp` -> `src/main.cp`），彻底拦截 `..` 路径穿越、空字节/控制字符注入、Unix/UNC 绝对路径逃逸及 Windows 盘符前缀（如 `C:\...`）。
  - 内置敏感文件黑名单（`.env`、`.env.*`、`.git/config`、`.git/credentials`、`id_rsa`、`id_ed25519`、`.npmrc`、`.netrc`、`secrets.json`、`*.pem`、`*.key`、`*.p12`、`*.pfx`），并支持自定义拦截策略（`addDeniedPattern`）。
- **多租户隔离内存 VFS 与配额管理（`CodeWorkspaceHub`）**：
  - 跨租户工作区完全物理隔离，强制执行每租户 `max_files`、`max_total_bytes`、`max_file_bytes` 配额（超限返回 `WorkspaceError.QuotaExceeded`）。
  - 内置修订审计日志（`RevisionRecord`）与脏文件变更集导出（`exportChangeset` / `markTenantClean`）。
- **原子精准补丁引擎（`applyUnifiedPatch` / `applySearchReplace` / `applySearchReplaceBlocks`）**：
  - 支持标准多 hunk Unified Diff（`@@ -a,b +c,d @@`），严格逐行校验上下文行与删除行。
  - 支持精确 `SEARCH/REPLACE` 与多块 `<<<<<<< SEARCH` / `=======` / `>>>>>>> REPLACE` 补丁，可选唯一匹配约束（`AmbiguousMatch`）。
  - **原子回滚保证**：任一 hunk、搜索块或配额校验失败时，原文件内容与租户字节配额保持 100% 未修改。
- **紧凑多语言 RepoMap 符号骨架（`buildRepoMap`）**：
  - 零 FFI 极速提取 `.cp`、`.zig`、`.rs`、`.ts`/`.tsx`、`.js`/`.jsx`、`.py` 顶层导出与函数/结构体/类/枚举/Trait 签名。
  - 支持按查询关键词加权排序（路径与符号双重打分）与严格的 `max_chars` / `max_tokens_est` 预算裁剪。
- **Zstd 检查点快照与一键回滚（`snapshotTenant` / `restoreTenant`）**：
  - 使用 `cap:pack`（RFC 8878 Zstd）将租户完整文件树、配额与修订历史编码为 `"CWK1"` 魔数压缩块，支持一键回滚与跨 Capdux 休眠无损唤醒。

## 快速上手

```cp
const std = @import("std");
import { CodeWorkspaceHub, RepoMapOptions } from "@agent/codeWorkspace";

const alloc = std.heap.page_allocator;
let hub = CodeWorkspaceHub.init(alloc);
defer hub.deinit();

* = hub.writeFile("tenant-acme", "src/router.cp", "pub struct Router {\n    port: u16,\n}\n", 1_000)?;
* = hub.applySearchReplace("tenant-acme", "src/router.cp", "port: u16,", "port: u16,\n    tls: bool,", true, 1_100)?;

let map = hub.buildRepoMap(alloc, "tenant-acme", RepoMapOptions { query: "Router", max_chars: 1024 })?;
defer map.deinit(alloc);

let snap = hub.snapshotTenant(alloc, "tenant-acme")?;
defer snap.deinit(alloc);
```

## 许可证

MIT
