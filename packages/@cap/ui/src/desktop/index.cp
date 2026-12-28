// Origin: Ported from _ref/blood/pkg/ui/desktop/package.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified barrel exports for `@cap/ui/desktop`: desktop dialogs/URL/reveal/notification/clipboard
// contracts & validators (`desktop`), system theme/dark-mode/reduced-motion observer & live host +
// secure credential store (`system`), and in-memory test double + memory pressure monitor (`memory`).

export {
    MAX_INPUT_BYTES, MAX_URL_BYTES, MAX_CLIPBOARD_FILES_BYTES, MAX_CLIPBOARD_PNG_BYTES,
    MAX_CLIPBOARD_TEXT_BYTES, MAX_NOTIFICATION_CLICKS, MAX_RESULT_BYTES,
    DesktopError, DesktopErrorKind, DesktopErrorInfo,
    OwnedStringSpan, OwnedStringList,
    OpenFileOptions, SaveFileOptions, Notification,
    ClipboardKind, ClipboardData,
    validateText, validateExtensions, validateOpenOptions, validateSaveOptions,
    validateDockBadge, validateNotificationIdentifier, validateNotification,
    isAbsoluteRevealPath, validateRevealPath, validateClipboardFiles,
    validateClipboardPng, validateOpenUrl,
    encodeExtensions, encodeNulPaths, decodeNulPaths, decodeSingleUtf8,
} from "./desktop.cp";

export {
    SystemAppearance, SystemPrefs, SystemPrefsDiff, SystemPrefsCallbackFn,
    SystemPrefsListener, SystemPrefsEvent, SystemPrefsObserver,
    DESKTOP_OK, DESKTOP_CANCELLED, DESKTOP_ERR_UNSUPPORTED, DESKTOP_ERR_INVALID_URL,
    DESKTOP_ERR_INVALID_ARG, DESKTOP_ERR_FAILED, DESKTOP_ERR_NO_APP, DESKTOP_ERR_NO_BUNDLE,
    OPEN_FLAG_FILES, OPEN_FLAG_DIRS, OPEN_FLAG_MULTI,
    desktopStatusToError, DesktopHostVTable, LiveDesktopHost,
    MAX_CREDENTIAL_KEY_BYTES, MAX_CREDENTIAL_SECRET_BYTES,
    CRED_OK, CRED_ERR_NOT_FOUND, CRED_ERR_ACCESS_DENIED, CRED_ERR_INVALID_KEY,
    CRED_ERR_INVALID_SECRET, CRED_ERR_BUFFER_TOO_SMALL, CRED_ERR_FAILED,
    CredentialError, CredentialErrorKind,
    validateCredentialKey, validateCredentialSecret, credStatusToError, zeroizeBytes,
    CredStoreVTable, LiveKeychainCredStore, MemoryCredStore, CredStore,
} from "./system.cp";

export {
    MemoryLevel, MemoryBudgetConfig, MemorySample, TrimCallbackFn,
    TrimRegistration, TrimReport, MemoryPressureMonitor,
    MemoryDesktopHost,
} from "./memory.cp";
