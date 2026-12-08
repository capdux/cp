// Source: crates.io/keyring@4.2.0 (https://github.com/open-source-cooperative/keyring-rs, MIT OR Apache-2.0) | Upstream LOC: 521 -> CP LOC: 556 (106.7%)
// All-in-One Cross-Platform Keyring: v1 Entry API and CLI multi-store manager.

import * as core from "./core.cp";
import * as v1 from "./v1.cp";
import * as cli from "./cli.cp";

export {
    core,
    v1,
    cli,
};

pub const KeyringError = core.KeyringError;
pub const ErrorDetail = core.ErrorDetail;
pub const StoreConfig = core.StoreConfig;
pub const CredentialStore = core.CredentialStore;
pub const Entry = v1.Entry;
pub const NAMED_STORES = cli.NAMED_STORES;
pub const useNamedStore = cli.useNamedStore;
pub const useNamedStoreWithModifiers = cli.useNamedStoreWithModifiers;
pub const useNativeStore = cli.useNativeStore;
pub const useSampleStore = cli.useSampleStore;
pub const useAppleKeychainStore = cli.useAppleKeychainStore;
pub const useAppleProtectedStore = cli.useAppleProtectedStore;
pub const useLinuxKeyutilsStore = cli.useLinuxKeyutilsStore;
pub const useDbusSecretServiceStore = cli.useDbusSecretServiceStore;
pub const useZbusSecretServiceStore = cli.useZbusSecretServiceStore;
pub const useWindowsNativeStore = cli.useWindowsNativeStore;
pub const useAndroidNativeStore = cli.useAndroidNativeStore;
pub const useSqliteStore = cli.useSqliteStore;
pub const releaseStore = cli.releaseStore;
pub const storeInfo = cli.storeInfo;
pub const internalize = cli.internalize;
