// Type definitions for CP

import { FindUpOptions, findUpInList } from "../../find-up/src/index.cp";
export fn pkgUp(opts: FindUpOptions, existing_paths: []string, out: []u8): usize?;
export fn pkgUpSync(cwd: string, existing_paths: []string, out: []u8): usize?;
