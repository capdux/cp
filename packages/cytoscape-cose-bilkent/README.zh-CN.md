[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cytoscape-cose-bilkent

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CoSE-Bilkent compound spring embedder layout extension for Cytoscape.js in pure CP

## 安装与导入

```bash
cap add cytoscape-cose-bilkent
```

```cp
import { defaultOptions } from "cytoscape-cose-bilkent";
```

## 核心导出 API

- `export enum CoseQuality`
- `export enum CoseAnimateMode`
- `export enum LayoutEventKind`
- `export fn defaultOptions(): CoseBilkentOptions;`
- `export fn applyUserOptions(options: CoseBilkentOptions): CoSEConstants;`
- `export fn register(): LayoutExtension;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`cytoscape-cose-bilkent@4.1.0`)，许可证：MIT
