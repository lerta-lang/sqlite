// The glue between exports.lerta and SQLite: a handle crosses as an int64_t, as Lerta has no
// pointers, and a C int as an int64_t, which an extern takes.
#include <lerta.h>
#include <math.h>
#include <string.h>

#include "sqlite3/sqlite3.h"

#define DB(pointer) ((sqlite3 *)(intptr_t)(pointer))
#define STMT(pointer) ((sqlite3_stmt *)(intptr_t)(pointer))

static LertaString *string_of(const void *bytes, int length) {
  return lerta_string_from_bytes(bytes ? bytes : "", length);
}

LERTA_STATIC_STRING(out_of_memory, "SQLite is out of memory");

// What a column gives: NULL is an empty value, or no memory, which panics as the runtime's own
// allocations do, rather than read as empty.
static const void *column_bytes(sqlite3_stmt *stmt, const void *bytes) {
  if (!bytes && sqlite3_errcode(sqlite3_db_handle(stmt)) == SQLITE_NOMEM) {
    lerta_panic_string(LERTA_STR(out_of_memory));
  }
  return bytes;
}

// The database, even one that failed to open, whose error tells why; 0 without memory; -1 for a
// path with a NUL, which would name another file.
int64_t lerta_sqlite_open(const LertaString *path, int64_t flags) {
  if (memchr(path->bytes, 0, (size_t)path->length)) return -1;
  char *name = sqlite3_malloc64((sqlite3_uint64)path->length + 1);
  if (!name) return 0;
  memcpy(name, path->bytes, (size_t)path->length);
  name[path->length] = '\0';
  sqlite3 *db = NULL;
  sqlite3_open_v2(name, &db, (int)flags | SQLITE_OPEN_URI, NULL);
  sqlite3_free(name);
  if (db) sqlite3_extended_result_codes(db, 1);
  return (int64_t)(intptr_t)db;
}

// Waits up to `seconds` for a lock that another connection holds, rather than failing at once: in
// whole milliseconds, rounded up so that a wait asked for is never none, up to INT32_MAX, the most
// that SQLite takes.
void lerta_sqlite_busy_timeout(int64_t db, double seconds) {
  double milliseconds = ceil(seconds * 1000);
  sqlite3_busy_timeout(DB(db), milliseconds > INT32_MAX ? INT32_MAX : (int)milliseconds);
}

// Finalizes the statements left of the database first, as SQLite does not close one that has any:
// one left partly read would keep its lock. Nothing else is left of it, as the package opens no
// blobs and no backups, so that sqlite3_close does not fail. The statements are all the package's
// own, as the build has no module that keeps statements of its own, as FTS5 and RTREE do: SQLite
// would finalize those again.
void lerta_sqlite_close(int64_t db) {
  sqlite3_stmt *stmt;
  while ((stmt = sqlite3_next_stmt(DB(db), NULL))) sqlite3_finalize(stmt);
  sqlite3_close(DB(db));
}

int64_t lerta_sqlite_error_code(int64_t db) { return sqlite3_extended_errcode(DB(db)); }

LertaString *lerta_sqlite_error_message(int64_t db) {
  const char *message = sqlite3_errmsg(DB(db));
  return string_of(message, (int)strlen(message));
}

// Whether a transaction is open, which SQLite ends by itself on some errors.
bool lerta_sqlite_in_transaction(int64_t db) { return !sqlite3_get_autocommit(DB(db)); }

int64_t lerta_sqlite_changes(int64_t db) { return sqlite3_changes64(DB(db)); }

int64_t lerta_sqlite_total_changes(int64_t db) { return sqlite3_total_changes64(DB(db)); }

int64_t lerta_sqlite_last_insert_id(int64_t db) { return sqlite3_last_insert_rowid(DB(db)); }

// The statement of `sql`; 0 if SQLite fails, whose error tells why; -1 if `sql` holds no
// statement, or more than one, which a call would otherwise run only the first of; -2 if it holds
// a NUL, where SQLite stops reading.
int64_t lerta_sqlite_prepare(int64_t db, const LertaString *sql) {
  const char *start = (const char *)sql->bytes;
  const char *end = start + sql->length;
  if (memchr(start, 0, (size_t)sql->length)) return -2;
  // SQLite refuses SQL over its limit, far below INT32_MAX, as too big.
  int length = sql->length > INT32_MAX ? INT32_MAX : (int)sql->length;
  sqlite3_stmt *stmt = NULL;
  const char *tail = NULL;
  if (sqlite3_prepare_v2(DB(db), start, length, &stmt, &tail) != SQLITE_OK) return 0;
  if (!stmt) return -1;
  // A tail of comments and blanks alone prepares no statement.
  sqlite3_stmt *next = NULL;
  int code = sqlite3_prepare_v2(DB(db), tail, (int)(end - tail), &next, NULL);
  // A tail that fails to prepare, as one that uses a table the first statement creates, is a
  // statement too.
  if (code != SQLITE_OK || next) {
    sqlite3_finalize(next);
    sqlite3_finalize(stmt);
    return -1;
  }
  return (int64_t)(intptr_t)stmt;
}

void lerta_sqlite_finalize(int64_t stmt) { sqlite3_finalize(STMT(stmt)); }

// It drops the values bound, which a kept statement would hold on to. sqlite3_reset repeats the
// error of the last step, which the caller has thrown already.
void lerta_sqlite_reset(int64_t stmt) {
  sqlite3_reset(STMT(stmt));
  sqlite3_clear_bindings(STMT(stmt));
}

// Whether SQLite takes the statement for read-only, as a SELECT.
bool lerta_sqlite_readonly(int64_t stmt) { return sqlite3_stmt_readonly(STMT(stmt)); }

int64_t lerta_sqlite_parameter_count(int64_t stmt) {
  return sqlite3_bind_parameter_count(STMT(stmt));
}

// The name of the parameter at the place, from 1, with its `:`, `@` or `$`, as `:name`, or `?2` of
// a numbered one; NULL for a `?`.
LertaString *lerta_sqlite_parameter_name(int64_t stmt, int64_t place) {
  const char *name = sqlite3_bind_parameter_name(STMT(stmt), (int)place);
  return name ? string_of(name, (int)strlen(name)) : NULL;
}

// The binds take a place from 1 and give SQLite's result code.
int64_t lerta_sqlite_bind_null(int64_t stmt, int64_t place) {
  return sqlite3_bind_null(STMT(stmt), (int)place);
}

int64_t lerta_sqlite_bind_int(int64_t stmt, int64_t place, int64_t value) {
  return sqlite3_bind_int64(STMT(stmt), (int)place, value);
}

int64_t lerta_sqlite_bind_float(int64_t stmt, int64_t place, double value) {
  return sqlite3_bind_double(STMT(stmt), (int)place, value);
}

int64_t lerta_sqlite_bind_text(int64_t stmt, int64_t place, const LertaString *value) {
  return sqlite3_bind_text64(STMT(stmt), (int)place, (const char *)value->bytes,
                             (sqlite3_uint64)value->length, SQLITE_TRANSIENT, SQLITE_UTF8);
}

int64_t lerta_sqlite_bind_blob(int64_t stmt, int64_t place, const LertaString *value) {
  return sqlite3_bind_blob64(STMT(stmt), (int)place, value->bytes, (sqlite3_uint64)value->length,
                             SQLITE_TRANSIENT);
}

int64_t lerta_sqlite_step(int64_t stmt) { return sqlite3_step(STMT(stmt)); }

int64_t lerta_sqlite_column_count(int64_t stmt) { return sqlite3_column_count(STMT(stmt)); }

LertaString *lerta_sqlite_column_name(int64_t stmt, int64_t column) {
  const char *name = column_bytes(STMT(stmt), sqlite3_column_name(STMT(stmt), (int)column));
  return string_of(name, name ? (int)strlen(name) : 0);
}

// The column's type in the row: SQLITE_INTEGER, SQLITE_FLOAT, SQLITE_TEXT, SQLITE_BLOB or
// SQLITE_NULL.
int64_t lerta_sqlite_column_type(int64_t stmt, int64_t column) {
  return sqlite3_column_type(STMT(stmt), (int)column);
}

int64_t lerta_sqlite_column_int(int64_t stmt, int64_t column) {
  return sqlite3_column_int64(STMT(stmt), (int)column);
}

double lerta_sqlite_column_float(int64_t stmt, int64_t column) {
  return sqlite3_column_double(STMT(stmt), (int)column);
}

// The bytes are read before their length, as SQLite's documentation asks.
LertaString *lerta_sqlite_column_blob(int64_t stmt, int64_t column) {
  const void *bytes = column_bytes(STMT(stmt), sqlite3_column_blob(STMT(stmt), (int)column));
  return string_of(bytes, sqlite3_column_bytes(STMT(stmt), (int)column));
}

// The text as a String, or NULL if it is not UTF-8, which SQLite does not check.
LertaString *lerta_sqlite_column_text(int64_t stmt, int64_t column) {
  const void *bytes = column_bytes(STMT(stmt), sqlite3_column_text(STMT(stmt), (int)column));
  LertaString *binary = string_of(bytes, sqlite3_column_bytes(STMT(stmt), (int)column));
  LertaString *text = lerta_binary_text(binary);
  lerta_release(binary);
  return text;
}
