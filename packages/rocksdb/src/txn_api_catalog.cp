// packages/rocksdb/src/txn_api_catalog.cp — RocksDB Transaction & TransactionDB API Specification Catalog

const std = @import("std");

pub struct TxnApiSpec {
    pub method_name: []const u8;
    pub module_group: []const u8;
    pub doc_summary: []const u8;
    pub requires_write: bool;
    pub cf_aware: bool;
}

pub const TXN_API_COUNT: usize = 30;

// Write all batched keys to the DB atomically.
// May return any error that could be returned by `DB::write`.
// If this transaction was created by a [`TransactionDB`], an error of
// the [`Expired`] kind may be returned if this transaction has
// lived longer than expiration time in [`TransactionOptions`].
// If this transaction was created by an [`OptimisticTransactionDB`], an error of
pub fn txnSpecCommit(): TxnApiSpec {
    return TxnApiSpec { method_name: "commit", module_group: "txn", doc_summary: "Write all batched keys to the DB atomically.", requires_write: true, cf_aware: false };
}

// Returns snapshot associated with transaction if snapshot was enabled in [`TransactionOptions`].
// Otherwise, returns a snapshot with `nullptr` inside which doesn't affect read operations.
// [`TransactionOptions`]: crate::TransactionOptions
pub fn txnSpecSnapshot(): TxnApiSpec {
    return TxnApiSpec { method_name: "snapshot", module_group: "txn", doc_summary: "Returns snapshot associated with transaction if snapshot was enabled in [`TransactionOptions`].", requires_write: false, cf_aware: false };
}

// Discard all batched writes in this transaction.
pub fn txnSpecRollback(): TxnApiSpec {
    return TxnApiSpec { method_name: "rollback", module_group: "txn", doc_summary: "Discard all batched writes in this transaction.", requires_write: true, cf_aware: false };
}

// Record the state of the transaction for future calls to [`rollback_to_savepoint`].
// May be called multiple times to set multiple save points.
// [`rollback_to_savepoint`]: Self::rollback_to_savepoint
pub fn txnSpecSetSavepoint(): TxnApiSpec {
    return TxnApiSpec { method_name: "set_savepoint", module_group: "txn", doc_summary: "Record the state of the transaction for future calls to [`rollback_to_savepoint`].", requires_write: true, cf_aware: false };
}

// Undo all operations in this transaction since the most recent call to [`set_savepoint`]
// and removes the most recent [`set_savepoint`].
// Returns error if there is no previous call to [`set_savepoint`].
// [`set_savepoint`]: Self::set_savepoint
pub fn txnSpecRollbackToSavepoint(): TxnApiSpec {
    return TxnApiSpec { method_name: "rollback_to_savepoint", module_group: "txn", doc_summary: "Undo all operations in this transaction since the most recent call to [`set_savepoint`]", requires_write: true, cf_aware: false };
}

// Return the values associated with the given keys.
pub fn txnSpecMultiGet(): TxnApiSpec {
    return TxnApiSpec { method_name: "multi_get", module_group: "txn", doc_summary: "Return the values associated with the given keys.", requires_write: false, cf_aware: false };
}

// Return the values associated with the given keys using read options.
pub fn txnSpecMultiGetOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "multi_get_opt", module_group: "txn", doc_summary: "Return the values associated with the given keys using read options.", requires_write: false, cf_aware: false };
}

// Return the values associated with the given keys and column families.
pub fn txnSpecMultiGetCf(): TxnApiSpec {
    return TxnApiSpec { method_name: "multi_get_cf", module_group: "txn", doc_summary: "Return the values associated with the given keys and column families.", requires_write: false, cf_aware: true };
}

// Return the values associated with the given keys and column families using read options.
pub fn txnSpecMultiGetCfOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "multi_get_cf_opt", module_group: "txn", doc_summary: "Return the values associated with the given keys and column families using read options.", requires_write: false, cf_aware: true };
}

// Opens an iterator using the provided ReadOptions.
// This is used when you want to iterate over a specific ColumnFamily with a modified ReadOptions.
pub fn txnSpecIteratorCfOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "iterator_cf_opt", module_group: "txn", doc_summary: "Opens an iterator using the provided ReadOptions.", requires_write: false, cf_aware: true };
}

// Opens an iterator with `set_total_order_seek` enabled.
// This must be used to iterate across prefixes when `set_memtable_factory` has been called
// with a Hash-based implementation.
pub fn txnSpecFullIterator(): TxnApiSpec {
    return TxnApiSpec { method_name: "full_iterator", module_group: "txn", doc_summary: "Opens an iterator with `set_total_order_seek` enabled.", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the database, using the default read options
pub fn txnSpecRawIterator(): TxnApiSpec {
    return TxnApiSpec { method_name: "raw_iterator", module_group: "txn", doc_summary: "Opens a raw iterator over the database, using the default read options", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the given column family, using the default read options
pub fn txnSpecRawIteratorCf(): TxnApiSpec {
    return TxnApiSpec { method_name: "raw_iterator_cf", module_group: "txn", doc_summary: "Opens a raw iterator over the given column family, using the default read options", requires_write: false, cf_aware: true };
}

// Opens a raw iterator over the database, using the given read options
pub fn txnSpecRawIteratorOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "raw_iterator_opt", module_group: "txn", doc_summary: "Opens a raw iterator over the database, using the given read options", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the given column family, using the given read options
pub fn txnSpecRawIteratorCfOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "raw_iterator_cf_opt", module_group: "txn", doc_summary: "Opens a raw iterator over the given column family, using the given read options", requires_write: false, cf_aware: true };
}

// Opens a database with the given database options and column family names.
// Column families opened using this function will be created with default `Options`.
pub fn txnSpecOpenCf(): TxnApiSpec {
    return TxnApiSpec { method_name: "open_cf", module_group: "txn", doc_summary: "Opens a database with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database with the given database options and column family descriptors.
pub fn txnSpecOpenCfDescriptors(): TxnApiSpec {
    return TxnApiSpec { method_name: "open_cf_descriptors", module_group: "txn", doc_summary: "Opens a database with the given database options and column family descriptors.", requires_write: false, cf_aware: true };
}

// Flushes the WAL buffer. If `sync` is set to `true`, also syncs
// the data to disk.
pub fn txnSpecFlushWal(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush_wal", module_group: "txn", doc_summary: "Flushes the WAL buffer. If `sync` is set to `true`, also syncs", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk.
pub fn txnSpecFlushOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush_opt", module_group: "txn", doc_summary: "Flushes database memtables to SST files on the disk.", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk using default options.
pub fn txnSpecFlush(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush", module_group: "txn", doc_summary: "Flushes database memtables to SST files on the disk using default options.", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk for a given column family.
pub fn txnSpecFlushCfOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush_cf_opt", module_group: "txn", doc_summary: "Flushes database memtables to SST files on the disk for a given column family.", requires_write: true, cf_aware: true };
}

// Flushes multiple column families.
// If atomic flush is not enabled, it is equivalent to calling flush_cf multiple times.
// If atomic flush is enabled, it will flush all column families specified in `cfs` up to the latest sequence
// number at the time when flush is requested.
pub fn txnSpecFlushCfsOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush_cfs_opt", module_group: "txn", doc_summary: "Flushes multiple column families.", requires_write: true, cf_aware: true };
}

// Flushes database memtables to SST files on the disk for a given column family using default
// options.
pub fn txnSpecFlushCf(): TxnApiSpec {
    return TxnApiSpec { method_name: "flush_cf", module_group: "txn", doc_summary: "Flushes database memtables to SST files on the disk for a given column family using default", requires_write: true, cf_aware: true };
}

// Creates a transaction with default options.
pub fn txnSpecTransaction(): TxnApiSpec {
    return TxnApiSpec { method_name: "transaction", module_group: "txn", doc_summary: "Creates a transaction with default options.", requires_write: false, cf_aware: false };
}

// Creates a transaction with options.
pub fn txnSpecTransactionOpt(): TxnApiSpec {
    return TxnApiSpec { method_name: "transaction_opt", module_group: "txn", doc_summary: "Creates a transaction with options.", requires_write: false, cf_aware: false };
}

// Get all prepared transactions for recovery.
// This function is expected to call once after open database.
// User should commit or rollback all transactions before start other transactions.
pub fn txnSpecPreparedTransactions(): TxnApiSpec {
    return TxnApiSpec { method_name: "prepared_transactions", module_group: "txn", doc_summary: "Get all prepared transactions for recovery.", requires_write: false, cf_aware: false };
}

// Returns the underlying column family handle.
pub fn txnSpecCfHandle(): TxnApiSpec {
    return TxnApiSpec { method_name: "cf_handle", module_group: "txn", doc_summary: "Returns the underlying column family handle.", requires_write: false, cf_aware: true };
}

// Drops the column family with the given name
pub fn txnSpecDropCf(): TxnApiSpec {
    return TxnApiSpec { method_name: "drop_cf", module_group: "txn", doc_summary: "Drops the column family with the given name", requires_write: true, cf_aware: true };
}

// Retrieves a RocksDB property by name.
// Full list of properties could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L428-L634).
pub fn txnSpecPropertyValue(): TxnApiSpec {
    return TxnApiSpec { method_name: "property_value", module_group: "txn", doc_summary: "Retrieves a RocksDB property by name.", requires_write: false, cf_aware: false };
}

// Retrieves a RocksDB property and casts it to an integer.
// Full list of properties that return int values could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L654-L689).
pub fn txnSpecPropertyIntValue(): TxnApiSpec {
    return TxnApiSpec { method_name: "property_int_value", module_group: "txn", doc_summary: "Retrieves a RocksDB property and casts it to an integer.", requires_write: false, cf_aware: false };
}

pub fn lookupTxnApi(name: []const u8): (TxnApiSpec)? {
    if (std.mem.eql(u8, name, "commit")) { return txnSpecCommit(); }
    if (std.mem.eql(u8, name, "snapshot")) { return txnSpecSnapshot(); }
    if (std.mem.eql(u8, name, "rollback")) { return txnSpecRollback(); }
    if (std.mem.eql(u8, name, "set_savepoint")) { return txnSpecSetSavepoint(); }
    if (std.mem.eql(u8, name, "rollback_to_savepoint")) { return txnSpecRollbackToSavepoint(); }
    if (std.mem.eql(u8, name, "multi_get")) { return txnSpecMultiGet(); }
    if (std.mem.eql(u8, name, "multi_get_opt")) { return txnSpecMultiGetOpt(); }
    if (std.mem.eql(u8, name, "multi_get_cf")) { return txnSpecMultiGetCf(); }
    if (std.mem.eql(u8, name, "multi_get_cf_opt")) { return txnSpecMultiGetCfOpt(); }
    if (std.mem.eql(u8, name, "iterator_cf_opt")) { return txnSpecIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "full_iterator")) { return txnSpecFullIterator(); }
    if (std.mem.eql(u8, name, "raw_iterator")) { return txnSpecRawIterator(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf")) { return txnSpecRawIteratorCf(); }
    if (std.mem.eql(u8, name, "raw_iterator_opt")) { return txnSpecRawIteratorOpt(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf_opt")) { return txnSpecRawIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "open_cf")) { return txnSpecOpenCf(); }
    if (std.mem.eql(u8, name, "open_cf_descriptors")) { return txnSpecOpenCfDescriptors(); }
    if (std.mem.eql(u8, name, "flush_wal")) { return txnSpecFlushWal(); }
    if (std.mem.eql(u8, name, "flush_opt")) { return txnSpecFlushOpt(); }
    if (std.mem.eql(u8, name, "flush")) { return txnSpecFlush(); }
    if (std.mem.eql(u8, name, "flush_cf_opt")) { return txnSpecFlushCfOpt(); }
    if (std.mem.eql(u8, name, "flush_cfs_opt")) { return txnSpecFlushCfsOpt(); }
    if (std.mem.eql(u8, name, "flush_cf")) { return txnSpecFlushCf(); }
    if (std.mem.eql(u8, name, "transaction")) { return txnSpecTransaction(); }
    if (std.mem.eql(u8, name, "transaction_opt")) { return txnSpecTransactionOpt(); }
    if (std.mem.eql(u8, name, "prepared_transactions")) { return txnSpecPreparedTransactions(); }
    if (std.mem.eql(u8, name, "cf_handle")) { return txnSpecCfHandle(); }
    if (std.mem.eql(u8, name, "drop_cf")) { return txnSpecDropCf(); }
    if (std.mem.eql(u8, name, "property_value")) { return txnSpecPropertyValue(); }
    if (std.mem.eql(u8, name, "property_int_value")) { return txnSpecPropertyIntValue(); }
    return null;
}
