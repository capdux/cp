// Source: crates.io/include_dir@0.7.4 (https://github.com/Michael-F-Bryan/include_dir, MIT) | Upstream LOC: 415 -> CP LOC: 391 (94.2%)
// Embed and query directory trees in pure CP.

import * as metadata_mod from "./metadata.cp";
import * as tree_mod from "./tree.cp";

export {
    metadata_mod,
    tree_mod,
};

pub const Duration = metadata_mod.Duration;
pub const Metadata = metadata_mod.Metadata;
pub const IncludeDirError = tree_mod.IncludeDirError;
pub const File = tree_mod.File;
pub const DirEntryTag = tree_mod.DirEntryTag;
pub const DirEntry = tree_mod.DirEntry;
pub const FileIterator = tree_mod.FileIterator;
pub const SubDirIterator = tree_mod.SubDirIterator;
pub const Globs = tree_mod.Globs;
pub const Dir = tree_mod.Dir;
