// Type definitions for CP

import { File as ConfigFile, Metadata, InitOptions } from "../../gix-config/src/index.cp";
import { Ignore, FetchRecurse, Branch, Update } from "./config.cp";
import { IsActivePlatform } from "./is_active_platform.cp";
import { SubmoduleUrl, SubmoduleActiveEntry, collectModuleNames, findNameByPath, lookupTryPath, lookupPath, lookupUrl, lookupUpdate, lookupBranch, lookupFetchRecurse, lookupIgnore, lookupShallow, evaluateNamesAndActiveState } from "./access.cp";
export class SubmoduleFile {
    alloc: std.mem.Allocator,
    config: &mut ConfigFile,
    config_path_buf: ([]u8)?,
    module_names: std.StringHashMapUnmanaged(u8),
    overridden_updates: std.StringHashMapUnmanaged(u8),
    fn fromBytes(alloc: std.mem.Allocator, bytes: &[]u8, config_path: (&[]u8)?, override_config: (&mut ConfigFile)?): !SubmoduleFile;
    fn deinit(_: auto);
    fn appendSubmoduleOverrides(_: auto, override_config: &mut ConfigFile): !void;
    fn configPtr(_: auto): &mut ConfigFile;
    fn configPath(): (&[]u8)?;
    fn names(_: auto): !std.ArrayListUnmanaged([]u8);
    fn nameByPath(_: auto, relative_path: &[]u8): !([]u8)?;
    fn tryPath(_: auto, name: &[]u8): !([]u8)?;
    fn path(_: auto, name: &[]u8): ![]u8;
    fn url(_: auto, name: &[]u8): !SubmoduleUrl;
    fn update(_: auto, name: &[]u8): !Update?;
    fn branch(_: auto, name: &[]u8): !Branch?;
    fn fetchRecurse(_: auto, name: &[]u8): !FetchRecurse?;
    fn ignore(_: auto, name: &[]u8): !Ignore?;
    fn shallow(_: auto, name: &[]u8): !bool?;
    fn isActivePlatform(_: auto, super_config: &mut ConfigFile): !IsActivePlatform;
    fn namesAndActiveState(_: auto, super_config: &mut ConfigFile): !std.ArrayListUnmanaged(SubmoduleActiveEntry);
}

