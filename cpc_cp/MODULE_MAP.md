# cpc → cpc_cp 1:1 模块无损迁移映射表 (MODULE_MAP) ✅ 100% 自举封板

> **最终结论**：Rust `cpc/src/`（67 文件 / 96,202 LOC）已 **100% 无损迁移**至纯 Safe CP 自举编译器 `cpc_cp/src/`（**100 文件 / ~100,136 LOC**，LOC 覆盖率 **104.1%**，单文件全部 `≤ 1,500` LOC，全员 `cpc check/brief --strict-raii` 0 违规）+ 13 套独立测试套件（`cpc_cp/test/`，6,882 LOC，全员 `DebugAllocator` **0-byte 泄漏**）。
>
> **三阶段自举不动点验收（`bash cpc_cp/scripts/bootstrap_verify.sh`）**：
> - **Stage 0 (Rust `cpc`) → Stage 1 (`cpc_stage1`, 44 MB)**：126 模块全量转译 `14,170 ms`
> - **Stage 1 (`cpc_stage1`) → Stage 2 (`cpc_stage2`, 44 MB)**：126 模块全量转译 **`1,346 ms`**（较 Rust `cpc` 提速 **10.5×**）
> - **Stage 2 (`cpc_stage2`) → Stage 3**：126 模块全量转译 **`1,370 ms`**
> - **字节级不动点**：**`Stage 2 == Stage 3`（128/128 `.zig` 文件 100% 字节级一致）**
>
> **全仓对拍与代码生成验真**：
> - Phase 0 语法影子对拍：**7,622/7,622**（`cpc_cp/src` + `lib/` + `cap/test/`，0 误报；解析提速 **14.2×–22.0×**）
> - Stage 2 `batch-check` 全仓 `cpc_cp/src/`：**100/100 PASS（`234 ms`）**
> - Stage 2 `shadow_codegen_verify.sh`（`--lib` + `zig ast-check`）：**17/17 PASS（0 FAIL）**；`diagnostic.cp --lib` **`24 ms` vs Rust `101 ms`（4.2× 提速）**
>
> 状态标记：`[✓]` 全量三阶段自举验收通过

## Phase 0 — 核心前端（词法 / AST / 诊断 / 语法解析 / 严格门禁 / 格式化）

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/lib.rs` | 41 | `cpc_cp/src/span.cp` (110) | `[✓]` | Span / LineIndex |
| `cpc/src/lexer.rs` | 511 | `cpc_cp/src/token.cp` + `lexer.cp` (1,530) | `[✓]` | 100% Token 契约 + 零拷贝词法器 |
| `cpc/src/limits.rs` | 378 | `cpc_cp/src/limits.cp` (216) | `[✓]` | 递归与体积保护上限 |
| `cpc/src/diagnostic.rs` | 1,318 | `cpc_cp/src/diagnostic.cp` (1,465) | `[✓]` | AI-First 三段式诊断 + `--brief` + 17 条 `--fix` |
| `cpc/src/ast.rs` | 1,245 | `cpc_cp/src/ast.cp` + `ast_pool.cp` + `ast_dump.cp` (3,711) | `[✓]` | 59 连续池扁平索引式 AST，0 泄漏 |
| `cpc/src/parser/mod.rs` | 1,100 | `cpc_cp/src/parser/state.cp` (685) | `[✓]` | O(1) 栈快照前瞻（永不清错）+ 错误恢复 |
| `cpc/src/parser/types.rs` | 2,099 | `cpc_cp/src/parser/types.cp` + `types_ext.cp` (2,220) | `[✓]` | 全量类型解析 |
| `cpc/src/parser/pattern.rs` | 673 | `cpc_cp/src/parser/pattern.cp` (550) | `[✓]` | 全量模式与范围模式 |
| `cpc/src/parser/primary.rs` | 2,521 | `cpc_cp/src/parser/primary*.cp` (2,958) | `[✓]` | 主表达式、字面量、Lambda、Match |
| `cpc/src/parser/expr.rs` | 2,227 | `cpc_cp/src/parser/expr.cp` (1,354) | `[✓]` | Pratt 优先级、后缀、调用、catch 消歧 |
| `cpc/src/parser/stmt.rs` | 1,215 | `cpc_cp/src/parser/stmt.cp` (1,387) | `[✓]` | 语句块、控制流、defer、for/while |
| `cpc/src/parser/decl.rs` | 2,029 | `cpc_cp/src/parser/decl.cp` + `decl_fn.cp` (2,002) | `[✓]` | 顶层声明、fn/import/export/enum/err |
| `cpc/src/parser/container.rs` | 1,115 | `cpc_cp/src/parser/container.cp` (1,063) | `[✓]` | class/struct/union/trait/impl/interface |
| `cpc/src/strict.rs` | 337 | `cpc_cp/src/strict.cp` (592) | `[✓]` | `--strict` / `--strict-raii` 静态纯净门禁 |
| `cpc/src/formatter.rs` | 664 | `cpc_cp/src/formatter.cp` (534) | `[✓]` | `cpc fmt` 4 空格格式化器 |

## Phase 1 — 模块解析、分析工具链与增量引擎

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/ast_visitor.rs` | 739 | `cpc_cp/src/ast_visitor.cp` (1,461) | `[✓]` | AST 通用遍历器 + AstWalkSummary |
| `cpc/src/brief.rs` | 833 | `cpc_cp/src/brief.cp` (810) | `[✓]` | `cpc brief` 联合门禁 + `zig ast-check` |
| `cpc/src/caps.rs` | 1,004 | `cpc_cp/src/caps.cp` (1,396) | `[✓]` | 能力审计 `--caps`/`--deny-ffi`/`--deny-unsafe` |
| `cpc/src/deadcode.rs` | 300 | `cpc_cp/src/deadcode.cp` (538) | `[✓]` | 死代码扫描 |
| `cpc/src/dcp.rs` | 484 | `cpc_cp/src/dcp.cp` (609) | `[✓]` | `.d.cp` 声明发射 |
| `cpc/src/resolver.rs` | 970 | `cpc_cp/src/resolver.cp` (1,470) | `[✓]` | 模块路径与 `cap:*` 解析 |
| `cpc/src/modular.rs` | 1,663 | `cpc_cp/src/modular.cp` + `modular_meta.cp` + `modular_pool.cp` (2,903) | `[✓]` | `--emit-dir` 增量模块化输出（`cpc-modular-v6`） |
| `cpc/src/symgraph.rs` | 2,545 | `cpc_cp/src/symgraph.cp` + `symgraph_query.cp` (2,425) | `[✓]` | `map`/`show --callers`/`affected` 符号图 |
| `cpc/src/incremental.rs` | 1,018 | `cpc_cp/src/incremental.cp` (1,264) | `[✓]` | Red-Green 增量引擎 |
| `cpc/src/daemon.rs` | 365 | `cpc_cp/src/daemon.cp` (814) | `[✓]` | Unix Socket 常驻守护进程 |
| `cpc/src/source_map.rs` | 204 | `cpc_cp/src/source_map.cp` (809) | `[✓]` | 源码映射发射（v1 + VLQ v3） |
| `cpc/src/scratch.rs` | 303 | `cpc_cp/src/scratch.cp` (260) | `[✓]` | 沙盒临时脚本校验 |

## Phase 2 — 语义分析（Sema）与代码生成（Codegen）

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/sema/mod.rs` | 1,959 | `cpc_cp/src/sema/{state,types,diag,mod}.cp` (2,859) | `[✓]` | Sema 入口与 Pass 0-3 编排 |
| `cpc/src/sema/decl.rs` | 976 | `cpc_cp/src/sema/decl.cp` (1,050) | `[✓]` | 声明检查 |
| `cpc/src/sema/stmt_expr.rs` | 2,174 | `cpc_cp/src/sema/stmt_expr.cp` + `expr_check.cp` (2,113) | `[✓]` | 语句与表达式语义检查 |
| `cpc/src/sema/type_infer.rs` | 1,573 | `cpc_cp/src/sema/type_infer.cp` (1,500) | `[✓]` | 56 表达式全量类型推导 |
| `cpc/src/sema/coerce.rs` | 1,587 | `cpc_cp/src/sema/coerce.cp` + `coerce_ext.cp` (1,807) | `[✓]` | 隐式转换与兼容性 |
| `cpc/src/sema/safety.rs` | 1,525 | `cpc_cp/src/sema/safety.cp` + `safety_raii.cp` (1,966) | `[✓]` | 借用/所有权/穷尽/Strict-RAII 语义安全 |
| `cpc/src/sema/macros.rs` | 1,456 | `cpc_cp/src/sema/macros.cp` (1,369) | `[✓]` | 宏与装饰器展开 |
| `cpc/src/codegen/mod.rs` | 3,779 | `cpc_cp/src/codegen/state.cp` + `mod.cp` (2,325) | `[✓]` | Codegen 主控与模块装配 |
| `cpc/src/codegen/prelude.rs` | 927 | `cpc_cp/src/codegen/prelude.cp` (1,481) | `[✓]` | Zig prelude + 30 项 ModuleFeatures 扫描 |
| `cpc/src/codegen/zig_escape.rs` | 239 | `cpc_cp/src/codegen/zig_escape.cp` (543) | `[✓]` | Zig 标识符/关键字转义 |
| `cpc/src/codegen/runtime_emit.rs` | 1,864 | `cpc_cp/src/codegen/runtime_emit.cp` + `runtime_entry.cp` (1,013) | `[✓]` | 运行时辅助、@arena 与 --fuzz 入口 |
| `cpc/src/codegen/types/mod.rs` | 1,173 | `cpc_cp/src/codegen/types_meta.cp` (1,473) | `[✓]` | 类型元数据、RAII/错误集/方法查询 |
| `cpc/src/codegen/types/map_type.rs` | 613 | `cpc_cp/src/codegen/types_map.cp` (1,084) | `[✓]` | CP → Zig 类型映射 |
| `cpc/src/codegen/types/infer_cp.rs` | 1,586 | `cpc_cp/src/codegen/types_infer.cp` + `types_infer_helper.cp` (1,898) | `[✓]` | CP 类型推导 |
| `cpc/src/codegen/types/infer_zig.rs` | 514 | `cpc_cp/src/codegen/types_infer_zig.cp` (574) | `[✓]` | Zig 表达式类型推导 |
| `cpc/src/codegen/decl_class.rs` | 972 | `cpc_cp/src/codegen/decl_class.cp` (878) | `[✓]` | class/struct/trait/impl/fn 降级 |
| `cpc/src/codegen/decl_enum.rs` | 477 | `cpc_cp/src/codegen/decl_enum.cp` (434) | `[✓]` | enum/err 降级 |
| `cpc/src/codegen/stmt.rs` | 4,242 | `cpc_cp/src/codegen/stmt*.cp` (3,183) | `[✓]` | 语句降级 |
| `cpc/src/codegen/expr/mod.rs` | 791 | `cpc_cp/src/codegen/expr/mod.cp` (1,097) | `[✓]` | 表达式分发 |
| `cpc/src/codegen/expr/ops.rs` | 1,409 | `cpc_cp/src/codegen/expr/ops.cp` (1,494) | `[✓]` | 一元/二元/赋值运算 |
| `cpc/src/codegen/expr/call.rs` | 2,544 | `cpc_cp/src/codegen/expr/call.cp` + `call_spawn.cp` (2,859) | `[✓]` | 函数/方法/spawn 调用 |
| `cpc/src/codegen/expr/builtin.rs` | 914 | `cpc_cp/src/codegen/expr/builtin.cp` (1,250) | `[✓]` | `@builtin` 内建降级 |
| `cpc/src/codegen/expr/control.rs` | 979 | `cpc_cp/src/codegen/expr/control.cp` (1,270) | `[✓]` | if/match/try 表达式 |
| `cpc/src/codegen/expr/error_flow.rs` | 1,553 | `cpc_cp/src/codegen/expr/error_flow*.cp` (2,002) | `[✓]` | `?`/`catch`/`errdefer` |
| `cpc/src/codegen/expr/iter_chain.rs` | 516 | `cpc_cp/src/codegen/expr/iter_chain.cp` (733) | `[✓]` | 迭代器链式融合 |
| `cpc/src/codegen/pattern.rs` | 2,676 | `cpc_cp/src/codegen/pattern.cp` + `pattern_emit.cp` (2,605) | `[✓]` | 模式匹配决策树降级 |
| `cpc/src/codegen/borrow.rs` | 3,819 | `cpc_cp/src/codegen/borrow*.cp` (2,275) | `[✓]` | RAII `~init()` 与借用插入 |
| `cpc/src/codegen/actor.rs` | 3,064 | `cpc_cp/src/codegen/actor.cp` + `actor_cps.cp` (1,756) | `[✓]` | Actor / CPS 无栈状态机 |

## Phase 3 — CLI、LSP/MCP、迁移器与自举验收

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/main.rs` | 1,615 | `cpc_cp/src/{main,cli,cli_ext}.cp` (1,872) | `[✓]` | 100% 全量 CLI 子命令对齐 |
| `cpc/src/lsp.rs` | 290 | `cpc_cp/src/lsp.cp` (948) | `[✓]` | JSON-RPC LSP 服务 |
| `cpc/src/mcp.rs` | 1,065 | `cpc_cp/src/mcp.cp` (907) | `[✓]` | MCP 协议服务 |
| `cpc/src/migrate/mod.rs` | 1,035 | `cpc_cp/src/migrate/mod.cp` (1,328) | `[✓]` | 迁移入口总编排 |
| `cpc/src/migrate/deps.rs` | 1,877 | `cpc_cp/src/migrate/deps*.cp` (2,340) | `[✓]` | 依赖图映射 |
| `cpc/src/migrate/registry.rs` | 894 | `cpc_cp/src/migrate/registry.cp` (1,051) | `[✓]` | 注册表映射 |
| `cpc/src/migrate/js_infer.rs` | 2,360 | `cpc_cp/src/migrate/js_infer*.cp` (2,213) | `[✓]` | JS/TS 类型推导 |
| `cpc/src/migrate/ts.rs` | 9,336 | `cpc_cp/src/migrate/ts*.cp` (6,334) | `[✓]` | TS→CP 迁移器 |
| `cpc/src/migrate/ts_test.rs` | 1,322 | `cpc_cp/test/testMigrateTsRs.cp` (451) + `ts_stmt.cp` | `[✓]` | TS/RS 迁移回归测试 |
| `cpc/src/migrate/rs.rs` | 2,605 | `cpc_cp/src/migrate/rs*.cp` (2,800) | `[✓]` | Rust→CP 迁移器 |
| `cpc/src/type_infer.rs` / `test_script.rs` | 1 | （占位旧文件，合并清除） | `[✓]` | 无需迁移 |
