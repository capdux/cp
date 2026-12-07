[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-docker

> 版本：`0.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if the process is running inside a Docker container

## 安装与导入

```bash
cap add is-docker
```

```cp
import { hasDockerEnvFile } from "is-docker";
```

## 核心导出 API

- `export fn hasDockerEnvFile(): bool;`
- `export fn hasDockerInCgroup(): bool;`
- `export fn isDockerFrom(has_env_file: bool, cgroup_contents: &[]u8): bool;`
- `export fn isDocker(): bool;`
