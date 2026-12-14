# sqlite

SQLite for Lerta. The package carries SQLite 3.55.0 (`native/sqlite3`, the public-domain amalgamation), which a build compiles with the program, so it needs no SQLite on the system.

A package takes it as a dependency by `lerta add github.com/lerta-lang/sqlite`, which writes its newest version to the package's `package.llit`.

```lerta
import SQLite from 'sqlite'
import sleep from 'std:time'

db := SQLite.open('app.db')
db.execute 'CREATE TABLE IF NOT EXISTS people (id INTEGER PRIMARY KEY, name TEXT)'
db.execute_named 'INSERT INTO people (name) VALUES (:name)', { 'name': 'ann' }
for row in db.query('SELECT id, name FROM people WHERE id >= ?', [1])
  print "#{row.int('id')!}: #{row.text('name')!}"
await db.transaction((tx) ->
  tx.execute 'INSERT INTO people (name) VALUES (?)', ['bob']
  await sleep(1)
  tx.execute 'UPDATE people SET name = ? WHERE id = ?', ['cid', tx.last_insert_id()]
)
db.close()
```

| Name | |
|---|---|
| `SQLite.open(path: String, { mode: OpenMode = 'rwc', busy_timeout: Float = 5.0, statement_cache: Int = 16 }): SQLite` | Opens the file as `mode` says: `'ro'` to read it or `'rw'` to read and write it, both of which throw for a path with no file, or `'rwc'` to read and write it, creating it if there is none. `':memory:'` and `file:` URIs as SQLite takes them; the `mode` of a URI may allow less than `mode`, not more. A statement that finds the database locked by another connection waits up to `busy_timeout` seconds, then throws `SQLiteError` 5 (`SQLITE_BUSY`). Up to `statement_cache` statements that are no longer in use are kept by their SQL, the least recently used dropped first, so that one of the same SQL runs again without being prepared again; 0 keeps none. |
| `db.execute(sql, parameters = []): Int` | Runs one statement and gives the rows it inserted, updated or deleted. |
| `db.query(sql, parameters = []): Row[]` | Runs one statement and gives its rows. Columns of one name throw: name them apart with `AS`. |
| `db.execute_named(sql, parameters: Map<String, Value>): Int`, `db.query_named(sql, parameters: Map<String, Value>): Row[]` | As `execute` and `query`, with the parameters by name, for `:name`, `@name` and `$name`, whose keys leave out the `:`, `@` or `$`: `db.query_named('SELECT * FROM people WHERE name = :name', { 'name': 'ann' })`. A name without a value, a value without a name, one name with two signs, a `?`, or a `?N` at a place without a name throws; a `?N` takes the value of the name at its place, as in SQLite. |
| `db.each(sql, parameters = []): Iter<Row>`, `db.each_named(sql, parameters: Map<String, Value>): Iter<Row>` | As `query` and `query_named`, giving the rows one at a time, as the `Iter` is read. Reading the next row, if the rows have not ended, throws once the database is closed or a transaction is open; one of `tx.each` throws once the transaction has ended or while one inside it is open. One left partly read holds its read lock on the database, which other connections may wait for, until it is freed or the database is closed. A statement that SQLite does not take for read-only throws at once, without running, as one left partly read would leave what it wrote, and what later statements write, uncommitted: `query` runs it. Such are `INSERT ... RETURNING`, an `EXPLAIN` of one, and some PRAGMAs that only read, as `PRAGMA journal_mode`. |
| `db.last_insert_id(): Int` | The rowid of the last row inserted, or 0. |
| `db.transaction(body: (Transaction) -> Promise): Promise` | Runs the body, which may await, in a transaction, which takes the database's write lock at once, waiting for it up to `busy_timeout`, as `BEGIN IMMEDIATE`, so that it throws on a connection of `PRAGMA query_only`: commits it once the body ends, or rolls it back if the body or the commit throws, and throws again. The body runs its statements by the handle it is given, `tx.execute`, `tx.query`, `tx.each`, their `_named` forms, `tx.last_insert_id` and `tx.transaction`, the last of which is a savepoint that rolls back alone. While it is open, the database's own statements and transactions throw, so that no other code runs inside it; after it ends, the handle's do. If SQLite rolls back all of it, as on `INSERT OR ROLLBACK`, the handle's statements throw rather than run outside it. It is the only way to begin or end one: a statement that begins with `BEGIN`, `COMMIT`, `END`, `ROLLBACK`, `SAVEPOINT` or `RELEASE`, after blanks, comments and `;`, throws. |
| `db.from_transaction<T>(body: (Transaction) -> Promise<T>): Promise<T>` | As `transaction`, giving what the body gives. |
| `db.close(): void` | Closes the database, with its statements, those of rows left partly read too; the methods throw after it. A transaction open is rolled back, and its promise rejects, with the error of its body if that throws. Without it, the database closes once neither the program nor rows left partly read hold it. |
| `Value` | `(Int \| Float \| String \| Binary)?`: INTEGER, REAL, TEXT, BLOB or NULL. TEXT that is not UTF-8 is read as `Binary`. |
| `Transaction` | The handle of an open transaction, as above. |
| `OpenMode` | `'ro'`, `'rw'` or `'rwc'`, as `SQLite.open` takes them. |
| `Row` | A row of a query, whose columns its methods read by their names, as below. |
| `SQLiteError` | `message` and `code`, SQLite's extended result code, or 21 (`SQLITE_MISUSE`) for a misuse that the package finds: not one statement, a count of parameters that differs, a closed database. |

A `Row`'s methods:

- `row.int(name)`, `row.float(name)`, `row.text(name)` and `row.blob(name)` give the column as an `Int?`, a `Float?`, a `String?` and a `Binary?`, nil for NULL, so that `!` reads a column that is never NULL.
  - `float` converts an INTEGER too, to the nearest Float beyond 2^53.
  - TEXT that is not UTF-8 is a Binary, which `blob` reads.
- `row.value(name)` gives the column as a `Value`, of whichever type.
- `row.names()` gives the names of the columns, in the order of the query.
- A column of another type than the method's is a `CastError`, and one that the row does not have a `ValueError`.

Notes:

- The calls are synchronous: the program waits for SQLite, and for a lock up to `busy_timeout`.
- SQLite is built without loadable extensions and for one thread, as a Lerta program runs its code on one.

## License

MIT or Apache-2.0, at your option: [LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE). SQLite, in `native/sqlite3`, is in the public domain.
