# sqlite

SQLite for Lerta. The package carries SQLite 3.55.0 (`native/sqlite3`, the public-domain amalgamation), which a build compiles with the program, so it needs no SQLite on the system.

```lerta
import SQLite from 'sqlite'

db := SQLite.open('app.db')
db.execute 'CREATE TABLE IF NOT EXISTS people (id INTEGER PRIMARY KEY, name TEXT)'
db.execute 'INSERT INTO people (name) VALUES (?)', ['ann']
for row in db.query('SELECT id, name FROM people WHERE id >= ?', [1])
  print "#{row['id']}: #{row['name']}"
db.close()
```

| Name | |
|---|---|
| `SQLite.open(path: String): SQLite` | Opens the file, creating it if there is none; `':memory:'` and `file:` URIs as SQLite takes them. |
| `db.execute(sql, parameters = []): Int` | Runs one statement and gives the rows it inserted, updated or deleted. |
| `db.query(sql, parameters = []): Row[]` | Runs one statement and gives its rows. Columns of one name throw: name them apart with `AS`. |
| `db.last_insert_id(): Int` | The rowid of the last row inserted, or 0. |
| `db.close(): void` | Closes the database; the methods throw after it. Without it, the database closes once nothing holds it. |
| `Value` | `(Int \| Float \| String \| Binary)?`: INTEGER, REAL, TEXT, BLOB or NULL. TEXT that is not UTF-8 is read as `Binary`. |
| `Row` | `Map<String, Value>`, by column name. |
| `SQLiteError` | `message` and `code`, SQLite's extended result code, or 21 (`SQLITE_MISUSE`) for a misuse that the package finds: not one statement, a count of parameters that differs, a closed database. |

- The calls are synchronous: the program waits for SQLite.
- SQLite is built without loadable extensions and for one thread, as a Lerta program runs its code on one.
