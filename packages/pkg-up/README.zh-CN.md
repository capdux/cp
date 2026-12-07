[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pkg-up

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Find the closest package.json file by walking up parent directories (reuses find-up)

## 安装与导入

```bash
cap add pkg-up
```

```cp
import { pkgUp } from "pkg-up";
```

## 核心导出 API

- `export fn pkgUp(opts: FindUpOptions, existing_paths: []string, out: []u8): usize?;`
- `export fn pkgUpSync(cwd: string, existing_paths: []string, out: []u8): usize?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`pkg-up@5.0.0`)，许可证：MIT
