[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# robust-predicates

> 版本：`3.0.3` | 许可证：`Unlicense` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast robust adaptive-precision geometric predicates (orient2d, orient3d, incircle, insphere) — npm robust-predicates 1:1 port in pure CP

## 安装与导入

```bash
cap add robust-predicates
```

```cp
import { fabs } from "robust-predicates";
```

## 核心导出 API

- `export fn fabs(x: f64): f64;`
- `export fn finadd(pair: &mut FinPair, finlen: usize, alen: usize, a: &[]f64): usize;`
- `export fn sum(elen: usize, e: &[]f64, flen: usize, f: &[]f64, h: []f64): usize;`
- `export fn sumThree(alen: usize, a: &[]f64, blen: usize, b: &[]f64, clen: usize, c: &[]f64, tmp: []f64, out: []f64): usize;`
- `export fn scale(elen: usize, e: &[]f64, b: f64, h: []f64): usize;`
- `export fn negate(elen: usize, e: []f64): usize;`
- `export fn estimate(elen: usize, e: &[]f64): f64;`
- `export fn orient2dadapt(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, detsum: f64): f64;`
- `export fn orient2d(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;`
- `export fn orient2dfast(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64): f64;`
- `export fn tailinit(xtail: f64, ytail: f64, ax: f64, ay: f64, bx: f64, by: f64, a: []f64, b: []f64): usize;`
- `export fn tailadd(pair: &mut FinPair, finlen_in: usize, a: f64, b: f64, k: f64, z: f64): usize;`
- `export fn orient3dadapt(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64, permanent: f64): f64;`
- `export fn orient3d(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64): f64;`
- `export fn orient3dfast(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64): f64;`
- `export fn incircleadapt(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, dx: f64, dy: f64, permanent: f64): f64;`
- `export fn incircle(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, dx: f64, dy: f64): f64;`
- `export fn incirclefast(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, dx: f64, dy: f64): f64;`
- `export fn sumThreeScale(a: &[]f64, b: &[]f64, c: &[]f64, az: f64, bz: f64, cz: f64, out: []f64): usize;`
- `export fn liftexact(alen: usize, a: &[]f64, blen: usize, b: &[]f64, clen: usize, c: &[]f64, dlen: usize, d: &[]f64, x: f64, y: f64, z: f64, out: []f64): usize;`
- `export fn insphereexact(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64, ex: f64, ey: f64, ez: f64): f64;`
- `export fn liftadapt(a: &[]f64, b: &[]f64, c: &[]f64, az: f64, bz: f64, cz: f64, x: f64, y: f64, z: f64, out: []f64): usize;`
- `export fn insphereadapt(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64, ex: f64, ey: f64, ez: f64, permanent: f64): f64;`
- `export fn insphere(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64, ex: f64, ey: f64, ez: f64): f64;`
- `export fn inspherefast(ax: f64, ay: f64, az: f64, bx: f64, by: f64, bz: f64, cx: f64, cy: f64, cz: f64, dx: f64, dy: f64, dz: f64, ex: f64, ey: f64, ez: f64): f64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`robust-predicates@3.0.3`)，许可证：Unlicense
