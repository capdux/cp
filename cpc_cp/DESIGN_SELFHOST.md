# cpc_cp — CP 自举编译器架构设计 (Self-Hosting Design)

> **目标**：将 Rust 版 `cpc`（67 文件 / 96,202 LOC）无损、高保真、高性能地迁移为 100% Safe CP 自举编译器 `cpc_cp`，并最终通过 `stage0 (Rust cpc) → stage1 (cpc_cp) → stage2 (cpc_cp 编译 cpc_cp)` 字节级一致验证。

---

## 一、核心架构原则

1. **扁平索引式节点池 AST（Indexed Arena / SoA-Ready AST）**：
   - 彻底告别 Rust `Box<Expr>` / `Vec<Stmt>` 零散堆指针；
   - 所有 AST 节点存放在 `AstPool` 拥有的连续 `ManagedVec<T>` 节点池中，子节点通过 4 字节 `u32` 句柄引用（`NO_NODE: u32 = 0xFFFFFFFF`），列表通过 `(start: u32, len: u32)` 索引切片存入统一的 `u32` 索引池（`extra_ids: ManagedVec<u32>`）或专用列表池；
   - 词法/语法字符串统一存放在 `StringArena`（连续 `OwnedBytes` 字节池 + `(start: u32, len: u32)` 切片句柄）或直接零拷贝指向源码 `[]const u8`；
   - 收益：零递归析构、缓存友好、释放整棵 AST 仅需释放数个连续缓冲，目标转译速度较 Rust `cpc` 提升 **3×–10×**。
2. **Strict-RAII 零手动堆铁律**：
   - 所有 `cpc_cp/src/*.cp` 必须 **100% 通过 `cpc check --strict-raii` 与 `cpc brief --strict-raii` 0 违规**；
   - 统一使用 `cap:col` 的 `ManagedVec<T>` / `OwnedBytes` / `ManagedStringMap<V>` / `ManagedAutoMap<K, V>`；禁用裸 `alloc.*`、`std.ArrayListUnmanaged`、`var`、`zig{}`、`*anyopaque`。
3. **模块化规模红线**：
   - 单 `.cp` 文件严格控制在 `≤ 1,500` 行；
   - Rust 侧超大文件（如 `codegen/stmt.rs` 4.2k、`codegen/borrow.rs` 3.8k、`parser/primary.rs` 2.5k）拆分为清晰的同领域子模块，并在 [`MODULE_MAP.md`](MODULE_MAP.md) 中精确登记映射关系。
4. **CP 语言缺陷反向闭环机制**：
   - 迁移过程中若发现 CP 语言或 Rust `cpc` 存在表达力/语义/代码生成短板（如 `match` 穷尽检查、泛型推断、递归结构人体工学、Strict-RAII 误报等），立即在 Rust `cpc/src`（同步 `cpc_dev/src`）修复优化，再继续推进 `cpc_cp`。
5. **热修独立并行隔离**：
   - 下游仓（`capsurf`/`bun`/`capdux`/`capcode`/`capchat`/`capflow`/`capbim` 等）热修工单由独立子智能体在 `cpc/src` 极速闭环，不阻塞 `cpc_cp` 主线，修复完成后同步合入 `cpc_cp` 保持 1:1 零漂移。

---

## 二、分阶段无损演进路线

### Phase 0 — 前端试金石与全仓影子对拍（当前阶段）
- **交付模块**：
  - `src/span.cp`、`src/token.cp`、`src/limits.cp`
  - `src/lexer.cp`（100% 对齐 `cpc/src/lexer.rs`，含 `\\` 多行字符串、模板串、字符字面量、数值下划线/后缀、`@"..."` 标识符）
  - `src/diagnostic.cp`（AI-First 三段式诊断、`--brief` 根因聚合与级联折叠、`--json`、`--fix`）
  - `src/ast.cp` + `src/ast_pool.cp`（全量 CP AST 节点池，1:1 覆盖 `cpc/src/ast.rs` 全部 Decl/Stmt/Expr/Type/Pattern）
  - `src/parser/`（`mod.cp`、`types.cp`、`pattern.cp`、`primary.cp`、`expr.cp`、`stmt.cp`、`decl.cp`、`container.cp`）
  - `src/strict.cp`、`src/formatter.cp`、`src/main.cp`（Phase 0 CLI：`lex`/`parse`/`check`/`fmt`）
- **退出门禁**：
  1. 全部 `.cp` 通过 `cpc check --strict-raii` & `cpc brief --strict-raii` 0 违规；
  2. 单元测试覆盖全部词法/语法/诊断/格式化场景并实跑通过；
  3. **Shadow Diff 影子对拍**：对 `lib/` 与 `cap/test/` 跑批量对拍，验证 Rust `cpc check` vs `cpc_cp check` 报错集合与通过率一致，同时采集解析耗时基准。

### Phase 1 — 只读分析工具链与模块解析全量对齐
- **交付模块**：`resolver.cp`、`brief.cp`、`caps.cp`、`deadcode.cp`、`dcp.cp`、`symgraph.cp`、`source_map.cp`、`incremental.cp`、`daemon.cp`、`modular.cp`、`ast_visitor.cp`、`scratch.cp`。
- **退出门禁**：`cpc_cp` 完整支持 `check` / `brief` / `fmt` / `fix` / `map` / `show` / `affected` / `dcp` / `daemon` 子命令，并与 Rust `cpc` 在真实项目上结果一致。

### Phase 2 — 语义分析、借用检查与 Zig 代码生成全量迁移
- **交付模块**：
  - `src/sema/`（`mod.cp`、`decl.cp`、`stmt_expr.cp`、`type_infer.cp`、`coerce.cp`、`safety.cp`、`macros.cp`）
  - `src/codegen/`（`mod.cp`、`prelude.cp`、`zig_escape.cp`、`runtime_emit.cp`、`types/`、`decl_class.cp`、`decl_enum.cp`、`stmt.cp`、`expr/`、`pattern.cp`、`borrow.cp`、`actor.cp`）
- **退出门禁**：`cpc_cp --lib` 生成的 `.zig` 在 `cap/test/` 与 `lib/` 上 100% 通过 `zig ast-check` 与运行期断言，覆盖全部 CP 特性（RAII `~init()`、借用检查、错误传播 `?`/`!`、Actor/CPS、`spawn.cpu`、泛型、`@arena`、`@comptime`）。

### Phase 3 — 全 CLI 对齐、辅助工具收官与三阶段自举验收
- **交付模块**：`migrate/`（按需拆分迁入或插件化）、`lsp.cp`、`mcp.cp`、完整 `main.cp` CLI（100% 参数兼容 Rust `cpc`）。
- **终极自举门禁**：
  1. `stage0`（Rust `cpc`）编译 `cpc_cp` → 产出 `bin/cpc_stage1`；
  2. `bin/cpc_stage1` 编译 `cpc_cp` → 产出 `bin/cpc_stage2`；
  3. `bin/cpc_stage2` 编译 `cpc_cp` → 产出 `bin/cpc_stage3`；
  4. **验证 `stage2` 与 `stage3` 生成的 `.zig` 字节级 100% 一致（Self-Hosting Fixed Point）**；
  5. 用 `cpc_stage2` 全量编译并实跑代表性回归测试与 `verify_ecosystem_integrity.py` 全部门禁。
