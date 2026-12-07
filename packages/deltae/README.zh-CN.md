[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# deltae

> 版本：`0.3.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CIE76, CIE94 (Graphics & Textiles), CIEDE2000, and CMC(l:c) perceptual color difference (Delta E) calculator with CIE Lab, Lch, and XYZ conversions for CP

## 安装与导入

```bash
cap add deltae
```

```cp
import { delta } from "deltae";
```

## 核心导出 API

- `export enum Ordering`
- `export fn delta(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`deltae@0.3.2`)，许可证：MIT
