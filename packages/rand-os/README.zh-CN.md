[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rand-os

> 版本：`0.2.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Interface to the random number generator of the operating system (OsRng)

## 安装与导入

```bash
cap add rand-os
```

```cp
import { getrandom } from "rand-os";
```

## 核心导出 API

- `export enum OsRngErrorKind`
- `export fn getrandom(dest: []u8): OsRngError?;`
- `export fn nextU32ViaFill(rng: &mut OsRng): u32;`
- `export fn nextU64ViaFill(rng: &mut OsRng): u64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rand_os@0.2.2`)，许可证：MIT OR Apache-2.0
