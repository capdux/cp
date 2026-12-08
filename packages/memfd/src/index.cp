// Source: crates.io/memfd@0.6.6 (https://github.com/lucab/memfd-rs, MIT OR Apache-2.0) | Upstream LOC: 416 -> CP LOC: 379 (91.1%)
// Linux memfd_create and file sealing library in pure CP.

import * as errors_mod from "./errors.cp";
import * as sealing_mod from "./sealing.cp";
import * as memfd_mod from "./memfd.cp";

export {
    errors_mod,
    sealing_mod,
    memfd_mod,
};

pub const MemfdError = errors_mod.MemfdError;
pub const ErrorKind = errors_mod.ErrorKind;
pub const ErrorInfo = errors_mod.ErrorInfo;
pub const FileSeal = sealing_mod.FileSeal;
pub const SealsHashSet = sealing_mod.SealsHashSet;
pub const HugetlbSize = memfd_mod.HugetlbSize;
pub const MemfdOptions = memfd_mod.MemfdOptions;
pub const Memfd = memfd_mod.Memfd;
pub const isMemfd = memfd_mod.isMemfd;
