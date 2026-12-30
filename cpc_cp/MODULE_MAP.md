# cpc → cpc_cp 1:1 模块无损迁移映射表 (MODULE_MAP)

> 追踪 `cpc/src/`（67 个 Rust 文件 / 96,202 LOC）向 `cpc_cp/src/` 的无损迁移状态。  
> 状态标记：`[ ]` 待迁移 · `[~]` 进行中 · `[P]` Phase 验收通过 · `[✓]` 全量自举验收通过

## Phase 0 — 核心前端（词法 / AST / 诊断 / 语法解析 / 严格门禁 / 格式化）✅ 已封板

> **Shadow Diff 实测（7,622 合法文件 0 误报，100.00% 对齐 Rust `cpc`）**：`cpc_cp/src/` 29/29 (`23.5ms`) · `lib/` 2,923/2,923 (`701.1ms`) · `cap/test/` 4,670/4,670 (`593.7ms`)  
> **速度基准**：单文件 62KB `diagnostic.cp` **2.94ms vs 41.72ms（14.20× 提速）**；29 文件批检 **24.4ms vs 538.2ms（22.04× 提速）**；全部 3 套测试经 `DebugAllocator` 实测 **0 泄漏**。

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/lib.rs` | 41 | `cpc_cp/src/span.cp` (110) | `[P]` | Span / LineIndex |
| `cpc/src/lexer.rs` | 511 | `cpc_cp/src/token.cp` (466) + `cpc_cp/src/lexer.cp` (1,064) | `[P]` | 100% Token 契约 + 零拷贝词法器 |
| `cpc/src/limits.rs` | 378 | `cpc_cp/src/limits.cp` (216) | `[P]` | 递归与体积保护上限 |
| `cpc/src/diagnostic.rs` | 1,318 | `cpc_cp/src/diagnostic.cp` (1,465) | `[P]` | AI-First 三段式诊断 + `--brief` + 17 条 `--fix` |
| `cpc/src/ast.rs` | 1,245 | `cpc_cp/src/ast.cp` (1,135) + `ast_pool.cp` (1,142) + `ast_dump.cp` (1,434) | `[P]` | 59 连续池扁平索引式 AST，0 泄漏 |
| `cpc/src/parser/mod.rs` | 1,100 | `cpc_cp/src/parser/state.cp` (685) | `[P]` | O(1) 栈快照前瞻（永不清错）+ 错误恢复 |
| `cpc/src/parser/types.rs` | 2,099 | `cpc_cp/src/parser/types.cp` (1,434) + `types_ext.cp` (786) | `[P]` | 全量类型解析 |
| `cpc/src/parser/pattern.rs` | 673 | `cpc_cp/src/parser/pattern.cp` (550) | `[P]` | 全量模式与范围模式 |
| `cpc/src/parser/primary.rs` | 2,521 | `cpc_cp/src/parser/primary.cp` (1,011) + `primary_lit.cp` (1,241) + `primary_util.cp` (706) | `[P]` | 主表达式、字面量、Lambda、Match |
| `cpc/src/parser/expr.rs` | 2,227 | `cpc_cp/src/parser/expr.cp` (1,354) | `[P]` | Pratt 优先级、后缀、调用、catch 消歧 |
| `cpc/src/parser/stmt.rs` | 1,215 | `cpc_cp/src/parser/stmt.cp` (1,387) | `[P]` | 语句块、控制流、defer、for/while |
| `cpc/src/parser/decl.rs` | 2,029 | `cpc_cp/src/parser/decl.cp` (934) + `decl_fn.cp` (1,068) | `[P]` | 顶层声明、fn/import/export/enum/err |
| `cpc/src/parser/container.rs` | 1,115 | `cpc_cp/src/parser/container.cp` (1,063) | `[P]` | class/struct/union/trait/impl/interface |
| `cpc/src/strict.rs` | 337 | `cpc_cp/src/strict.cp` (592) | `[P]` | `--strict` / `--strict-raii` 静态纯净门禁 |
| `cpc/src/formatter.rs` | 664 | `cpc_cp/src/formatter.cp` (534) | `[P]` | `cpc fmt` 4 空格格式化器 |

## Phase 1 — 模块解析、分析工具链与增量引擎

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/ast_visitor.rs` | 739 | `cpc_cp/src/ast_visitor.cp` (1,461) | `[P]` | AST 通用遍历器 + AstWalkSummary |
| `cpc/src/brief.rs` | 833 | `cpc_cp/src/brief.cp` (810) | `[P]` | `cpc brief` 联合门禁 + `zig ast-check` |
| `cpc/src/caps.rs` | 1,004 | `cpc_cp/src/caps.cp` (1,396) | `[P]` | 能力审计 `--caps`/`--deny-ffi`/`--deny-unsafe` |
| `cpc/src/deadcode.rs` | 300 | `cpc_cp/src/deadcode.cp` (538) | `[P]` | 死代码扫描 |
| `cpc/src/dcp.rs` | 484 | `cpc_cp/src/dcp.cp` (609) | `[P]` | `.d.cp` 声明发射 |
| `cpc/src/resolver.rs` | 970 | `cpc_cp/src/resolver.cp` (1,470) | `[P]` | 模块路径与 `cap:*` 解析 |
| `cpc/src/modular.rs` | 1,663 | `cpc_cp/src/modular.cp` (1,352) + `modular_meta.cp` (1,048) + `modular_pool.cp` (503) | `[P]` | `--emit-dir` 增量模块化输出（0 泄漏，6/6 E2E PASS） |
| `cpc/src/symgraph.rs` | 2,545 | `cpc_cp/src/symgraph.cp` (1,373) + `symgraph_query.cp` (1,052) | `[P]` | `map`/`show --callers`/`affected` 符号图 |
| `cpc/src/incremental.rs` | 1,018 | `cpc_cp/src/incremental.cp` (1,264) | `[P]` | Red-Green 增量引擎 |
| `cpc/src/daemon.rs` | 365 | `cpc_cp/src/daemon.cp` (814) | `[P]` | Unix Socket 常驻守护进程 |
| `cpc/src/source_map.rs` | 204 | `cpc_cp/src/source_map.cp` (809) | `[P]` | 源码映射发射（v1 + VLQ v3） |
| `cpc/src/scratch.rs` | 303 | `cpc_cp/src/scratch.cp` (260) | `[P]` | 沙盒临时脚本校验 |

## Phase 2 — 语义分析（Sema）与代码生成（Codegen）

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/sema/mod.rs` | 1,959 | `cpc_cp/src/sema/state.cp` (1,442) + `types.cp` (1,085) + `diag.cp` (244) + `mod.cp` (88) | `[P]` | Sema 入口与 Pass 0-3 编排（0 泄漏） |
| `cpc/src/sema/decl.rs` | 976 | `cpc_cp/src/sema/decl.cp` (1,050) | `[P]` | 声明检查 |
| `cpc/src/sema/stmt_expr.rs` | 2,174 | `cpc_cp/src/sema/stmt_expr.cp` (830) + `expr_check.cp` (1,283) | `[P]` | 语句与表达式语义检查 |
| `cpc/src/sema/type_infer.rs` | 1,573 | `cpc_cp/src/sema/type_infer.cp` (1,487) | `[P]` | 56 表达式全量类型推导 |
| `cpc/src/sema/coerce.rs` | 1,587 | `cpc_cp/src/sema/coerce.cp` (1,405) + `coerce_ext.cp` (402) | `[P]` | 隐式转换与兼容性（0 泄漏） |
| `cpc/src/sema/safety.rs` | 1,525 | `cpc_cp/src/sema/safety.cp` (1,360) + `safety_raii.cp` (606) | `[P]` | 借用/所有权/穷尽/Strict-RAII 语义安全 |
| `cpc/src/sema/macros.rs` | 1,456 | `cpc_cp/src/sema/macros.cp` (1,369) | `[P]` | 宏与装饰器展开（0 泄漏） |
| `cpc/src/codegen/mod.rs` | 3,779 | `cpc_cp/src/codegen/state.cp` (1,399) + `mod.cp` (926) | `[P]` | Codegen 主控与模块装配 |
| `cpc/src/codegen/prelude.rs` | 927 | `cpc_cp/src/codegen/prelude.cp` (1,479) | `[P]` | Zig prelude + 30 项 ModuleFeatures 扫描 |
| `cpc/src/codegen/zig_escape.rs` | 239 | `cpc_cp/src/codegen/zig_escape.cp` (543) | `[P]` | Zig 标识符/关键字转义 |
| `cpc/src/codegen/runtime_emit.rs` | 1,864 | `cpc_cp/src/codegen/runtime_emit.cp` (548) + `runtime_entry.cp` (465) | `[P]` | 运行时辅助、@arena 与 --fuzz 入口 |
| `cpc/src/codegen/types/mod.rs` | 1,173 | `cpc_cp/src/codegen/types_meta.cp` (1,473) | `[P]` | 类型元数据、RAII/错误集/方法查询 |
| `cpc/src/codegen/types/map_type.rs` | 613 | `cpc_cp/src/codegen/types_map.cp` (1,084) | `[P]` | CP → Zig 类型映射 |
| `cpc/src/codegen/types/infer_cp.rs` | 1,586 | `cpc_cp/src/codegen/types_infer.cp` (1,422) + `types_infer_helper.cp` (433) | `[P]` | CP 类型推导 |
| `cpc/src/codegen/types/infer_zig.rs` | 514 | `cpc_cp/src/codegen/types_infer_zig.cp` (574) | `[P]` | Zig 表达式类型推导 |
| `cpc/src/codegen/decl_class.rs` | 972 | `cpc_cp/src/codegen/decl_class.cp` (777) | `[P]` | class/struct/trait/impl/fn 降级 |
| `cpc/src/codegen/decl_enum.rs` | 477 | `cpc_cp/src/codegen/decl_enum.cp` (433) | `[P]` | enum/err 降级 |
| `cpc/src/codegen/stmt.rs` | 4,242 | `cpc_cp/src/codegen/stmt.cp` (689) + `stmt_loop.cp` (1,057) + `stmt_var.cp` (1,437) | `[P]` | 语句降级 |
| `cpc/src/codegen/expr/mod.rs` | 791 | `cpc_cp/src/codegen/expr/mod.cp` (1,097) | `[P]` | 表达式分发 |
| `cpc/src/codegen/expr/ops.rs` | 1,409 | `cpc_cp/src/codegen/expr/ops.cp` (1,477) | `[P]` | 一元/二元/赋值运算 |
| `cpc/src/codegen/expr/call.rs` | 2,544 | `cpc_cp/src/codegen/expr/call.cp` (1,445) + `call_spawn.cp` (1,411) | `[P]` | 函数/方法/spawn 调用 |
| `cpc/src/codegen/expr/builtin.rs` | 914 | `cpc_cp/src/codegen/expr/builtin.cp` (1,250) | `[P]` | `@builtin` 内建降级 |
| `cpc/src/codegen/expr/control.rs` | 979 | `cpc_cp/src/codegen/expr/control.cp` (1,270) | `[P]` | if/match/try 表达式 |
| `cpc/src/codegen/expr/error_flow.rs` | 1,553 | `cpc_cp/src/codegen/expr/error_flow.cp` (1,264) + `error_flow_init.cp` (738) | `[P]` | `?`/`catch`/`errdefer` |
| `cpc/src/codegen/expr/iter_chain.rs` | 516 | `cpc_cp/src/codegen/expr/iter_chain.cp` (733) | `[P]` | 迭代器链式融合 |
| `cpc/src/codegen/pattern.rs` | 2,676 | `cpc_cp/src/codegen/pattern.cp` (1,159) + `pattern_emit.cp` (1,437) | `[P]` | 模式匹配决策树降级 |
| `cpc/src/codegen/borrow.rs` | 3,819 | `cpc_cp/src/codegen/borrow.cp` (579) + `borrow_raii.cp` (566) + `borrow_check.cp` (1,130) | `[P]` | RAII `~init()` 与借用插入 |
| `cpc/src/codegen/actor.rs` | 3,064 | `cpc_cp/src/codegen/actor.cp` (1,039) + `actor_cps.cp` (709) | `[P]` | Actor / CPS 无栈状态机 |

## Phase 3 — CLI、LSP/MCP、迁移器与自举验收

| Rust 源文件 | Rust LOC | CP 目标文件 | 状态 | 备注 |
| :--- | ---: | :--- | :---: | :--- |
| `cpc/src/main.rs` | 1,615 | `cpc_cp/src/main.cp` + `cpc_cp/src/cli.cp` | `[ ]` | 全量 CLI 子命令对齐 |
| `cpc/src/lsp.rs` | 290 | `cpc_cp/src/lsp.cp` (948) | `[P]` | JSON-RPC LSP 服务（0 泄漏） |
| `cpc/src/mcp.rs` | 1,065 | `cpc_cp/src/mcp.cp` (907) | `[P]` | MCP 协议服务（0 泄漏） |
| `cpc/src/migrate/mod.rs` | 1,035 | `cpc_cp/src/migrate/mod.cp` (1,328) | `[P]` | 迁移入口总编排（0 泄漏） |
| `cpc/src/migrate/deps.rs` | 1,877 | `cpc_cp/src/migrate/deps.cp` (1,282) + `deps_resolve.cp` (1,058) | `[P]` | 依赖图映射（0 泄漏） |
| `cpc/src/migrate/registry.rs` | 894 | `cpc_cp/src/migrate/registry.cp` (1,051) | `[P]` | 注册表映射（0 泄漏） |
| `cpc/src/migrate/js_infer.rs` | 2,360 | `cpc_cp/src/migrate/js_infer.cp` (1,040) + `js_infer_expr.cp` (1,173) | `[P]` | JS/TS 类型推导（0 泄漏） |
| `cpc/src/migrate/ts.rs` | 9,336 | `cpc_cp/src/migrate/ts_{util,expr,stmt,decl}.cp` + `ts.cp` (6,334) | `[P]` | TS→CP 迁移器（0 泄漏） |
| `cpc/src/migrate/ts_test.rs` | 1,322 | `cpc_cp/test/testMigrateTsRs.cp` (451) + `ts_stmt.cp` | `[P]` | TS/RS 迁移回归测试（9/9 PASS） |
| `cpc/src/migrate/rs.rs` | 2,605 | `cpc_cp/src/migrate/rs_util.cp` (1,420) + `rs.cp` (1,380) | `[P]` | Rust→CP 迁移器（0 泄漏） |
| `cpc/src/type_infer.rs` / `test_script.rs` | 1 | （占位旧文件，合并清除） | `[✓]` | 无需迁移 |
