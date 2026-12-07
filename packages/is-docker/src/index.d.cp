// Type definitions for CP

import { exists, readFile } from "cap:sys";
export fn hasDockerEnvFile(): bool;
export fn hasDockerInCgroup(): bool;
export fn isDockerFrom(has_env_file: bool, cgroup_contents: &[]u8): bool;
export fn isDocker(): bool;
