// Type definitions for CP

import { exists } from "cap:fs";
import { PackageMeta, RcConfig, EnvConfig, InstallAction, InstallPlan } from "./types.cp";
import { getDownloadUrl, localPrebuild, cachedPrebuild, packageOrigin } from "./util.cp";
export fn isUnsupportedElectron(opts: &RcConfig): bool;
export fn isNodeAddonPath(entry_name: &[]u8): bool;
export fn planInstall(allocator: std.mem.Allocator, pkg: &PackageMeta, opts: &RcConfig, env: &EnvConfig): !InstallPlan;
