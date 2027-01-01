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

### Phase 3 — 全 CLI 对齐、辅助工具收官与三阶段自举验收 ✅ 已完成并切换生产
- **交付模块**：`migrate/`（11 模块）、`lsp.cp`、`mcp.cp`、完整 `main.cp`/`cli.cp`/`cli_ext.cp`（100% 参数兼容 Rust `cpc`）。
- **已通过的终极自举与切换门禁（2027-01-01）**：
  1. `stage0`（Rust `cpc-stage0`）编译 `cpc_cp`（126 模块，`14,025 ms`）→ `bin/cpc_stage1`（44 MB）；
  2. `bin/cpc_stage1` 自编译 `cpc_cp`（`1,347 ms`，**10.5× 提速**）→ `bin/cpc_stage2`（44 MB）；
  3. `bin/cpc_stage2` 自编译 `cpc_cp`（`1,342 ms`）→ `Stage 2 == Stage 3`（**128/128 `.zig` 100% 字节级一致**）；
  4. 生产切换 5 大门禁全绿：`lib/` 2,917/2,917（100%）、`capsurf/wpt_native_runner.cp`（`490 ms`，11.3× 提速）、`bun/{test_command,bundle_v2}.cp`、`cap/test/testWebLargeBody.cp`（177 模块实编实跑 4/4 PASS）、`cap_cp`（441 模块实编实跑 `cap 2.0.0 (pure-cp)`）。

---

## 三、生产运维、日常自举发布与应急回滚指南

### 1. 二进制布局
- **默认主编译器**：`/root/.cap/bin/cpc` → `/data/dev/cp/cap/bin/cpc`（纯 CP 自举版 `cpc_cp v1.0.0-selfhost`）
- **灰度/显式别名**：`/root/.cap/bin/cpc-cp`（同步指向纯 CP 自举版）
- **Stage 0 冷启动与应急兜底**：`/root/.cap/bin/cpc-stage0` → `/data/dev/cp/cap/bin/cpc-stage0`（原 Rust `cpc 1.0.0`）

### 2. 日常修改与原子发布
```bash
# 1. 修改 cpc_cp/src/*.cp 后先跑单文件 Strict-RAII 检查
cpc check --brief --strict-raii cpc_cp/src/<mod>.cp
cpc brief --strict-raii cpc_cp/src/<mod>.cp

# 2. 纯 CP 自举构建并原子部署（debug 约 20s，release 约 4min）
bash scripts/sync_cpc.sh debug
bash scripts/sync_cpc.sh release

# 3. 重大改动执行三阶段不动点验收（Stage 2 == Stage 3）
systemd-run --scope --slice=agy.slice -p MemoryMax=16G -p TasksMax=128 bash cpc_cp/scripts/bootstrap_verify.sh
bash cpc_cp/scripts/shadow_codegen_verify.sh
```

### 3. 紧急回滚与 Stage 0 冷启动
```bash
# 如自举编译器发生阻断回归，1 秒回切 Rust Stage 0 冷备：
install -m 755 /data/dev/cp/cap/bin/cpc-stage0 /data/dev/cp/cap/bin/cpc.tmp.$$ && mv -f /data/dev/cp/cap/bin/cpc.tmp.$$ /data/dev/cp/cap/bin/cpc

# 或重新编译并回切 Rust 默认版：
bash scripts/sync_cpc.sh rust-default release

# 仅更新 Rust Stage 0 冷备（不覆盖纯 CP 默认编译器）：
bash scripts/sync_cpc.sh rust release
```

