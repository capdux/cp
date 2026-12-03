// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB KeyRange (only, lowerBound, upperBound, bound) with open/closed bounds and includes().

import { IDBError } from "./types.cp";
import { IDBKey } from "./key.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IDBKeyRange {
    pub lower: IDBKey? = null,
    pub upper: IDBKey? = null,
    pub lower_open: bool = false,
    pub upper_open: bool = false,

    pub static fn all(): IDBKeyRange {
        return IDBKeyRange {
            lower: null,
            upper: null,
            lower_open: false,
            upper_open: false,
        };
    }

    pub static fn only(key: IDBKey): IDBKeyRange! {
        key.validate()?;
        return IDBKeyRange {
            lower: key,
            upper: key,
            lower_open: false,
            upper_open: false,
        };
    }

    pub static fn lowerBound(lower: IDBKey, open: bool): IDBKeyRange! {
        lower.validate()?;
        return IDBKeyRange {
            lower: lower,
            upper: null,
            lower_open: open,
            upper_open: false,
        };
    }

    pub static fn upperBound(upper: IDBKey, open: bool): IDBKeyRange! {
        upper.validate()?;
        return IDBKeyRange {
            lower: null,
            upper: upper,
            lower_open: false,
            upper_open: open,
        };
    }

    pub static fn bound(lower: IDBKey, upper: IDBKey, lower_open: bool, upper_open: bool): IDBKeyRange! {
        lower.validate()?;
        upper.validate()?;
        const cmp = IDBKey.compare(lower, upper);
        if (cmp > 0) {
            return IDBError.DataError;
        }
        if (cmp == 0 && (lower_open || upper_open)) {
            return IDBError.DataError;
        }
        return IDBKeyRange {
            lower: lower,
            upper: upper,
            lower_open: lower_open,
            upper_open: upper_open,
        };
    }

    pub fn validate(): void! {
        if (lo := _.lower) {
            lo.validate()?;
        }
        if (hi := _.upper) {
            hi.validate()?;
        }
        if (lo := _.lower) {
            if (hi := _.upper) {
                const cmp = IDBKey.compare(lo, hi);
                if (cmp > 0) {
                    return IDBError.DataError;
                }
                if (cmp == 0 && (_.lower_open || _.upper_open)) {
                    return IDBError.DataError;
                }
            }
        }
    }

    pub fn includes(key: IDBKey): bool {
        if (lo := _.lower) {
            const cmp = IDBKey.compare(key, lo);
            if (_.lower_open) {
                if (cmp <= 0) return false;
            } else {
                if (cmp < 0) return false;
            }
        }
        if (hi := _.upper) {
            const cmp = IDBKey.compare(key, hi);
            if (_.upper_open) {
                if (cmp >= 0) return false;
            } else {
                if (cmp > 0) return false;
            }
        }
        return true;
    }
}
