# CapPage 前端按需动态加载协议规范（`cap` × `capdux.org` × CapPage Actor × `base/module.js`）

> **版本**：v1.0 (2026-12-06)  
> **协同方**：`cp_agy`（`cap` 工具链：双源安装、DAG 扁平化、单包 Rspack 预打包、`capdux.org` 专属发布、`cap deploy` 预热）、`cappage_agy`（CapPage 后端 CP Actor + 前端 `packages/base/src/module.js` & `dep-tree.js`）、`capdux_agy`（Capdux BEAM 运行时加载 CapPage Actor 与本地边缘缓存）。

---

## 一、三大标准化随包产物（仅发布至 `capdux.org`）

### 1. `cap.json`（替代 `package.json`）
由 `cap` 在镜像/发布前端包到 `capdux.org` 时自动合成，保留精确锁定依赖版本并标记增强产物。

### 2. `cap.dag.json`（拓扑后序扁平化依赖 DAG — 极小体积 + O(N) Diff）
叶子依赖在前、上层依赖在后，无重复节点：
```json
{
  "v": 1,
  "pkg": "@shop/cart@1.2.0",
  "h": "sha256-AbC...",
  "dag": [
    ["cap-icons@1.1.0", 8120, "sha256-111..."],
    ["@wiajs/dom@1.7.11", 19400, "sha256-222..."],
    ["@wiajs/core@2.1.0", 34200, "sha256-333..."],
    ["@cappage/ui@2.2.0", 42180, "sha256-444..."]
  ]
}
```
- 浏览器 `base/dep-tree.js` 只需 O(N) 线性 Diff：
  `const missing = dag.filter(([id]) => !loaded.has(id)).map(([id]) => id)`。

### 3. `cap.bundle.json`（单包独立 Rspack 预打包模块字典 — 直通 `base/module.js`）
- 打包配置严格对齐 `apbma/rspack.config.js`：`chunkIds: 'named'`、`moduleIds: 'named'`、`concatenateModules: false`、`usedExports: false`、`SwcJsMinimizerRspackPlugin`（`ecma: 2022`, `passes: 2`, `comments: false`）。
- 所有 `dependencies`/`peerDependencies` 外部化（`externals`）并改写为带版本 ID（`__webpack_require__("@wiajs/core@2.1.0")`）。
- 产物格式（直接兼容 `packages/base/src/module.js` 的 `add(ms)`）：
```json
{
  "id": "@wiajs/core@2.1.0",
  "h": "sha256-333...",
  "m": {
    "@wiajs/core@2.1.0": "function(r,t,a){...}",
    "@wiajs/core@2.1.0/util/tool.js": "function(r,t,a){...}"
  }
}
```

---

## 二、CapPage 后端 Actor 接口契约（交付方：`cappage_agy`，由 Capdux BEAM 加载）

1. **`GET /v1/pages/:ref/dag`**（如 `/v1/pages/@shop/cart@1.2.0/dag`）
   - 返回目标 Page/包的 `cap.dag.json`，响应头：`Cache-Control: public, max-age=31536000, immutable`。
2. **`POST /v1/deps/bundle`**
   - 请求体：`{ "missing": ["cap-icons@1.1.0", "@wiajs/core@2.1.0"] }`
   - 行为：按 `missing` 顺序从 Capdux 本地缓存读取各包的 `cap.bundle.json`（**运行时绝不执行 rspack 打包**）；若某个包未命中本地缓存，透明回源 `https://capdux.org/api/v1/pkg/<encoded_name>/<ver>/cap.bundle.json` 拉取并回填本地缓存。
   - 响应体：合并为紧凑 JSON 数组 `[{ "id": "...", "h": "...", "m": { ... } }, ...]`，并按 `Accept-Encoding`（优先 `br` / `zstd` / `gzip`）压缩下发。
3. **`POST /v1/internal/deps/warm`**（由 `cap deploy` 在部署前端+后端项目时触发）
   - 请求体：`{ "app": "<app>", "dag": [["cap-icons@1.1.0", 8120, "sha256-..."], ...] }`
   - 行为：并发从 `capdux.org` 预拉取缺失的 `cap.bundle.json` 并写入 Capdux 本地缓存，返回 `{ "ok": true, "warmed": N, "cached": M }`。

---

## 三、前端 `packages/base` 对齐要求（交付方：`cappage_agy`）

1. `packages/base/src/dep-tree.js`：支持解析 `cap.dag.json` 的扁平元组 `dag: [[id, size, hash], ...]` 执行 O(N) Diff。
2. `packages/base/src/module.js`：新增 `addBundles(bundles)`，批量遍历后端返回的 `[bundle, ...]` 写入 `PersistentDepCache` 并调用 `add(b.m)` 注册到 `_m`，支持多版本隔离 `load("pkg@ver")`。
