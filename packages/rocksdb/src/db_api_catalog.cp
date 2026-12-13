// packages/rocksdb/src/db_api_catalog.cp — RocksDB DB & DBCommon API Specification Catalog

const std = @import("std");

pub struct DbApiSpec {
    pub method_name: []const u8;
    pub module_group: []const u8;
    pub doc_summary: []const u8;
    pub requires_write: bool;
    pub cf_aware: bool;
}

pub const DB_API_COUNT: usize = 53;

// Opens the database with a Time to Live compaction filter and column family names.
// Column families opened using this function will be created with default `Options`.
pub fn dbSpecOpenCfWithTtl(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_with_ttl", module_group: "db", doc_summary: "Opens the database with a Time to Live compaction filter and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database with the given database with a Time to Live compaction filter and
// column family descriptors.
// Applies the provided `ttl` as the default TTL for all column families.
// Column families will inherit this TTL by default, unless their descriptor explicitly
// sets a different TTL using [`ColumnFamilyTtl::Duration`] or opts out using [`ColumnFamilyTtl::Disabled`].
// *NOTE*: The `default` column family is opened with `Options::default()` unless
pub fn dbSpecOpenCfDescriptorsWithTtl(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_descriptors_with_ttl", module_group: "db", doc_summary: "Opens a database with the given database with a Time to Live compaction filter and", requires_write: false, cf_aware: true };
}

// Opens a database with the given database options and column family names.
// Column families opened using this function will be created with default `Options`.
pub fn dbSpecOpenCf(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf", module_group: "db", doc_summary: "Opens a database with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database with the given database options and column family names.
// Column families opened using given `Options`.
pub fn dbSpecOpenCfWithOpts(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_with_opts", module_group: "db", doc_summary: "Opens a database with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database for read only with the given database options and column family names.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfForReadOnly(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_for_read_only", module_group: "db", doc_summary: "Opens a database for read only with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database for read only with the given database options and column family names.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfWithOptsForReadOnly(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_with_opts_for_read_only", module_group: "db", doc_summary: "Opens a database for read only with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens a database for ready only with the given database options and
// column family descriptors.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfDescriptorsReadOnly(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_descriptors_read_only", module_group: "db", doc_summary: "Opens a database for ready only with the given database options and", requires_write: false, cf_aware: true };
}

// Opens the database as a secondary with the given database options and column family names.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfAsSecondary(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_as_secondary", module_group: "db", doc_summary: "Opens the database as a secondary with the given database options and column family names.", requires_write: false, cf_aware: true };
}

// Opens the database as a secondary with the given database options and
// column family descriptors.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfDescriptorsAsSecondary(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_descriptors_as_secondary", module_group: "db", doc_summary: "Opens the database as a secondary with the given database options and", requires_write: false, cf_aware: true };
}

// Opens a database with the given database options and column family descriptors.
// *NOTE*: `default` column family is opened with `Options::default()`.
// If you want to open `default` cf with different options, set them explicitly in `cfs`.
pub fn dbSpecOpenCfDescriptors(): DbApiSpec {
    return DbApiSpec { method_name: "open_cf_descriptors", module_group: "db", doc_summary: "Opens a database with the given database options and column family descriptors.", requires_write: false, cf_aware: true };
}

// Suspend deleting obsolete files. Compactions will continue to occur,
// but no obsolete files will be deleted. To resume file deletions, each
// call to disable_file_deletions() must be matched by a subsequent call to
// enable_file_deletions(). For more details, see enable_file_deletions().
pub fn dbSpecDisableFileDeletions(): DbApiSpec {
    return DbApiSpec { method_name: "disable_file_deletions", module_group: "db", doc_summary: "Suspend deleting obsolete files. Compactions will continue to occur,", requires_write: false, cf_aware: false };
}

// Resume deleting obsolete files, following up on `disable_file_deletions()`.
// File deletions disabling and enabling is not controlled by a binary flag,
// instead it's represented as a counter to allow different callers to
// independently disable file deletion. Disabling file deletion can be
// critical for operations like making a backup. So the counter implementation
// makes the file deletion disabled as long as there is one caller requesting
pub fn dbSpecEnableFileDeletions(): DbApiSpec {
    return DbApiSpec { method_name: "enable_file_deletions", module_group: "db", doc_summary: "Resume deleting obsolete files, following up on `disable_file_deletions()`.", requires_write: false, cf_aware: false };
}

// Flushes the WAL buffer. If `sync` is set to `true`, also syncs
// the data to disk.
pub fn dbSpecFlushWal(): DbApiSpec {
    return DbApiSpec { method_name: "flush_wal", module_group: "db", doc_summary: "Flushes the WAL buffer. If `sync` is set to `true`, also syncs", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk.
pub fn dbSpecFlushOpt(): DbApiSpec {
    return DbApiSpec { method_name: "flush_opt", module_group: "db", doc_summary: "Flushes database memtables to SST files on the disk.", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk using default options.
pub fn dbSpecFlush(): DbApiSpec {
    return DbApiSpec { method_name: "flush", module_group: "db", doc_summary: "Flushes database memtables to SST files on the disk using default options.", requires_write: true, cf_aware: false };
}

// Flushes database memtables to SST files on the disk for a given column family.
pub fn dbSpecFlushCfOpt(): DbApiSpec {
    return DbApiSpec { method_name: "flush_cf_opt", module_group: "db", doc_summary: "Flushes database memtables to SST files on the disk for a given column family.", requires_write: true, cf_aware: true };
}

// Flushes multiple column families.
// If atomic flush is not enabled, it is equivalent to calling flush_cf multiple times.
// If atomic flush is enabled, it will flush all column families specified in `cfs` up to the latest sequence
// number at the time when flush is requested.
pub fn dbSpecFlushCfsOpt(): DbApiSpec {
    return DbApiSpec { method_name: "flush_cfs_opt", module_group: "db", doc_summary: "Flushes multiple column families.", requires_write: true, cf_aware: true };
}

// Flushes database memtables to SST files on the disk for a given column family using default
// options.
pub fn dbSpecFlushCf(): DbApiSpec {
    return DbApiSpec { method_name: "flush_cf", module_group: "db", doc_summary: "Flushes database memtables to SST files on the disk for a given column family using default", requires_write: true, cf_aware: true };
}

// Return the values associated with the given keys.
pub fn dbSpecMultiGet(): DbApiSpec {
    return DbApiSpec { method_name: "multi_get", module_group: "db", doc_summary: "Return the values associated with the given keys.", requires_write: false, cf_aware: false };
}

// Return the values associated with the given keys using read options.
pub fn dbSpecMultiGetOpt(): DbApiSpec {
    return DbApiSpec { method_name: "multi_get_opt", module_group: "db", doc_summary: "Return the values associated with the given keys using read options.", requires_write: false, cf_aware: false };
}

// Return the values associated with the given keys and column families.
pub fn dbSpecMultiGetCf(): DbApiSpec {
    return DbApiSpec { method_name: "multi_get_cf", module_group: "db", doc_summary: "Return the values associated with the given keys and column families.", requires_write: false, cf_aware: true };
}

// Return the values associated with the given keys and column families using read options.
pub fn dbSpecMultiGetCfOpt(): DbApiSpec {
    return DbApiSpec { method_name: "multi_get_cf_opt", module_group: "db", doc_summary: "Return the values associated with the given keys and column families using read options.", requires_write: false, cf_aware: true };
}

// Return the values associated with the given keys and the specified column family
// where internally the read requests are processed in batch if block-based table
// SST format is used. It is a more optimized version of multi_get_cf.
pub fn dbSpecBatchedMultiGetCf(): DbApiSpec {
    return DbApiSpec { method_name: "batched_multi_get_cf", module_group: "db", doc_summary: "Return the values associated with the given keys and the specified column family", requires_write: false, cf_aware: true };
}

// Return the values associated with the given keys and the specified column family
// where internally the read requests are processed in batch if block-based table
// SST format is used. It is a more optimized version of multi_get_cf_opt.
pub fn dbSpecBatchedMultiGetCfOpt(): DbApiSpec {
    return DbApiSpec { method_name: "batched_multi_get_cf_opt", module_group: "db", doc_summary: "Return the values associated with the given keys and the specified column family", requires_write: false, cf_aware: true };
}

// Opens an iterator using the provided ReadOptions.
// This is used when you want to iterate over a specific ColumnFamily with a modified ReadOptions
pub fn dbSpecIteratorCfOpt(): DbApiSpec {
    return DbApiSpec { method_name: "iterator_cf_opt", module_group: "db", doc_summary: "Opens an iterator using the provided ReadOptions.", requires_write: false, cf_aware: true };
}

// Opens an iterator with `set_total_order_seek` enabled.
// This must be used to iterate across prefixes when `set_memtable_factory` has been called
// with a Hash-based implementation.
pub fn dbSpecFullIterator(): DbApiSpec {
    return DbApiSpec { method_name: "full_iterator", module_group: "db", doc_summary: "Opens an iterator with `set_total_order_seek` enabled.", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the database, using the default read options
pub fn dbSpecRawIterator(): DbApiSpec {
    return DbApiSpec { method_name: "raw_iterator", module_group: "db", doc_summary: "Opens a raw iterator over the database, using the default read options", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the given column family, using the default read options
pub fn dbSpecRawIteratorCf(): DbApiSpec {
    return DbApiSpec { method_name: "raw_iterator_cf", module_group: "db", doc_summary: "Opens a raw iterator over the given column family, using the default read options", requires_write: false, cf_aware: true };
}

// Opens a raw iterator over the database, using the given read options
pub fn dbSpecRawIteratorOpt(): DbApiSpec {
    return DbApiSpec { method_name: "raw_iterator_opt", module_group: "db", doc_summary: "Opens a raw iterator over the database, using the given read options", requires_write: false, cf_aware: false };
}

// Opens a raw iterator over the given column family, using the given read options
pub fn dbSpecRawIteratorCfOpt(): DbApiSpec {
    return DbApiSpec { method_name: "raw_iterator_cf_opt", module_group: "db", doc_summary: "Opens a raw iterator over the given column family, using the given read options", requires_write: false, cf_aware: true };
}

// Set the database entry for 'key' to 'value' with WriteOptions.
// If 'key' already exists, it will coexist with previous entry.
// `Get` with a timestamp ts specified in ReadOptions will return
// the most recent key/value whose timestamp is smaller than or equal to ts.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecPutWithTsOpt(): DbApiSpec {
    return DbApiSpec { method_name: "put_with_ts_opt", module_group: "db", doc_summary: "Set the database entry for 'key' to 'value' with WriteOptions.", requires_write: true, cf_aware: false };
}

// Put with timestamp in a specific column family with WriteOptions.
// If 'key' already exists, it will coexist with previous entry.
// `Get` with a timestamp ts specified in ReadOptions will return
// the most recent key/value whose timestamp is smaller than or equal to ts.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecPutCfWithTsOpt(): DbApiSpec {
    return DbApiSpec { method_name: "put_cf_with_ts_opt", module_group: "db", doc_summary: "Put with timestamp in a specific column family with WriteOptions.", requires_write: true, cf_aware: true };
}

// Remove the database entry (if any) for 'key' with WriteOptions.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecDeleteWithTsOpt(): DbApiSpec {
    return DbApiSpec { method_name: "delete_with_ts_opt", module_group: "db", doc_summary: "Remove the database entry (if any) for 'key' with WriteOptions.", requires_write: true, cf_aware: false };
}

// Delete with timestamp in a specific column family with WriteOptions.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecDeleteCfWithTsOpt(): DbApiSpec {
    return DbApiSpec { method_name: "delete_cf_with_ts_opt", module_group: "db", doc_summary: "Delete with timestamp in a specific column family with WriteOptions.", requires_write: true, cf_aware: true };
}

// Set the database entry for 'key' to 'value'.
// If 'key' already exists, it will coexist with previous entry.
// `Get` with a timestamp ts specified in ReadOptions will return
// the most recent key/value whose timestamp is smaller than or equal to ts.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecPutWithTs(): DbApiSpec {
    return DbApiSpec { method_name: "put_with_ts", module_group: "db", doc_summary: "Set the database entry for 'key' to 'value'.", requires_write: true, cf_aware: false };
}

// Put with timestamp in a specific column family.
// If 'key' already exists, it will coexist with previous entry.
// `Get` with a timestamp ts specified in ReadOptions will return
// the most recent key/value whose timestamp is smaller than or equal to ts.
// Takes an additional argument `ts` as the timestamp.
// Note: the DB must be opened with user defined timestamp enabled.
pub fn dbSpecPutCfWithTs(): DbApiSpec {
    return DbApiSpec { method_name: "put_cf_with_ts", module_group: "db", doc_summary: "Put with timestamp in a specific column family.", requires_write: true, cf_aware: true };
}

// Wait for all flush and compactions jobs to finish. Jobs to wait include the
// unscheduled (queued, but not scheduled yet).
// NOTE: This may also never return if there's sufficient ongoing writes that
// keeps flush and compaction going without stopping. The user would have to
// cease all the writes to DB to make this eventually return in a stable
// state. The user may also use timeout option in WaitForCompactOptions to
pub fn dbSpecWaitForCompact(): DbApiSpec {
    return DbApiSpec { method_name: "wait_for_compact", module_group: "db", doc_summary: "Wait for all flush and compactions jobs to finish. Jobs to wait include the", requires_write: true, cf_aware: false };
}

// Retrieves a RocksDB property by name.
// Full list of properties could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L428-L634).
pub fn dbSpecPropertyValue(): DbApiSpec {
    return DbApiSpec { method_name: "property_value", module_group: "db", doc_summary: "Retrieves a RocksDB property by name.", requires_write: false, cf_aware: false };
}

// Retrieves a RocksDB property by name, for a specific column family.
// Full list of properties could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L428-L634).
pub fn dbSpecPropertyValueCf(): DbApiSpec {
    return DbApiSpec { method_name: "property_value_cf", module_group: "db", doc_summary: "Retrieves a RocksDB property by name, for a specific column family.", requires_write: false, cf_aware: true };
}

// Retrieves a RocksDB property and casts it to an integer.
// Full list of properties that return int values could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L654-L689).
pub fn dbSpecPropertyIntValue(): DbApiSpec {
    return DbApiSpec { method_name: "property_int_value", module_group: "db", doc_summary: "Retrieves a RocksDB property and casts it to an integer.", requires_write: false, cf_aware: false };
}

// Retrieves a RocksDB property for a specific column family and casts it to an integer.
// Full list of properties that return int values could be find
// [here](https://github.com/facebook/rocksdb/blob/08809f5e6cd9cc4bc3958dd4d59457ae78c76660/include/rocksdb/db.h#L654-L689).
pub fn dbSpecPropertyIntValueCf(): DbApiSpec {
    return DbApiSpec { method_name: "property_int_value_cf", module_group: "db", doc_summary: "Retrieves a RocksDB property for a specific column family and casts it to an integer.", requires_write: false, cf_aware: true };
}

// The sequence number of the most recent transaction.
pub fn dbSpecLatestSequenceNumber(): DbApiSpec {
    return DbApiSpec { method_name: "latest_sequence_number", module_group: "db", doc_summary: "The sequence number of the most recent transaction.", requires_write: false, cf_aware: false };
}

// Return the approximate file system space used by keys in each ranges.
// Note that the returned sizes measure file system space usage, so
// if the user data compresses by a factor of ten, the returned
// sizes will be one-tenth the size of the corresponding user data size.
// Due to lack of abi, only data flushed to disk is taken into account.
pub fn dbSpecGetApproximateSizes(): DbApiSpec {
    return DbApiSpec { method_name: "get_approximate_sizes", module_group: "db", doc_summary: "Return the approximate file system space used by keys in each ranges.", requires_write: false, cf_aware: false };
}

// Iterate over batches of write operations since a given sequence.
// Produce an iterator that will provide the batches of write operations
// that have occurred since the given sequence (see
// `latest_sequence_number()`). Use the provided iterator to retrieve each
// (`u64`, `WriteBatch`) tuple, and then gather the individual puts and
// deletes using the `WriteBatch::iterate()` function.
pub fn dbSpecGetUpdatesSince(): DbApiSpec {
    return DbApiSpec { method_name: "get_updates_since", module_group: "db", doc_summary: "Iterate over batches of write operations since a given sequence.", requires_write: false, cf_aware: false };
}

// Tries to catch up with the primary by reading as much as possible from the
// log files.
pub fn dbSpecTryCatchUpWithPrimary(): DbApiSpec {
    return DbApiSpec { method_name: "try_catch_up_with_primary", module_group: "db", doc_summary: "Tries to catch up with the primary by reading as much as possible from the", requires_write: false, cf_aware: false };
}

// Obtains the LSM-tree meta data of the default column family of the DB
pub fn dbSpecGetColumnFamilyMetadata(): DbApiSpec {
    return DbApiSpec { method_name: "get_column_family_metadata", module_group: "db", doc_summary: "Obtains the LSM-tree meta data of the default column family of the DB", requires_write: false, cf_aware: false };
}

// Obtains the LSM-tree meta data of the specified column family of the DB
pub fn dbSpecGetColumnFamilyMetadataCf(): DbApiSpec {
    return DbApiSpec { method_name: "get_column_family_metadata_cf", module_group: "db", doc_summary: "Obtains the LSM-tree meta data of the specified column family of the DB", requires_write: false, cf_aware: true };
}

// Returns a list of all table files with their level, start key
// and end key
pub fn dbSpecLiveFiles(): DbApiSpec {
    return DbApiSpec { method_name: "live_files", module_group: "db", doc_summary: "Returns a list of all table files with their level, start key", requires_write: false, cf_aware: false };
}

// Request stopping background work, if wait is true wait until it's done.
pub fn dbSpecCancelAllBackgroundWork(): DbApiSpec {
    return DbApiSpec { method_name: "cancel_all_background_work", module_group: "db", doc_summary: "Request stopping background work, if wait is true wait until it's done.", requires_write: false, cf_aware: false };
}

// Get current full_history_ts value.
pub fn dbSpecGetFullHistoryTsLow(): DbApiSpec {
    return DbApiSpec { method_name: "get_full_history_ts_low", module_group: "db", doc_summary: "Get current full_history_ts value.", requires_write: false, cf_aware: false };
}

// Returns the DB identity. This is typically ASCII bytes, but that is not guaranteed.
pub fn dbSpecGetDbIdentity(): DbApiSpec {
    return DbApiSpec { method_name: "get_db_identity", module_group: "db", doc_summary: "Returns the DB identity. This is typically ASCII bytes, but that is not guaranteed.", requires_write: false, cf_aware: false };
}

// Drops the column family with the given name
pub fn dbSpecDropCf(): DbApiSpec {
    return DbApiSpec { method_name: "drop_cf", module_group: "db", doc_summary: "Drops the column family with the given name", requires_write: true, cf_aware: true };
}

// Returns the underlying column family handle
pub fn dbSpecCfHandle(): DbApiSpec {
    return DbApiSpec { method_name: "cf_handle", module_group: "db", doc_summary: "Returns the underlying column family handle", requires_write: false, cf_aware: true };
}

pub fn lookupDbApi(name: []const u8): (DbApiSpec)? {
    if (std.mem.eql(u8, name, "open_cf_with_ttl")) { return dbSpecOpenCfWithTtl(); }
    if (std.mem.eql(u8, name, "open_cf_descriptors_with_ttl")) { return dbSpecOpenCfDescriptorsWithTtl(); }
    if (std.mem.eql(u8, name, "open_cf")) { return dbSpecOpenCf(); }
    if (std.mem.eql(u8, name, "open_cf_with_opts")) { return dbSpecOpenCfWithOpts(); }
    if (std.mem.eql(u8, name, "open_cf_for_read_only")) { return dbSpecOpenCfForReadOnly(); }
    if (std.mem.eql(u8, name, "open_cf_with_opts_for_read_only")) { return dbSpecOpenCfWithOptsForReadOnly(); }
    if (std.mem.eql(u8, name, "open_cf_descriptors_read_only")) { return dbSpecOpenCfDescriptorsReadOnly(); }
    if (std.mem.eql(u8, name, "open_cf_as_secondary")) { return dbSpecOpenCfAsSecondary(); }
    if (std.mem.eql(u8, name, "open_cf_descriptors_as_secondary")) { return dbSpecOpenCfDescriptorsAsSecondary(); }
    if (std.mem.eql(u8, name, "open_cf_descriptors")) { return dbSpecOpenCfDescriptors(); }
    if (std.mem.eql(u8, name, "disable_file_deletions")) { return dbSpecDisableFileDeletions(); }
    if (std.mem.eql(u8, name, "enable_file_deletions")) { return dbSpecEnableFileDeletions(); }
    if (std.mem.eql(u8, name, "flush_wal")) { return dbSpecFlushWal(); }
    if (std.mem.eql(u8, name, "flush_opt")) { return dbSpecFlushOpt(); }
    if (std.mem.eql(u8, name, "flush")) { return dbSpecFlush(); }
    if (std.mem.eql(u8, name, "flush_cf_opt")) { return dbSpecFlushCfOpt(); }
    if (std.mem.eql(u8, name, "flush_cfs_opt")) { return dbSpecFlushCfsOpt(); }
    if (std.mem.eql(u8, name, "flush_cf")) { return dbSpecFlushCf(); }
    if (std.mem.eql(u8, name, "multi_get")) { return dbSpecMultiGet(); }
    if (std.mem.eql(u8, name, "multi_get_opt")) { return dbSpecMultiGetOpt(); }
    if (std.mem.eql(u8, name, "multi_get_cf")) { return dbSpecMultiGetCf(); }
    if (std.mem.eql(u8, name, "multi_get_cf_opt")) { return dbSpecMultiGetCfOpt(); }
    if (std.mem.eql(u8, name, "batched_multi_get_cf")) { return dbSpecBatchedMultiGetCf(); }
    if (std.mem.eql(u8, name, "batched_multi_get_cf_opt")) { return dbSpecBatchedMultiGetCfOpt(); }
    if (std.mem.eql(u8, name, "iterator_cf_opt")) { return dbSpecIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "full_iterator")) { return dbSpecFullIterator(); }
    if (std.mem.eql(u8, name, "raw_iterator")) { return dbSpecRawIterator(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf")) { return dbSpecRawIteratorCf(); }
    if (std.mem.eql(u8, name, "raw_iterator_opt")) { return dbSpecRawIteratorOpt(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf_opt")) { return dbSpecRawIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "put_with_ts_opt")) { return dbSpecPutWithTsOpt(); }
    if (std.mem.eql(u8, name, "put_cf_with_ts_opt")) { return dbSpecPutCfWithTsOpt(); }
    if (std.mem.eql(u8, name, "delete_with_ts_opt")) { return dbSpecDeleteWithTsOpt(); }
    if (std.mem.eql(u8, name, "delete_cf_with_ts_opt")) { return dbSpecDeleteCfWithTsOpt(); }
    if (std.mem.eql(u8, name, "put_with_ts")) { return dbSpecPutWithTs(); }
    if (std.mem.eql(u8, name, "put_cf_with_ts")) { return dbSpecPutCfWithTs(); }
    if (std.mem.eql(u8, name, "wait_for_compact")) { return dbSpecWaitForCompact(); }
    if (std.mem.eql(u8, name, "property_value")) { return dbSpecPropertyValue(); }
    if (std.mem.eql(u8, name, "property_value_cf")) { return dbSpecPropertyValueCf(); }
    if (std.mem.eql(u8, name, "property_int_value")) { return dbSpecPropertyIntValue(); }
    if (std.mem.eql(u8, name, "property_int_value_cf")) { return dbSpecPropertyIntValueCf(); }
    if (std.mem.eql(u8, name, "latest_sequence_number")) { return dbSpecLatestSequenceNumber(); }
    if (std.mem.eql(u8, name, "get_approximate_sizes")) { return dbSpecGetApproximateSizes(); }
    if (std.mem.eql(u8, name, "get_updates_since")) { return dbSpecGetUpdatesSince(); }
    if (std.mem.eql(u8, name, "try_catch_up_with_primary")) { return dbSpecTryCatchUpWithPrimary(); }
    if (std.mem.eql(u8, name, "get_column_family_metadata")) { return dbSpecGetColumnFamilyMetadata(); }
    if (std.mem.eql(u8, name, "get_column_family_metadata_cf")) { return dbSpecGetColumnFamilyMetadataCf(); }
    if (std.mem.eql(u8, name, "live_files")) { return dbSpecLiveFiles(); }
    if (std.mem.eql(u8, name, "cancel_all_background_work")) { return dbSpecCancelAllBackgroundWork(); }
    if (std.mem.eql(u8, name, "get_full_history_ts_low")) { return dbSpecGetFullHistoryTsLow(); }
    if (std.mem.eql(u8, name, "get_db_identity")) { return dbSpecGetDbIdentity(); }
    if (std.mem.eql(u8, name, "drop_cf")) { return dbSpecDropCf(); }
    if (std.mem.eql(u8, name, "cf_handle")) { return dbSpecCfHandle(); }
    return null;
}
